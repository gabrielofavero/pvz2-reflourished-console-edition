# Xbox port plans

| Status | Plans |
|---|---|
| [To do](to-do/) | Empty |
| [In progress](in-progress/) | [PvZ2 controller checklist](in-progress/2026-12-25-pvz2-controller-checklist.md), [Automated compatibility audit](in-progress/2026-12-20-automated-compatibility-audit.md), [Two-player local co-op](in-progress/2026-12-20-two-player-co-op.md) |
| [Done](done/) | [Console bring-up, AOT, and native startup](done/2026-12-14-console-bring-up-and-native-startup.md), [Controller tutorial coverage](done/2026-12-17-controller-tutorial-coverage.md), [First game frame and title screen validation](done/2026-12-14-first-game-frame-and-title-screen.md), [Handoff](done/2026-12-20-HANDOFF.md), [Main menu controller](done/2026-12-14-main-menu-controller.md), [Phase 1](done/2026-12-20-PHASE1.md), [Playable level and lifecycle](done/2026-12-14-playable-level-and-lifecycle.md), [Sideloadable release](done/2026-12-14-sideloadable-release.md), [UI Improvement Pack 1](done/2026-12-16-ui-improvement-pack-1.md), [Xbox diagnostics](done/2026-12-20-xbox-diagnostics.md) |
| [Cancelled](cancelled/) | Empty |

A plan's directory records its current status.

## Scope

Run *PvZ2: Reflourished* 1.5.0 on an Xbox in Developer Mode, from first launch through a saved level played entirely with a controller. Ship a signed x64 UWP package and use the player's APK and OBB. The target is sideloaded Dev Mode. Retail mode, Store submission, and a GDK port are outside this plan.

Xbox Series is the measured target. Validate Xbox One separately before listing it as supported. Keep the game-version layout and hook data pinned so that a later Reflourished update can be evaluated and rebuilt independently.

## Xbox constraints

- Package the host for `Windows.Xbox` and load the translated DLL with `LoadPackagedLibrary` inside AppContainer. The tested Xbox rejected runtime executable memory, so translate the game and bake its hooks before packaging. [Xbox diagnostics](done/2026-12-20-xbox-diagnostics.md) · [Phase 1 results](done/2026-12-20-PHASE1.md)
- Set **App type → Game** in Dev Home. The measured memory limit was 5,120 MB in that configuration. An app classified as **App** has a 1,024 MB budget. Measure the working set again with real textures, OBB reads, and the game heap. [Xbox diagnostics](done/2026-12-20-xbox-diagnostics.md)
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

Use the [README](../../README.md#build-the-diagnostic-appx) for current build commands and the [handoff](done/2026-12-20-HANDOFF.md) for the detailed measurements.
