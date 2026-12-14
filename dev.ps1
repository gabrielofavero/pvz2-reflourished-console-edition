# Dot-source from PowerShell to load the local development commands.
[CmdletBinding()]
param(
    [string]$WorkRoot = (Join-Path (Split-Path -Qualifier $PSScriptRoot) 'snx'),
    [string]$Msys2Root = (Join-Path (Split-Path -Qualifier $PSScriptRoot) 'msys64')
)

$pvz2Dev = @{
    Root = $PSScriptRoot
    WorkRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($WorkRoot)
    Msys2Root = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Msys2Root)
}
$pvz2Dev.PcExe = Join-Path $pvz2Dev.WorkRoot 'rfl-x64-portable\PvZ2 Reflourished x64.exe'

function run-pc {
    [CmdletBinding()]
    param()

    if (-not (Test-Path -LiteralPath $pvz2Dev.PcExe -PathType Leaf)) {
        throw "No PC executable at $($pvz2Dev.PcExe). Run build-pc first."
    }
    Write-Host "PC executable: $($pvz2Dev.PcExe)"
    Start-Process -FilePath $pvz2Dev.PcExe -WorkingDirectory (Split-Path -Parent $pvz2Dev.PcExe) -ErrorAction Stop
}

function build-pc {
    [CmdletBinding()]
    param([string]$Apk)

    $ErrorActionPreference = 'Stop'
    $stagedApk = Join-Path (Split-Path -Parent $pvz2Dev.PcExe) 'Game\pvz2.apk'
    if ($Apk) {
        $apkFile = Get-Item -LiteralPath $Apk
        if ($apkFile.PSIsContainer) { throw "Supply an APK file: $Apk" }
        $Apk = $apkFile.FullName
        if ($Apk -eq $stagedApk) { $Apk = '' }
    } elseif (-not (Test-Path -LiteralPath $stagedApk -PathType Leaf)) {
        throw 'Supply the Reflourished 1.5.0 APK with build-pc -Apk <path>.'
    }

    & (Join-Path $pvz2Dev.Root 'scripts\build-desktop-host.ps1') `
        -Msys2Root $pvz2Dev.Msys2Root -WorkRoot $pvz2Dev.WorkRoot -Apk $Apk
    $exe = Get-Item -LiteralPath $pvz2Dev.PcExe
    Write-Host "PC executable: $($exe.FullName)"
}

function import-xbox {
    [CmdletBinding()]
    param(
        [string]$Package,
        [string]$ConsoleIp = 'xbox'
    )

    $ErrorActionPreference = 'Stop'
    if (-not $Package) {
        $outDir = Join-Path $pvz2Dev.Root 'out\dev-xbox'
        if (Test-Path -LiteralPath $outDir -PathType Container) {
            $Package = Get-ChildItem -LiteralPath $outDir -Filter 'PvZ2Reflourished.Phase0_*_x64.appx' -File |
                Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
        }
        if (-not $Package) { throw "No Xbox package in $outDir. Run build-xbox or specify import-xbox -Package <path>." }
    }

    $file = Get-Item -LiteralPath $Package
    if ($file.PSIsContainer -or $file.Extension -ne '.appx') { throw "Supply a signed Xbox APPX file: $Package" }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($file.FullName)
    try {
        $manifest = $archive.GetEntry('AppxManifest.xml')
        if (-not $manifest -or -not $archive.GetEntry('AppxSignature.p7x')) {
            throw "Missing manifest or signature in $($file.FullName)"
        }
        $reader = [IO.StreamReader]::new($manifest.Open())
        try { [xml]$appx = $reader.ReadToEnd() }
        finally { $reader.Dispose() }
    } finally { $archive.Dispose() }

    $identity = $appx.Package.Identity
    if ($identity.Name -cne 'PvZ2Reflourished.Phase0' -or $identity.Publisher -cne 'CN=PvZ2ReflourishedPhase0' -or
        $identity.ProcessorArchitecture -ne 'x64' -or 'Windows.Xbox' -notin $appx.Package.Dependencies.TargetDeviceFamily.Name) {
        throw "APPX does not match the PvZ2 Reflourished Xbox development package: $($file.FullName)"
    }

    Write-Host "Xbox package: $($file.FullName)"
    Write-Host "Xbox Device Portal: https://${ConsoleIp}:11443/"
    & (Join-Path $pvz2Dev.Root 'scripts\xbox-run.ps1') -ConsoleIp $ConsoleIp -Package $file.FullName `
        -Deploy -ExpectedVersion ([version]$identity.Version)
}

