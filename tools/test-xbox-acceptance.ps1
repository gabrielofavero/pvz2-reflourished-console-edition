# Silent synthetic Xbox telemetry tests. No device or package deployment.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out = Join-Path $root 'out'
$scratch = Join-Path $out ('xbox-acceptance-test-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $scratch | Out-Null
try {
    Copy-Item -LiteralPath (Join-Path $root 'scripts/audit-xbox-acceptance.ps1') -Destination $scratch
    @'
function Get-XboxPackageManifest([string]$Package) { [xml]'<Package><Identity Version="1.2.3.4" /></Package>' }
'@ | Set-Content -LiteralPath (Join-Path $scratch 'xbox-package-identity.ps1') -Encoding utf8
    @'
param($ConsoleIp, [switch]$InstalledVersion, [version]$ExpectedVersion, [switch]$Report, $ReportPath, [switch]$QuietReport)
if ($InstalledVersion) { [version]'1.2.3.4'; return }
$value = @{
    package_family='PvZ2Reflourished_1c7sm03v380bp'; app_version='1.2.3.4'
    game_startup=@{fault=0;miss_pc=0;undef_pc=0;brk_pc=0}
    game_launch=@{initialized=1;will_finish=1;frames_presented=42}
    angle=@{loaded=1;load_error=0;egl_error=0}; gate_input=@{game_events=4}
    gate_memory=@{usage_mb=1200;limit_mb=5120}
}
if (Test-Path (Join-Path $PSScriptRoot 'fault')) { $value.game_startup.fault=1 }
$value | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $ReportPath -Encoding utf8
'@ | Set-Content -LiteralPath (Join-Path $scratch 'xbox-run.ps1') -Encoding utf8
    $script = Join-Path $scratch 'audit-xbox-acceptance.ps1'
    $common = @{ Package='fixture.appx'; PackageSha256=('a'*64); EvidenceDirectory=$scratch; ConsoleIp='fixture' }
    & $script @common
    $assessment = Get-Content -LiteralPath (Join-Path $scratch 'console-assessment.json') -Raw | ConvertFrom-Json
    if ($assessment.outcome -ne 'blocked' -or $assessment.checks.identity -ne 'observed' -or $assessment.checks.gameplay -ne 'not-run') { throw 'Telemetry alone must leave hardware acceptance incomplete.' }
    $manual = @{schema=1; family='PvZ2Reflourished_1c7sm03v380bp';version='1.2.3.4';package_sha256=('a'*64); checks=@{}}
    foreach ($key in @('input','gameplay','transition','lifecycle')) { $manual.checks[$key] = @{outcome='passed';evidence='Synthetic observation'} }
    $manualPath = Join-Path $scratch 'manual.json'
    $manual | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manualPath -Encoding utf8
    & $script @common -Observations $manualPath
    $assessment = Get-Content -LiteralPath (Join-Path $scratch 'console-assessment.json') -Raw | ConvertFrom-Json
    if ($assessment.outcome -ne 'passed' -or $assessment.checks.gameplay -ne 'manual-passed') { throw 'Matching manual and telemetry evidence did not pass.' }
    $manual.package_sha256 = 'wrong'
    $manual | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manualPath -Encoding utf8
    & $script @common -Observations $manualPath
    $assessment = Get-Content -LiteralPath (Join-Path $scratch 'console-assessment.json') -Raw | ConvertFrom-Json
    if ($assessment.outcome -ne 'blocked') { throw 'Wrong-package manual evidence must block acceptance.' }
    New-Item -ItemType File -Path (Join-Path $scratch 'fault') | Out-Null
    & $script @common
    $assessment = Get-Content -LiteralPath (Join-Path $scratch 'console-assessment.json') -Raw | ConvertFrom-Json
    if ($assessment.outcome -ne 'failed') { throw 'Native fault was not classified as a failure.' }
    Write-Output 'Xbox assessment: 4 synthetic checks passed.'
} finally {
    $owned = Get-Item -LiteralPath $scratch
    if ($owned.Parent.FullName -ne (Get-Item -LiteralPath $out).FullName -or $owned.LinkType) { throw "Unexpected fixture path: $scratch" }
    Remove-Item -LiteralPath $owned.FullName -Recurse -Force
}
