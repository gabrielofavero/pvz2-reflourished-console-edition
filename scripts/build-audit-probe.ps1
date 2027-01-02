# Rebuild the desktop audit probe against the existing translated guest.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([string]$WorkRoot, [string]$Msys2Root, [string]$GuestDir, [string]$ProbeDir,
    [ValidatePattern('^[a-zA-Z0-9_-]+\.exe$')][string]$OutputName = 'aotprobe.exe')
$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    . (Join-Path $PSScriptRoot 'guest-headers.ps1')
    $config = Get-BuildConfiguration $WorkRoot $Msys2Root
    if (-not $GuestDir) { $GuestDir = Join-Path $config.WorkRoot 'dev-xbox-guest' }
    if (-not $ProbeDir) { $ProbeDir = Join-Path $config.WorkRoot 'dev-xbox-probe' }
    $GuestDir = (Resolve-Path -LiteralPath $GuestDir).Path
    $ProbeDir = (Resolve-Path -LiteralPath $ProbeDir).Path
    $zlib = Join-Path $ProbeDir 'zlib'
    $dll = Join-Path $GuestDir 'pvz2_native.dll'
    $image = Join-Path $GuestDir 'pvz2_guest.img'
    $symbols = Join-Path $GuestDir 'symbols.json'
    $stubs = Join-Path $GuestDir 'stubs.json'
    $hookTable = Join-Path $GuestDir 'hooks\hook_table.h'
    foreach ($path in @($dll, $image, $symbols, $stubs, $hookTable, (Join-Path $zlib 'zstddeclib.c'))) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing existing guest/probe prerequisite: $path" }
    }
    Assert-BuildSpace @(@{Path=$config.Root;Bytes=64MB}, @{Path=$ProbeDir;Bytes=256MB}, @{Path=$env:TEMP;Bytes=128MB})
    $lock = Enter-BuildLock (Join-Path $config.WorkRoot '.pvz2-guest.lock')
    $stage = Join-Path $ProbeDir ('audit-build-' + [guid]::NewGuid().ToString('N'))
    try {
        $hostDir = Join-Path $stage 'xbox\host'
        $toolDir = Join-Path $stage 'tools'
        New-Item -ItemType Directory -Path $hostDir, $toolDir -Force | Out-Null
        Copy-Item -Path (Join-Path $config.Root 'xbox\host\*.h') -Destination $hostDir
        Copy-Item -LiteralPath (Join-Path $config.Root 'tools\aotprobe.c'), (Join-Path $config.Root 'tools\aotprobe-screen-audit.h') -Destination $toolDir
        $geo = Get-Content -LiteralPath $symbols -Raw | ConvertFrom-Json
        $stubTable = Get-Content -LiteralPath $stubs -Raw | ConvertFrom-Json
        Write-GuestHeaders $geo $stubTable $hostDir
        Copy-Item -LiteralPath $hookTable -Destination (Join-Path $hostDir 'hook_table.h') -Force
        $rflib = Join-Path $GuestDir 'hooks\libRFLib.so'
        $rflibHash = if (Test-Path -LiteralPath $rflib) { (Get-FileHash -LiteralPath $rflib -Algorithm SHA256).Hash }
        $variantFlag = switch ($rflibHash) {
            '9BE4B844E6B3C1F61096A2891801B7245700C9A59DDD91C17FCE618B120A237A' { '/DPVZ2_AUDIT_RFLIB_BASE' }
            'AFFD41027E9DFBDD089B1ADE409E82554C6F02CA739B76132076FEA543B3F6F1' { '/DPVZ2_AUDIT_RFLIB_R02' }
            default { '' }
        }
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC Build Tools are required to rebuild the audit probe.' }
        $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
        $zlibSources = @('adler32','crc32','deflate','trees','inflate','inffast','inftrees','zutil','gzlib','gzread','gzwrite','gzclose','zstddeclib')
        $zlibInputs = ($zlibSources | ForEach-Object { '"' + (Join-Path $zlib "$_.c") + '"' }) -join ' '
        $cmd = Join-Path $stage 'build.cmd'
        @('@echo off', "call `"$vcvars`" >nul", 'if errorlevel 1 exit /b 1', 'cd /d "%~dp0"',
            "cl /nologo /O2 /W3 /std:c++17 /EHsc /Fe:aotprobe.exe /DPVZ2_GUEST_ZLIB /DPVZ2_GUEST_ZSTD $variantFlag /I`"$zlib`" $zlibInputs /Tp`"$toolDir\aotprobe.c`" /link /SUBSYSTEM:CONSOLE") |
            Set-Content -LiteralPath $cmd -Encoding ascii
        & cmd.exe /c "`"$cmd`""
        if ($LASTEXITCODE) { throw 'Audit probe compilation failed.' }
        $candidate = Join-Path $stage 'aotprobe.exe'
        & $candidate guest $dll $image
        if ($LASTEXITCODE) { throw 'Audit probe rejected the cached guest; the previous executable was retained.' }
        & $candidate silent-audio-selftest
        if ($LASTEXITCODE) { throw 'Silent PCM queue self-test failed; the previous executable was retained.' }
        & $candidate surface-geometry-selftest
        if ($LASTEXITCODE) { throw 'Surface and input geometry self-test failed; the previous executable was retained.' }
        & $candidate coop-contact-selftest
        if ($LASTEXITCODE) { throw 'Co-op contact self-test failed; the previous executable was retained.' }
        $destination = Join-Path $ProbeDir $OutputName
        # Publish by replacing the directory entry rather than overwriting existing hard links.
        & python -c 'import os,sys;os.replace(sys.argv[1],sys.argv[2])' $candidate $destination
        if ($LASTEXITCODE) { throw 'Verified audit probe could not be published.' }
        Get-FileHash -LiteralPath $destination -Algorithm SHA256
    } finally {
        $lock.Dispose()
        if (Test-Path -LiteralPath $stage) {
            $owned = Get-Item -LiteralPath $stage
            if ($owned.Parent.FullName -ne $ProbeDir -or $owned.LinkType) { throw "Unexpected staging path: $stage" }
            Remove-Item -LiteralPath $owned.FullName -Recurse -Force
        }
    }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Audit probe build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished audit probe build $pvz2BuildStatus."
    }
}
