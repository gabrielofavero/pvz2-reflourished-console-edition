# Read and validate the identity of the current signed Xbox package.
# SPDX-License-Identifier: GPL-2.0-only

function Test-XboxPublisher([string]$Publisher) {
    # Windows encodes the first eight SHA-256 bytes of the UTF-16LE publisher
    # as the publisher ID. These bytes correspond to 1c7sm03v380bp.
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $hash = $sha.ComputeHash([Text.Encoding]::Unicode.GetBytes($Publisher)) }
    finally { $sha.Dispose() }
    [BitConverter]::ToString($hash, 0, 8) -eq '0B-0F-9A-00-7B-1A-00-BB'
}

function Get-XboxSigningCertificate {
    Get-ChildItem Cert:\CurrentUser\My |
        Where-Object { $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date).AddDays(30) -and
            (Test-XboxPublisher $_.Subject) } |
        Sort-Object NotAfter -Descending | Select-Object -First 1
}

function Assert-XboxPackageIdentity([xml]$Manifest, [string]$Package) {
    $identity = $Manifest.Package.Identity
    $application = $Manifest.Package.Applications.Application
    if ($identity.Name -cne 'PvZ2Reflourished' -or -not (Test-XboxPublisher $identity.Publisher) -or
        $identity.ProcessorArchitecture -ne 'x64' -or 'Windows.Xbox' -notin $Manifest.Package.Dependencies.TargetDeviceFamily.Name -or
        $application.Id -cne 'App' -or $application.EntryPoint -cne 'PvZ2Reflourished') {
        throw "APPX does not match the current PvZ2Reflourished Xbox package identity: $Package"
    }
}

function Get-XboxPackageManifest([string]$Package) {
    $file = Get-Item -LiteralPath $Package -ErrorAction Stop
    if ($file.PSIsContainer -or $file.Extension -ne '.appx') { throw "Supply a signed Xbox APPX file: $Package" }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($file.FullName)
    try {
        $entry = $archive.GetEntry('AppxManifest.xml')
        if (-not $entry -or -not $archive.GetEntry('AppxSignature.p7x')) {
            throw "Missing manifest or signature in $($file.FullName)"
        }
        $reader = [IO.StreamReader]::new($entry.Open())
        try { [xml]$manifest = $reader.ReadToEnd() }
        finally { $reader.Dispose() }
    } finally { $archive.Dispose() }
    Assert-XboxPackageIdentity $manifest $file.FullName
    $manifest
}

function Get-CurrentXboxPackages([string[]]$Directories) {
    foreach ($directory in $Directories) {
        if (-not (Test-Path -LiteralPath $directory -PathType Container)) { continue }
        Get-ChildItem -LiteralPath $directory -Filter 'PvZ2Reflourished_*_x64.appx' -File |
            Where-Object Name -match '^PvZ2Reflourished_\d+\.\d+\.\d+\.\d+_x64\.appx$' |
            ForEach-Object {
                try {
                    $null = Get-XboxPackageManifest $_.FullName
                    $_
                } catch { Write-Verbose $_.Exception.Message }
            }
    }
}
