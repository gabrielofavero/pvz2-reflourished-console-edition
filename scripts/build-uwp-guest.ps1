# Both UWP hosts share one guest translation; reuse only fully verified outputs.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([string]$WorkRoot, [string]$Msys2Root, [string]$Layout)
$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $config = Get-BuildConfiguration $WorkRoot $Msys2Root
    if (-not $Layout) { $Layout = Join-Path $config.WorkRoot 'aot\layout.txt' }
    $guestDir = Join-Path $config.WorkRoot 'dev-xbox-guest'
    $probeDir = Join-Path $config.WorkRoot 'dev-xbox-probe'
    $translatorDir = Join-Path $config.WorkRoot 'dev-xbox-translator'
    $receipt = Join-Path $guestDir 'pvz2-build.json'
    $generated = @('snx_offsets.h', 'aot_probe_pcs.h', 'guest_pcs.h', 'guest_stub_symbols.h', 'hook_table.h')
    $paths = @($PSCommandPath, $Layout, (Join-Path $config.Root 'build-lock.json'))
    foreach ($relative in @('scripts\build-translator.ps1', 'scripts\build-guest.ps1', 'scripts\guest-headers.ps1', 'scripts\build-aot-probe.ps1',
        'tools\snxtl\main.c', 'tools\snxtl\CMakeLists.txt', 'patches\scarletnx\0001-portable-windows-aot.patch', 'tools\build-hooks.py', 'tools\elf-image.py',
        'tools\verify-aot-coverage.py', 'tools\aot_audit.py', 'tools\test-elf-image.py', 'tools\abi_offsets.c', 'tools\aotprobe.c', 'tools\aotprobe-screen-audit.h',
        'deps\reflourished-darwin\data\hooks-1.5.0.json', 'xbox\aot\startup-coverage-1.5.0.json',
        'deps\reflourished-darwin-llvm\runtime\win\x64\scarletnx\scarletnx.patch')) { $paths += Join-Path $config.Root $relative }
    $paths += Get-ChildItem -LiteralPath (Join-Path $config.Root 'tools\probe-guest') -File | Select-Object -ExpandProperty FullName
    $paths += Get-ChildItem -LiteralPath (Join-Path $config.Root 'xbox\host') -Filter '*.h' -File |
        Where-Object Name -notin $generated | Select-Object -ExpandProperty FullName
    foreach ($line in Get-Content -LiteralPath $Layout) {
        if ($line -match '^\s*([^#].*?)\s+0x[0-9a-f]+\s*$') {
            $library = $Matches[1].Trim()
            if (-not [IO.Path]::IsPathRooted($library)) { $library = Join-Path (Split-Path -Parent $Layout) $library }
            $paths += $library
        }
    }
    $sourceLines = @($paths | Sort-Object -Unique | ForEach-Object { "$_ $((Get-FileHash -LiteralPath $_).Hash)" })
    $optimization = if ($env:SNXTL_OPT) { $env:SNXTL_OPT } else { '0' }
    $sourceLines += "SNXTL_OPT=$optimization;SNXTL_A64=$env:SNXTL_A64"
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $fingerprint = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($sourceLines -join "`n")))).Replace('-', '') }
    finally { $sha.Dispose() }
    $guestLock = Enter-BuildLock (Join-Path $config.WorkRoot '.pvz2-guest.lock')
    try {
        if (Test-Path -LiteralPath $receipt) {
            $built = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
            $valid = $built.SourceFingerprint -eq $fingerprint -and $built.Outputs.Count -ge 9
            if ($valid) {
                foreach ($output in $built.Outputs) {
                    if (-not (Test-Path -LiteralPath $output.Path) -or (Get-FileHash -LiteralPath $output.Path).Hash -ne $output.Sha256) {
                        $valid = $false
                        break
                    }
                }
            }
            if ($valid) { Write-Host 'Reusing the verified UWP guest and probe build.'; return }
        }
        $tools = @{ WorkRoot = $config.WorkRoot; Msys2Root = $config.Msys2Root }
        & (Join-Path $PSScriptRoot 'build-translator.ps1') @tools -ToolOnly -ToolOutDir $translatorDir
        $oldPath = $env:PATH
        $oldOptimization = $env:SNXTL_OPT
        $oldJobs = $env:SNXTL_JOBS
        try {
            $env:SNXTL_OPT = $optimization
            if (-not $env:SNXTL_JOBS) { $env:SNXTL_JOBS = [string](Get-BuildParallelism) }
            $snxtl = Join-Path $translatorDir 'snxtl.exe'
            $hooks = Join-Path $config.Root 'deps\reflourished-darwin\data\hooks-1.5.0.json'
            & (Join-Path $PSScriptRoot 'build-guest.ps1') @tools -Snxtl $snxtl -Layout $Layout -Hooks $hooks -OutDir $guestDir
            & (Join-Path $PSScriptRoot 'build-aot-probe.ps1') @tools -Snxtl $snxtl -ZlibSource (Join-Path $config.WorkRoot 'zdeps\zlib-1.3.1') -OutDir $probeDir
        } finally { $env:PATH = $oldPath; $env:SNXTL_OPT = $oldOptimization; $env:SNXTL_JOBS = $oldJobs }
        $outputs = @((Join-Path $guestDir 'pvz2_native.dll'), (Join-Path $guestDir 'pvz2_guest.img'),
            (Join-Path $guestDir 'symbols.json'), (Join-Path $guestDir 'startup-entries.txt'),
            (Join-Path $probeDir 'snx_probe_image.dll'), (Join-Path $probeDir 'snx_probe.img'))
        $outputs += $generated | ForEach-Object { Join-Path $config.Root "xbox\host\$_" }
        if (Test-Path -LiteralPath (Join-Path $probeDir 'aotprobe.exe')) { $outputs += Join-Path $probeDir 'aotprobe.exe' }
        [ordered]@{
            SourceFingerprint = $fingerprint
            Outputs = @($outputs | ForEach-Object { @{ Path = $_; Sha256 = (Get-FileHash -LiteralPath $_).Hash } })
        } | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $receipt -Encoding UTF8
    } finally { $guestLock.Dispose() }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "UWP guest build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished uwp guest build $pvz2BuildStatus."
    }
}
