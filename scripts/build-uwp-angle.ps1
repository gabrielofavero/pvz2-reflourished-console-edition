# Build the AppContainer/CoreWindow ANGLE variant; desktop release DLLs do not work here.
# SPDX-License-Identifier: MIT
[CmdletBinding()]
param([string]$WorkRoot)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build-environment.ps1')
$config = Get-BuildConfiguration $WorkRoot
$lock = Get-BuildLock
$buildRoot = Join-Path $config.Root 'out\uwp-angle'
$angle = Join-Path $buildRoot 'angle'
$depot = Join-Path $buildRoot 'depot_tools'
$output = Join-Path $angle 'out\uwp-x64'
$receipt = Join-Path $output 'pvz2-build.json'
if ((Test-Path -LiteralPath $receipt) -and (Test-Path -LiteralPath (Join-Path $output 'libEGL.dll')) -and
    (Test-Path -LiteralPath (Join-Path $output 'libGLESv2.dll'))) {
    $built = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
    if ($built.AngleCommit -eq $lock.angleCommit -and
        $built.EglSha256 -eq (Get-FileHash -LiteralPath (Join-Path $output 'libEGL.dll')).Hash -and
        $built.GlesSha256 -eq (Get-FileHash -LiteralPath (Join-Path $output 'libGLESv2.dll')).Hash) { return }
}
Assert-BuildSpace @(@{ Path = $buildRoot; Bytes = 16GB }, @{ Path = $config.WorkRoot; Bytes = 0 }, @{ Path = $env:TEMP; Bytes = 2GB })
$missing = @(Get-BuildPrerequisites)
if ($missing.Count) { throw "ANGLE prerequisites missing: $($missing -join '; ')" }
Get-PinnedCheckout 'https://chromium.googlesource.com/chromium/tools/depot_tools.git' $lock.depotToolsCommit $depot
Get-PinnedCheckout 'https://chromium.googlesource.com/angle/angle.git' $lock.angleCommit $angle
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msvc = Get-ChildItem -LiteralPath (Join-Path $vs 'VC\Tools\MSVC') -Directory | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10'
$libPaths = @((Join-Path $msvc.FullName 'lib\x64\store'), (Join-Path $sdk "Lib\$($lock.windowsSdk)\ucrt\x64"), (Join-Path $sdk "Lib\$($lock.windowsSdk)\um\x64"))
foreach ($path in $libPaths) { if (-not (Test-Path -LiteralPath $path)) { throw "Missing UWP library path: $path" } }
$sysLibFlags = ($libPaths | ForEach-Object { '/LIBPATH=\"' + ($_ -replace '\\', '/') + '\"' }) -join ' '
$oldEnvironment = @{}
foreach ($name in @('PATH', 'DEPOT_TOOLS_WIN_TOOLCHAIN', 'DEPOT_TOOLS_UPDATE', 'GYP_MSVS_OVERRIDE_PATH')) { $oldEnvironment[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
try {
    $env:PATH = "$depot;$env:PATH"
    $env:DEPOT_TOOLS_WIN_TOOLCHAIN = '0'
    $env:DEPOT_TOOLS_UPDATE = '0'
    $env:GYP_MSVS_OVERRIDE_PATH = $vs
    Push-Location $angle
    try {
        if (-not (Test-Path -LiteralPath (Join-Path $angle '.gclient'))) { Invoke-BuildCommand (Join-Path $depot 'vpython3.bat') @('scripts/bootstrap.py') }
        Invoke-BuildCommand (Join-Path $depot 'vpython3.bat') @((Join-Path $config.Root 'deps\reflourished-darwin\runtime\win\trim-angle-deps.py'), 'DEPS',
            'third_party/catapult', 'third_party/dawn', 'third_party/llvm/src', 'third_party/SwiftShader', 'third_party/VK-GL-CTS/src')
        Invoke-BuildCommand (Join-Path $depot 'gclient.bat') @('sync', '--no-history')
        # Chromium's stock UWP toolchain selects cl.exe and omits lld's Store LIBPATHs.
        # Define the working clang/Store combination explicitly, without editing upstream.
        $custom = Join-Path $angle 'pvz2_uwp'
        New-Item -ItemType Directory -Force -Path $custom, $output | Out-Null
        $toolchain = @'
import("//build/config/win/visual_studio_version.gni")
import("//build/toolchain/win/toolchain.gni")
store_data = exec_script("//build/toolchain/win/setup_toolchain.py",
    [visual_studio_path, windows_sdk_path, visual_studio_runtime_dirs,
     "winuwp", "x64", "environment.store_x64"], "scope")
msvc_toolchain("uwp_x64") {
  environment = "environment.store_x64"
  cl = "\"" + rebase_path("//third_party/llvm-build/Release+Asserts/bin/clang-cl.exe", root_build_dir) + "\""
  sys_lib_flags = "__LIB_FLAGS__"
  toolchain_args = {
    current_os = "winuwp"
    current_cpu = "x64"
    is_clang = true
    use_lld = true
  }
}
'@
        [IO.File]::WriteAllText((Join-Path $custom 'BUILD.gn'), $toolchain.Replace('__LIB_FLAGS__', $sysLibFlags))
        $gnArgs = @'
target_os="winuwp"
target_cpu="x64"
custom_toolchain="//pvz2_uwp:uwp_x64"
is_clang=true
use_lld=true
is_debug=false
is_component_build=false
use_custom_libcxx=false
angle_build_all=false
angle_enable_d3d11=true
angle_enable_d3d9=false
angle_enable_gl=false
angle_enable_vulkan=false
angle_enable_wgpu=false
angle_enable_null=false
angle_enable_perfetto=false
angle_has_frame_capture=false
use_siso=false
symbol_level=0
'@
        [IO.File]::WriteAllText((Join-Path $output 'args.gn'), $gnArgs)
        Invoke-BuildCommand (Join-Path $depot 'gn.bat') @('gen', 'out/uwp-x64', '--fail-on-unused-args')
        Invoke-BuildCommand (Join-Path $depot 'autoninja.bat') @('-C', 'out/uwp-x64', 'libEGL', 'libGLESv2')
        $compiler = Join-Path $sdk 'Redist\D3D\x64\d3dcompiler_47.dll'
        if (-not (Test-Path -LiteralPath $compiler)) { $compiler = Join-Path $sdk "Redist\$($lock.windowsSdk)\D3D\x64\d3dcompiler_47.dll" }
        Copy-Item -LiteralPath $compiler -Destination $output -Force
        Copy-Item -LiteralPath (Join-Path $angle 'LICENSE') -Destination (Join-Path $output 'ANGLE-LICENSE.txt') -Force
        [ordered]@{
            AngleCommit = $lock.angleCommit; DepotToolsCommit = $lock.depotToolsCommit; Sdk = $lock.windowsSdk
            EglSha256 = (Get-FileHash -LiteralPath (Join-Path $output 'libEGL.dll')).Hash
            GlesSha256 = (Get-FileHash -LiteralPath (Join-Path $output 'libGLESv2.dll')).Hash
        } | ConvertTo-Json | Set-Content -LiteralPath $receipt -Encoding UTF8
    } finally { Pop-Location }
} finally {
    foreach ($name in $oldEnvironment.Keys) { [Environment]::SetEnvironmentVariable($name, $oldEnvironment[$name], 'Process') }
}
Write-Host "UWP ANGLE ready: $output"
