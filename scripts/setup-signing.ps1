# Keep the publisher stable while making key provisioning explicit on new machines.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding(DefaultParameterSetName='Existing')]
param(
    [Parameter(ParameterSetName='Import', Mandatory)][string]$Pfx,
    [Parameter(ParameterSetName='Import', Mandatory)][securestring]$Password,
    [Parameter(ParameterSetName='New', Mandatory)][switch]$CreateNew,
    [Parameter(ParameterSetName='New')][string]$Publisher
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'xbox-package-identity.ps1')
$output = Join-Path $PSScriptRoot '..\out\dev-xbox'
$publicCert = Join-Path $output 'PvZ2Reflourished.cer'
if ($Pfx) {
    $imported = Import-PfxCertificate -FilePath (Get-Item -LiteralPath $Pfx).FullName -Password $Password -CertStoreLocation Cert:\CurrentUser\My
    if (-not ($imported | Where-Object { $_.HasPrivateKey -and (Test-XboxPublisher $_.Subject) })) { throw 'The PFX has no private signing key for the Xbox package family.' }
}
$cert = Get-XboxSigningCertificate
if (-not $cert -and $CreateNew) {
    if (-not $Publisher -and (Test-Path -LiteralPath $publicCert)) {
        $Publisher = ([Security.Cryptography.X509Certificates.X509Certificate2]::new($publicCert)).Subject
    }
    if (-not (Test-XboxPublisher $Publisher)) {
        throw 'Supply -Publisher with the subject from the existing Xbox certificate or place its public certificate in out\dev-xbox\PvZ2Reflourished.cer.'
    }
    $cert = New-SelfSignedCertificate -Type Custom -Subject $publisher -KeyUsage DigitalSignature `
        -FriendlyName 'PvZ2 Reflourished (dev)' -CertStoreLocation Cert:\CurrentUser\My `
        -NotAfter (Get-Date).AddYears(3) -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3')
}
if (-not $cert) { throw 'Import the trusted PFX with -Pfx/-Password, or use -CreateNew for a new environment.' }
New-Item -ItemType Directory -Path $output -Force | Out-Null
Export-Certificate -Cert $cert -FilePath $publicCert -Force | Out-Null
Write-Host "Signing certificate: $($cert.Thumbprint)"
Write-Host "Public certificate: $([IO.Path]::GetFullPath($publicCert))"
Write-Host 'The package family remains PvZ2Reflourished_1c7sm03v380bp. Xbox Device Portal accepts the signed development package without a separate certificate upload.'
