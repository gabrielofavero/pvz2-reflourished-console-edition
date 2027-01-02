# Shared configuration and checked I/O for fresh and existing build machines.
# SPDX-License-Identifier: GPL-2.0-only
function Get-BuildLock {
    Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\build-lock.json') -Raw | ConvertFrom-Json
}

function Get-BuildConfiguration([string]$WorkRoot, [string]$Msys2Root) {
    $repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    $configPath = Join-Path $repo 'out\build-config.json'
    $saved = if (Test-Path -LiteralPath $configPath) { Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json }
    if (-not $WorkRoot) { $WorkRoot = $env:PVZ2_WORK_ROOT }
    if (-not $WorkRoot -and $saved) { $WorkRoot = $saved.WorkRoot }
    if (-not $WorkRoot) { $WorkRoot = Join-Path ([IO.Path]::GetPathRoot($repo)) 'snx' }
    if (-not $Msys2Root) { $Msys2Root = $env:PVZ2_MSYS2_ROOT }
    if (-not $Msys2Root -and $saved) { $Msys2Root = $saved.Msys2Root }
    if (-not $Msys2Root) { $Msys2Root = Join-Path ([IO.Path]::GetPathRoot($WorkRoot)) 'msys64' }
    $WorkRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($WorkRoot)
    $Msys2Root = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Msys2Root)
    foreach ($path in @($WorkRoot, $Msys2Root)) {
        if ($path -match '[^\x20-\x7e]|[\s''"`$;&|<>!%()]' -or $path -notmatch '^[A-Za-z]:\\') {
            throw "Use a local, short ASCII build path without spaces or shell metacharacters: $path"
        }
        if (-not (Test-Path -LiteralPath ([IO.Path]::GetPathRoot($path)))) { throw "Build drive is not mounted: $path" }
    }
    [pscustomobject]@{
        Root = $repo; WorkRoot = $WorkRoot; Msys2Root = $Msys2Root
        Assets = Join-Path $WorkRoot 'inputs\reflourished-1.5.0'
        AngleDir = Join-Path $repo 'out\uwp-angle\angle\out\uwp-x64'
    }
}

function Invoke-BuildCommand([string]$File, [string[]]$Arguments) {
    & $File @Arguments | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "$File failed with exit code $LASTEXITCODE" }
}

function Invoke-GitProbe([string[]]$Arguments) {
    # Windows PowerShell 5 treats redirected native stderr as ErrorRecords.
    # A nonzero exit is expected when checking whether a patch applies.
    $ErrorActionPreference = 'Continue'
    $output = & git @Arguments 2>&1
    [pscustomobject]@{ ExitCode = $LASTEXITCODE; Output = ($output | Out-String).Trim() }
}

function Get-BuildParallelism {
    if ($env:PVZ2_BUILD_JOBS) {
        $jobs = 0
        if (-not [int]::TryParse($env:PVZ2_BUILD_JOBS, [ref]$jobs) -or $jobs -lt 1) { throw 'PVZ2_BUILD_JOBS must be a positive integer' }
        return $jobs
    }
    $memory = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory
    [int][Math]::Max(1, [Math]::Min([Environment]::ProcessorCount, [Math]::Floor(($memory - 2GB) / 2GB)))
}

function Enter-BuildLock([string]$Path) {
    $deadline = (Get-Date).AddMinutes(30)
    while ($true) {
        try { return [IO.File]::Open($Path, 'OpenOrCreate', 'ReadWrite', 'None') }
        catch [IO.IOException] {
            if ((Get-Date) -ge $deadline) { throw "Timed out waiting for build lock: $Path" }
            Start-Sleep -Seconds 1
        }
    }
}

