# Dot-source from PowerShell to load the local development commands.
[CmdletBinding()]
param(
    [string]$WorkRoot,
    [string]$Msys2Root
)

. (Join-Path $PSScriptRoot 'scripts\build-environment.ps1')
. (Join-Path $PSScriptRoot 'scripts\dev-env.ps1')
$buildConfiguration = Get-BuildConfiguration $WorkRoot $Msys2Root
$pvz2Dev = @{
    Root = $PSScriptRoot
    WorkRoot = $buildConfiguration.WorkRoot
    Msys2Root = $buildConfiguration.Msys2Root
}
# Reuse the portable PC build and its compiler output directory on every build.
$pvz2Dev.PcExe = Join-Path $pvz2Dev.WorkRoot 'rfl-x64-portable\PvZ2 Reflourished x64.exe'
# Versioned APPX files here are managed dev builds. Keep release and rollback copies elsewhere.
$pvz2Dev.XboxOut = Join-Path $pvz2Dev.Root 'out\dev-xbox'
$pvz2Dev.PcUwpOut = Join-Path $pvz2Dev.Root 'out\dev-pc-uwp'
. (Join-Path $pvz2Dev.Root 'scripts\xbox-package-identity.ps1')

function run-audit {
    [CmdletBinding()]
    param(
        [string]$ProfileRoot,
        [string]$InventoryFile,
        [ValidateRange(1,60)][int]$ZombieSeconds = 3
    )
    $arguments = @{}
    foreach ($key in $PSBoundParameters.Keys) { $arguments[$key] = $PSBoundParameters[$key] }
    & (Join-Path $pvz2Dev.Root 'scripts\compatibility-audit.ps1') -Action Interactive -Suite content-smoke `
        -WorkRoot $pvz2Dev.WorkRoot -Msys2Root $pvz2Dev.Msys2Root @arguments
}

function run-pc {
    [CmdletBinding()]
    param()

    if (-not (Test-Path -LiteralPath $pvz2Dev.PcExe -PathType Leaf)) {
        throw "No PC executable at $($pvz2Dev.PcExe). Run build-pc first."
    }
    Write-Host "PC executable: $($pvz2Dev.PcExe)"
    Start-Process -FilePath $pvz2Dev.PcExe -WorkingDirectory (Split-Path -Parent $pvz2Dev.PcExe) -ErrorAction Stop
}

function play-pc {
    [CmdletBinding()]
    param([string]$Package)

    $ErrorActionPreference = 'Stop'
    if (-not $Package) {
        $Package = Get-CurrentXboxPackages $pvz2Dev.XboxOut |
            Sort-Object { [version]($_.Name -split '_')[1] } -Descending |
            Select-Object -First 1 -ExpandProperty FullName
        if (-not $Package) { throw 'Run build-xbox first or supply play-pc -Package <signed Xbox APPX>.' }
    }
    & (Join-Path $pvz2Dev.Root 'scripts\play-pc.ps1') -Package $Package -WorkRoot $pvz2Dev.WorkRoot
}

function build-pc {
    [CmdletBinding()]
    param([string]$Apk)

    $ErrorActionPreference = 'Stop'
    $pvz2BuildInProgress = $true
    try {
        $settings = Get-DevEnv $pvz2Dev.Root
        $zipEnabled = $false
        if ($settings.BUILD_WINDOWS_PORTABLE_ZIP -and
            -not [bool]::TryParse($settings.BUILD_WINDOWS_PORTABLE_ZIP, [ref]$zipEnabled)) {
            throw 'Set BUILD_WINDOWS_PORTABLE_ZIP to true or false in .env.'
        }
        $portableDir = Split-Path -Parent $pvz2Dev.PcExe
        $zipPath = $null
        if ($zipEnabled) {
            $zipPath = $portableDir
            if ($settings.WINDOWS_PORTABLE_ZIP_PATH) {
                $zipPath = Resolve-DevEnvPath $pvz2Dev.Root $settings.WINDOWS_PORTABLE_ZIP_PATH
            }
            if ([IO.Path]::GetExtension($zipPath) -ine '.zip' -or [IO.Directory]::Exists($zipPath)) {
                $zipPath = [IO.Path]::Combine($zipPath, 'PvZ2Reflourished-x64-portable.zip')
            }
        }
        $stagedApk = Join-Path $portableDir 'Game\pvz2.apk'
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
        if ($zipPath) { Write-DevPortableZip $exe $zipPath }
    } catch {
        & (Join-Path $PSScriptRoot 'scripts\send-ntfy.ps1') -Title 'Desktop host build failed' `
            -Message 'PvZ2 Reflourished desktop host build failed. See the build output for details.'
        throw
    }
    & (Join-Path $PSScriptRoot 'scripts\send-ntfy.ps1') -Title 'Desktop host build completed' `
        -Message "Built the PvZ2 Reflourished desktop host. Executable: $($exe.FullName)"
}

function Write-DevPortableZip([IO.FileInfo]$Executable, [string]$Destination) {
    $dlls = @(Get-ChildItem -LiteralPath $Executable.DirectoryName -Filter '*.dll' -File)
    $apkPath = Join-Path $Executable.DirectoryName 'Game\pvz2.apk'
    $apk = Get-Item -LiteralPath $apkPath -ErrorAction SilentlyContinue
    $files = @($Executable) + $dlls
    if ($apk -and -not $apk.PSIsContainer) { $files += $apk }

    $bytes = ($files | Measure-Object -Property Length -Sum).Sum
    Assert-BuildSpace @(
        @{ Path = $pvz2Dev.Root; Bytes = 0 },
        @{ Path = $pvz2Dev.WorkRoot; Bytes = 0 },
        @{ Path = $env:TEMP; Bytes = 0 },
        @{ Path = $Destination; Bytes = [long]($bytes * 1.01) + 1MB }
    )
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Destination)) | Out-Null
    $temporary = "$Destination.$([guid]::NewGuid().ToString('N')).partial"
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    try {
        $archive = [IO.Compression.ZipFile]::Open($temporary, [IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($file in $files) {
                $entry = if ($file.FullName -eq $apkPath) { 'Game/pvz2.apk' } else { $file.Name }
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                    $archive, $file.FullName, $entry, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
            }
        } finally {
            $archive.Dispose()
        }
        Publish-DevArtifact $temporary $Destination
        Write-Host "Portable ZIP: $Destination"
    } finally {
        if ([IO.File]::Exists($temporary)) { [IO.File]::Delete($temporary) }
    }
}

function Publish-DevArtifact([string]$Temporary, [string]$Destination) {
    if ([IO.File]::Exists($Destination)) {
        [IO.File]::Replace($Temporary, $Destination, [NullString]::Value)
    } else {
        [IO.File]::Move($Temporary, $Destination)
    }
}

function Copy-DevPackageOutput([string]$Package, [string]$Certificate, [string]$Directory) {
    [IO.Directory]::CreateDirectory($Directory) | Out-Null
    foreach ($source in @($Certificate, $Package)) {
        if (-not $source) { continue }
        $destination = [IO.Path]::Combine($Directory, [IO.Path]::GetFileName($source))
        if ($source -eq $destination) { continue }
        $temporary = "$destination.$([guid]::NewGuid().ToString('N')).partial"
        try {
            [IO.File]::Copy($source, $temporary)
            Publish-DevArtifact $temporary $destination
            Write-Host "Saved $destination"
        } finally {
            if ([IO.File]::Exists($temporary)) { [IO.File]::Delete($temporary) }
        }
    }
}

function Get-DevXboxPackages([string]$Directory) {
    if (Test-Path -LiteralPath $Directory -PathType Container) {
        Get-ChildItem -LiteralPath $Directory -Filter 'PvZ2Reflourished*_x64.appx' -File |
            Where-Object { $_.Name -match '^PvZ2Reflourished_\d+\.\d+\.\d+\.\d+_x64\.appx$' }
    }
}

function Get-NextDevUwpVersion([string]$ConsoleIp = 'xbox', [switch]$ReadXbox) {
    $versions = @([version](Get-BuildLock).minimumPackageVersion)
    $versions += Get-AppxPackage -Name 'PvZ2Reflourished.DevPC' | ForEach-Object { [version]$_.Version }
    $versions += $(Get-DevXboxPackages $pvz2Dev.XboxOut; Get-DevXboxPackages (Join-Path $pvz2Dev.XboxOut 'pending')) |
        ForEach-Object { [version]($_.Name -split '_')[1] }
    $pcPackage = Join-Path $pvz2Dev.PcUwpOut 'PvZ2Reflourished.appx'
    if (Test-Path -LiteralPath $pcPackage) {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $archive = [IO.Compression.ZipFile]::OpenRead($pcPackage)
        try {
            $reader = [IO.StreamReader]::new($archive.GetEntry('AppxManifest.xml').Open())
            try { [xml]$manifest = $reader.ReadToEnd() } finally { $reader.Dispose() }
            $versions += [version]$manifest.Package.Identity.Version
        } finally { $archive.Dispose() }
    }
    if ($ReadXbox) {
        try { $versions += & (Join-Path $pvz2Dev.Root 'scripts\xbox-run.ps1') -ConsoleIp $ConsoleIp -InstalledVersion }
        catch { Write-Warning "Unable to read the installed Xbox version: $($_.Exception.Message)" }
    }
    $latest = $versions | Sort-Object -Descending | Select-Object -First 1
    if ($latest.Build -eq 65535) { throw 'Supply the next APPX version with -Version <version>.' }
    [version]::new($latest.Major, $latest.Minor, ($latest.Build + 1), 0)
}

function Enter-DevXboxOutput {
    $outDir = $pvz2Dev.XboxOut
    foreach ($directory in @((Split-Path -Parent $outDir), $outDir, (Join-Path $outDir 'pending'))) {
        New-Item -ItemType Directory -Path $directory -Force | Out-Null
        $item = Get-Item -LiteralPath $directory -Force
        if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Xbox development output must be a local directory: $directory"
        }
    }
    $lockPath = Join-Path $outDir '.build.lock'
    try { [IO.File]::Open($lockPath, 'OpenOrCreate', 'ReadWrite', 'None') }
    catch [IO.IOException] { throw "Cannot lock $outDir. Check for another Xbox development build or import. $_" }
}

function Install-DevXboxPackage([string]$Package, [string]$ConsoleIp) {
    $file = Get-Item -LiteralPath $Package
    $identity = (Get-XboxPackageManifest $file.FullName).Package.Identity
    Write-Host "Xbox package: $($file.FullName)"
    Write-Host "Xbox Device Portal: https://${ConsoleIp}:11443/"
    & (Join-Path $pvz2Dev.Root 'scripts\xbox-run.ps1') -ConsoleIp $ConsoleIp -Package $file.FullName `
        -Deploy -ExpectedVersion ([version]$identity.Version)
    [ordered]@{ Version = [string]$identity.Version; Family = 'PvZ2Reflourished_1c7sm03v380bp';
        Package = $file.Name; Sha256 = (Get-FileHash -LiteralPath $file.FullName).Hash;
        VerifiedUtc = [DateTime]::UtcNow.ToString('o') } | ConvertTo-Json |
        Set-Content -LiteralPath (Join-Path $pvz2Dev.XboxOut 'deployment.json') -Encoding UTF8
}