function build-xbox {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$ConsoleIp = 'xbox',
        [string]$Layout = (Join-Path $pvz2Dev.WorkRoot 'aot\layout.txt'),
        [string]$AngleDir = (Join-Path $pvz2Dev.Root 'out\uwp-angle\angle\out\uwp-x64'),
        [string]$Obb,
        [string]$StartupCdnArchive
    )

    $ErrorActionPreference = 'Stop'
    $scripts = Join-Path $pvz2Dev.Root 'scripts'
    $outDir = Join-Path $pvz2Dev.Root 'out\dev-xbox'
    $xboxRun = Join-Path $scripts 'xbox-run.ps1'
    $zlib = Join-Path $pvz2Dev.WorkRoot 'zdeps\zlib-1.3.1'
    $hooks = Join-Path $pvz2Dev.Root 'deps\reflourished-darwin\data\hooks-1.5.0.json'
    $pcData = Join-Path $env:LOCALAPPDATA 'PvZ2 Reflourished'
    if (-not $Obb) { $Obb = Join-Path $pcData 'sdcard\Android\obb\com.ea.game.pvz2_rfl\main.675.com.ea.game.pvz2_rfl.obb' }
    if (-not $StartupCdnArchive) {
        $archive = Join-Path $pcData 'No_Backup\1.5.0.main.tar'
        if (Test-Path -LiteralPath $archive -PathType Leaf) { $StartupCdnArchive = $archive }
    }
    foreach ($file in @($Layout, $hooks, (Join-Path $zlib 'zlib.h'), $Obb,
            (Join-Path $AngleDir 'libEGL.dll'), (Join-Path $AngleDir 'libGLESv2.dll'))) {
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing Xbox build input: $file" }
    }
    if ($StartupCdnArchive -and -not (Test-Path -LiteralPath $StartupCdnArchive -PathType Leaf)) {
        throw "Missing startup archive: $StartupCdnArchive"
    }
    if ($Version) {
        $components = $Version.Major, $Version.Minor, $Version.Build, $Version.Revision
        if ($Version.Revision -lt 0 -or $Version -eq [version]'0.0.0.0' -or
            ($components | Measure-Object -Maximum).Maximum -gt 65535) {
            throw 'Use a four-part APPX version with components from 0 to 65535 and at least one nonzero component.'
        }
    }

    $tools = @{ Msys2Root = $pvz2Dev.Msys2Root; WorkRoot = $pvz2Dev.WorkRoot }
    $translatorDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-translator'
    $guestDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-guest'
    $probeDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-probe'
    & (Join-Path $scripts 'build-translator.ps1') @tools -ToolOnly -ToolOutDir $translatorDir
    $snxtl = Join-Path $translatorDir 'snxtl.exe'
    $originalPath = $env:PATH
    $originalOptimization = $env:SNXTL_OPT
    if (-not $originalOptimization) { $env:SNXTL_OPT = '0' }
    try {
        & (Join-Path $scripts 'build-guest.ps1') @tools -Snxtl $snxtl -Layout $Layout -Hooks $hooks -OutDir $guestDir
        & (Join-Path $scripts 'build-aot-probe.ps1') @tools -Snxtl $snxtl -ZlibSource $zlib -OutDir $probeDir
    } finally {
        $env:SNXTL_OPT = $originalOptimization
        $env:PATH = $originalPath
    }

    if (-not $Version) {
        $versions = @([version]'0.16.0.0')
        try { $versions += & $xboxRun -ConsoleIp $ConsoleIp -InstalledVersion }
        catch { Write-Warning "Unable to read the installed Xbox version: $($_.Exception.Message)" }
        if (Test-Path -LiteralPath $outDir -PathType Container) {
            $versions += Get-ChildItem -LiteralPath $outDir -Filter 'PvZ2Reflourished.Phase0_*_x64.appx' -File |
                ForEach-Object {
                    if ($_.Name -match '^PvZ2Reflourished\.Phase0_(\d+\.\d+\.\d+\.\d+)_x64\.appx$') {
                        [version]$Matches[1]
                    }
                }
        }
        $latest = $versions | Sort-Object -Descending | Select-Object -First 1
        if ($latest.Build -eq 65535) { throw 'Supply the next APPX version with build-xbox -Version <version>.' }
        $Version = [version]::new($latest.Major, $latest.Minor, ($latest.Build + 1), 0)
    }

    & (Join-Path $scripts 'build-xbox-package.ps1') -Version $Version -OutDir $outDir -ZlibSource $zlib `
        -AotDll (Join-Path $guestDir 'pvz2_native.dll') -RealGuestImage (Join-Path $guestDir 'pvz2_guest.img') `
        -AotExecDll (Join-Path $probeDir 'snx_probe_image.dll') -GuestImage (Join-Path $probeDir 'snx_probe.img') `
        -AngleDir $AngleDir -Obb $Obb -StartupCdnArchive $StartupCdnArchive
    import-xbox -ConsoleIp $ConsoleIp -Package (Join-Path $outDir "PvZ2Reflourished.Phase0_${Version}_x64.appx")
}
