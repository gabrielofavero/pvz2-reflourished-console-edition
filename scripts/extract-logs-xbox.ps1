# Pull PvZ2 logs from the Xbox Device Portal (https://xbox:11443) into a local folder.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [string]$ConsoleIp = "xbox",
    [int]$Port = 11443,
    [string]$OutDir = "",
    [string]$PackageFullName = "",
    [string]$User,
    [securestring]$Password
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$api = "https://${ConsoleIp}:${Port}/api"
$appId = "PvZ2Reflourished_1c7sm03v380bp!App"

$bstr = [IntPtr]::Zero
try {
    $curlArgs = @('-kSs', '--connect-timeout', '5', '--max-time', '40')
    if ($User -or $Password) {
        if (-not ($User -and $Password)) { throw 'Supply both User and Password for an authenticated Device Portal.' }
        $bstr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Password)
        $plain = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($bstr)
        $curlArgs += @('-u', "${User}:${plain}")
    }

    $version = ""
    if (-not $PackageFullName) {
        $json = & curl.exe @curlArgs -f "$api/app/packagemanager/packages"
        if ($LASTEXITCODE -ne 0) { throw "Could not query the Xbox Device Portal at https://${ConsoleIp}:${Port}." }
        $found = (($json -join "`n") | ConvertFrom-Json).InstalledPackages |
            Where-Object PackageRelativeId -eq $appId |
            Sort-Object { [version]"$($_.Version.Major).$($_.Version.Minor).$($_.Version.Build).$($_.Version.Revision)" } -Descending |
            Select-Object -First 1
        if (-not $found) { throw "PvZ2Reflourished is not installed on the console." }
        $PackageFullName = $found.PackageFullName
        $version = "$($found.Version.Major).$($found.Version.Minor).$($found.Version.Build).$($found.Version.Revision)"
    } elseif ($PackageFullName -match '^PvZ2Reflourished_(\d+\.\d+\.\d+\.\d+)_') {
        $version = $Matches[1]
    }

    if (-not $OutDir) {
        $label = if ($version) { $version } else { $PackageFullName -replace '[^A-Za-z0-9._-]', '_' }
        $OutDir = Join-Path $root "out\console\xbox-logs\$label"
    }
    $OutDir = [IO.Path]::GetFullPath($OutDir)
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

    $enc = [uri]::EscapeDataString($PackageFullName)
    $names = @('host.log', 'host-report.json', 'jit-translations.log')
    $listing = & curl.exe @curlArgs "$api/filesystem/apps/files?knownfolderid=LocalAppData&packagefullname=$enc&path=%5CLocalState"
    if ($LASTEXITCODE -eq 0 -and $listing) {
        $items = (($listing -join "`n") | ConvertFrom-Json).Items
        $extra = @($items | Where-Object { $_.Name -match '\.log$' -and $null -ne $_.FileSize } | ForEach-Object { $_.Name })
        $names = @(($names + $extra) | Select-Object -Unique)
    }

    $saved = @()
    $missing = @()
    foreach ($name in $names) {
        $url = "$api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname=$enc&filename=$([uri]::EscapeDataString($name))&path=%5CLocalState"
        $dest = Join-Path $OutDir $name
        $temp = "$dest.$PID.download"
        try {
            $code = (& curl.exe @curlArgs -o $temp -w '%{http_code}' $url) -join ''
            if ($LASTEXITCODE -ne 0) { throw "Could not download $name from $PackageFullName." }
            if ($code -eq '200') {
                if (-not (Test-Path -LiteralPath $temp -PathType Leaf)) { throw "Device Portal did not return $name." }
                Move-Item -LiteralPath $temp -Destination $dest -Force
                $saved += Get-Item -LiteralPath $dest
            } elseif ($code -eq '404') {
                $missing += $name
            } else {
                $detail = ""
                if (Test-Path -LiteralPath $temp) {
                    $detail = (Get-Content -LiteralPath $temp -Raw -ErrorAction SilentlyContinue)
                    if ($detail) { $detail = $detail.Trim() }
                }
                throw "Device Portal returned HTTP $code for $name. $detail"
            }
        } finally {
            if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force }
        }
    }

    if (-not $saved) {
        throw "No PvZ2 log files were found in LocalState for $PackageFullName. Launch the app once and retry."
    }

    Write-Host "Xbox package: $PackageFullName"
    foreach ($file in $saved) { Write-Host "   $($file.Name) ($($file.Length) bytes) -> $($file.FullName)" }
    foreach ($name in $missing) { Write-Host "   $name not present on the console" }
} finally {
    if ($bstr -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($bstr) }
}