function Move-DevXboxPackage([string]$Package, [string]$Destination) {
    if ($Package -ne $Destination) {
        if (Test-Path -LiteralPath $Destination -PathType Leaf) {
            [IO.File]::Replace($Package, $Destination, [NullString]::Value)
        } else {
            Move-Item -LiteralPath $Package -Destination $Destination
        }
    }
    Get-DevXboxPackages (Split-Path -Parent $Destination) |
        Where-Object FullName -ne $Destination |
        Remove-Item -Force
}

function Complete-DevXboxBuild([string]$Package, [string]$ConsoleIp) {
    $retained = Join-Path $pvz2Dev.XboxOut (Split-Path -Leaf $Package)
    try { Install-DevXboxPackage $Package $ConsoleIp }
    catch { throw "Xbox deployment failed. Signed APPX available at $Package. $_" }

    Move-DevXboxPackage $Package $retained
    Write-Host "Retained Xbox package: $retained"
}

function import-xbox {
    [CmdletBinding()]
    param(
        [string]$Package,
        [string]$ConsoleIp = 'xbox'
    )

    $ErrorActionPreference = 'Stop'
    if ($Package) {
        Install-DevXboxPackage $Package $ConsoleIp
        return
    }

    $outputLock = Enter-DevXboxOutput
    try {
        $pendingDir = Join-Path $pvz2Dev.XboxOut 'pending'
        $file = Get-CurrentXboxPackages $pendingDir | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if (-not $file) {
            $file = Get-CurrentXboxPackages $pvz2Dev.XboxOut | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        }
        if (-not $file) { throw "No Xbox package in $($pvz2Dev.XboxOut). Run build-xbox or specify import-xbox -Package <path>." }
        Complete-DevXboxBuild $file.FullName $ConsoleIp
    } finally {
        $outputLock.Dispose()
    }
}

