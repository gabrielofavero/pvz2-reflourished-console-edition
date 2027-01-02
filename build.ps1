# Build one or both UWP targets from a fresh checkout. Installation is explicit.
# SPDX-License-Identifier: GPL-2.0-only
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
try {
    if ('Xbox' -in $Target) {
        # Establish signing before downloading or compiling gigabytes.
        & (Join-Path $PSScriptRoot 'scripts\setup-signing.ps1')
    }
    . (Join-Path $PSScriptRoot 'dev.ps1') -WorkRoot $WorkRoot -Msys2Root $Msys2Root
    $arguments = @{ PackageOnly = $true }
    if (-not $Version) { $Version = Get-NextDevUwpVersion -ConsoleIp $ConsoleIp -ReadXbox:('Xbox' -in $Target) }
    $arguments.Version = $Version
} catch {
    & (Join-Path $PSScriptRoot 'scripts\send-ntfy.ps1') -Title 'UWP build setup failed' `
        -Message 'PvZ2 Reflourished UWP build setup failed. See the build output for details.'
    throw
}
foreach ($platform in $Target) {
    if ($platform -eq 'Windows') { build-pc-uwp-aot @arguments }
    else { build-xbox-aot @arguments -ConsoleIp $ConsoleIp }
}
if ($Install) {
    # Finish both artifacts before deployment or the Windows UAC prompt.
    if ('Xbox' -in $Target) { import-xbox -ConsoleIp $ConsoleIp }
    if ('Windows' -in $Target) {
        & (Join-Path $PSScriptRoot 'scripts\install-pc-uwp.ps1') `
            -Package (Join-Path $pvz2Dev.PcUwpOut 'PvZ2Reflourished.appx') -Elevate
    }
}
