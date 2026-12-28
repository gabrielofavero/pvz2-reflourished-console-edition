# Durable desktop compatibility audits. Python 3.10+ is an explicit prerequisite.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [ValidateSet('Start','Run','Status','Cancel','Resume','Report','Triage','Gate','Interactive')][string]$Action = 'Start',
    [string]$RunId,
    [ValidateSet('smoke','content-smoke','inventory','scenario','all-level-load','all-level-play','mechanics','full','xbox','self-test')][string]$Suite = 'smoke',
    [string[]]$Case,
    [switch]$PlanOnly,
    [switch]$SkipIfBusy,
    [string]$WorkRoot,
    [string]$Msys2Root,
    [ValidateSet('aot','jit')][string]$Backend = 'aot',
    [int[]]$Seed = @(0),
    [ValidateRange(0,2147483647)][int]$ExplorationSeed = 0,
    [ValidateRange(0,64)][int]$GeneratedCases = 8,
    [ValidateRange(0,16)][int]$ExplorationCases = 4,
    [ValidateSet('all','worlds','minigames','plants','zombies')][string]$Focus = 'all',
    [int]$Part,
    [int]$Parts = 1,
    [ValidateRange(1,60)][int]$ZombieSeconds = 3,
    [ValidateSet('640x360','1280x720','1920x1080','3840x2160')][string]$Surface = '1280x720',
    [ValidateSet('normal','unpaced')][string]$Pacing = 'normal',
    [ValidateSet('normal','maximum')][string]$GameplaySpeed = 'normal',
    [ValidateRange(0,1048576)][int]$CaseMemoryBudgetMB = 0,
    [ValidateRange(1,32)][int]$Workers = 1,
    [ValidateRange(1,86400)][int]$CaseTimeoutSeconds = 120,
    [ValidateRange(1,86400)][int]$StageTimeoutSeconds = 60,
    [ValidateRange(1,86400)][int]$DiscoveryTimeoutSeconds = 1800,
    [ValidateRange(1,86400)][int]$GameplayIdleTimeoutSeconds = 180,
    [ValidateRange(1,604800)][int]$TotalTimeoutSeconds = 600,
    [ValidateRange(16,1048576)][int]$ArtifactBudgetMB = 2048,
    [string]$RoutesFile,
    [string]$ProfileRoot,
    [string]$Obb,
    [string]$StartupCdnArchive,
    [string]$Probe,
    [string]$GuestDir,
    [string]$JitDir,
    [string]$AotIdentity,
    [string]$AngleDir,
    [string]$InventoryDependencies,
    [string]$InventoryFile,
    [string]$XboxPackage,
    [string]$ConsoleIp,
    [string]$XboxObservations,
    [string]$AfterRunId,
    [string]$ParentRunId,
    [string]$BaselineRunId,
    [string]$RerunManifest,
    [ValidateRange(1,86400)][int]$GateMaxSeconds
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-environment.ps1')
$configuration = Get-BuildConfiguration $WorkRoot $Msys2Root
$python = Get-Command python -ErrorAction Stop
& $python.Source -c 'import sys; sys.exit(0 if sys.version_info >= (3,10) else 1)'
if ($LASTEXITCODE) { throw 'Compatibility audits require Python 3.10 or later; no build was started.' }
# JSON over stdin preserves arrays and values without shell command construction.
$request = @{}
foreach ($key in $PSBoundParameters.Keys) { $request[$key] = $PSBoundParameters[$key] }
$request.Action = $Action
if ($PSBoundParameters.ContainsKey('PlanOnly')) { $request.PlanOnly = [bool]$PlanOnly }
if ($PSBoundParameters.ContainsKey('SkipIfBusy')) { $request.SkipIfBusy = [bool]$SkipIfBusy }
$request.Root = $configuration.Root
$request.WorkRoot = $configuration.WorkRoot
$request.Assets = $configuration.Assets
$savedPath = Join-Path $configuration.Root 'out\build-config.json'
if (-not $RerunManifest -and (Test-Path -LiteralPath $savedPath)) {
    $saved = Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json
    if ($saved.WorkRoot -eq $configuration.WorkRoot) {
        foreach ($name in @('Obb','StartupCdnArchive')) {
            if (-not $request.ContainsKey($name) -and $saved.$name) { $request[$name] = $saved.$name }
        }
    }
}
$json = $request | ConvertTo-Json -Depth 12 -Compress
if ($Action -eq 'Interactive') {
    # Leave stdin connected to the terminal for the resume/restart prompt.
    $payload = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($json))
    & $python.Source (Join-Path $configuration.Root 'tools\run_audit.py') $payload
    return
}
$output = $json | & $python.Source (Join-Path $configuration.Root 'tools\compatibility_audit.py')
$code = $LASTEXITCODE
if ($output) { ($output -join "`n") | ConvertFrom-Json }
if ($code) { throw "Compatibility audit $Action failed (exit $code). See the structured result above." }
