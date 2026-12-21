# Durable desktop compatibility audits. Python 3.10+ is an explicit prerequisite.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [ValidateSet('Start','Run','Status','Cancel','Resume','Report')][string]$Action = 'Start',
    [string]$RunId,
    [ValidateSet('smoke','all-level-load','mechanics','full','self-test')][string]$Suite = 'smoke',
    [string[]]$Case,
    [string]$WorkRoot,
    [string]$Msys2Root,
    [ValidateSet('aot','jit')][string]$Backend = 'aot',
    [int[]]$Seed = @(0),
    [ValidateSet('1280x720','1920x1080','3840x2160')][string]$Surface = '1280x720',
    [ValidateRange(1,32)][int]$Workers = 1,
    [ValidateRange(1,86400)][int]$CaseTimeoutSeconds = 120,
    [ValidateRange(1,86400)][int]$StageTimeoutSeconds = 60,
    [ValidateRange(1,604800)][int]$TotalTimeoutSeconds = 600,
    [ValidateRange(16,1048576)][int]$ArtifactBudgetMB = 2048,
    [string]$RoutesFile,
    [string]$ProfileRoot,
    [string]$Obb,
    [string]$StartupCdnArchive,
    [string]$Probe,
    [string]$GuestDir,
    [string]$AngleDir,
    [string]$ParentRunId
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
$request.Root = $configuration.Root
$request.WorkRoot = $configuration.WorkRoot
$request.Assets = $configuration.Assets
$savedPath = Join-Path $configuration.Root 'out\build-config.json'
if (Test-Path -LiteralPath $savedPath) {
    $saved = Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json
    if ($saved.WorkRoot -eq $configuration.WorkRoot) {
        foreach ($name in @('Obb','StartupCdnArchive')) {
            if (-not $request.ContainsKey($name) -and $saved.$name) { $request[$name] = $saved.$name }
        }
    }
}
$output = ($request | ConvertTo-Json -Depth 12 -Compress) | & $python.Source (Join-Path $configuration.Root 'tools\compatibility_audit.py')
$code = $LASTEXITCODE
if ($output) { ($output -join "`n") | ConvertFrom-Json }
if ($code) { throw "Compatibility audit $Action failed (exit $code). See the structured result above." }
