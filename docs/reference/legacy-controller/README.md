# Retired Xbox controller implementation

These headers are preserved for reference outside the build.

| File | Contents |
|---|---|
| [game_controller.h](game_controller.h) | Navigation, touch gestures, bindings, and rumble |
| [game_overlay.h](game_overlay.h) | GLES cursor, prompts, settings, and screen readback |
| [game_guest_input.h](game_guest_input.h) | Guest scene, board, and HUD inspection |

The full snapshot is commit `6b4e274`. For the old host wiring and settings storage, run `git show 6b4e274:xbox/host/game_surface_input.h`. The input packet definitions are in `xbox/host/game_input.h` at that commit. The sound hook spans `tools/build-hooks.py` and `xbox/host/guest_startup.h`. For the original control mappings, run `git show 6b4e274:README.md`.

The current host keeps the tutorial loading and rendering fix in [`game_tutorial.h`](../../../xbox/host/game_tutorial.h).
