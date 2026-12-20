# Keep the publisher stable while making key provisioning explicit on new machines.
# SPDX-License-Identifier: MIT
[CmdletBinding(DefaultParameterSetName='Existing')]
param(
    [Parameter(ParameterSetName='Import', Mandatory)][string]$Pfx,
    [Parameter(ParameterSetName='Import', Mandatory)][securestring]$Password,
    [Parameter(ParameterSetName='New', Mandatory)][switch]$CreateNew
)
$ErrorActionPreference = 'Stop'
$publisher = 'CN=PvZ2ReflourishedPhase0'
if ($Pfx) {
    $imported = Import-PfxCertificate -FilePath (Get-Item -LiteralPath $Pfx).FullName -Password $Password -CertStoreLocation Cert:\CurrentUser\My
    if (-not ($imported | Where-Object { $_.Subject -eq $publisher -and $_.HasPrivateKey })) { throw "The PFX has no private signing key for $publisher" }
}
$cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq $publisher -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date).AddDays(30) } | Sort-Object NotAfter -Descending | Select-Object -First 1
if (-not $cert -and $CreateNew) {
    $cert = New-SelfSignedCertificate -Type Custom -Subject $publisher -KeyUsage DigitalSignature `
        -FriendlyName 'PvZ2 Reflourished (dev)' -CertStoreLocation Cert:\CurrentUser\My `
        -NotAfter (Get-Date).AddYears(3) -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3')
}
if (-not $cert) { throw 'Import the trusted PFX with -Pfx/-Password, or use -CreateNew for a new environment.' }
$output = Join-Path $PSScriptRoot '..\out\dev-xbox'
New-Item -ItemType Directory -Path $output -Force | Out-Null
$publicCert = Join-Path $output 'PvZ2Reflourished.Phase0.cer'
Export-Certificate -Cert $cert -FilePath $publicCert -Force | Out-Null
Write-Host "Signing certificate: $($cert.Thumbprint)"
Write-Host "Public certificate: $([IO.Path]::GetFullPath($publicCert))"
Write-Host 'The package family remains PvZ2Reflourished_1c7sm03v380bp. Xbox Device Portal accepts the signed development package without a separate certificate upload.'
