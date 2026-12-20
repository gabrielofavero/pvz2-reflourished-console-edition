# Read and validate the identity of the current signed Xbox package.
# SPDX-License-Identifier: MIT

function Assert-XboxPackageIdentity([xml]$Manifest, [string]$Package) {
    $identity = $Manifest.Package.Identity
    $application = $Manifest.Package.Applications.Application
    if ($identity.Name -cne 'PvZ2Reflourished' -or $identity.Publisher -cne 'CN=PvZ2ReflourishedPhase0' -or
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
