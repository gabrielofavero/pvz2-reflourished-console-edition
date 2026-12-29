# Builds the UWP binaries, manifest, artwork and APPX. Xbox signing reuses the
# certificate provisioned by setup-signing.ps1; Windows uses its development identity.
#
# No MSBuild and no UWP workload: cl/link drive the build, MakeAppx packs it. That
# keeps the gate reproducible on a machine with only the Windows SDK and the C++
# build tools.
#
# SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [string]$Version = "0.2.1.0",
    [string]$Publisher,
    [string]$OutDir = "",
    # The build-time translation of the guest (tools/snxtl's output). Staged as
    # pvz2_native.dll so the app can prove the loader accepts it inside the package.
    [string]$AotDll = "",
    # A translated guest of arithmetic only, staged as snx_probe.dll: loaded and then run.
    [string]$AotExecDll = "",
    # The guest's memory image for that probe (tools/elf-image.py's output), staged as
    # snx_probe.img. Without it the probe's memory cases are skipped.
    [string]$GuestImage = "",
    # The real guest's memory image (scripts\build-guest.ps1's output), staged as
    # pvz2_guest.img beside the translated image -AotDll puts in the package.
    [string]$RealGuestImage = "",
    # Optional source directory from Darwin's fetch-zlib.sh, e.g. zdeps\zlib-1.3.1.
    [string]$ZlibSource = "",
    # Optional x64 UWP ANGLE build for the EGL/CoreWindow presentation probe.
    [string]$AngleDir = "",
    # Optional player-supplied expansion file for a private development package.
    [string]$Obb = "",
    # Optional cached Reflourished 1.5.0 startup archive for an offline boot.
    [string]$StartupCdnArchive = "",
    [switch]$NoSign,
    [switch]$Timestamp,
    # Optional APPX output folder. Staging and signing files still use OutDir.
    [string]$PackageDir = "",
    # Use the existing Windows development identity to preserve the PC save profile.
    [switch]$PcUwp,
    [switch]$Jit
)