Set-Alias -Name deploy-xbox -Value import-xbox

function import-xbox-save {
    [CmdletBinding()]
    param(
        [Parameter(Position = 0)][string]$Path,
        [string]$ConsoleIp = 'xbox',
        [ValidateRange(1,65535)][int]$Port = 11443
    )

    & (Join-Path $pvz2Dev.Root 'scripts\xbox-save.ps1') -Action Import @PSBoundParameters
}

function export-xbox-save {
    [CmdletBinding()]
    param(
        [Parameter(Position = 0)][string]$Path,
        [string]$ConsoleIp = 'xbox',
        [ValidateRange(1,65535)][int]$Port = 11443,
        [switch]$Force
    )

    & (Join-Path $pvz2Dev.Root 'scripts\xbox-save.ps1') -Action Export @PSBoundParameters
}

function extract-logs-xbox {
    [CmdletBinding()]
    param(
        [string]$ConsoleIp = 'xbox',
        [int]$Port = 11443,
        [string]$OutDir,
        [string]$PackageFullName,
        [string]$User,
        [securestring]$Password
    )

    & (Join-Path $pvz2Dev.Root 'scripts\extract-logs-xbox.ps1') @PSBoundParameters
}

function build-xbox {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$ConsoleIp = 'xbox',
        [string]$Layout,
        [string]$AngleDir,
        [string]$Obb,
        [string]$StartupCdnArchive,
        [string]$SmokeRunId,
        [ValidateRange(1,86400)][int]$SmokeMaxSeconds,
        [switch]$PackageOnly
    )

    Build-DevUwp @PSBoundParameters -Jit
}

