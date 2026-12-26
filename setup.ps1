# Bootstrap a fresh Windows x64 build machine; dot-sourcing is not required.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [ValidateSet('Doctor', 'Assets', 'Full')][string]$Mode = 'Full',
    [string]$WorkRoot,
    [string]$Msys2Root,
    [string]$Apk,
    [string]$Obb,
    [string]$StartupCdnArchive
)
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'scripts\bootstrap-build.ps1') @PSBoundParameters
