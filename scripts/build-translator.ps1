<#
.SYNOPSIS
    Sets up the build-time translator: MSYS2 CLANG64 at the versions the x64 build is
    pinned to, ScarletNX's recompiler library at the commit the project patches, and
    tools/snxtl built against it.

.DESCRIPTION
    The UWP guest uses the pinned LLVM toolchain and the portable AOT patch.
    This script reproduces the documented route end to end, and is idempotent: re-running
    it only redoes what is missing.

    Nothing here ends up in the package. It installs a build toolchain outside the repo.

.PARAMETER Msys2Root
    Where MSYS2 lives (or goes). Its clang64 tree carries clang 23 and LLVM 23.

.PARAMETER WorkRoot
    Working folder for the ScarletNX checkout, its install prefix and the snxtl build.
    ASCII and short on purpose: the recompiler's build does not enjoy long or non-ASCII
    paths, and this folder is always outside the repository.

.PARAMETER SkipPackages
    Skip the pinned CLANG64 package install (when the packages are already there).

.PARAMETER Force
    Re-download and re-extract MSYS2 even if it is present.

.PARAMETER ToolOnly
    Builds snxtl from this checkout using the already installed toolchain and prefix.

.PARAMETER ToolOutDir
    Directory for the snxtl build. Defaults to <WorkRoot>\snxtl-build.

.EXAMPLE
    .\scripts\build-translator.ps1 -Msys2Root D:\msys64 -WorkRoot D:\snx
#>
[CmdletBinding()]
param(
    [string]$Msys2Root,
    [string]$WorkRoot,
    [switch]$SkipPackages,
    [switch]$Force,
    [switch]$ToolOnly,
    [string]$ToolOutDir
)

