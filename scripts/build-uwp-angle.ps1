# Build the AppContainer/CoreWindow ANGLE variant; desktop release DLLs do not work here.
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param([string]$WorkRoot, [switch]$SkipSync)
$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $config = Get-BuildConfiguration $WorkRoot
    $lock = Get-BuildLock
    $buildRoot = Join-Path $config.Root 'out\uwp-angle'
    $angle = Join-Path $buildRoot 'angle'
    $depot = Join-Path $config.WorkRoot 'depot_tools'
    $output = Join-Path $angle 'out\uwp-x64'
    $sdkPatch = Join-Path $config.Root 'patches\angle-uwp\0001-sdk-26100.patch'
    $legacySdkPatch = Join-Path $config.Root 'patches\angle-uwp\0000-legacy-sdk-toolchain.patch'
    New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
    $angleLock = Enter-BuildLock (Join-Path $buildRoot '.build.lock')
    try {
    $receipt = Join-Path $output 'pvz2-build.json'
    if ((Test-Path -LiteralPath $receipt) -and (Test-Path -LiteralPath (Join-Path $output 'libEGL.dll')) -and
        (Test-Path -LiteralPath (Join-Path $output 'libGLESv2.dll'))) {
        $built = Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
        if ($built.AngleCommit -eq $lock.angleCommit -and
            $built.ScriptSha256 -eq (Get-FileHash -LiteralPath $PSCommandPath).Hash -and
            $built.PatchSha256 -eq (Get-FileHash -LiteralPath $sdkPatch).Hash -and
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
    $sysLibFlags = ($libPaths | ForEach-Object { '/LIBPATH:\"' + ($_ -replace '\\', '/') + '\"' }) -join ' '
    $oldEnvironment = @{}
    foreach ($name in @('PATH', 'DEPOT_TOOLS_WIN_TOOLCHAIN', 'DEPOT_TOOLS_UPDATE', 'GYP_MSVS_OVERRIDE_PATH', 'vs2022_install', 'GIT_CONFIG_PARAMETERS')) { $oldEnvironment[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
    try {
        $env:PATH = "$depot;$env:PATH"
        $env:DEPOT_TOOLS_WIN_TOOLCHAIN = '0'
        $env:DEPOT_TOOLS_UPDATE = '0'
        $env:GYP_MSVS_OVERRIDE_PATH = $vs
        $env:vs2022_install = $vs
        # gclient creates nested repositories whose test filenames exceed MAX_PATH
        # under a normal Documents checkout. Apply this to every child Git process.
        $env:GIT_CONFIG_PARAMETERS = ($oldEnvironment.GIT_CONFIG_PARAMETERS + " 'core.longpaths=true'").Trim()
        # With self-update disabled, gclient's vpython bootstrap does not initialize
        # the Python used by gn.bat/autoninja.bat. Provision it from the pinned manifest.
        Invoke-BuildCommand (Join-Path $depot 'bootstrap\win_tools.bat') @()
        Push-Location $angle
        try {
            $chromiumBuild = Join-Path $angle 'build'
            if (Test-Path -LiteralPath (Join-Path $chromiumBuild '.git')) {
                $patchCheck = Invoke-GitProbe @('-C', $chromiumBuild, 'apply', '--ignore-space-change', '--reverse', '--check', $sdkPatch)
                if ($patchCheck.ExitCode -eq 0) { Invoke-BuildCommand git @('-C', $chromiumBuild, 'apply', '--ignore-space-change', '--reverse', $sdkPatch) }
                else {
                    # Older local UWP builds directly modified Chromium's SDK and toolchain.
                    # Reverse that known patch before migrating to the managed toolchain.
                    $legacyCheck = Invoke-GitProbe @('-C', $chromiumBuild, 'apply', '--ignore-space-change', '--reverse', '--check', $legacySdkPatch)
                    if ($legacyCheck.ExitCode -eq 0) {
                        Invoke-BuildCommand git @('-C', $chromiumBuild, 'apply', '--ignore-space-change', '--reverse', $legacySdkPatch)
                    }
                    $patchCheck = Invoke-GitProbe @('-C', $chromiumBuild, 'apply', '--ignore-space-change', '--check', $sdkPatch)
                    if ($patchCheck.ExitCode -ne 0) { throw "The managed ANGLE SDK patch conflicts with local changes: $($patchCheck.Output)" }
                }
            }
            if (-not (Test-Path -LiteralPath (Join-Path $angle '.gclient'))) { Invoke-BuildCommand (Join-Path $depot 'vpython3.bat') @('scripts/bootstrap.py') }
            Invoke-BuildCommand (Join-Path $depot 'vpython3.bat') @((Join-Path $config.Root 'deps\reflourished-darwin\runtime\win\trim-angle-deps.py'), 'DEPS',
                'third_party/catapult', 'third_party/dawn', 'third_party/llvm/src', 'third_party/SwiftShader', 'third_party/VK-GL-CTS/src')
            # First-use gsutil extraction can exceed gclient's 30-second shared-lock
            # timeout when several GCS dependencies request it at the same time.
            Invoke-BuildCommand (Join-Path $depot 'vpython3.bat') @((Join-Path $depot 'gsutil.py'), 'version')
            if ($SkipSync) {
                foreach ($relative in @('buildtools\win\gn.exe', 'third_party\llvm-build\Release+Asserts\bin\clang-cl.exe', 'third_party\cpython3\host\bin\python3.exe')) {
                    if (-not (Test-Path -LiteralPath (Join-Path $angle $relative))) { throw '-SkipSync requires a completed dependency sync. Run again without it.' }
                }
            } else {
                Invoke-BuildCommand (Join-Path $depot 'gclient.bat') @('sync', '--no-history', '-j', [string](Get-BuildParallelism))
            }
            Invoke-BuildCommand git @('-C', $chromiumBuild, 'apply', '--ignore-space-change', $sdkPatch)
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
assert(store_data.vc_bin_dir != "", "Store compiler environment is unavailable")
msvc_toolchain("uwp_x64") {
  environment = "environment.store_x64"
  cl = "\"" + rebase_path("//third_party/llvm-build/Release+Asserts/bin/clang-cl.exe", root_build_dir) + "\""
  sys_include_flags = store_data.include_flags_imsvc
  sys_lib_flags = "-libpath:" + rebase_path("$clang_base_path/lib/clang/$clang_version/lib/windows", root_build_dir) + " __LIB_FLAGS__"
  toolchain_args = {
    current_os = "winuwp"
    current_cpu = "x64"
    is_clang = true
    use_lld = true
  }
}
'@
            [IO.File]::WriteAllText((Join-Path $custom 'BUILD.gn'), $toolchain.Replace('__LIB_FLAGS__', $sysLibFlags))
            # Register the reviewed local toolchain's setup script in a separate
            # dotfile. Keep ANGLE's original .gn and Chromium build files intact.
            $dotfile = [IO.File]::ReadAllText((Join-Path $angle '.gn')) + "`nexec_script_allowlist += [ `"//pvz2_uwp/BUILD.gn`" ]`n"
            [IO.File]::WriteAllText((Join-Path $angle '.gn.pvz2-uwp'), $dotfile)
            $gnArgs = @'
target_os="winuwp"
target_cpu="x64"
custom_toolchain="//pvz2_uwp:uwp_x64"
is_clang=true
use_lld=true
is_debug=false
treat_warnings_as_errors=false
is_component_build=false
use_custom_libcxx=false
angle_build_all=false
angle_enable_d3d11=true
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
            Invoke-BuildCommand (Join-Path $depot 'gn.bat') @('gen', 'out/uwp-x64', "--root=$angle", "--dotfile=$(Join-Path $angle '.gn.pvz2-uwp')", '--fail-on-unused-args')
            Invoke-BuildCommand (Join-Path $depot 'autoninja.bat') @('-C', 'out/uwp-x64', '-j', [string](Get-BuildParallelism), 'libEGL', 'libGLESv2')
            $compiler = Join-Path $sdk 'Redist\D3D\x64\d3dcompiler_47.dll'
            if (-not (Test-Path -LiteralPath $compiler)) { $compiler = Join-Path $sdk "Redist\$($lock.windowsSdk)\D3D\x64\d3dcompiler_47.dll" }
            Copy-Item -LiteralPath $compiler -Destination $output -Force
            Copy-Item -LiteralPath (Join-Path $angle 'LICENSE') -Destination (Join-Path $output 'ANGLE-LICENSE.txt') -Force
            [ordered]@{
                AngleCommit = $lock.angleCommit; DepotToolsCommit = $lock.depotToolsCommit; Sdk = $lock.windowsSdk
                ScriptSha256 = (Get-FileHash -LiteralPath $PSCommandPath).Hash
                PatchSha256 = (Get-FileHash -LiteralPath $sdkPatch).Hash
                EglSha256 = (Get-FileHash -LiteralPath (Join-Path $output 'libEGL.dll')).Hash
                GlesSha256 = (Get-FileHash -LiteralPath (Join-Path $output 'libGLESv2.dll')).Hash
            } | ConvertTo-Json | Set-Content -LiteralPath $receipt -Encoding UTF8
        } finally { Pop-Location }
    } finally {
        foreach ($name in $oldEnvironment.Keys) { [Environment]::SetEnvironmentVariable($name, $oldEnvironment[$name], 'Process') }
    }
    Write-Host "UWP ANGLE ready: $output"
    } finally { $angleLock.Dispose() }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "UWP ANGLE build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished uwp angle build $pvz2BuildStatus."
    }
}
