# Pulls the diagnostic report off the console: the package list, host-report.json and
# host.log, through the Device Portal file API.
#
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [string]$ConsoleIp = "xbox",
    [string]$User,
    [securestring]$Password,
    [int]$Port = 11443,
    [string]$PackageFullName = "",
    [string]$OutDir = "",
    [switch]$ListPackages
)

$ErrorActionPreference = "Stop"
if (-not $OutDir) { $OutDir = Join-Path (Split-Path -Parent $PSScriptRoot) "out\console" }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$bstr = [IntPtr]::Zero
try {
    $curlArgs = @('-kfSs', '--connect-timeout', '5', '--max-time', '20')
    if ($User -or $Password) {
        if (-not ($User -and $Password)) { throw 'Supply both User and Password for an authenticated Device Portal.' }
        $bstr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Password)
        $plain = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($bstr)
        $curlArgs += @('-u', "${User}:${plain}")
    }
    $api = "https://${ConsoleIp}:${Port}/api"

    if (-not $PackageFullName) {
        Write-Host "== packages =="
        $json = & curl.exe @curlArgs "$api/app/packagemanager/packages"
        if ($LASTEXITCODE -ne 0) { throw 'Could not list Device Portal packages.' }
        if ($ListPackages) { $json | Out-Host }
        $found = ($json | ConvertFrom-Json).InstalledPackages |
            Where-Object PackageRelativeId -eq 'PvZ2Reflourished_1c7sm03v380bp!App' |
            Sort-Object { [version]"$($_.Version.Major).$($_.Version.Minor).$($_.Version.Build).$($_.Version.Revision)" } -Descending |
            Select-Object -First 1
        if (-not $found) { throw "PvZ2Reflourished is not installed on the console" }
        $PackageFullName = $found.PackageFullName
        Write-Host "   $PackageFullName"
    }

    $failed = @()
    foreach ($name in @("host-report.json", "host.log")) {
        $dest = Join-Path $OutDir $name
        $url = "$api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname=$([uri]::EscapeDataString($PackageFullName))&filename=$([uri]::EscapeDataString($name))&path=%5CLocalState"
        $temp = "$dest.$PID.download"
        try {
            & curl.exe @curlArgs -o $temp $url
            if ($LASTEXITCODE -ne 0) {
                $failed += $name
                continue
            }
            Move-Item -LiteralPath $temp -Destination $dest -Force
            Write-Host "   $name -> $dest"
        } finally {
            if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force }
        }
    }
    if ($failed) { throw "Could not fetch $($failed -join ', ') from $PackageFullName." }
} finally {
    if ($bstr -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($bstr) }
}

$report = Join-Path $OutDir "host-report.json"
if (Test-Path $report) {
    Write-Host ""
    Write-Host "== report =="
    Get-Content $report -Raw | Out-Host
}
