# PvZ2: Reflourished on Xbox

An in-development port of *Plants vs. Zombies 2: Reflourished* 1.5.0 for Xbox Developer Mode. It uses [Reflourished-Darwin](https://github.com/oenderg/Reflourished-Darwin) and ScarletNX to translate the Android ARM64 libraries to x64 ahead of time for the Xbox UWP app.

**The Xbox port reaches the native main menu.** A fresh profile shows the game's Welcome dialog.

## Current status

- **Xbox:** the UWP host, packaged translated code, guest memory, host-call dispatch, and a baked-hook self-test have passed on console. [Console bring-up](docs/PHASE0.md) · [AOT testing](docs/PHASE1.md)
- **Startup on Windows and Xbox (0.10.0.0):** Nimble and the game return JNI 1.6 and 1.4, respectively. The game registers four natives, and 398 baked hook slots resolve to translated replacements before a mod constructor reaches `pthread_create`. [Handoff and measured results](docs/HANDOFF.md)
- **Startup on Windows and Xbox (0.11.0.0):** all 1,087 constructors complete with a guest worker and zero AOT dispatch misses. The BASE mod installs 452 of the 453 baked hooks. [Handoff and measured results](docs/HANDOFF.md)
- **First launch on Windows and Xbox (0.13.0.0):** the translated game completes `Native_GameAppInitialize` and `Native_applicationWillFinishLaunching` with 21 additional registered natives and zero AOT dispatch misses. Xbox presents the startup diagnostics at 1920×1080. [Handoff](docs/HANDOFF.md)
- In **Xbox build 0.16.3.0**, ANGLE presents a 1920×1080 diagnostic frame and the translated guest reads 12,976,128 bytes from the packaged OBB. A guest worker faults during surface creation before the first game frame. [Handoff](docs/HANDOFF.md)
- **First guest frames (0.16.7.0).** Xbox presented at least 90 guest frames and read 75,618,304 bytes from the expansion file before its report connection stopped responding. The Windows probe completed 900 draw callbacks. Frame captures from that build showed a black screen after the initial splash. [Handoff](docs/HANDOFF.md)
- **Main menu on Xbox (0.16.11.0).** The console reported the native main-menu state and sustained guest presentation after applying the cached startup archive. The 1080p Windows probe showed the Welcome dialog and completed 2,400 guest draw callbacks. [Handoff](docs/HANDOFF.md)

## Xbox startup

The Xbox shell and the game host use the same widescreen Reflourished title artwork. The host shows it full-screen as soon as the game surface is ready and keeps it visible while the translated game loads. The package build extracts the title artwork from the supplied `-Obb` when it recognizes the atlas. Builds without compatible game artwork use `assets/splashscreen.png`. The game uses the active Xbox display resolution at launch, with the window size as a fallback.

If Xbox starts the game in App Mode, the launch prompt lets you continue or exit. To switch modes, highlight PvZ2 Reflourished in Dev Home, open **View details**, set **App type** to **Game**, and relaunch.

## Controller controls

- **Menus:** Use the D-pad or left stick to snap between controls on the title screen and world map. Move the cursor with the right stick. Press **A** to tap or hold **A** while moving to drag. Press **B** to go back.
- **Player name:** Press **A** on the Welcome dialog's name field to open the Xbox on-screen keyboard. Use **Done** on the keyboard to confirm the name.
- **First tutorial:** Use left or right on the D-pad or left stick to choose **Skip Over** or **Play Through**, then press **A**. After the countdown, move along the grass and press **A** to drag the highlighted Peashooter to the focused tile. Move the selector into the sun’s column to collect it. Press **R3** for free cursor control.
- **Lawn:** Move the tile selector with the left stick or D-pad, select seeds with **LB**, **RB**, or the right stick, and plant with **A**. Move the selector over sun and coins to collect them. Use **X** for the shovel, **Y** for Plant Food, **LT** for fast-forward, and **RT** for targeting. Press **View** to cycle powers, **L3** to start a Last Stand, **Menu** to pause, and **R3** to switch to the free cursor.
- **Seed chooser:** The D-pad and left stick move through the visible cards and scroll at the top and bottom. Use **A** to select or return a seed, **LB** to jump to the seed bank, **RB** to open upgrades, **X** to reuse the previous loadout, **LT** for the Zen Garden, **RT** to preview the lawn, and **Y** to start. Press **A** on highlighted **Continue** buttons in level dialogs, or **R3** for the cursor.
- **World map:** **LB** opens the Almanac, **RB** opens the Zen Garden, **X** opens the Travel Log, and **Y** opens the shop. **LT** and **RT** open Vasebreaker and the event when available.
- **Controller settings:** Press **Menu** on the main menu or hold **View** and press **Menu**. Choose a controller and adjust stick speed, deadzone, button bindings, and rumble.

## Remaining work

1. **Verify a full level on console.** Exercise the controller modes, text entry, XAudio2 playback, save persistence, and suspend/resume. Implement the remaining network services.
2. **Prepare a release.** Validate clean builds and sideloading, document how players supply their game files, and automate the build and packaging checks.

See the [implementation plan](docs/IMPLEMENTATION-PLAN.md) for the proposed architecture and release criteria.

## Build the diagnostic APPX

Choose one of the builds below. Run the commands from the repository root on Windows with the Visual Studio x64 C++ Build Tools and Windows SDK 10.0.26100.0 installed. When updating an installed build, use a higher package version and adjust the deployment filename.

### UWP host only

```powershell
.\scripts\build-xbox-package.ps1 -Version 0.10.0.0
```

The script produces an x64 `.appx` and a development certificate in `out\`. Use this build for the host's package-loading, rendering, memory, and controller probes.

### UWP host with the game startup check

Install Python and make it available as `python`. Have your own Reflourished 1.5.0 APK ready. Extract `lib/arm64-v8a` from the APK and place a copy of the [1.5.0 layout file](xbox/aot/layout-1.5.0.txt) beside the four libraries named in the layout. Keep their listed base addresses.

If the upstream runtime is missing, check out its pinned tag in `deps/reflourished-darwin`.

```powershell
git clone --depth 1 --branch v1.5.7 https://github.com/oenderg/Reflourished-Darwin.git deps/reflourished-darwin
```

Adjust the example paths for your machine. The guest build includes recorded startup entries when the original libraries match their expected SHA-256 hashes. Pass `-Hints` to include another desktop trace. [Coverage loop](docs/HANDOFF.md#what-to-run)

Use the zlib 1.3.1 source tree prepared by the pinned Darwin checkout's `runtime/win/fetch-zlib.sh`. The desktop-host build also prepares it under the work root's `zdeps` directory. Both startup probes use it to answer the guest's `zlibVersion` call.

```powershell
$msys = 'D:\msys64'
$work = 'D:\snx'
$layout = 'D:\reflourished-apk\lib\arm64-v8a\layout-1.5.0.txt'
$guest = Join-Path $work 'guest-build'
$probe = Join-Path $work 'aot-probe'
$zlib = Join-Path $work 'zdeps\zlib-1.3.1'

.\scripts\build-translator.ps1 -Msys2Root $msys -WorkRoot $work
.\scripts\build-guest.ps1 -Layout $layout -Msys2Root $msys -WorkRoot $work `
    -Hooks .\deps\reflourished-darwin\data\hooks-1.5.0.json
.\scripts\build-aot-probe.ps1 -Msys2Root $msys -WorkRoot $work -ZlibSource $zlib
.\scripts\build-xbox-package.ps1 -Version 0.15.0.0 -ZlibSource $zlib `
    -AotDll "$guest\pvz2_native.dll" -RealGuestImage "$guest\pvz2_guest.img" `
    -AotExecDll "$probe\snx_probe_image.dll" -GuestImage "$probe\snx_probe.img"
```

`pvz2_native.dll`, `pvz2_guest.img`, and the generated guest headers must come from the same build. To reproduce the startup check on Windows, run the desktop probe if `build-aot-probe.ps1` produced it.

```powershell
& "$probe\aotprobe.exe" startup "$guest\pvz2_native.dll" "$guest\pvz2_guest.img"
& "$probe\aotprobe.exe" launch "$guest\pvz2_native.dll" "$guest\pvz2_guest.img"
& "$probe\aotprobe.exe" lifecycle "$guest\pvz2_native.dll" "$guest\pvz2_guest.img"
```

`launch` checks Nimble's launch callback and `Native_GameAppInitialize`. `lifecycle` also invokes the activity lifecycle observer and `Native_applicationWillFinishLaunching`. Both report the first unsupported Android service or untranslated address. The probe's working directory serves as guest `/sdcard`.

The Windows probe's `draw` mode continues through the foreground and surface callbacks using a D3D11-backed EGL pbuffer. Put the desktop ANGLE DLLs on `PATH` and run `draw` from the directory that contains `Android\obb\com.ea.game.pvz2_rfl\main.675.com.ea.game.pvz2_rfl.obb`.

For Xbox rendering, pass `-AngleDir` to `build-xbox-package.ps1` with the x64 UWP builds of `libEGL.dll` and `libGLESv2.dll`. For a private development package, `-Obb` takes your local expansion file so the guest can read it from the installed package. Keep that package private. The `angle` report records the diagnostic clear and present. `game_launch` counts guest draw callbacks and their successful presents.

To make the Reflourished startup archive available offline, pass `-StartupCdnArchive` with a local copy of `1.5.0.main.tar`. The host serves it when the game requests that archive. For the Windows `draw` probe, put the file at `No_Backup\1.5.0.main.tar` under the probe's working directory.

### Install and read the Xbox report

Install the development certificate if your Xbox does not already trust it. Set `$console` to the Xbox's IPv4 address from Dev Home. The TCP listener uses IPv4. [Console setup](docs/PHASE0.md)

```powershell
$console = '<Xbox IPv4 address>'
.\scripts\xbox-run.ps1 -ConsoleIp $console -Deploy -Launch -Report `
    -Package .\out\PvZ2Reflourished.Phase0_0.15.0.0_x64.appx
```

The script uses the installed package's app identifier and full package name to launch it. It reads the JSON report over TCP port 27500. You can also launch **PvZ2 Reflourished** from Dev Home. An early report may precede the startup check. Run `xbox-run.ps1 -Report` again and inspect `guest_image`, `game_startup`, and `game_launch`.

```powershell
$client = [System.Net.Sockets.TcpClient]::new($console, 27500)
try {
    $client.ReceiveTimeout = 5000
    $reader = [System.IO.StreamReader]::new($client.GetStream())
    $reader.ReadToEnd() | ConvertFrom-Json
} finally {
    $client.Dispose()
}
```

## Repository guide

| Path | Contents |
|---|---|
| [`xbox/host/`](xbox/host/) | UWP host, AOT guest runner, startup checks, and TCP reporting |
| [`xbox/aot/`](xbox/aot/) | Guest address layout for Reflourished 1.5.0 |
| [`tools/`](tools/) | Translator, ELF image builder, hook baker, and desktop probe |
| [`scripts/`](scripts/) | Build, packaging, deployment, and coverage tools |
| [`docs/`](docs/) | Handoff, test results, and implementation plan |

## License

The original code for this Xbox port is [MIT-licensed](LICENSE). Third-party components retain their own licenses, including Reflourished-Darwin's GPL-2.0-or-later runtime and converter. The game and its assets belong to their respective owners. Supply your own APK and OBB and keep both out of Git.
