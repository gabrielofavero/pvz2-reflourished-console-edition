# Build one or both UWP targets from a fresh checkout. Installation is explicit.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [ValidateSet('Windows', 'Xbox')][string[]]$Target = @('Windows', 'Xbox'),
    [switch]$Install,
    [version]$Version,
    [string]$ConsoleIp = 'xbox',
    [string]$WorkRoot,
    [string]$Msys2Root
)
$ErrorActionPreference = 'Stop'
if ($Install -and 'Windows' -in $Target) {
    $principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Windows unsigned UWP installation needs an elevated PowerShell. Run this command as administrator, or omit -Install to build packages first.'
    }
}
if ('Xbox' -in $Target) {
    # Establish signing before downloading or compiling gigabytes.
    & (Join-Path $PSScriptRoot 'scripts\setup-signing.ps1')
}
. (Join-Path $PSScriptRoot 'dev.ps1') -WorkRoot $WorkRoot -Msys2Root $Msys2Root
$arguments = @{ PackageOnly = (-not $Install) }
if ($Version) { $arguments.Version = $Version }
foreach ($platform in $Target) {
    if ($platform -eq 'Windows') { build-pc-uwp @arguments }
    else { build-xbox @arguments -ConsoleIp $ConsoleIp }
}
