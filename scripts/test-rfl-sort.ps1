# Run real R02 sorting and layout code without graphics, audio, or a player profile.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([string]$WorkRoot, [string]$Msys2Root, [string]$Layout, [string]$OutDir)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-environment.ps1')
$config = Get-BuildConfiguration $WorkRoot $Msys2Root
if (-not $Layout) { $Layout = Join-Path $config.WorkRoot 'aot\layout.txt' }
$Layout = (Resolve-Path -LiteralPath $Layout).Path
$library = $null
foreach ($line in Get-Content -LiteralPath $Layout) {
    if ($line -match '^\s*([^#].*?)\s+0x[0-9a-f]+\s*$') {
        $candidate = $Matches[1].Trim()
        if ([IO.Path]::GetFileName($candidate) -eq 'libRFLib.so') {
            $library = if ([IO.Path]::IsPathRooted($candidate)) { $candidate }
                else { Join-Path (Split-Path -Parent $Layout) $candidate }
        }
    }
}
if (-not $library) { throw "No libRFLib.so in $Layout" }
if ((Get-FileHash -LiteralPath $library).Hash -ne '74E449394A3735D075A3F4BF86C2A1D53A8785D9FB413F4F5725440CCAAE35CE') {
    throw 'The native sorting fixture requires the pinned R02 libRFLib.so. Review its ABI before updating the test.'
}
if (-not $OutDir) { $OutDir = Join-Path $config.Root 'out\rfl-sort' }
$evidence = (New-Item -ItemType Directory -Path $OutDir -Force).FullName
$scratch = (New-Item -ItemType Directory -Path (Join-Path $evidence ([guid]::NewGuid().ToString('N')))).FullName
try {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'The native regression requires the MSVC x64 tools.' }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    $source = Join-Path $config.Root 'tools\test-rfl-sort.cpp'
    $build = Join-Path $scratch 'build.cmd'
    @"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /W3 /std:c++17 /EHsc /D_CRT_SECURE_NO_WARNINGS /Fe:test.exe "$source" /link /SUBSYSTEM:CONSOLE
"@ | Set-Content -LiteralPath $build -Encoding ASCII
    & cmd.exe /c "`"$build`"" *> (Join-Path $evidence 'build.log')
    if ($LASTEXITCODE -ne 0) { throw "Native fixture compilation failed; see $evidence\build.log" }
    $guest = Join-Path $config.WorkRoot 'dev-xbox-guest'
    & (Join-Path $scratch 'test.exe') (Join-Path $guest 'pvz2_native.dll') (Join-Path $guest 'pvz2_guest.img') |
        Tee-Object -FilePath (Join-Path $evidence 'regression.log')
    if ($LASTEXITCODE -ne 0) { throw "Native R02 regression failed; see $evidence\regression.log" }
} finally {
    $item = Get-Item -LiteralPath $scratch
    if ($item.Parent.FullName -ne $evidence -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unexpected native regression scratch path: $scratch"
    }
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