$ErrorActionPreference = "Stop"

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    if ($Jit -and (-not $AotDll -or -not $RealGuestImage)) {
        throw 'UWP JIT requires both the AOT DLL and the guest image.'
    }
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $buildLock = Get-BuildLock
    . (Join-Path $PSScriptRoot 'xbox-package-identity.ps1')
    $root = Resolve-Path (Join-Path $PSScriptRoot "..")
    $app = Join-Path $root "xbox\host"
    if (-not $OutDir) { $OutDir = Join-Path $root "out" }
    $OutDir = [System.IO.Path]::GetFullPath($OutDir)
    if (-not $PackageDir) { $PackageDir = $OutDir }
    $stage = Join-Path $OutDir "stage"
    $obj = Join-Path $OutDir "obj"
    if ($PcUwp) {
        $Publisher = 'CN=PvZ2ReflourishedDevPC, OID.2.25.311729368913984317654407730594956997722=1'
        $NoSign = $true
    } elseif (-not $NoSign -or -not $Publisher) {
        $cert = Get-XboxSigningCertificate
        if (-not $cert) {
            throw 'Run scripts\setup-signing.ps1 to provision the Xbox signing certificate. For an unsigned build, supply -NoSign -Publisher with the existing publisher subject.'
        }
        if ($Publisher -and $Publisher -cne $cert.Subject) { throw 'Publisher differs from the Xbox signing certificate.' }
        $Publisher = $cert.Subject
    }

    Write-Host "== locating toolchain =="
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found; install the Visual Studio C++ build tools." }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw "No Visual Studio install with the x64 C++ tools." }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvarsall.bat"
    if (-not (Test-Path $vcvars)) { throw "vcvarsall.bat missing under $vs" }
    # The Store/UWP CRT, the configuration the known-good Xbox probe uses: a UWP app
    # links the CRT dynamically (/MD) against Microsoft.VCLibs, never statically.

    $sdkBin = Get-ChildItem (Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\bin") -Directory |
        Where-Object { $_.Name -match '^10\.0\.\d+\.0$' } |
        Where-Object Name -eq $buildLock.windowsSdk |
        Where-Object { Test-Path (Join-Path $_.FullName "x64\makeappx.exe") } |
        Select-Object -First 1
    if (-not $sdkBin) { throw "No Windows 10 SDK with makeappx.exe." }
    $makeappx = Join-Path $sdkBin.FullName "x64\makeappx.exe"
    $signtool = Join-Path $sdkBin.FullName "x64\signtool.exe"
    Write-Host "   VS     : $vs"
    Write-Host "   SDK bin: $($sdkBin.FullName)"

    Write-Host "== staging =="
    foreach ($d in @($stage, $obj)) {
        if (Test-Path $d) { Remove-Item $d -Recurse -Force }
        New-Item -ItemType Directory -Path $d | Out-Null
    }
    New-Item -ItemType Directory -Path (Join-Path $stage "Assets") | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'assets\cursor\mouse.png') -Destination (Join-Path $stage 'Assets\MouseCursor.png')
    Copy-Item -LiteralPath (Join-Path $root 'assets\cursor\corner.png') -Destination (Join-Path $stage 'Assets\SelectionCorner.png')
    Copy-Item -LiteralPath (Join-Path $root 'assets\cursor\arrow.png') -Destination (Join-Path $stage 'Assets\LawnArrow.png')
    Copy-Item -LiteralPath (Join-Path $root 'assets\cursor\corner-p2.png') -Destination (Join-Path $stage 'Assets\SelectionCornerP2.png')
    Copy-Item -LiteralPath (Join-Path $root 'assets\cursor\arrow-p2.png') -Destination (Join-Path $stage 'Assets\LawnArrowP2.png')
    $buttons = New-Item -ItemType Directory -Path (Join-Path $stage 'Assets\Buttons')
    foreach ($button in @('00 A', '01 B', '02 X', '03 Y', '06 D-pad Left', '07 D-pad Right', '13 Left Stick Down Arrow Above', '18 Right Stick Down Arrow Above', '19 Left Stick Press', '20 Right Stick Press', '21 LT', '22 RT', '23 LB', '24 RB', '25 View', '26 Menu')) {
        Copy-Item -LiteralPath (Join-Path $root "assets\buttons\$button.png") -Destination $buttons.FullName
    }

    $exeName = "PvZ2Reflourished.exe"

    # Size the supplied artwork for the shell.
    Write-Host "   generating cover tiles"
    Add-Type -AssemblyName System.Drawing
    function Save-OverlayLabel([string]$name, [string]$label) {
        $font = [System.Drawing.Font]::new('Segoe UI', 64, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
        $scratch = [System.Drawing.Bitmap]::new(1, 1)
        try {
            $measure = [System.Drawing.Graphics]::FromImage($scratch)
            try { $size = $measure.MeasureString($label, $font) }
            finally { $measure.Dispose() }
            $tile = [System.Drawing.Bitmap]::new([int][Math]::Ceiling($size.Width), [int][Math]::Ceiling($size.Height))
            try {
                $graphics = [System.Drawing.Graphics]::FromImage($tile)
                try {
                    $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
                    $graphics.DrawString($label, $font, [System.Drawing.Brushes]::White, [single]0, [single]0)
                } finally { $graphics.Dispose() }
                $tile.Save((Join-Path $stage "Assets\$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
            } finally { $tile.Dispose() }
        } finally {
            $scratch.Dispose()
            $font.Dispose()
        }
    }

    & (Join-Path $PSScriptRoot 'build-controller-legends.ps1') -AssetsDir (Join-Path $stage 'Assets')
    Save-OverlayLabel 'AnnouncementsLoading' 'Loading announcements'
    Save-OverlayLabel 'AnnouncementsUnavailable' 'Announcements unavailable'
    Save-OverlayLabel 'AlmanacScrollDetails' 'Scroll details'
    New-Item -ItemType Directory -Path (Join-Path $stage 'Assets\Keys') | Out-Null
    foreach ($key in @('1', '2', '3', '4', 'Q', 'W', 'E', 'R', '5', 'T', 'S', 'Tab', 'F', 'Z', 'X', 'C')) {
        Save-OverlayLabel "Keys\$key" $key
    }

    function Save-ShellImage([System.Drawing.Image]$image, [string]$name, [int]$width, [int]$height = $width, [switch]$Fit) {
        $tile = [System.Drawing.Bitmap]::new($width, $height)
        try {
            $graphics = [System.Drawing.Graphics]::FromImage($tile)
            try {
                $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                if ($Fit) {
                    $scale = [Math]::Min($width / $image.Width, $height / $image.Height)
                    $drawWidth = $image.Width * $scale
                    $drawHeight = $image.Height * $scale
                    $graphics.DrawImage($image, ($width - $drawWidth) / 2, ($height - $drawHeight) / 2,
                                        $drawWidth, $drawHeight)
                } else {
                    $cropHeight = [single]($image.Width * $height / $width)
                    $cropTop = [single](($image.Height - $cropHeight) / 2)
                    $bounds = [System.Drawing.Rectangle]::new(0, 0, $width, $height)
                    $graphics.DrawImage($image, $bounds, [single]0, $cropTop, [single]$image.Width,
                                       $cropHeight, [System.Drawing.GraphicsUnit]::Pixel)
                }
            } finally { $graphics.Dispose() }
            $tile.Save((Join-Path $stage "Assets\$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
        } finally { $tile.Dispose() }
    }

    # UWP centers the launch logo while the host loads its full-screen StartupArtwork.
    $logo = [System.Drawing.Image]::FromFile((Join-Path $root 'assets\logo.png'))
    try {
        Save-ShellImage $logo 'SplashScreen' 620 300 -Fit
        Save-ShellImage $logo 'SplashScreen.scale-200' 1240 600 -Fit
    } finally {
        $logo.Dispose()
    }

    $cover = [System.Drawing.Image]::FromFile((Join-Path $app "Assets\reflourished-tile-ensemble.png"))
    try {
        Save-ShellImage $cover "StoreLogo" 50
        Save-ShellImage $cover "Square44x44Logo" 44
        Save-ShellImage $cover "Square44x44Logo.scale-200" 88
        Save-ShellImage $cover "Square150x150Logo" 150
        Save-ShellImage $cover "Square150x150Logo.scale-200" 300
        Save-ShellImage $cover "Square310x310Logo" 310
        Save-ShellImage $cover "Square310x310Logo.scale-200" 620
    } finally {
        $cover.Dispose()
    }

    $wideCover = [System.Drawing.Image]::FromFile((Join-Path $app "Assets\reflourished-tile-wide.png"))
    try {
        Save-ShellImage $wideCover "Wide310x150Logo" 310 150
        Save-ShellImage $wideCover "Wide310x150Logo.scale-200" 620 300
    } finally {
        $wideCover.Dispose()
    }

    if ($Obb) {
        $sourceObb = Get-Item -LiteralPath $Obb
        if ($sourceObb.PSIsContainer -or $sourceObb.Length -eq 0) { throw "provide a nonempty OBB file" }
    }

    # Manifest with this build's identity.
    $manifest = Get-Content (Join-Path $app "Package.appxmanifest") -Raw
    $manifest = $manifest.Replace("__PUBLISHER__", $Publisher).
                          Replace("__VERSION__", $Version).
                          Replace("__EXE__", $exeName)
    if ($Jit) {
        $manifest = $manifest.Replace('<!-- JIT capability -->', '<Capability Name="codeGeneration" />')
    }
    if ($PcUwp) {
        $manifest = $manifest.Replace('Name="PvZ2Reflourished"', 'Name="PvZ2Reflourished.DevPC"').
                              Replace('Name="Windows.Xbox"', 'Name="Windows.Desktop"').
                              Replace('Plants vs. Zombies 2: Reflourished for Xbox Developer Mode', 'Plants vs. Zombies 2: Reflourished for Windows')
    } else {
        Assert-XboxPackageIdentity ([xml]$manifest) 'generated Xbox manifest'
    }
    Set-Content -Path (Join-Path $stage "AppxManifest.xml") -Value $manifest -Encoding UTF8

    Write-Host "== compiling =="
    # The working copy may live under a non-ASCII path ("Área de Trabalho"), and a
    # .cmd file is read with the console code page. Pass the source path in the
    # environment and start the batch in its output directory.
    $rel = '%PVZ2_XBOX_REPO%\xbox\host'
    $jitSource = ''
    $jitObject = ''
    $jitFlags = ''
    $jitTest = ''
    if ($Jit) {
        $guestDir = Split-Path -Parent (Resolve-Path -LiteralPath $AotDll).Path
        if ((Resolve-Path -LiteralPath $RealGuestImage).Path -ne (Join-Path $guestDir 'pvz2_guest.img') -or
            (Split-Path -Leaf $AotDll) -ne 'pvz2_native.dll') {
            throw 'UWP JIT requires a verified pair of guest files from the same build.'
        }
        & python (Join-Path $root 'tools\xbox_jit.py') $guestDir (Join-Path $obj 'jit_ranges.h')
        if ($LASTEXITCODE) { throw 'Could not verify the JIT executable ranges.' }
        $jitFlags = '/DPVZ2_GUEST_JIT /Iobj'
        $jitSource = '"' + $rel + '\guest_jit.cpp"'
        $jitObject = 'obj\guest_jit.obj'
        # Run the silent desktop fixture before switching the toolchain to UWP.
        $jitTest = @"
setlocal
call "$vcvars" x64 >nul
if errorlevel 1 exit /b 1
pushd obj
cl /nologo /std:c++17 /O2 /W4 /EHsc /MD /D_CRT_SECURE_NO_WARNINGS /I. "%PVZ2_XBOX_REPO%\tools\test-xbox-jit.cpp" $jitSource /Fejit-test.exe WindowsApp.lib
if errorlevel 1 exit /b 1
jit-test.exe "%PVZ2_JIT_IMAGE%"
if errorlevel 1 exit /b 1
popd
endlocal
"@
    }
    $zlibFlags = ""
    $zlibObject = ""
    $zlibCompile = ""
    $zstdDir = Join-Path $root 'deps\reflourished-darwin\runtime\tools\vendor\zstd'
    $zstdDecoder = Join-Path $zstdDir 'zstddeclib.c'
    $haveZstd = Test-Path -LiteralPath $zstdDecoder -PathType Leaf
    if ($ZlibSource) {
        $zlibDir = New-Item -ItemType Directory -Path (Join-Path $obj "zlib")
        $zlibSources = @("adler32", "crc32", "deflate", "trees", "inflate", "inffast", "inftrees", "zutil",
            "gzlib", "gzread", "gzwrite", "gzclose")
        $zlibHeaders = @("crc32.h", "deflate.h", "trees.h", "inflate.h", "inffast.h", "inffixed.h", "inftrees.h",
            "zutil.h", "zlib.h", "zconf.h", "gzguts.h")
        foreach ($file in ($zlibHeaders + ($zlibSources | ForEach-Object { "$_.c" }))) {
            Copy-Item -LiteralPath (Join-Path $ZlibSource $file) -Destination $zlibDir.FullName
        }
        $zlibFlags = "/DPVZ2_GUEST_ZLIB /Iobj\zlib"
        if ($haveZstd) {
            Copy-Item -LiteralPath $zstdDecoder -Destination $zlibDir.FullName
            Copy-Item -LiteralPath (Join-Path $zstdDir 'LICENSE') -Destination (Join-Path $stage 'Zstandard-LICENSE.txt')
            $zlibSources += 'zstddeclib'
            $zlibFlags += ' /DPVZ2_GUEST_ZSTD'
        }
        $zlibObject = ($zlibSources | ForEach-Object { "obj\$_.obj" }) -join " "
        $zlibInputs = ($zlibSources | ForEach-Object { "obj\zlib\$_.c" }) -join " "
        $zlibCompile = "cl /nologo /c /MD /O2 /W3 /DWINAPI_FAMILY=WINAPI_FAMILY_APP /Foobj\ $zlibInputs`r`nif errorlevel 1 exit /b 1"
    }

    $splashBuildPath = $null
    if ($Obb -and $haveZstd) {
        $splashZstd = ""
        if (-not $ZlibSource) {
            Copy-Item -LiteralPath $zstdDecoder -Destination $obj
            $splashZstd = "cl /nologo /c /MD /O2 /Foobj\zstddeclib.obj obj\zstddeclib.c`r`nif errorlevel 1 exit /b 1"
        }
        # The extractor runs on Windows at build time and uses the desktop CRT.
        $splashBuild = @"
@echo off
setlocal
call "$vcvars" x64 10.0.26100.0 >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if errorlevel 1 exit /b 1
$splashZstd
cl /nologo /std:c++17 /EHsc /MD /O2 /W3 /Foobj\extract-splash.obj /Feobj\extract-splash.exe "%PVZ2_XBOX_REPO%\tools\extract-splash.cpp" obj\zstddeclib.obj
exit /b %errorlevel%
"@
        $splashBuildPath = Join-Path $OutDir 'build-splash.cmd'
        Set-Content -LiteralPath $splashBuildPath -Value $splashBuild -Encoding ASCII
    }

    $cmd = @"
@echo off
setlocal
cd /d "%~dp0"
if errorlevel 1 exit /b 1
$jitTest
call "$vcvars" x64 store 10.0.26100.0 >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if errorlevel 1 exit /b 1
$zlibCompile
cl /nologo /c /std:c++17 /EHsc /MD /O2 /W3 /permissive- /DWINAPI_FAMILY=WINAPI_FAMILY_APP /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DPVZ2_GUEST_AUDIO $jitFlags $zlibFlags /Foobj\ /Fdobj\xbox-host.pdb "$rel\main.cpp" "$rel\platform.cpp" "$rel\render.cpp" "$rel\angle.cpp" "$rel\net.cpp" "$rel\guest.cpp" $jitSource "$rel\guest_audio.cpp" "$rel\fulltrust_stub.cpp"
if errorlevel 1 exit /b 1
link /nologo /OUT:stage\$exeName /SUBSYSTEM:WINDOWS /APPCONTAINER /ENTRY:wWinMainCRTStartup /PDB:obj\xbox-host-link.pdb /IMPLIB:obj\xbox-host.lib obj\main.obj obj\platform.obj obj\render.obj obj\angle.obj obj\net.obj obj\guest.obj $jitObject obj\guest_audio.obj obj\fulltrust_stub.obj $zlibObject WindowsApp.lib d3d11.lib ws2_32.lib windowscodecs.lib xaudio2.lib
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++17 /EHsc /MD /O2 /W3 /permissive- /DWINAPI_FAMILY=WINAPI_FAMILY_APP /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /Foobj\probe\ /Fdobj\probe.pdb "$rel\probe\package_probe.cpp"
if errorlevel 1 exit /b 1
link /nologo /DLL /OUT:stage\xbox_probe.dll /IMPLIB:obj\probe\xbox_probe.lib /PDB:obj\probe\xbox_probe.pdb obj\probe\package_probe.obj WindowsApp.lib
if errorlevel 1 exit /b 1
rem The guest image. A stand-in today; the build-time translation replaces it.
cl /nologo /c /std:c++17 /EHsc /MD /O2 /W3 /permissive- /DWINAPI_FAMILY=WINAPI_FAMILY_APP /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /Foobj\guest\ /Fdobj\guest.pdb "%PVZ2_XBOX_REPO%\xbox\guest\guest_stub.cpp"
if errorlevel 1 exit /b 1
link /nologo /DLL /OUT:stage\pvz2_guest.dll /IMPLIB:obj\guest\pvz2_guest.lib /PDB:obj\guest\pvz2_guest.pdb obj\guest\guest_stub.obj WindowsApp.lib
if errorlevel 1 exit /b 1
exit /b 0
"@
    $cmdPath = Join-Path $OutDir "build.cmd"
    New-Item -ItemType Directory -Path (Join-Path $obj "probe") -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $obj "guest") -Force | Out-Null
    Set-Content -Path $cmdPath -Value $cmd -Encoding ASCII
    $previousSource = $env:PVZ2_XBOX_REPO
    $previousImage = $env:PVZ2_JIT_IMAGE
    try {
        $env:PVZ2_XBOX_REPO = $root.Path
        $env:PVZ2_JIT_IMAGE = $RealGuestImage
        & cmd.exe /c "`"$cmdPath`""
        if ($LASTEXITCODE -ne 0) { throw "compile/link failed (exit $LASTEXITCODE); see $cmdPath" }
        if ($splashBuildPath) {
            & cmd.exe /c "`"$splashBuildPath`""
            if ($LASTEXITCODE -ne 0) { throw "splash extractor build failed (exit $LASTEXITCODE); see $splashBuildPath" }
        }
    } finally {
        $env:PVZ2_XBOX_REPO = $previousSource
        $env:PVZ2_JIT_IMAGE = $previousImage
    }

    $splashPath = Join-Path $root 'assets\splashscreen.png'
    if ($Obb -and $haveZstd) {
        $extractedSplash = Join-Path $obj 'game-splash.bmp'
        & (Join-Path $obj 'extract-splash.exe') $sourceObb.FullName $extractedSplash
        if ($LASTEXITCODE -eq 0) {
            $splashPath = $extractedSplash
            Write-Host '   splash: using the game title artwork'
        } else {
            Write-Warning 'Could not extract the title artwork from this OBB. Using the bundled splash artwork.'
        }
    } elseif ($Obb) {
        Write-Warning 'The vendored Zstandard source is unavailable. Using the bundled splash artwork.'
    }
    $splash = [System.Drawing.Image]::FromFile($splashPath)
    try {
        Save-ShellImage $splash 'StartupArtwork' 1920 1080
        Save-ShellImage $splash 'StartupArtwork.scale-200' 3840 2160
    } finally {
        $splash.Dispose()
    }

    # The translated image, when one was given. It is not built here: it comes from the
    # translator, which needs a different compiler and a different repository.
    if ($AotDll) {
        if (-not (Test-Path $AotDll)) { throw "no translated image at $AotDll" }
        $sizeMB = [math]::Round((Get-Item $AotDll).Length / 1MB, 1)
        Copy-Item $AotDll (Join-Path $stage "pvz2_native.dll") -Force
        Write-Host "   aot   : pvz2_native.dll ($sizeMB MB)"
    }
    if ($AotExecDll) {
        if (-not (Test-Path $AotExecDll)) { throw "no probe image at $AotExecDll" }
        $sizeKB = [math]::Round((Get-Item $AotExecDll).Length / 1KB, 0)
        Copy-Item $AotExecDll (Join-Path $stage "snx_probe.dll") -Force
        Write-Host "   exec  : snx_probe.dll ($sizeKB KB)"

        # The probe's memory image lives beside its DLL: same build, same layout.
        if (-not $GuestImage) {
            $sibling = Join-Path (Split-Path -Parent $AotExecDll) "snx_probe.img"
            if (Test-Path $sibling) { $GuestImage = $sibling }
        }
    }
    if ($AotExecDll -and -not $GuestImage) {
        Write-Warning "no -GuestImage: the probe's memory cases will be skipped on the console"
    }
    if ($GuestImage) {
        if (-not (Test-Path $GuestImage)) { throw "no guest image at $GuestImage" }
        $sizeKB = [math]::Round((Get-Item $GuestImage).Length / 1KB, 0)
        Copy-Item $GuestImage (Join-Path $stage "snx_probe.img") -Force
        Write-Host "   gm    : snx_probe.img ($sizeKB KB)"
    }
    if ($RealGuestImage) {
        if (-not (Test-Path $RealGuestImage)) { throw "no real guest image at $RealGuestImage" }
        $sizeMB = [math]::Round((Get-Item $RealGuestImage).Length / 1MB, 1)
        Copy-Item $RealGuestImage (Join-Path $stage "pvz2_guest.img") -Force
        Write-Host "   rgi   : pvz2_guest.img ($sizeMB MB)"
    }

    # The probe's object files must not reach the exe's link line.
    if ($AngleDir) {
        foreach ($file in @("libEGL.dll", "libGLESv2.dll")) {
            Copy-Item -LiteralPath (Join-Path $AngleDir $file) -Destination $stage
        }
        $compiler = Join-Path $AngleDir "d3dcompiler_47.dll"
        if (Test-Path -LiteralPath $compiler) { Copy-Item -LiteralPath $compiler -Destination $stage }
        $angleLicense = Join-Path $AngleDir 'ANGLE-LICENSE.txt'
        if (Test-Path -LiteralPath $angleLicense) { Copy-Item -LiteralPath $angleLicense -Destination $stage }
    }
    if ($Obb) {
        $obbDir = Join-Path $stage "Android\obb\com.ea.game.pvz2_rfl"
        New-Item -ItemType Directory -Path $obbDir -Force | Out-Null
        Copy-Item -LiteralPath $sourceObb.FullName -Destination (Join-Path $obbDir "main.675.com.ea.game.pvz2_rfl.obb")
    }
    if ($StartupCdnArchive) {
        $archive = Get-Item -LiteralPath $StartupCdnArchive
        if ($archive.PSIsContainer -or $archive.Length -eq 0 -or $archive.Length -gt 16MB) {
            throw "provide a nonempty 1.5.0.main.tar no larger than 16 MB"
        }
        $cdnDir = Join-Path $stage 'No_Backup'
        New-Item -ItemType Directory -Path $cdnDir -Force | Out-Null
        Copy-Item -LiteralPath $archive.FullName -Destination (Join-Path $cdnDir '1.5.0.main.tar')
    }

    Write-Host "== packaging =="
    New-Item -ItemType Directory -Path $PackageDir -Force | Out-Null
    $packageName = if ($PcUwp) { 'PvZ2Reflourished.appx' } else { "PvZ2Reflourished_${Version}_x64.appx" }
    $msix = Join-Path $PackageDir $packageName
    $packArgs = @('pack', '/d', $stage, '/p', $msix, '/o', '/h', 'SHA256')
    if ($PcUwp) { $packArgs += '/nc' }
    & $makeappx @packArgs | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "makeappx failed" }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $payload = [IO.Compression.ZipFile]::OpenRead($msix)
    try {
        foreach ($path in @('Assets/SelectionCornerP2.png', 'Assets/LawnArrowP2.png')) {
            $entry = $payload.GetEntry($path)
            if (-not $entry -or -not $entry.Length) { throw "APPX is missing co-op cursor artwork: $path" }
        }
    } finally { $payload.Dispose() }

    if (-not $NoSign) {
        Write-Host "== signing =="
        $cer = Join-Path $OutDir "PvZ2Reflourished.cer"
        Export-Certificate -Cert $cert -FilePath $cer -Force | Out-Null
        # Use the certificate store directly; never export a private key with a fixed password.
        $signArgs = @("sign", "/fd", "SHA256", "/sha1", $cert.Thumbprint, "/s", "My")
        if ($Timestamp) { $signArgs += @("/tr", "http://timestamp.digicert.com", "/td", "SHA256") }
        $signArgs += $msix
        & $signtool @signArgs | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "signtool failed" }
        # Confirm the selected certificate was embedded. Generic Authenticode trust
        # requires a root CA on the build PC, which Xbox development signing does not.
        # Xbox deployment performs package integrity and development trust validation;
        # do not install a development leaf certificate as a Windows root CA here.
        $signature = Get-AuthenticodeSignature -LiteralPath $msix
        if (-not $signature.SignerCertificate -or $signature.SignerCertificate.Thumbprint -ne $cert.Thumbprint) {
            throw 'APPX does not contain the selected signing certificate'
        }
        Write-Host "   signed with $($cert.Thumbprint); Xbox verifies package integrity during installation"
        Write-Host "   certificate for the console: $cer"
    }

    Write-Host ""
    Write-Host "package : $msix"
    if (-not $PcUwp) {
        Write-Host "deploy  : scripts\xbox-run.ps1 -Deploy -Package `"$msix`" -ExpectedVersion $Version"
    }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "UWP package build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished uwp package build $pvz2BuildStatus."
    }
}