$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $configuration = Get-BuildConfiguration $WorkRoot $Msys2Root
    $WorkRoot = $configuration.WorkRoot
    $Msys2Root = $configuration.Msys2Root
    if (-not $ToolOutDir) { $ToolOutDir = Join-Path $WorkRoot 'snxtl-build' }
    $buildLock = Get-BuildLock
    $repo = Split-Path -Parent $PSScriptRoot
    $darwin = Join-Path $repo 'deps\reflourished-darwin-llvm'

    function Say($msg) { Write-Host "[translator] $msg" -ForegroundColor Cyan }
    function Step($msg) { Write-Host "[translator] == $msg ==" -ForegroundColor Green }

    # The MSYS2 base archive. Any recent one works: the pinned package list is installed on top
    # of it, and `pacman -U` installs exact versions whatever the base had.
    $msysBaseVersion = $buildLock.msys2.version
    $msysBaseUrl = $buildLock.msys2.url

    function Invoke-Msys([string]$script, [switch]$ClangOnPath) {
        $prefix = 'export CMAKE_BUILD_PARALLEL_LEVEL=' + (Get-BuildParallelism) + '; '
        if ($ClangOnPath) { $prefix += 'export PATH=/clang64/bin:$PATH; ' }
        $bash = Join-Path $Msys2Root 'usr\bin\bash.exe'
        & $bash -lc "$prefix$script"
        if ($LASTEXITCODE -ne 0) { throw "msys script failed (exit $LASTEXITCODE): $script" }
    }

    # MSYS2's tools take a Windows path with forward slashes; this avoids the /c/... rewriting.
    function ConvertTo-MsysPath([string]$path) { $path -replace '\\', '/' }

    function Set-PortableAotBackend {
        $patch = Join-Path $repo 'patches\scarletnx\0001-portable-windows-aot.patch'
        $head = Invoke-GitProbe @('-C', $scarlet, 'rev-parse', '--verify', 'HEAD')
        if ($head.ExitCode -ne 0 -or $head.Output -ne $buildLock.scarletNxCommit) {
            throw 'Portable AOT requires the pinned ScarletNX checkout. Run setup.ps1 first.'
        }
        $check = Invoke-GitProbe @('-C', $scarlet, 'apply', '--check', $patch)
        if ($check.ExitCode -eq 0) {
            Invoke-BuildCommand git @('-C', $scarlet, 'apply', $patch)
        } else {
            $applied = Invoke-GitProbe @('-C', $scarlet, 'apply', '--reverse', '--check', $patch)
            if ($applied.ExitCode -ne 0) { throw "Portable AOT patch conflicts with $scarlet; local changes were preserved." }
        }
        $buildUnix = ConvertTo-MsysPath (Join-Path $scarlet 'build\lib')
        $prefixUnix = ConvertTo-MsysPath $prefix
        Invoke-Msys "cmake --build '$buildUnix' --target scarletnx-recompiler && cmake --install '$buildUnix' --prefix '$prefixUnix' > /dev/null" -ClangOnPath
    }

    function Build-Snxtl {
        Step 'snxtl'
        $toolsUnix = ConvertTo-MsysPath (Join-Path $repo 'tools\snxtl')
        $buildUnix = ConvertTo-MsysPath $ToolOutDir
        $scarletUnix = ConvertTo-MsysPath $scarlet
        $prefixUnix = ConvertTo-MsysPath $prefix
        # The installed headers reach into the ScarletNX source tree.
        Invoke-Msys "cmake -S '$toolsUnix' -B '$buildUnix' -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$prefixUnix -DCMAKE_C_FLAGS=-I$scarletUnix/src && cmake --build '$buildUnix'" -ClangOnPath
        $exe = Join-Path $ToolOutDir 'snxtl.exe'
        Say "ready: $exe"
        Say "run it with: `$env:PATH = '$(Join-Path $Msys2Root 'clang64\bin');' + `$env:PATH; & '$exe' <library.so> [cache-dir]"
    }

    $scarlet = Join-Path $WorkRoot 'ScarletNX'
    $prefix = Join-Path $WorkRoot 'prefix'
    if ($ToolOnly) {
        Set-PortableAotBackend
        Build-Snxtl
        return
    }

    # ---------------------------------------------------------------- MSYS2

    Step 'MSYS2'
    $bashExe = Join-Path $Msys2Root 'usr\bin\bash.exe'
    if ($Force -or -not (Test-Path $bashExe)) {
        if (Test-Path -LiteralPath $Msys2Root) { throw "Refusing to replace existing MSYS2 at $Msys2Root. Choose an empty path for a fresh install." }
        $downloadDir = Join-Path $repo 'out\bootstrap\downloads'
        $sfx = Join-Path $downloadDir "msys2-base-$msysBaseVersion.sfx.exe"
        Get-CheckedDownload $msysBaseUrl $sfx $buildLock.msys2.sha256
        $scratch = Join-Path $repo ('out\bootstrap\msys-extract-' + [guid]::NewGuid())
        New-Item -ItemType Directory -Path $scratch -Force | Out-Null
        try {
            Say "extracting to $Msys2Root"
            $process = Start-Process -FilePath $sfx -ArgumentList @('-y', ('-o"{0}"' -f $scratch)) -Wait -WindowStyle Hidden -PassThru
            if ($process.ExitCode -ne 0) { throw "MSYS2 extraction failed: $($process.ExitCode)" }
            $extracted = Join-Path $scratch 'msys64'
            if (-not (Test-Path -LiteralPath (Join-Path $extracted 'usr\bin\bash.exe'))) { throw 'MSYS2 archive has no bash.exe' }
            New-Item -ItemType Directory -Path (Split-Path -Parent $Msys2Root) -Force | Out-Null
            Move-Item -LiteralPath $extracted -Destination $Msys2Root
        } finally {
            $resolvedScratch = [IO.Path]::GetFullPath($scratch)
            $expectedParent = [IO.Path]::GetFullPath((Join-Path $repo 'out\bootstrap'))
            if ([IO.Path]::GetDirectoryName($resolvedScratch) -ne $expectedParent) { throw 'Unexpected MSYS2 scratch path' }
            Remove-Item -LiteralPath $resolvedScratch -Recurse -Force
        }
        if (-not (Test-Path $bashExe)) { throw "extraction did not produce $bashExe" }
    }
    Say "MSYS2 at $Msys2Root"
    if (-not $SkipPackages) {
        # A second shell completes upgrades that replace the MSYS2 runtime itself.
        Invoke-Msys 'pacman -Syu --noconfirm'
        Invoke-Msys 'pacman -Syu --noconfirm'
    }

    # The pinned list and scripts come from the Darwin LLVM toolchain checkout. They are copied to an
    # ASCII path inside MSYS2 and their CRLF stripped: a carriage return in the package list
    # breaks every URL it builds, and one in the patch stops `git apply`.
    $stage = Join-Path $Msys2Root 'sn-setup'
    New-Item -ItemType Directory -Path $stage -Force | Out-Null
    $sources = @(
        (Join-Path $darwin 'runtime\win\x64\setup-msys2.sh'),
        (Join-Path $darwin 'runtime\win\x64\msys2-clang64.txt'),
        (Join-Path $darwin 'runtime\win\x64\scarletnx\build-scarletnx.sh'),
        (Join-Path $darwin 'runtime\win\x64\scarletnx\scarletnx.patch')
    )
    foreach ($src in $sources) {
        if (-not (Test-Path $src)) { throw "missing $src - run scripts\bootstrap-deps.ps1 first" }
        $name = Split-Path -Leaf $src
        $text = (Get-Content $src -Raw) -replace "`r`n", "`n"
        [IO.File]::WriteAllText((Join-Path $stage $name), $text)
    }

    if (-not $SkipPackages) {
        Step 'CLANG64 packages'
        Invoke-Msys "bash $(ConvertTo-MsysPath (Join-Path $stage 'setup-msys2.sh'))"
    }
    # git is not in the MSYS2 base archive any more, and the ScarletNX fetch needs it.
    Invoke-Msys 'pacman -S --noconfirm --needed git'

    # ---------------------------------------------------------------- ScarletNX

    Step 'ScarletNX recompiler'
    New-Item -ItemType Directory -Path $WorkRoot -Force | Out-Null
    # The upstream helper replaces a wrong checkout; preserve it and report instead.
    if (Test-Path -LiteralPath (Join-Path $scarlet '.git')) {
        $head = & git -C $scarlet rev-parse HEAD
        if ($LASTEXITCODE -ne 0 -or $head -ne $buildLock.scarletNxCommit) { throw "ScarletNX at $scarlet is not pinned to $($buildLock.scarletNxCommit). Choose a new WorkRoot." }
    }
    Invoke-Msys "bash $(ConvertTo-MsysPath (Join-Path $stage 'build-scarletnx.sh')) $(ConvertTo-MsysPath $scarlet)" -ClangOnPath

    Step 'install prefix'
    Set-PortableAotBackend

    # ---------------------------------------------------------------- snxtl

    Build-Snxtl
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Translator build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished translator build $pvz2BuildStatus."
    }
}
