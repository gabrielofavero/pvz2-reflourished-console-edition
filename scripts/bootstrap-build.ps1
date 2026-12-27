# Reconstruct the UWP inputs, translator, zlib and graphics build from their pins.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [ValidateSet('Doctor', 'Assets', 'Full')][string]$Mode = 'Full',
    [string]$WorkRoot, [string]$Msys2Root,
    [string]$Apk, [string]$Obb, [string]$StartupCdnArchive
)
$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $config = Get-BuildConfiguration $WorkRoot $Msys2Root
    $lock = Get-BuildLock
    $root = $config.Root
    $darwin = Join-Path $root 'deps\reflourished-darwin'
    $out = Join-Path $root 'out'
    $downloadDir = Join-Path $out 'bootstrap\downloads'
    $savedPath = Join-Path $out 'build-config.json'
    if (Test-Path -LiteralPath $savedPath) {
        $saved = Get-Content -LiteralPath $savedPath -Raw | ConvertFrom-Json
        if ($saved.WorkRoot -eq $config.WorkRoot) {
            if (-not $Obb) { $Obb = $saved.Obb }
            if ($saved.InputBundleSha256 -eq $lock.inputBundle.sha256) {
                if (-not $Apk) { $Apk = $saved.Apk }
                if (-not $StartupCdnArchive) { $StartupCdnArchive = $saved.StartupCdnArchive }
            }
        }
    }
    foreach ($inputPath in @($Apk, $Obb, $StartupCdnArchive)) {
        if ($inputPath -and -not (Test-Path -LiteralPath $inputPath -PathType Leaf)) { throw "Configured input is missing: $inputPath. Supply its new canonical path to setup.ps1." }
    }
    $missing = @(Get-BuildPrerequisites)

    # Cold and warm budgets include ANGLE, package caches, guest translation,
    # retained APPXs, staging, install and TEMP. Existing primary caches are reused.
    $fullBudget = $Mode -ne 'Assets'
    $hasAngle = Test-Path -LiteralPath (Join-Path $config.AngleDir 'pvz2-build.json')
    $hasGuest = Test-Path -LiteralPath (Join-Path $config.WorkRoot 'dev-xbox-guest\pvz2-build.json')
    $hasTranslator = Test-Path -LiteralPath (Join-Path $config.WorkRoot 'prefix')
    $hasMsys = Test-Path -LiteralPath (Join-Path $config.Msys2Root 'clang64\bin\libLLVM-23.dll')
    $locations = @(
        @{ Path = $root; Bytes = $(if (-not $fullBudget) { 256MB } elseif ($hasAngle) { 8GB } else { 18GB }) },
        @{ Path = $config.WorkRoot; Bytes = $(if (-not $fullBudget) { 2GB } elseif ($hasGuest) { 1GB } elseif ($hasTranslator) { 4GB } else { 8GB }) },
        @{ Path = $config.Msys2Root; Bytes = $(if (-not $fullBudget) { 0 } elseif ($hasMsys) { 512MB } else { 6GB }) },
        @{ Path = $env:TEMP; Bytes = $(if ($fullBudget) { 2GB } else { 64MB }) })
    if ($fullBudget) { $locations += @{ Path = (Get-AppxDefaultVolume).PackageStorePath; Bytes = 2GB } }
    if ($Mode -eq 'Doctor') {
        $config | Format-List | Out-Host
        Write-Host "Darwin $($lock.darwin.tag); Reflourished $($lock.gameVersion); SDK $($lock.windowsSdk)."
        foreach ($item in $missing) { Write-Host "Missing: $item" }
        # Doctor is read-only and reports the same remaining budget as Full.
        Assert-BuildSpace $locations
        if ($missing.Count) { throw "Missing prerequisites. See docs/building.md: $($missing -join '; ')" }
        return
    }
    if ($Mode -eq 'Full' -and $missing.Count) { throw "Missing prerequisites. See docs/building.md: $($missing -join '; ')" }
    Assert-BuildSpace $locations

    New-Item -ItemType Directory -Force -Path $out | Out-Null
    # All bootstrap entry points share a lock, including calls from dev.ps1.
    $bootstrapLock = [IO.File]::Open((Join-Path $out '.bootstrap.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
    try {
        & (Join-Path $PSScriptRoot 'bootstrap-deps.ps1')
        $game = Get-Content -LiteralPath (Join-Path $darwin "data\game-$($lock.gameVersion).json") -Raw | ConvertFrom-Json
        $bundleAssets = Join-Path $config.Assets "darwin-$($lock.darwin.tag)"
        New-Item -ItemType Directory -Path $bundleAssets -Force | Out-Null
        $cachedApk = Join-Path $bundleAssets 'pvz2.apk'
        $cachedStartup = Join-Path $bundleAssets '1.5.0.main.tar'
        # Existing canonical inputs remain in place. Never take data from a save profile
        # by copying the whole profile, or overwrite a caller's APK/OBB/archive.
        if (-not $Apk -and (Test-Path -LiteralPath $cachedApk)) { $Apk = $cachedApk }
        if (-not $StartupCdnArchive -and (Test-Path -LiteralPath $cachedStartup)) { $StartupCdnArchive = $cachedStartup }
        if (-not $Apk -or -not $StartupCdnArchive) {
            $bundle = Join-Path $downloadDir "darwin-$($lock.darwin.tag)-arm64.zip"
            Get-CheckedDownload $lock.inputBundle.url $bundle $lock.inputBundle.sha256
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            $zip = [IO.Compression.ZipFile]::OpenRead($bundle)
            try {
                foreach ($item in @(
                    @{ Needed = (-not $Apk); Member = $lock.inputBundle.apkMember; Path = $cachedApk },
                    @{ Needed = (-not $StartupCdnArchive); Member = $lock.inputBundle.startupMember; Path = $cachedStartup })) {
                    if (-not $item.Needed) { continue }
                    $entry = $zip.GetEntry($item.Member)
                    if (-not $entry -or -not $entry.Length) { throw "Pinned input bundle has no $($item.Member)" }
                    [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $item.Path)
                }
            } finally { $zip.Dispose() }
            if (-not $Apk) { $Apk = $cachedApk }
            if (-not $StartupCdnArchive) { $StartupCdnArchive = $cachedStartup }
        }
        $Apk = (Get-Item -LiteralPath $Apk).FullName
        $StartupCdnArchive = (Get-Item -LiteralPath $StartupCdnArchive).FullName
        if ((Get-Item -LiteralPath $StartupCdnArchive).Length -eq 0 -or (Get-Item -LiteralPath $StartupCdnArchive).Length -gt 16MB) { throw 'Invalid startup archive size' }
        if ((Get-FileHash -LiteralPath $StartupCdnArchive).Hash -ne $lock.inputBundle.startupSha256) { throw "Startup archive does not match the pinned release: $StartupCdnArchive" }
        $layoutDir = Join-Path $config.WorkRoot 'aot'
        Invoke-BuildCommand python @((Join-Path $PSScriptRoot 'bootstrap-assets.py'), '--apk', $Apk,
            '--game-pin', (Join-Path $darwin "data\game-$($lock.gameVersion).json"),
            '--layout-template', (Join-Path $root 'xbox\aot\layout-1.5.0.txt'), '--out', $layoutDir)
        if (-not $Obb) {
            $canonical = Join-Path $env:LOCALAPPDATA "PvZ2 Reflourished\sdcard\Android\obb\com.ea.game.pvz2_rfl\$($game.obb_name)"
            $Obb = if (Test-Path -LiteralPath $canonical) { $canonical } else { Join-Path $config.Assets $game.obb_name }
        }
        if (Test-Path -LiteralPath $Obb) {
            if ((Get-Item -LiteralPath $Obb).Length -ne $game.obb_size -or (Get-FileHash -LiteralPath $Obb).Hash -ne $game.obb_sha256) { throw "OBB does not match Reflourished $($lock.gameVersion): $Obb" }
        } else {
            $downloaded = $false
            foreach ($url in $game.obb_urls) {
                try { Get-CheckedDownload $url $Obb $game.obb_sha256 $game.obb_size; $downloaded = $true; break }
                catch { Write-Warning "OBB mirror failed: $($_.Exception.Message)" }
            }
            if (-not $downloaded) { throw 'No OBB mirror supplied the pinned file. Retry, or use setup.ps1 -Obb <existing-file>.' }
        }
        $Obb = (Get-Item -LiteralPath $Obb).FullName
        $config | Add-Member -NotePropertyName Apk -NotePropertyValue $Apk -Force
        $config | Add-Member -NotePropertyName Obb -NotePropertyValue $Obb -Force
        $config | Add-Member -NotePropertyName StartupCdnArchive -NotePropertyValue $StartupCdnArchive -Force
        $config | Add-Member -NotePropertyName Layout -NotePropertyValue (Join-Path $layoutDir 'layout.txt') -Force
        $config | Add-Member -NotePropertyName DarwinCommit -NotePropertyValue $lock.darwin.commit -Force
        $config | Add-Member -NotePropertyName InputBundleSha256 -NotePropertyValue $lock.inputBundle.sha256 -Force
        $record = [ordered]@{
            GameVersion = $lock.gameVersion; DarwinCommit = $lock.darwin.commit
            ApkSha256 = (Get-FileHash -LiteralPath $Apk).Hash
            ModLibrarySha256 = $game.libs_sha256.'libRFLib.so'
            ObbSha256 = $game.obb_sha256; StartupSha256 = (Get-FileHash -LiteralPath $StartupCdnArchive).Hash
        }
        New-Item -ItemType Directory -Path (Join-Path $out 'bootstrap') -Force | Out-Null
        $record | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $out 'bootstrap\assets.json') -Encoding UTF8
        $config | ConvertTo-Json | Set-Content -LiteralPath $savedPath -Encoding UTF8
        if ($Mode -eq 'Assets') { Write-Host 'Verified game inputs and guest layout ready.'; return }
        if (Test-PinnedTranslatorEnvironment $config) {
            Write-Host 'Pinned translator environment already installed; rebuilding only the local translator.'
            & (Join-Path $PSScriptRoot 'build-translator.ps1') -WorkRoot $config.WorkRoot -Msys2Root $config.Msys2Root -ToolOnly
        } else {
            & (Join-Path $PSScriptRoot 'build-translator.ps1') -WorkRoot $config.WorkRoot -Msys2Root $config.Msys2Root
        }
        $zlibDir = Join-Path $config.WorkRoot 'zdeps'
        $zlibSource = Join-Path $zlibDir "zlib-$($lock.zlib.version)"
        if (-not (Test-Path -LiteralPath (Join-Path $zlibSource 'zlib.h'))) {
            $zlibArchive = Join-Path $downloadDir 'zlib-1.3.1.tar.gz'
            Get-CheckedDownload $lock.zlib.url $zlibArchive $lock.zlib.sha256
            New-Item -ItemType Directory -Path $zlibDir -Force | Out-Null
            Invoke-BuildCommand tar.exe @('-xzf', $zlibArchive, '-C', $zlibDir)
        }
        & (Join-Path $PSScriptRoot 'build-uwp-angle.ps1') -WorkRoot $config.WorkRoot
        Write-Host 'Build environment ready. Dot-source dev.ps1, then run build-pc-uwp or build-xbox.'
    } finally { $bootstrapLock.Dispose() }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Build bootstrap $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished build bootstrap $pvz2BuildStatus."
    }
}
