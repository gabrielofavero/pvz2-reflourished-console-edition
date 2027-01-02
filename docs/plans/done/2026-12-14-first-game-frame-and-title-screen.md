# First game frame and title screen validation

Milestone 0B covers the guest's `Native_onDrawFrame` callback, presentation on Xbox, and entry to the native title screen using the player's OBB. The console reached the native main menu in 0.16.11.0. The validation below tracks surface changes, storage access, and AOT coverage on the console path. [Handoff](../../0006-10-00-HANDOFF.md)

## Recorded bring-up builds

| Build | Verified result |
|---|---|
| 0.16.1.0 on Xbox | The app presented a 1900×1080 ANGLE diagnostic frame and the translated guest read 10,754,944 bytes from the packaged OBB. It stopped during surface creation at `strtoll_l`, with zero dispatch misses. [Handoff](../../0006-10-00-HANDOFF.md) |
| 0.16.0.0 on Xbox | Surface creation passed the `strtoll_l` call and reached `atof`. ANGLE presentation and the expansion read matched 0.16.1.0. [Handoff](../../0006-10-00-HANDOFF.md) |
| 0.16.3.0 on Xbox | The guest started six threads and read 10,976,108 bytes from the packaged OBB. The same worker faults on Windows and Xbox during surface creation, before `Native_onDrawFrame`. [Handoff](../../0006-10-00-HANDOFF.md) |

## Validation

- Exercise the packaged x64 UWP build of ANGLE. Wait for usable CoreWindow dimensions before creating the game surface, then verify a resize on the console.
- Verify the Xbox mapping from guest `/sdcard` to the app's `LocalFolder` for player-supplied OBBs. The Windows storage checks cover metadata, a 4 KiB range read, and EOF.
- Verify both the guest draw callback and the displayed title screen on Xbox. Track any startup audio or network calls that block this path. [Playable level and lifecycle plan](0006-10-14-playable-level-and-lifecycle.md)
- Use the desktop miss recorder and `close-loop.ps1` to feed additional PCs to `build-guest.ps1 -Hints`. The translator already seeds from `.eh_frame_hdr`, symbols, and relocated constructors. Check for zero dispatch misses in the console title-screen smoke test. [Coverage loop](../../0006-10-00-HANDOFF.md#what-to-run)

[Plans](../README.md)
