# Xbox port plans

| Status | Plans |
|---|---|
| [To do](to-do/) | [Playable level and lifecycle](to-do/playable-level-and-lifecycle.md), [Sideloadable release](to-do/sideloadable-release.md), [UI Improvement Pack 1](to-do/ui-improvement-pack-1.md), [Controller tutorial coverage](to-do/controller-tutorial-coverage.md), [Two-player local co-op](to-do/two-player-co-op.md) |
| [In progress](in-progress/) | [Main menu controller](in-progress/main-menu-controller.md), [First game frame and title screen validation](in-progress/first-game-frame-and-title-screen.md), [Automated compatibility audit](in-progress/automated-compatibility-audit.md) |
| [Done](done/) | [Console bring-up, AOT, and native startup](done/console-bring-up-and-native-startup.md) |
| [Cancelled](cancelled/) | Empty |

A plan's directory records its current status.

## Scope

Run *PvZ2: Reflourished* 1.5.0 on an Xbox in Developer Mode, from first launch through a saved level played entirely with a controller. Ship a signed x64 UWP package and use the player's APK and OBB. The target is sideloaded Dev Mode. Retail mode, Store submission, and a GDK port are outside this plan.

Xbox Series is the measured target. Validate Xbox One separately before listing it as supported. Keep the game-version layout and hook data pinned so that a later Reflourished update can be evaluated and rebuilt independently.

## Xbox constraints

- Package the host for `Windows.Xbox` and load the translated DLL with `LoadPackagedLibrary` inside AppContainer. The tested Xbox rejected runtime executable memory, so translate the game and bake its hooks before packaging. [Xbox diagnostics](done/xbox-diagnostics.md) · [Phase 1 results](../PHASE1.md)
- Set **App type → Game** in Dev Home. The measured memory limit was 5,120 MB in that configuration. An app classified as **App** has a 1,024 MB budget. Measure the working set again with real textures, OBB reads, and the game heap. [Xbox diagnostics](done/xbox-diagnostics.md)
- Device Portal can install and launch the game using the identifiers from its installed app list. Read the JSON over TCP 27500. Dev Home can also launch the game. [Build and reporting commands](../../README.md#install-and-read-the-xbox-report)

## Build and runtime architecture

```mermaid
flowchart LR
    APK["Player's APK<br/>Four ARM64 libraries"] --> Build["build-guest.ps1<br/>Relocations, hook baking, translation"]
    Hooks["Pinned layout and hook table"] --> Build
    Build --> DLL["pvz2_native.dll<br/>x64 code and dispatch descriptor"]
    Build --> IMG["pvz2_guest.img<br/>Relocated guest memory and SVC stubs"]
    DLL --> Package["build-xbox-package.ps1<br/>Signed Xbox APPX"]
    IMG --> Package
    Package --> Host["UWP host<br/>ScarletNX ABI and guest host calls"]
    Host --> Report["TCP startup report"]
```

The DLL and memory image share the same guest layout and generated headers. The host loads the DLL, builds the dispatch table from `snx_lib_module`, and maps the guest memory image. Numbered SVC stubs call host handlers. Build-time hook trampolines and writable dispatch slots let the translated mod register replacements during startup. `pvz2_guest.dll` is the separate host–guest ABI probe. [Build scripts and source paths](../../README.md#repository-guide)

The pinned Reflourished-Darwin checkout supplies the driver, Java contract, startup order, hook list, and ScarletNX revision. Reuse its JNI, Bionic, graphics, and lifecycle code where it fits UWP. Put the Xbox-specific adapters in this repository and keep changes to the upstream driver small. The desktop miss-logging patch is the current local upstream patch. [Dependency notes](../../deps/README.md) · [Desktop miss recorder](../../patches/reflourished-darwin-local/0001-miss-log.patch)

## Validation and open risks


| Area | Test or decision |
|---|---|
| Guest artifacts | Build the DLL and image together. Run the `probe`, `guest`, and `startup` modes of `aotprobe` and record the first unsupported call until startup passes. |
| Console evidence | Verify the installed package version and capture `guest_image`, `game_startup`, and `game_launch` over TCP after launch. Confirm the displayed title screen separately from the draw callback. |
| Rendering and input | Validate ANGLE imports, surface recreation, and a representative shader-heavy level on the actual Xbox. Measure input and frame times with the game running. |
| Storage and memory | Check where the user can place the OBB, test interrupted setup and saved progress, and record peak memory in the title-screen and full-level tests. |
| Console compatibility | A Series result establishes the Series baseline. Run the packaged renderer and full gameplay smoke test on Xbox One before advertising support there. |

Use the [README](../../README.md#build-the-diagnostic-appx) for current build commands and the [handoff](../HANDOFF.md) for the detailed measurements.
