# Deploy the Xbox package, launch it, and read the live report.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [string]$ConsoleIp = "xbox",
    [int]$Port = 11443,
    [string]$Package = "",
    [string]$Praid = "App",
    [string]$Pfn = "PvZ2Reflourished.Phase0_1c7sm03v380bp",
    [switch]$Deploy,
    [switch]$Launch,
    [switch]$Report
)

$ErrorActionPreference = "Stop"
if (-not ($Deploy -or $Launch -or $Report)) { $Deploy = $true; $Launch = $true; $Report = $true }

$root = Resolve-Path (Join-Path $PSScriptRoot "..")
$api = "https://${ConsoleIp}:${Port}/api"
$appId = "${Pfn}!${Praid}"

function Encode-Id([string]$id) {
    [uri]::EscapeDataString([Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($id)))
}

function Get-InstalledApp {
    $body = curl.exe -kfSs --connect-timeout 5 --max-time 15 "$api/app/packagemanager/packages"
    if ($LASTEXITCODE -ne 0) { throw "could not list Device Portal packages" }
    ($body | ConvertFrom-Json).InstalledPackages |
        Where-Object PackageRelativeId -eq $appId |
        Sort-Object { [version]"$($_.Version.Major).$($_.Version.Minor).$($_.Version.Build).$($_.Version.Revision)" } -Descending |
        Select-Object -First 1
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

if ($Deploy -or $Launch) { $token = Get-CsrfToken }

if ($Deploy) {
    if (-not $Package) {
        $Package = Get-ChildItem (Join-Path $root "out") -Filter "PvZ2Reflourished.Phase0_*.appx" -File |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
        if (-not $Package) { throw "no package in out/; run scripts/build-xbox-package.ps1 first" }
    }
    $Package = (Resolve-Path -LiteralPath $Package).Path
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

if ($Launch) {
    $installed = Get-InstalledApp
    if (-not $installed) { throw "$appId is not installed on the console" }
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
    $outDir = Join-Path $root "out\console"
    New-Item -ItemType Directory -Path $outDir -Force | Out-Null
    Set-Content -LiteralPath (Join-Path $outDir "phase0-report.json") -Value $body
    $body | Out-Host
}