function Assert-BuildSpace([object[]]$Locations) {
    $totals = @{}
    foreach ($location in $Locations) {
        $drive = [IO.Path]::GetPathRoot([IO.Path]::GetFullPath($location.Path))
        $totals[$drive] += [long]$location.Bytes
    }
    $errors = @()
    foreach ($drive in $totals.Keys) {
        $free = [IO.DriveInfo]::new($drive).AvailableFreeSpace
        Write-Host ('Disk {0}: {1:N1} GB free; budget {2:N1} GB.' -f $drive, ($free / 1GB), ($totals[$drive] / 1GB))
        if ($free -lt $totals[$drive]) { $errors += ('{0} needs {1:N1} GB free, has {2:N1} GB' -f $drive, ($totals[$drive] / 1GB), ($free / 1GB)) }
    }
    if ($errors.Count) { throw "Insufficient build space: $($errors -join '; '). Use setup.ps1 -WorkRoot <drive:\snx> -Msys2Root <drive:\msys64> on a drive with room, or free space and retry." }
}

function Get-CheckedDownload([string]$Url, [string]$Destination, [string]$Sha256, [long]$Size = 0) {
    if (Test-Path -LiteralPath $Destination) {
        if ((-not $Size -or (Get-Item -LiteralPath $Destination).Length -eq $Size) -and
            (Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash -eq $Sha256) { return }
        throw "Cached input does not match its pin: $Destination. Move it aside and retry; it was not overwritten."
    }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Destination) | Out-Null
    $partial = "$Destination.partial"
    try {
        Invoke-BuildCommand curl.exe @('-fL', '--retry', '3', '--connect-timeout', '20', '--max-time', '1800', '-o', $partial, $Url)
        if ($Size -and (Get-Item -LiteralPath $partial).Length -ne $Size) { throw "Wrong download size: $Url" }
        if ((Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash -ne $Sha256) { throw "SHA256 mismatch: $Url" }
        Move-Item -LiteralPath $partial -Destination $Destination
    } finally {
        if (Test-Path -LiteralPath $partial) { Remove-Item -LiteralPath $partial -Force }
    }
}

function Get-PinnedCheckout([string]$Url, [string]$Commit, [string]$Directory, [string]$PreviousCommit) {
    $initialized = $false
    if (Test-Path -LiteralPath (Join-Path $Directory '.git')) {
        $headProbe = Invoke-GitProbe @('-C', $Directory, 'rev-parse', '--verify', 'HEAD')
        $head = $headProbe.Output
        if ($headProbe.ExitCode -eq 0) {
            if ($head -eq $Commit) { return }
            if ($PreviousCommit -and $head -eq $PreviousCommit) {
                $origin = Invoke-GitProbe @('-C', $Directory, 'remote', 'get-url', 'origin')
                $status = Invoke-GitProbe @('-C', $Directory, 'status', '--porcelain', '--untracked-files=all')
                if ($origin.ExitCode -eq 0 -and
                    ($origin.Output.TrimEnd('/') -replace '\.git$') -eq ($Url.TrimEnd('/') -replace '\.git$') -and
                    $status.ExitCode -eq 0 -and -not $status.Output) {
                    Invoke-BuildCommand git @('-C', $Directory, 'fetch', '--depth', '1', 'origin', $Commit)
                    Invoke-BuildCommand git @('-C', $Directory, 'checkout', '--detach', '--no-overwrite-ignore', 'FETCH_HEAD')
                    return
                }
            }
            throw "Wrong dependency revision or local changes at $Directory (expected $Commit, found $head). Existing checkout was not reset."
        }
        # A failed first fetch leaves an empty initialized repository. It is safe
        # to retry that fetch; preserve any directory with actual work in it.
        $origin = & git -C $Directory remote get-url origin
        if ($LASTEXITCODE -ne 0 -or $origin -ne $Url -or
            @(Get-ChildItem -LiteralPath $Directory -Force | Where-Object Name -ne '.git').Count) {
            throw "Incomplete dependency checkout contains unexpected files or origin: $Directory"
        }
        $initialized = $true
    }
    if (-not $initialized -and (Test-Path -LiteralPath $Directory) -and (Get-ChildItem -LiteralPath $Directory -Force | Select-Object -First 1)) { throw "Refusing to replace nonempty dependency directory: $Directory" }
    New-Item -ItemType Directory -Path $Directory -Force | Out-Null
    if (-not $initialized) {
        Invoke-BuildCommand git @('-C', $Directory, 'init', '-q')
        Invoke-BuildCommand git @('-C', $Directory, 'remote', 'add', 'origin', $Url)
    }
    Invoke-BuildCommand git @('-C', $Directory, 'config', 'core.autocrlf', 'false')
    Invoke-BuildCommand git @('-C', $Directory, 'config', 'core.longpaths', 'true')
    Invoke-BuildCommand git @('-C', $Directory, 'fetch', '--depth', '1', 'origin', $Commit)
    Invoke-BuildCommand git @('-C', $Directory, 'checkout', '--detach', 'FETCH_HEAD')
}

function Get-BuildPrerequisites {
    $lock = Get-BuildLock
    $missing = @()
    foreach ($command in @('git', 'python', 'curl.exe', 'tar.exe')) {
        if (-not (Get-Command $command -ErrorAction SilentlyContinue)) { $missing += $command }
    }
    if (Get-Command python -ErrorAction SilentlyContinue) {
        & python -c 'import sys; sys.exit(0 if sys.version_info >= (3, 10) else 1)'
        if ($LASTEXITCODE) { $missing += 'Python 3.10 or later (disable the Windows Store python alias if necessary)' }
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = if (Test-Path -LiteralPath $vswhere) { & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath }
    if (-not $vs) { $missing += 'Visual Studio 2022 C++ x64 build tools' }
    elseif (-not (Get-ChildItem -LiteralPath (Join-Path $vs 'VC\Tools\MSVC') -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'lib\x64\store\vcruntime.lib') })) { $missing += 'Visual Studio C++ UWP support (Store CRT libraries)' }
    $sdkRoot = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10'
    foreach ($relative in @("Include\$($lock.windowsSdk)\um\Windows.h", "bin\$($lock.windowsSdk)\x64\makeappx.exe", "bin\$($lock.windowsSdk)\x64\signtool.exe")) {
        if (-not (Test-Path -LiteralPath (Join-Path $sdkRoot $relative))) { $missing += "Windows SDK $($lock.windowsSdk): $relative" }
    }
    $missing
}