Set-Alias -Name build-xbox-jit -Value build-xbox

function build-xbox-aot {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$ConsoleIp = 'xbox',
        [string]$Layout,
        [string]$AngleDir,
        [string]$Obb,
        [string]$StartupCdnArchive,
        [string]$SmokeRunId,
        [ValidateRange(1,86400)][int]$SmokeMaxSeconds,
        [switch]$PackageOnly
    )

    Build-DevUwp @PSBoundParameters
}

function build-pc-uwp {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$Layout,
        [string]$AngleDir,
        [string]$Obb,
        [string]$StartupCdnArchive,
        [string]$SmokeRunId,
        [ValidateRange(1,86400)][int]$SmokeMaxSeconds,
        [switch]$PackageOnly
    )

    Build-DevUwp @PSBoundParameters -PcUwp -Jit
}

function build-pc-uwp-aot {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$Layout,
        [string]$AngleDir,
        [string]$Obb,
        [string]$StartupCdnArchive,
        [string]$SmokeRunId,
        [ValidateRange(1,86400)][int]$SmokeMaxSeconds,
        [switch]$PackageOnly
    )

    Build-DevUwp @PSBoundParameters -PcUwp
}

function Build-DevUwp {
    [CmdletBinding()]
    param(
        [version]$Version,
        [string]$ConsoleIp = 'xbox',
        [string]$Layout = (Join-Path $pvz2Dev.WorkRoot 'aot\layout.txt'),
        [string]$AngleDir = (Join-Path $pvz2Dev.Root 'out\uwp-angle\angle\out\uwp-x64'),
        [string]$Obb,
        [string]$StartupCdnArchive,
        [string]$SmokeRunId,
        [int]$SmokeMaxSeconds,
        [switch]$PcUwp,
        [switch]$Jit,
        [switch]$PackageOnly
    )

    $ErrorActionPreference = 'Stop'
    $targetName = if ($PcUwp) { 'Windows UWP' } else { 'Xbox' }
    $pvz2BuildInProgress = $true
    $result = @{}
    $outputLock = $null
    try {
        try {
            if ([bool]$SmokeRunId -ne [bool]$SmokeMaxSeconds) { throw 'Supply both SmokeRunId and SmokeMaxSeconds to enable the measured smoke gate.' }
            $outDir = if ($PcUwp) { $pvz2Dev.PcUwpOut } else { $pvz2Dev.XboxOut }
            $settings = Get-DevEnv $pvz2Dev.Root
            $outputSetting = if ($PcUwp) { $settings.WINDOWS_UWP_PATH } else { $settings.XBOX_BUILD_PATH }
            $deliveryDir = $null
            if ($outputSetting) {
                $deliveryDir = Resolve-DevEnvPath $pvz2Dev.Root $outputSetting
                if ($deliveryDir.TrimEnd('\', '/') -eq $outDir) { $deliveryDir = $null }
                elseif ($deliveryDir.StartsWith("$outDir\", [StringComparison]::OrdinalIgnoreCase)) {
                    throw "Choose an output folder outside the managed build directory $outDir."
                }
            }
            $scripts = Join-Path $pvz2Dev.Root 'scripts'
            $setupArgs = @{ Mode = 'Full'; WorkRoot = $pvz2Dev.WorkRoot; Msys2Root = $pvz2Dev.Msys2Root }
            if ($Obb) { $setupArgs.Obb = $Obb }
            if ($StartupCdnArchive) { $setupArgs.StartupCdnArchive = $StartupCdnArchive }
            # Fresh checkouts reconstruct missing inputs; existing machines use saved paths.
            $savedPath = Join-Path $pvz2Dev.Root 'out\build-config.json'
            $saved = if (Test-Path -LiteralPath $savedPath) { Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json }
            if (-not $saved -or $saved.WorkRoot -ne $pvz2Dev.WorkRoot -or
                -not (Test-Path -LiteralPath (Join-Path $pvz2Dev.WorkRoot 'prefix')) -or
                -not (Test-Path -LiteralPath $Layout) -or -not (Test-Path -LiteralPath (Join-Path $AngleDir 'libGLESv2.dll'))) {
                & (Join-Path $scripts 'bootstrap-build.ps1') @setupArgs
                $saved = Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json
            } else {
                $buildLock = Get-BuildLock
                if (-not $PSBoundParameters.ContainsKey('Layout') -and
                    ($saved.DarwinCommit -ne $buildLock.darwin.commit -or
                     $saved.InputBundleSha256 -ne $buildLock.inputBundle.sha256)) {
                    $setupArgs.Mode = 'Assets'
                    & (Join-Path $scripts 'bootstrap-build.ps1') @setupArgs
                    $saved = Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json
                } else {
                    & (Join-Path $scripts 'bootstrap-deps.ps1')
                }
                & (Join-Path $scripts 'build-uwp-angle.ps1') -WorkRoot $pvz2Dev.WorkRoot
            }
            if ($saved -and $saved.WorkRoot -eq $pvz2Dev.WorkRoot) {
                if (-not $Obb) { $Obb = $saved.Obb }
                if (-not $StartupCdnArchive) { $StartupCdnArchive = $saved.StartupCdnArchive }
            }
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
                if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing UWP build input: $file" }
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

            # Both hosts compile the same generated guest headers and reuse the same build cache.
            $outputLock = Enter-DevXboxOutput
            $directory = New-Item -ItemType Directory -Path $outDir -Force
            if ($directory.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "UWP development output must be a local directory: $outDir"
            }
            $expandedBytes = (Get-Item -LiteralPath $Obb).Length + 1GB
            $requiredByDrive = @{}
            $locations = @(
                @{ Path = $outDir; Bytes = 2 * $expandedBytes },
                @{ Path = $pvz2Dev.WorkRoot; Bytes = 4GB },
                @{ Path = $env:TEMP; Bytes = $expandedBytes })
            if ($PcUwp) { $locations += @{ Path = (Get-AppxDefaultVolume).PackageStorePath; Bytes = $expandedBytes } }
            if ($deliveryDir) { $locations += @{ Path = $deliveryDir; Bytes = $expandedBytes } }
            foreach ($location in $locations) {
                $driveRoot = [IO.Path]::GetPathRoot($location.Path)
                $requiredByDrive[$driveRoot] += $location.Bytes
            }
            foreach ($driveRoot in $requiredByDrive.Keys) {
                if ([IO.DriveInfo]::new($driveRoot).AvailableFreeSpace -lt $requiredByDrive[$driveRoot]) {
                    throw ('Need {0:N1} GB free on {1} for the UWP build.' -f ($requiredByDrive[$driveRoot] / 1GB), $driveRoot)
                }
            }
            Build-DevUwpPackage -Scripts $scripts -OutDir $outDir -ConsoleIp $ConsoleIp -Version $Version `
                -Layout $Layout -Hooks $hooks -Zlib $zlib -Obb $Obb -StartupCdnArchive $StartupCdnArchive -AngleDir $AngleDir `
                -SmokeRunId $SmokeRunId -SmokeMaxSeconds $SmokeMaxSeconds -PcUwp:$PcUwp -Jit:$Jit -Result $result
        } catch {
            & (Join-Path $PSScriptRoot 'scripts\send-ntfy.ps1') -Title "$targetName build failed" `
                -Message "PvZ2 Reflourished $targetName build failed. See the build output for details."
            throw
        }
        $package = $result.Package
        & (Join-Path $PSScriptRoot 'scripts\send-ntfy.ps1') -Title "$targetName build completed" `
            -Message "Built PvZ2 Reflourished version $($result.Version). Package: $package"
        $deliveryError = $null
        if ($deliveryDir) {
            $certificate = if (-not $PcUwp) { Join-Path $outDir 'PvZ2Reflourished.cer' }
            try { Copy-DevPackageOutput $package $certificate $deliveryDir }
            catch {
                $deliveryError = $_
                Write-Warning "Could not copy package $($result.Version) to $deliveryDir. $($_.Exception.Message)"
            }
        }
        if ($PackageOnly) {
            if ($deliveryError) { throw $deliveryError }
            Write-Host "Built package $($result.Version) (installation skipped): $package"
            return
        }
        if ($PcUwp) {
            Write-Host "PC UWP package: $package"
            try {
                & (Join-Path $scripts 'install-pc-uwp.ps1') -Package $package -Elevate
                $installed = Get-AppxPackage -Name 'PvZ2Reflourished.DevPC' |
                    Where-Object Publisher -eq 'CN=PvZ2ReflourishedDevPC, OID.2.25.311729368913984317654407730594956997722=1'
                if (-not $installed -or [version]$installed.Version -ne $result.Version) {
                    throw "Windows did not register PC UWP version $($result.Version)."
                }
                $manifest = Get-AppxPackageManifest -Package $installed.PackageFullName
                if ($manifest.Package.Properties.DisplayName -ne 'PvZ2 Reflourished' -or
                    $manifest.Package.Applications.Application.VisualElements.DisplayName -ne 'PvZ2 Reflourished') {
                    throw 'Windows registered an unexpected PC UWP display name.'
                }
                Write-Host "Installed PC UWP version $($result.Version)"
            } catch {
                throw "PC UWP install failed. Package available at $package. $_"
            }
        } else {
            Complete-DevXboxBuild $package $ConsoleIp
        }
        if ($deliveryError) { throw $deliveryError }
    } finally {
        if ($outputLock) { $outputLock.Dispose() }
    }
}

function Build-DevUwpPackage {
    param($Scripts, $OutDir, $ConsoleIp, [version]$Version, $Layout, $Hooks, $Zlib, $Obb, $StartupCdnArchive, $AngleDir,
        [string]$SmokeRunId, [int]$SmokeMaxSeconds, [switch]$PcUwp, [switch]$Jit, [hashtable]$Result)

    $pendingDir = Join-Path $outDir 'pending'
    $tools = @{ Msys2Root = $pvz2Dev.Msys2Root; WorkRoot = $pvz2Dev.WorkRoot }
    $translatorDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-translator'
    $guestDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-guest'
    $probeDir = Join-Path $pvz2Dev.WorkRoot 'dev-xbox-probe'
    & (Join-Path $scripts 'build-uwp-guest.ps1') @tools -Layout $Layout
    $preflight = & (Join-Path $probeDir 'aotprobe.exe') guest (Join-Path $guestDir 'pvz2_native.dll') (Join-Path $guestDir 'pvz2_guest.img')
    $preflight | Out-Host
    if ($LASTEXITCODE -ne 0 -or $preflight -notcontains 'JNI NONFATAL LOGGER PASS') {
        throw 'Guest preflight failed or the probe is missing the JNI nonfatal logger check.'
    }
    & (Join-Path $scripts 'test-rfl-sort.ps1') @tools -Layout $Layout -OutDir (Join-Path $outDir 'rfl-sort')
    & python (Join-Path $pvz2Dev.Root 'tools\audit-compact-switches.py') `
        (Join-Path $guestDir 'pvz2_guest.img') (Join-Path $guestDir 'symbols.json') $Layout `
        --out (Join-Path $outDir 'switch-audit.json')
    if ($LASTEXITCODE -ne 0) { throw 'Compact switch preflight could not complete' }
    if ($SmokeRunId) {
        & (Join-Path $scripts 'compatibility-audit.ps1') @tools -Action Gate -RunId $SmokeRunId -GateMaxSeconds $SmokeMaxSeconds `
            -GuestDir $guestDir -Obb $Obb -StartupCdnArchive $StartupCdnArchive | Out-Host
    }

    if (-not $Version) {
        $Version = Get-NextDevUwpVersion -ConsoleIp $ConsoleIp -ReadXbox:(-not $PcUwp)
    }

    $scratchDirs = 'stage', 'obj' | ForEach-Object { Join-Path $outDir $_ }
    foreach ($directory in $scratchDirs) {
        if (Test-Path -LiteralPath $directory) {
            $item = Get-Item -LiteralPath $directory -Force
            if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw "UWP packaging scratch must be a local directory: $directory"
            }
        }
    }
    $packageName = if ($PcUwp) { 'PvZ2Reflourished.appx' } else { "PvZ2Reflourished_${Version}_x64.appx" }
    $packageDir = Join-Path $outDir 'obj'
    $package = Join-Path $(if ($PcUwp) { $outDir } else { $pendingDir }) $packageName
    try {
        & (Join-Path $scripts 'build-xbox-package.ps1') -Version $Version -OutDir $outDir -PackageDir $packageDir -ZlibSource $zlib `
            -AotDll (Join-Path $guestDir 'pvz2_native.dll') -RealGuestImage (Join-Path $guestDir 'pvz2_guest.img') `
            -AotExecDll (Join-Path $probeDir 'snx_probe_image.dll') -GuestImage (Join-Path $probeDir 'snx_probe.img') `
            -AngleDir $AngleDir -Obb $Obb -StartupCdnArchive $StartupCdnArchive -PcUwp:$PcUwp -Jit:$Jit
        $builtPackage = Join-Path $packageDir $packageName
        if ($PcUwp) {
            if (Test-Path -LiteralPath $package -PathType Leaf) {
                [IO.File]::Replace($builtPackage, $package, [NullString]::Value)
            } else {
                Move-Item -LiteralPath $builtPackage -Destination $package
            }
        } else {
            Move-DevXboxPackage $builtPackage $package
        }
    } finally {
        foreach ($directory in $scratchDirs) {
            if (Test-Path -LiteralPath $directory -PathType Container) {
                $item = Get-Item -LiteralPath $directory -Force
                if ($item.Parent.FullName -ne $outDir -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                    throw "Unexpected UWP scratch directory: $directory"
                }
                Remove-Item -LiteralPath $item.FullName -Recurse -Force
            }
        }
    }
    $Result.Package = $package
    $Result.Version = $Version
}
