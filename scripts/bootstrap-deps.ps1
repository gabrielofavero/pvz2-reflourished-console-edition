# Ignored, pinned source checkouts. Never changes .gitmodules or the parent index.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([switch]$IncludeAngle)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-environment.ps1')
$lock = Get-BuildLock
$root = Split-Path -Parent $PSScriptRoot
Get-PinnedCheckout $lock.darwin.url $lock.darwin.commit (Join-Path $root 'deps\reflourished-darwin') $lock.darwin.llvmToolchainCommit
Get-PinnedCheckout $lock.darwin.url $lock.darwin.llvmToolchainCommit (Join-Path $root 'deps\reflourished-darwin-llvm')
if ($IncludeAngle) {
    Get-PinnedCheckout 'https://chromium.googlesource.com/angle/angle.git' $lock.angleCommit (Join-Path $root 'deps\angle')
}
Write-Host "Darwin $($lock.darwin.tag) pinned at $($lock.darwin.commit)."
