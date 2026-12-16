# Replay known routes with the silent desktop AOT probe and summarize Xbox reports.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [switch]$Replay,
    [switch]$RequireVerified,
    [switch]$CollectHints,
    [string[]]$Route,
    [string]$RoutesFile,
    [string]$ProfileRoot,
    [string]$Obb,
    [string]$Probe,
    [string]$GuestDir,
    [string]$AngleDir,
    [string[]]$ReplayReport,
    [string[]]$XboxReport,
    [string]$XboxRoute,
    [string]$WatchXbox,
    [ValidateRange(1, 3600)][int]$WatchSeconds = 30,
    [ValidateRange(1, 3600)][int]$RouteTimeoutSeconds = 240,
    [string]$OutDir
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$work = Join-Path ([IO.Path]::GetPathRoot($root)) 'snx'
if (-not $RoutesFile) { $RoutesFile = Join-Path $PSScriptRoot 'screen-audit-routes.json' }
$routes = @(foreach ($entry in (Get-Content -LiteralPath $RoutesFile -Raw -Encoding UTF8 | ConvertFrom-Json)) {
    $entry
})
$validIds = @($routes | ForEach-Object id)
if ($routes.Count -eq 0 -or @($validIds | Sort-Object -Unique).Count -ne $routes.Count -or
    @($validIds | Where-Object { $_ -cnotmatch '^[a-z0-9]+(-[a-z0-9]+)*$' }).Count) {
    throw 'The route catalog must contain unique lowercase route IDs.'
}
foreach ($id in @($Route) + @($XboxRoute)) {
    if ($id -and $id -cnotin $validIds) { throw "Unknown route '$id'." }
}
if ($Route) { $routes = @($routes | Where-Object { $_.id -cin $Route }) }
if ($RequireVerified -and -not @($routes | Where-Object steps).Count) {
    throw '-RequireVerified needs at least one scripted route.'
}
if (-not $OutDir) { $OutDir = Join-Path $root ('out\screen-audit\' + [guid]::NewGuid().ToString('N')) }
$OutDir = (New-Item -ItemType Directory -Path $OutDir -Force).FullName

$modulePattern = '\{ "(?<name>[^"]+\.so)", 0x(?<base>[0-9a-f]+)ull, 0x(?<span>[0-9a-f]+)ull \}'
$modules = @(Select-String -LiteralPath (Join-Path $root 'xbox\host\guest_pcs.h') -Pattern $modulePattern |
    ForEach-Object {
        $m = $_.Matches[0]
        [pscustomobject]@{
            name = $m.Groups['name'].Value
            base = [Convert]::ToUInt64($m.Groups['base'].Value, 16)
            span = [Convert]::ToUInt64($m.Groups['span'].Value, 16)
        }
    })

function Format-GuestPc([uint64]$Pc) {
    foreach ($module in $modules) {
        if ($Pc -ge $module.base -and ($Pc - $module.base) -lt $module.span) {
            return '{0}+0x{1:x} (0x{2:x})' -f $module.name, ($Pc - $module.base), $Pc
        }
    }
    '0x{0:x}' -f $Pc
}

function Get-Fault([uint64]$Miss, [uint64]$Undef, [uint64]$Brk, [int]$Svc,
                   [string]$Service, [uint64]$LegacyStop, [int]$Fault) {
    if ($Miss) { return "AOT dispatch miss at $(Format-GuestPc $Miss)" }
    if ($Undef) { return "Undefined guest instruction at $(Format-GuestPc $Undef)" }
    if ($Brk) { return "Guest breakpoint at $(Format-GuestPc $Brk)" }
    if ($Svc -ge 0) { return "Unhandled guest service $Svc ($Service)" }
    if ($LegacyStop) { return "Guest stop at $(Format-GuestPc $LegacyStop) (legacy report has no stop reason)" }
    if ($Fault -eq 4) { return 'Frame presentation failed' }
    if ($Fault) { return "Host or guest fault $Fault (no specific stop recorded)" }
}

function Get-XboxEvidence($report, [string]$path, [string]$state = 'Snapshot') {
    if (-not $report.app_version -or -not $report.game_startup -or -not $report.game_launch) {
        throw "Missing Xbox report fields in '$path'."
    }
    $startup = $report.game_startup
    $launch = $report.game_launch
    $serviceId = if ($null -ne $startup.unhandled_svc) { $startup.unhandled_svc } else { -1 }
    $fault = if ($startup.fault) {
        Get-Fault $startup.miss_pc $startup.undef_pc $startup.brk_pc $serviceId $startup.service $startup.stop_pc $startup.fault
    }
    [pscustomobject]@{
        route = $XboxRoute; version = $report.app_version; screen = $launch.screen
        status = if ($fault) { 'Fault' } else { $state }
        frames = $launch.frames_presented; step = $launch.step; finding = $fault
        miss_pc = $startup.miss_pc; detail = $launch.detail; evidence = $path
    }
}

function Read-XboxSample([string]$Address) {
    $client = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
    try {
        if (-not $client.ConnectAsync($Address, 27500).Wait(1500)) { return }
        $client.ReceiveTimeout = 1500
        $reader = [IO.StreamReader]::new($client.GetStream())
        $sample = $reader.ReadToEnd() | ConvertFrom-Json
        if ($sample.app_version -and $sample.game_startup -and $sample.game_launch) { $sample }
    } catch {
        Write-Verbose "Xbox report sample failed: $($_.Exception.Message)"
    } finally { $client.Dispose() }
}

function Watch-XboxReports([string]$Address) {
    $path = Join-Path $OutDir 'xbox-samples.ndjson'
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $latest = $null
    $frames = $null
    $lastResponse = $lastAdvance = 0
    while ($timer.Elapsed.TotalSeconds -lt $WatchSeconds) {
        $sample = Read-XboxSample $Address
        if ($sample) {
            $latest = $sample
            $lastResponse = $timer.Elapsed.TotalSeconds
            if ($frames -ne $sample.game_launch.frames_presented) {
                $frames = $sample.game_launch.frames_presented
                $lastAdvance = $lastResponse
            }
            [pscustomobject]@{ utc = [DateTime]::UtcNow.ToString('o'); report = $sample } |
                ConvertTo-Json -Compress -Depth 12 | Add-Content -LiteralPath $path -Encoding utf8
            if ($sample.game_startup.fault) { break }
        }
        Start-Sleep -Milliseconds 750
    }
    if (-not $latest) {
        return [pscustomobject]@{ route = $XboxRoute; status = 'No report'; finding = "No report from $Address on TCP 27500" }
    }
    $state = if ($timer.Elapsed.TotalSeconds - $lastResponse -gt 4) { 'Connection lost' }
        elseif ($frames -and $timer.Elapsed.TotalSeconds - $lastAdvance -gt 8) { 'Frames stalled' }
        else { 'Snapshot' }
    Get-XboxEvidence $latest $path $state
}

function Invoke-Replay($Case, [string]$AuditObb) {
    $caseDir = (New-Item -ItemType Directory -Path (Join-Path $OutDir $Case.id)).FullName
    Copy-Item -LiteralPath (Join-Path $ProfileRoot 'No_Backup') -Destination $caseDir -Recurse
    $guestData = Join-Path $ProfileRoot 'Android\data'
    if (Test-Path -LiteralPath $guestData -PathType Container) {
        $android = New-Item -ItemType Directory -Path (Join-Path $caseDir 'Android')
        Copy-Item -LiteralPath $guestData -Destination $android.FullName -Recurse
    }
    $localObb = Join-Path $caseDir 'Android\obb\com.ea.game.pvz2_rfl\main.675.com.ea.game.pvz2_rfl.obb'
    New-Item -ItemType Directory -Path (Split-Path -Parent $localObb) -Force | Out-Null
    New-Item -ItemType HardLink -Path $localObb -Target $AuditObb | Out-Null
    $dll = Join-Path $GuestDir 'pvz2_native.dll'
    $img = Join-Path $GuestDir 'pvz2_guest.img'
    $stdout = Join-Path $caseDir 'replay.log'
    $stderr = Join-Path $caseDir 'errors.log'
    $arguments = 'audit "{0}" "{1}" "{2}"' -f $dll, $img, $Case.steps
    $options = @{ FilePath = $Probe; ArgumentList = $arguments; WorkingDirectory = $caseDir
        RedirectStandardOutput = $stdout; RedirectStandardError = $stderr; NoNewWindow = $true; PassThru = $true }
    $originalPath = $env:PATH
    try {
        $env:PATH = "$AngleDir;$originalPath"
        $process = Start-Process @options
    } finally { $env:PATH = $originalPath }
    try {
        $finished = $process.WaitForExit(1000 * $RouteTimeoutSeconds)
        if (-not $finished) {
            try { $process.Kill() } catch [InvalidOperationException] { }
            $process.WaitForExit()
        }
        $exitCode = $process.ExitCode
    } finally { $process.Dispose() }

    $log = @(Get-Content -LiteralPath $stdout)
    $stops = $log | Select-String '^startup stops: miss=0x([0-9a-f]+) undef=0x([0-9a-f]+) brk=0x([0-9a-f]+)$' | Select-Object -Last 1
    $guest = $log | Select-String '^game startup: .* fault=(\d+) svc=(-?\d+) \((.*)\)$' | Select-Object -Last 1
    $missPc = if ($stops) { [Convert]::ToUInt64($stops.Matches[0].Groups[1].Value, 16) } else { 0 }
    $fault = if ($stops -and $guest) {
        $pcs = @(1..3 | ForEach-Object { [Convert]::ToUInt64($stops.Matches[0].Groups[$_].Value, 16) })
        $match = $guest.Matches[0]
        Get-Fault $pcs[0] $pcs[1] $pcs[2] $match.Groups[2].Value $match.Groups[3].Value 0 $match.Groups[1].Value
    }
    $actions = @($log | Where-Object { $_ -like 'audit action:*' } | ForEach-Object { $_.Substring(14) })
    $observed = @($log | Where-Object { $_ -like 'audit screen:*' } | ForEach-Object { $_.Substring(14) })
    $reached = @($log | Where-Object { $_ -like 'audit reached:*' } | ForEach-Object { $_.Substring(15) })
    $stage = $log | Where-Object { $_ -like 'guest lifecycle:*' } | Select-Object -Last 1
    $detail = $log | Where-Object { $_ -like 'startup service argument:*' } | Select-Object -Last 1
    $expected = @($Case.steps.Split(',') | ForEach-Object { ($_ -split ':')[2] })
    $verified = $reached.Count -eq $expected.Count -and ($reached -join ',') -ceq ($expected -join ',')
    $status = if ($fault) { 'Fault' } elseif (-not $finished) { 'Timed out' }
        elseif ($exitCode -eq 0 -and $verified) { 'Passed' } else { 'Probe error' }
    $finding = if ($fault) { $fault }
        elseif (-not $finished -and -not $actions.Count) { "No route action dispatched within $RouteTimeoutSeconds seconds" }
        elseif (-not $finished) { "No verified route completion within $RouteTimeoutSeconds seconds" }
        elseif ($exitCode) { "Probe exited with code $exitCode" }
        elseif (-not $verified) { 'Probe exited without recording the expected destinations' }
    [pscustomobject]@{
        status = $status; finding = $finding; actions = $actions; observed = $observed; reached = $reached
        stage = $stage; miss_pc = $missPc
        detail = if ($detail) { $detail } else { Get-Content -LiteralPath $stderr | Select-Object -First 1 }
        evidence = $stdout
    }
}

if ($Replay -and @($routes | Where-Object steps).Count) {
    if (-not $ProfileRoot -or -not $Obb) { throw '-Replay requires -ProfileRoot and -Obb.' }
    if (-not $Probe) { $Probe = Join-Path $work 'dev-xbox-probe\aotprobe.exe' }
    if (-not $GuestDir) { $GuestDir = Join-Path $work 'dev-xbox-guest' }
    if (-not $AngleDir) { $AngleDir = Join-Path $work 'rfl-x64-portable' }
    $Probe = (Resolve-Path -LiteralPath $Probe).Path
    $GuestDir = (Resolve-Path -LiteralPath $GuestDir).Path
    $AngleDir = (Resolve-Path -LiteralPath $AngleDir).Path
    $ProfileRoot = (Resolve-Path -LiteralPath $ProfileRoot).Path
    if (-not (Test-Path -LiteralPath $Obb -PathType Leaf)) { throw "Missing OBB file '$Obb'." }
    foreach ($file in @((Join-Path $ProfileRoot 'No_Backup'), (Join-Path $GuestDir 'pvz2_native.dll'),
                        (Join-Path $GuestDir 'pvz2_guest.img'), (Join-Path $AngleDir 'libEGL.dll'),
                        (Join-Path $AngleDir 'libGLESv2.dll'))) {
        if (-not (Test-Path -LiteralPath $file)) { throw "Missing replay input '$file'." }
    }
    $copiedObb = Join-Path $OutDir 'expansion.obb'
    if (Test-Path -LiteralPath $copiedObb) { throw "Use a new output directory for each replay: '$OutDir' already contains an expansion copy." }
    Copy-Item -LiteralPath $Obb -Destination $copiedObb
}

$console = @(foreach ($file in $XboxReport) {
    $path = (Resolve-Path -LiteralPath $file).Path
    Get-XboxEvidence (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json) $path
})
if ($WatchXbox) { $console += Watch-XboxReports $WatchXbox }
$previous = @{}
foreach ($file in $ReplayReport) {
    $prior = Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
    foreach ($result in $prior.routes) {
        if ($result.replay) { $previous[$result.id] = $result }
    }
}
$results = foreach ($case in $routes) {
    $replayResult = if ($Replay -and $case.steps) {
        Write-Host "Replaying $($case.id)"
        Invoke-Replay $case $copiedObb
    } elseif ($previous.ContainsKey($case.id) -and $previous[$case.id].steps -ceq $case.steps) {
        $previous[$case.id].replay
    }
    [pscustomobject]@{
        id = $case.id; screen = $case.screen; controller = $case.controller; steps = $case.steps
        status = if ($replayResult) { $replayResult.status } elseif ($case.steps) { 'Not run' } else { 'Manual' }
        note = $case.manual; replay = $replayResult
    }
}

function Format-Cell([string]$Value) { $Value -replace '\|', '\|' -replace '\r?\n', ' ' }

$summary = @('# Screen audit', '', '| Route | Screen | Controller source | Desktop replay | Evidence |',
    '| --- | --- | --- | --- | --- |')
$reportLocation = [uri]($OutDir.TrimEnd('\') + '\')
$summary += foreach ($result in $results) {
    $finding = if ($result.replay) {
        $lastAction = $result.replay.actions | Select-Object -Last 1
        $lastScreen = $result.replay.observed | Select-Object -Last 1
        if (-not $lastAction) { $lastAction = $result.replay.action }
        if (-not $lastScreen) { $lastScreen = $result.replay.screen }
        if (-not $lastScreen) { $lastScreen = $result.replay.stage }
        $details = (@($lastAction, $lastScreen, $result.replay.finding, $result.replay.detail) |
            Where-Object { $_ }) -join ' / '
        $logLink = $reportLocation.MakeRelativeUri([uri]$result.replay.evidence).OriginalString
        "$details [log]($logLink)"
    } else { $result.note }
    "| $($result.id) | $($result.screen) | $($result.controller) | $($result.status) | $(Format-Cell $finding) |"
}
if ($console.Count) {
    $summary += @('', '## Xbox evidence', '', '| Route label | Version | Screen | Status | Frames | Evidence |',
        '| --- | --- | --- | --- | --- | --- |')
    $summary += foreach ($item in $console) {
        $finding = (@($item.step, $item.finding, $item.detail) | Where-Object { $_ }) -join ' / '
        "| $($item.route) | $($item.version) | $($item.screen) | $($item.status) | $($item.frames) | $(Format-Cell $finding) |"
    }
}
$summary | Set-Content -LiteralPath (Join-Path $OutDir 'report.md') -Encoding utf8
[pscustomobject]@{ routes = @($results); xbox = @($console) } | ConvertTo-Json -Depth 12 |
    Set-Content -LiteralPath (Join-Path $OutDir 'report.json') -Encoding utf8
Write-Output (Join-Path $OutDir 'report.md')
if ($CollectHints) {
    $misses = @($results | ForEach-Object { $_.replay.miss_pc }) + @($console | ForEach-Object { $_.miss_pc })
    $misses = @($misses | Where-Object { $_ -and ($_ -band 3) -eq 0 } | Sort-Object -Unique)
    foreach ($module in $modules) {
        $offsets = @($misses | Where-Object { $_ -ge $module.base -and ($_ - $module.base) -lt $module.span } |
            ForEach-Object { '{0:x}' -f ($_ - $module.base) })
        if ($offsets.Count) {
            $hintDir = (New-Item -ItemType Directory -Path (Join-Path $OutDir 'hints') -Force).FullName
            $offsets | Set-Content -LiteralPath (Join-Path $hintDir "hints-$($module.name).txt") -Encoding ascii
        }
    }
}
if ($RequireVerified) {
    $failed = @($results | Where-Object { $_.steps -and $_.status -ne 'Passed' })
    if ($failed.Count) {
        throw "Screen replays did not pass: $($failed.id -join ', '). See $OutDir\report.md."
    }
}
