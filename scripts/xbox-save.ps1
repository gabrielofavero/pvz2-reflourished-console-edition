# Transfer the Reflourished pp.dat through Xbox Device Portal.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Import','Export')][string]$Action,
    [string]$Path,
    [string]$ConsoleIp = 'xbox',
    [ValidateRange(1,65535)][int]$Port = 11443,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$saveName = 'pp.dat'
if (-not $Path) {
    . (Join-Path $PSScriptRoot 'dev-env.ps1')
    $key = "XBOX_SAVE_$($Action.ToUpperInvariant())_PATH"
    $Path = (Get-DevEnv $root)[$key]
    if (-not $Path) { throw "Supply -Path <folder> or set $key in $(Join-Path $root '.env')." }
    $Path = Resolve-DevEnvPath $root $Path
}

$provider = $null
$localFolder = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path, [ref]$provider, [ref]$null)
if ($provider.Name -ne 'FileSystem' -or (Test-Path -LiteralPath $localFolder -PathType Leaf)) {
    throw "Supply a folder path: $Path"
}
$localPath = Join-Path $localFolder $saveName
if ($Action -eq 'Import') {
    if (-not (Test-Path -LiteralPath $localPath -PathType Leaf) -or
        (Get-Item -LiteralPath $localPath).Length -eq 0) {
        throw "Supply a nonempty pp.dat file to import: $localPath"
    }
    $message = "Importing $localPath will replace the current Reflourished save on $ConsoleIp. If a save exists, it will be backed up to out/xbox-saves/backups/ before the upload."
    if ($Host.UI.PromptForChoice('Import Xbox save', $message, @('&Yes', '&No'), 1) -ne 0) {
        Write-Host 'Xbox save import cancelled.'
        return
    }
} elseif (Test-Path -LiteralPath $localPath -PathType Container) {
    throw "The export file path is occupied by a folder: $localPath"
} elseif ((Test-Path -LiteralPath $localPath) -and -not $Force) {
    throw "A save already exists at $localPath. Use -Force to replace it."
}

$api = "https://${ConsoleIp}:${Port}/api"
$curlArgs = @('-kSs', '--connect-timeout', '5', '--max-time', '60')
$json = & curl.exe @curlArgs -f "$api/app/packagemanager/packages"
if ($LASTEXITCODE -ne 0) { throw "Could not list installed packages at $api." }
$installed = (($json -join "`n") | ConvertFrom-Json).InstalledPackages |
    Where-Object PackageRelativeId -eq 'PvZ2Reflourished_1c7sm03v380bp!App' |
    Sort-Object { [version]"$($_.Version.Major).$($_.Version.Minor).$($_.Version.Build).$($_.Version.Revision)" } -Descending |
    Select-Object -First 1
if (-not $installed.PackageFullName) { throw "PvZ2Reflourished is not installed on $ConsoleIp." }

$package = [uri]::EscapeDataString($installed.PackageFullName)
$folder = [uri]::EscapeDataString('\LocalState\No_Backup')
$folderUrl = "$api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname=$package&path=$folder"
$saveUrl = "$folderUrl&filename=$saveName"

function Receive-XboxSave([string]$Destination, [switch]$AllowMissing) {
    $status = & curl.exe @curlArgs -o $Destination -w '%{http_code}' $saveUrl
    if ($LASTEXITCODE -ne 0) { throw "Could not download pp.dat from $ConsoleIp." }
    if ($status -eq '404' -and $AllowMissing) { return $false }
    if ($status -ne '200') { throw "Device Portal returned HTTP $status for pp.dat. Launch the game once to initialize its save folder." }
    if ((Get-Item -LiteralPath $Destination).Length -eq 0) { throw 'Device Portal returned an empty pp.dat.' }
    return $true
}

$transferId = [guid]::NewGuid().ToString('N')
if ($Action -eq 'Export') {
    [IO.Directory]::CreateDirectory($localFolder) | Out-Null
    $partial = "$localPath.$transferId.partial"
    try {
        Receive-XboxSave $partial | Out-Null
        if ($Force -and [IO.File]::Exists($localPath)) {
            [IO.File]::Replace($partial, $localPath, [NullString]::Value)
        } else {
            [IO.File]::Move($partial, $localPath)
        }
        Write-Host "Exported Xbox pp.dat to $localPath"
    } finally {
        if ([IO.File]::Exists($partial)) { [IO.File]::Delete($partial) }
    }
    return
}

$backupDir = Join-Path $root 'out\xbox-saves\backups'
[IO.Directory]::CreateDirectory($backupDir) | Out-Null
$lock = [IO.File]::Open((Join-Path $backupDir '.import.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
$backupPartial = Join-Path $backupDir "$transferId.partial"
$verifyPath = Join-Path $backupDir "$transferId.verify"
try {
    $sourceHash = (Get-FileHash -LiteralPath $localPath).Hash
    if (Receive-XboxSave $backupPartial -AllowMissing) {
        $stamp = [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
        $backupPath = Join-Path $backupDir "pp-$stamp-$transferId.dat"
        [IO.File]::Move($backupPartial, $backupPath)
        Write-Host "Saved the previous Xbox pp.dat to $backupPath"
    }

    $headers = & curl.exe @curlArgs -f -D - -o NUL "$api/os/info"
    $csrf = $headers | Select-String '^Set-Cookie:\s*CSRF-Token=([^;]+)' | Select-Object -First 1
    if ($LASTEXITCODE -ne 0 -or -not $csrf) { throw 'Device Portal did not return a CSRF token.' }
    $token = $csrf.Matches[0].Groups[1].Value.Trim()

    # Quote the path for curl's multipart parser, then escape it for curl's config parser.
    # Using stdin for the config preserves literal quotes in Windows PowerShell 5.1.
    $form = 'file=@"' + $localPath.Replace('\', '\\') + '";filename=' + $saveName + ';type=application/octet-stream'
    $config = 'form = "' + $form.Replace('\', '\\').Replace('"', '\"') + '"'
    $OutputEncoding = [Text.UTF8Encoding]::new($false)
    $status = $config | & curl.exe @curlArgs --config - -o NUL -w '%{http_code}' `
        -H "X-CSRF-Token: $token" -b "CSRF-Token=$token" "$folderUrl&extract=false"
    if ($LASTEXITCODE -ne 0 -or $status -ne '200') {
        throw "Could not upload pp.dat to $ConsoleIp (HTTP $status)."
    }

    Receive-XboxSave $verifyPath | Out-Null
    if ((Get-FileHash -LiteralPath $verifyPath).Hash -ne $sourceHash) {
        throw 'The uploaded Xbox pp.dat did not match the source file.'
    }
    Write-Host "Imported and verified Xbox pp.dat from $localPath"
} finally {
    $lock.Dispose()
    foreach ($temporary in $backupPartial, $verifyPath) {
        if ([IO.File]::Exists($temporary)) { [IO.File]::Delete($temporary) }
    }
}