function Test-PinnedTranslatorEnvironment($Configuration) {
    $required = @('prefix\lib\libscarletnx-recompiler.a',
        'prefix\lib\cmake\ScarletNXRecompiler\ScarletNXRecompilerConfig.cmake')
    foreach ($relative in $required) {
        if (-not (Test-Path -LiteralPath (Join-Path $Configuration.WorkRoot $relative))) { return $false }
    }
    $darwin = Join-Path $Configuration.Root 'deps\reflourished-darwin-llvm'
    $packageList = Join-Path $darwin 'runtime\win\x64\msys2-clang64.txt'
    if (-not (Test-Path -LiteralPath $packageList)) { return $false }
    foreach ($line in Get-Content -LiteralPath $packageList) {
        if ($line -match '^\s*([^#\s]+)\s+(\S+)\s*$') {
            $package = "mingw-w64-clang-x86_64-$($Matches[1])-$($Matches[2])"
            if (-not (Test-Path -LiteralPath (Join-Path $Configuration.Msys2Root "var\lib\pacman\local\$package\desc"))) { return $false }
        }
    }
    $scarlet = Join-Path $Configuration.WorkRoot 'ScarletNX'
    $head = Invoke-GitProbe @('-C', $scarlet, 'rev-parse', '--verify', 'HEAD')
    if ($head.ExitCode -ne 0 -or $head.Output -ne (Get-BuildLock).scarletNxCommit) { return $false }
    $patch = Join-Path $darwin 'runtime\win\x64\scarletnx\scarletnx.patch'
    $check = Invoke-GitProbe @('-C', $scarlet, 'apply', '--reverse', '--check', $patch)
    $check.ExitCode -eq 0
}
