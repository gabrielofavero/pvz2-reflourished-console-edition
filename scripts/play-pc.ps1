# Launch the Xbox port's exact build as a local Windows development app.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$WorkRoot
)

$ErrorActionPreference = 'Stop'
$pcName = 'PvZ2Reflourished.DevPC'
# Windows 11 uses this publisher marker for local unsigned development packages.
$pcPublisher = 'CN=PvZ2ReflourishedDevPC, OID.2.25.311729368913984317654407730594956997722=1'
$source = Get-Item -LiteralPath $Package
if ($source.PSIsContainer -or $source.Extension -ne '.appx') {
    throw "Supply a signed Xbox APPX file: $Package"
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($source.FullName)
try {
    $manifestEntry = $archive.GetEntry('AppxManifest.xml')
    if (-not $manifestEntry -or -not $archive.GetEntry('AppxSignature.p7x')) {
        throw "Missing manifest or signature in $($source.FullName)"
    }
    $reader = [IO.StreamReader]::new($manifestEntry.Open())
    try { [xml]$manifest = $reader.ReadToEnd() }
    finally { $reader.Dispose() }
    $identity = $manifest.Package.Identity
    if ($identity.Name -cne 'PvZ2Reflourished.Phase0' -or $identity.Publisher -cne 'CN=PvZ2ReflourishedPhase0' -or
        $identity.ProcessorArchitecture -ne 'x64' -or $manifest.Package.Dependencies.TargetDeviceFamily.Name -ne 'Windows.Xbox') {
        throw "Expected the x64 Reflourished Xbox development package: $($source.FullName)"
    }
    foreach ($path in @('pvz2_native.dll', 'pvz2_guest.img', 'libEGL.dll', 'libGLESv2.dll',
            'Android/obb/com.ea.game.pvz2_rfl/main.675.com.ea.game.pvz2_rfl.obb')) {
        $entry = $archive.GetEntry($path)
        if (-not $entry -or -not $entry.Length) { throw "Xbox APPX is missing playable game data: $path" }
    }
    $expandedBytes = ($archive.Entries | Measure-Object -Property Length -Sum).Sum
} finally { $archive.Dispose() }

$version = [version]$identity.Version
$installed = Get-AppxPackage -Name $pcName | Where-Object Publisher -eq $pcPublisher
if (-not $installed -or [version]$installed.Version -ne $version) {
    if (-not (Get-Command Add-AppxPackage).Parameters.ContainsKey('AllowUnsigned')) {
        throw 'Installing the PC development package requires Windows 11 and Add-AppxPackage -AllowUnsigned.'
    }
    $principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Use an elevated PowerShell to install or update the PC development package. You can launch the installed version without elevation.'
    }

    $sdk = Get-ChildItem (Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin') -Directory |
        Where-Object { $_.Name -match '^10\.0\.\d+\.0$' -and (Test-Path (Join-Path $_.FullName 'x64\makeappx.exe')) } |
        Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
    if (-not $sdk) { throw 'Install a Windows SDK with x64 makeappx.exe to prepare the PC package.' }
    $makeappx = Join-Path $sdk.FullName 'x64\makeappx.exe'
    $out = (New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot '..\out'))
    if ($out.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Packaging scratch must be a local directory: $($out.FullName)"
    }
    $installVolume = Get-AppxDefaultVolume
    $installPath = if ($installed) { $installed.InstallLocation } else { $installVolume.PackageStorePath }
    $requiredByDrive = @{}
    foreach ($location in @(
            @{ Path = $out.FullName; Bytes = 2 * $expandedBytes + 128MB },
            @{ Path = $env:TEMP; Bytes = $expandedBytes + 128MB },
            @{ Path = $installPath; Bytes = $expandedBytes + 128MB },
            @{ Path = $WorkRoot; Bytes = 0 })) {
        $driveRoot = [IO.Path]::GetPathRoot($location.Path)
        $requiredByDrive[$driveRoot] += $location.Bytes
    }
    foreach ($driveRoot in $requiredByDrive.Keys) {
        $free = [IO.DriveInfo]::new($driveRoot).AvailableFreeSpace
        if ($free -lt $requiredByDrive[$driveRoot]) {
            throw ('Need {0:N1} GB free on {1} to prepare and install the PC package.' -f
                ($requiredByDrive[$driveRoot] / 1GB), $driveRoot)
        }
    }

    $scratch = New-Item -ItemType Directory -Path (Join-Path $out.FullName ('pc-package-' + [guid]::NewGuid()))
    try {
        $stage = Join-Path $scratch.FullName 'stage'
        $pcAppx = Join-Path $scratch.FullName "${pcName}_${version}_x64.appx"
        Write-Host "Preparing PC development package $version from $($source.Name)"
        $output = & $makeappx unpack /p $source.FullName /d $stage
        if ($LASTEXITCODE -ne 0) { throw "MakeAppx unpack failed: $($output | Select-Object -Last 8 | Out-String)" }

        $identity.Name = $pcName
        $identity.Publisher = $pcPublisher
        $manifest.Package.Dependencies.TargetDeviceFamily.Name = 'Windows.Desktop'
        $manifest.Package.Properties.DisplayName = 'PvZ2 Reflourished (PC Dev)'
        $visuals = $manifest.Package.Applications.Application.VisualElements
        $visuals.DisplayName = 'PvZ2 Reflourished (PC Dev)'
        $visuals.Description = 'Play the Xbox port of PvZ2 Reflourished on Windows.'
        $manifest.Save((Join-Path $stage 'AppxManifest.xml'))
        foreach ($name in @('AppxSignature.p7x', 'AppxBlockMap.xml', '[Content_Types].xml',
                'AppxMetadata\CodeIntegrity.cat')) {
            $path = Join-Path $stage $name
            if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path -Force }
        }

        $output = & $makeappx pack /d $stage /p $pcAppx /nc
        if ($LASTEXITCODE -ne 0) { throw "MakeAppx pack failed: $($output | Select-Object -Last 8 | Out-String)" }
        Write-Host "Installing PC development package $version"
        try {
            Add-AppxPackage -Path $pcAppx -AllowUnsigned -ForceUpdateFromAnyVersion
        } catch {
            throw "Windows could not install PC development version $version from $($source.FullName). $_"
        }
        $installed = Get-AppxPackage -Name $pcName | Where-Object Publisher -eq $pcPublisher
        if (-not $installed -or [version]$installed.Version -ne $version) {
            throw "Windows did not register PC development version $version."
        }
    } finally {
        Remove-Item -LiteralPath $scratch.FullName -Recurse -Force
    }
}

Write-Host "PC development build: $version ($($source.Name))"
Start-Process -FilePath explorer.exe -ArgumentList "shell:AppsFolder\$($installed.PackageFamilyName)!App"
