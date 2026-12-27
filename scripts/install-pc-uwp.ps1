# Install a concrete Windows development package and verify its identity and host.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package, [switch]$Elevate, [switch]$SkipNotification)
$ErrorActionPreference = 'Stop'
$packageFile = $null
trap {
    if (-not $SkipNotification) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title 'Windows UWP installation failed' `
            -Message 'PvZ2 Reflourished Windows UWP installation failed. See the installation output for details.'
    }
    if ($packageFile) { $_ | Out-String | Set-Content -LiteralPath (Join-Path $packageFile.DirectoryName 'install-error.log') -Encoding UTF8 }
    Write-Error $_ -ErrorAction Continue
    exit 1
}
$packageFile = Get-Item -LiteralPath $Package
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($packageFile.FullName)
try {
    $reader = [IO.StreamReader]::new($archive.GetEntry('AppxManifest.xml').Open())
    try { [xml]$manifest = $reader.ReadToEnd() } finally { $reader.Dispose() }
    $expected = $manifest.Package.Identity
    $publisher = 'CN=PvZ2ReflourishedDevPC, OID.2.25.311729368913984317654407730594956997722=1'
    if ($expected.Name -cne 'PvZ2Reflourished.DevPC' -or $expected.Publisher -cne $publisher -or
        $manifest.Package.Dependencies.TargetDeviceFamily.Name -cne 'Windows.Desktop') { throw 'Unexpected Windows development package identity' }
    $exe = $archive.GetEntry('PvZ2Reflourished.exe')
    if (-not $exe) { throw 'Package has no Windows host executable' }
    $stream = $exe.Open()
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $exeHash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '') }
    finally { $sha.Dispose(); $stream.Dispose() }
} finally { $archive.Dispose() }
$principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    if (-not $Elevate) { throw 'Windows unsigned UWP installation requires elevation. Run from an administrator PowerShell, or pass -Elevate to request UAC consent.' }
    $windowsPowerShell = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
    $arguments = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Package "{1}" -SkipNotification' -f $PSCommandPath, $packageFile.FullName
    $process = Start-Process -FilePath $windowsPowerShell -Verb RunAs -WindowStyle Hidden -ArgumentList $arguments -PassThru -Wait
    if ($process.ExitCode -ne 0) { throw "Elevated Windows installation failed (exit $($process.ExitCode))." }
}
else {
    Add-AppxPackage -Path $packageFile.FullName -AllowUnsigned -ForceUpdateFromAnyVersion -ErrorAction Stop
}
$installed = Get-AppxPackage -Name $expected.Name | Where-Object Publisher -eq $publisher
if (-not $installed -or [version]$installed.Version -ne [version]$expected.Version -or
    $installed.PackageFamilyName -cne 'PvZ2Reflourished.DevPC_wns4bc77s9tde') { throw "Windows did not register the expected version $($expected.Version) and identity" }
$installedExe = Join-Path $installed.InstallLocation 'PvZ2Reflourished.exe'
if ((Get-FileHash -LiteralPath $installedExe).Hash -ne $exeHash) { throw 'Installed Windows host differs from the built package' }
[ordered]@{
    Version = [string]$expected.Version; Family = $installed.PackageFamilyName
    Package = $packageFile.Name; Sha256 = (Get-FileHash -LiteralPath $packageFile.FullName).Hash
    HostSha256 = $exeHash; VerifiedUtc = [DateTime]::UtcNow.ToString('o')
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $packageFile.DirectoryName 'deployment.json') -Encoding UTF8
Write-Host "Verified Windows UWP $($installed.Version) ($($installed.PackageFamilyName))."
if (-not $SkipNotification) {
    & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title 'Windows UWP installation verified' `
        -Message "Verified PvZ2 Reflourished version $($installed.Version) on Windows."
}
