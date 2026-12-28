# Console bring-up, AOT, and native startup

Milestones 0, 1, and 2A established the UWP host, the translated guest, and native startup for the BASE mod.

| Milestone | Verified result |
|---|---|
| 0. UWP bring-up | The packaged DLL executes and Xbox reports the memory, presentation, and pad probes. |
| 1. Translated guest and hooks | The console maps the guest assets, dispatches host calls, and passes the baked-hook self-test. |
| 2A. Native startup for BASE | `JNI_OnLoad` returns its JNI version, required natives register, and `libRFLib` initializes with its expected 452 hooks on Windows and Xbox. |

## Recorded builds

| Build | Verified result |
|---|---|
| 0.1.4.0 on Xbox | The UWP host loaded a packaged DLL, presented D3D11 FL 11_0 frames, and read a WinRT gamepad. [Xbox diagnostics](2026-12-20-xbox-diagnostics.md) |
| 0.7.0.0 and 0.8.0.0 on Xbox | Relocated guest memory and host calls passed. The baked-hook self-test dispatched to a replacement and back through its trampoline. [Phase 1 results](2026-12-20-PHASE1.md) |
| 0.9.0.0 on Windows | The AOT image translated 103,161 functions. The guest ran all 1,046 pre-JNI constructors and entered `libPVZ2.so`'s `JNI_OnLoad`. The first unsupported JNI call was `FindClass` for `com/popcap/SexyAppFramework/AndroidGameApp`. [Handoff](2026-12-20-HANDOFF.md) |
| 0.9.0.0 on Xbox | The guest and baked-hook probes passed. Startup matched the Windows result and stopped at `JNI.FindClass`. [Handoff](2026-12-20-HANDOFF.md) |
| 0.10.0.0 on Windows and Xbox | Nimble returned JNI 1.6 and the game returned JNI 1.4. Both hosts verified four registrations and 398 of 453 baked hook slots before the mod reached `pthread_create` after 1,070 constructors. [Handoff](2026-12-20-HANDOFF.md) |
| 0.11.0.0 on Windows and Xbox | A guest worker started and all 1,087 constructors completed with zero dispatch misses. The strict hook check recorded 452 of 453 hooks installed. [Handoff](2026-12-20-HANDOFF.md) |
| 0.13.0.0 on Windows and Xbox | The AOT guest completed game initialization and the will-finish-launching callback, with 21 additional native registrations and zero dispatch misses. Xbox presented diagnostics at 1920×1080. [Handoff](2026-12-20-HANDOFF.md) |

## Native startup details

1. The startup probe now follows Reflourished-Darwin's JNI load order and verifies the three classes and four native signatures used by the game. It also services Nimble's class loader calls.
2. The startup probe runs guest pthreads with a separate CPU, stack, and thread-local state and waits for them to stop before releasing the shared image. With zlib linked, the full constructor sequence completes on Windows and Xbox.
3. The APK contains the BASE mod, and the pinned Darwin notes record one additional hook in revisions R00 through R02. The strict startup gate still reports the unused baked slot at `0x5a0000b9a944`.

[Xbox diagnostics](2026-12-20-xbox-diagnostics.md) · [Phase 1 results](2026-12-20-PHASE1.md) · [Handoff](2026-12-20-HANDOFF.md) · [Plans](../README.md)
