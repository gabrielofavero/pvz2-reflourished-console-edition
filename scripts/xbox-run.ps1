# Deploy the Xbox package, launch it, and read the live report.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [string]$ConsoleIp = "xbox",
    [int]$Port = 11443,
    [string]$Package = "",
    [string]$Praid = "App",
    [string]$Pfn = "PvZ2Reflourished_1c7sm03v380bp",
    [version]$ExpectedVersion,
    [switch]$InstalledVersion,
    [switch]$Deploy,
    [switch]$Launch,
    [switch]$Report,
    [string]$ReportPath,
    [string]$JitLogPath,
    [switch]$QuietReport
)

$ErrorActionPreference = "Stop"

$deployStatus = 'failed'
$deployMessage = 'PvZ2 Reflourished Xbox deployment failed. See the deployment output for details.'
try {
    . (Join-Path $PSScriptRoot 'xbox-package-identity.ps1')
    if (-not ($InstalledVersion -or $ExpectedVersion -or $Deploy -or $Launch -or $Report -or $JitLogPath)) { $Deploy = $true; $Launch = $true; $Report = $true }

    $root = Resolve-Path (Join-Path $PSScriptRoot "..")
    $api = "https://${ConsoleIp}:${Port}/api"
    $appId = "${Pfn}!${Praid}"

    function Encode-Id([string]$id) {
        [uri]::EscapeDataString([Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($id)))
    }

    function Get-InstalledApp([version]$Version) {
        $body = curl.exe -kfSs --connect-timeout 5 --max-time 15 "$api/app/packagemanager/packages"
        if ($LASTEXITCODE -ne 0) { throw "could not list Device Portal packages" }
        ($body | ConvertFrom-Json).InstalledPackages |
            Where-Object { $_.PackageRelativeId -eq $appId -and (-not $Version -or (Get-AppVersion $_) -eq $Version) } |
            Sort-Object { Get-AppVersion $_ } -Descending |
            Select-Object -First 1
    }

    function Get-AppVersion($app) {
        [version]"$($app.Version.Major).$($app.Version.Minor).$($app.Version.Build).$($app.Version.Revision)"
    }

    function Get-CsrfToken {
        $header = curl.exe -kfSs -D - -o NUL --connect-timeout 5 --max-time 15 "$api/os/info"
        $field = $header | Select-String '^Set-Cookie: CSRF-Token=([^;]+)'
        if ($LASTEXITCODE -ne 0 -or -not $field) { throw "Device Portal did not return a CSRF token" }
        $field.Matches[0].Groups[1].Value.Trim()
    }

    function Read-TcpReport {
        $client = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
        try {
            if (-not $client.ConnectAsync($ConsoleIp, 27500).Wait(5000)) { return }
            $client.ReceiveTimeout = 5000
            $reader = [IO.StreamReader]::new($client.GetStream())
            $reader.ReadToEnd()
        } catch [System.AggregateException], [System.IO.IOException], [Net.Sockets.SocketException] {
            # The app may still be starting its listener.
        } finally {
            $client.Dispose()
        }
    }

    if ($InstalledVersion) {
        $installed = Get-InstalledApp
        if ($installed) { Get-AppVersion $installed }
        return
    }

    if ($Deploy) {
        if ($appId -cne 'PvZ2Reflourished_1c7sm03v380bp!App') {
            throw "Xbox deployment requires the current PvZ2Reflourished package identity"
        }
        if (-not $Package) {
            $Package = Get-CurrentXboxPackages @((Join-Path $root 'out\dev-xbox\pending'), (Join-Path $root 'out\dev-xbox'), (Join-Path $root 'out')) |
                Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
            if (-not $Package) { throw "No current-identity Xbox package in out/. Run build-xbox first." }
        }
        $Package = (Resolve-Path -LiteralPath $Package).Path
        $packageVersion = [version](Get-XboxPackageManifest $Package).Package.Identity.Version
        if ($ExpectedVersion -and $ExpectedVersion -ne $packageVersion) {
            throw "Package version $packageVersion does not match expected version $ExpectedVersion"
        }
        $ExpectedVersion = $packageVersion
        $token = Get-CsrfToken
        $name = Split-Path $Package -Leaf
        Write-Host "== deploy $name =="
        Push-Location (Split-Path $Package -Parent)
        try {
            curl.exe -ksS --fail-with-body --max-time 600 -H "X-CSRF-Token: $token" -b "CSRF-Token=$token" `
                -F "file=@$name;type=application/octet-stream" `
                "$api/app/packagemanager/package?package=$([uri]::EscapeDataString($name))" | Out-Host
            if ($LASTEXITCODE -ne 0) { throw "Device Portal package upload failed" }
        } finally { Pop-Location }
        $state = ""
        $deployment = $null
        for ($attempt = 0; $attempt -lt 90; ++$attempt) {
            $state = curl.exe -ksS --max-time 15 "$api/app/packagemanager/state"
            $deployment = $state | ConvertFrom-Json -ErrorAction SilentlyContinue
            if ($deployment.Success -is [bool]) { break }
            Start-Sleep -Seconds 2
        }
        if ($deployment.Success -ne $true) { throw "Device Portal did not confirm installation. Last state: $state" }
        Write-Host $state
    }

    if ($Launch -or $ExpectedVersion -or $JitLogPath) {
        $installed = Get-InstalledApp $ExpectedVersion
        if ($ExpectedVersion) {
            if (-not $installed) { throw "Xbox version $ExpectedVersion is not installed for $appId" }
            if ($Deploy) {
                $deployStatus = 'verified'
                $deployMessage = "Verified PvZ2 Reflourished version $ExpectedVersion on Xbox."
            }
            Write-Host "Verified installed Xbox version $ExpectedVersion for $appId"
        }
        if (-not $installed) { throw "$appId is not installed on the console" }
    }

    if ($JitLogPath) {
        $full = [uri]::EscapeDataString($installed.PackageFullName)
        $url = "$api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname=$full&filename=%5CLocalState%5Cjit-translations.log"
        $path = [IO.Path]::GetFullPath($JitLogPath)
        New-Item -ItemType Directory -Path (Split-Path -Parent $path) -Force | Out-Null
        $lines = @(curl.exe -kfSs --max-time 30 $url)
        if ($LASTEXITCODE -ne 0 -or $lines[0] -notmatch '^jit-v1 [a-f0-9]{64} [a-f0-9]{64}$') {
            throw "Could not read the JIT log from $($installed.PackageFullName)"
        }
        Set-Content -LiteralPath $path -Value $lines -Encoding ascii
        Write-Host "Saved Xbox JIT translations to $path"
    }

    if ($Launch) {
        if (-not $Deploy) { $token = Get-CsrfToken }
        Write-Host "== launch $($installed.PackageFullName) =="
        $app = Encode-Id $installed.PackageRelativeId
        $full = Encode-Id $installed.PackageFullName
        curl.exe -ksS --fail-with-body --max-time 20 -H "X-CSRF-Token: $token" -b "CSRF-Token=$token" `
            -X POST -d "" "$api/taskmanager/app?appid=$app&package=$full" | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Device Portal did not launch $appId" }
    }

    if ($Report) {
        Write-Host "== read TCP report =="
        $body = ""
        for ($attempt = 0; $attempt -lt 10; ++$attempt) {
            $body = Read-TcpReport
            if ($body) { break }
            Start-Sleep -Seconds 1
        }
        if (-not $body) { throw "no TCP report from the console on port 27500" }
        $body | ConvertFrom-Json | Out-Null
        if (-not $ReportPath) { $ReportPath = Join-Path $root 'out\console\host-report.json' }
        $outDir = Split-Path -Parent ([IO.Path]::GetFullPath($ReportPath))
        New-Item -ItemType Directory -Path $outDir -Force | Out-Null
        Set-Content -LiteralPath $ReportPath -Value $body -Encoding utf8
        if (-not $QuietReport) { $body | Out-Host }
    }
} finally {
    if ($Deploy) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Xbox deployment $deployStatus" -Message $deployMessage
    }
}
