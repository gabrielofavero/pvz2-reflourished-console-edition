# Called by the compatibility supervisor's owned Xbox telemetry worker.
# No deployment, launch, or controller interaction is performed by sampling.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$PackageSha256,
    [Parameter(Mandatory)][string]$EvidenceDirectory,
    [string]$ConsoleIp = 'xbox',
    [string]$Observations
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'xbox-package-identity.ps1')
$family = 'PvZ2Reflourished_1c7sm03v380bp'
$assessment = [ordered]@{
    schema = 1; outcome = 'blocked'; finding = $null; package = $Package; package_sha256 = $PackageSha256
    family = $family; expected_version = $null; installed_version = $null; milestones = @(); gaps = @()
    checks = [ordered]@{ identity='not-run'; startup='not-run'; presentation='not-run'; memory='not-run'; input='not-run'; gameplay='not-run'; transition='not-run'; lifecycle='not-run' }
}
try {
    $expected = [version](Get-XboxPackageManifest $Package).Package.Identity.Version
    $assessment.expected_version = [string]$expected
    $installed = & (Join-Path $PSScriptRoot 'xbox-run.ps1') -ConsoleIp $ConsoleIp -InstalledVersion
    if (-not $installed) { throw 'Device Portal did not report an installed package with the required family.' }
    $assessment.installed_version = [string]$installed
    if ([version]$installed -ne $expected) { throw "Installed Xbox version $installed differs from package version $expected." }
    $assessment.checks.identity = 'observed'
    $assessment.milestones += 'console-identity-verified'
    $liveFile = Join-Path $EvidenceDirectory 'console-live.json'
    & (Join-Path $PSScriptRoot 'xbox-run.ps1') -ConsoleIp $ConsoleIp -ExpectedVersion $expected -Report -ReportPath $liveFile -QuietReport
    $live = Get-Content -LiteralPath $liveFile -Raw | ConvertFrom-Json
    if ($live.package_family -cne $family -or $live.app_version -ne [string]$expected) { throw 'The live telemetry identity differs from the verified installed package.' }
    $assessment.telemetry = [ordered]@{
        startup=$live.game_startup; launch=$live.game_launch; presentation=$live.angle; input=$live.gate_input; memory=$live.gate_memory
    }
    $failed = @()
    if ($live.game_startup.fault -or $live.game_startup.miss_pc -or $live.game_startup.undef_pc -or $live.game_startup.brk_pc) {
        $assessment.checks.startup = 'failed'; $failed += 'guest startup or dispatch fault'
    } elseif ($live.game_launch.initialized -and $live.game_launch.will_finish) {
        $assessment.checks.startup = 'observed'; $assessment.milestones += 'console-startup-observed'
    }
    if ($live.angle.load_error -or $live.angle.egl_error) {
        $assessment.checks.presentation = 'failed'; $failed += 'graphics initialization or presentation fault'
    } elseif ($live.game_launch.frames_presented -gt 0 -and $live.angle.loaded) {
        $assessment.checks.presentation = 'observed'; $assessment.milestones += 'console-presentation-observed'
    }
    if ($live.gate_memory.limit_mb -gt 0 -and $live.gate_memory.usage_mb -gt 0) {
        if ($live.gate_memory.usage_mb -gt $live.gate_memory.limit_mb) { $assessment.checks.memory = 'failed'; $failed += 'reported memory above limit' }
        else { $assessment.checks.memory = 'observed'; $assessment.milestones += 'console-memory-sample-observed' }
    }
    if ($live.gate_input.game_events -gt 0) { $assessment.input_activity_observed = $true }
    if ($Observations) {
        $manual = Get-Content -LiteralPath $Observations -Raw | ConvertFrom-Json
        if ($manual.schema -ne 1 -or $manual.family -cne $family -or $manual.version -ne [string]$expected -or
            $manual.package_sha256 -ne $PackageSha256) { throw 'Manual observations must match the installed package identity and frozen package hash.' }
        foreach ($key in @('input','gameplay','transition','lifecycle')) {
            $observation = $manual.checks.$key
            if ($observation.outcome -in @('passed','failed') -and $observation.evidence) {
                $assessment.checks[$key] = 'manual-' + $observation.outcome
                if ($observation.outcome -eq 'failed') { $failed += "manual $key regression" }
                else { $assessment.milestones += "console-$key-manually-observed" }
            }
        }
        $assessment.manual_observations = $manual
    }
    $assessment.gaps = @($assessment.checks.Keys | Where-Object { $assessment.checks[$_] -eq 'not-run' })
    if ($failed.Count) { $assessment.outcome = 'failed'; $assessment.finding = $failed -join ', ' }
    elseif ($assessment.gaps.Count) { $assessment.finding = 'Incomplete hardware acceptance: ' + ($assessment.gaps -join ', ') }
    else { $assessment.outcome = 'passed' }
} catch {
    $assessment.finding = $_.Exception.Message
    if (@($assessment.checks.Values | Where-Object { $_ -in @('failed', 'manual-failed') }).Count) { $assessment.outcome = 'failed' }
    $assessment.gaps = @($assessment.checks.Keys | Where-Object { $assessment.checks[$_] -eq 'not-run' })
} finally {
    $assessment.captured_utc = [DateTime]::UtcNow.ToString('o')
    $assessment | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $EvidenceDirectory 'console-assessment.json') -Encoding utf8
}
