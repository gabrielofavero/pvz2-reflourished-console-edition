# Playable level and lifecycle

Milestone 3 is complete when a player can finish a full level on Xbox with a controller, hear game audio, and keep the save through suspend/resume and a relaunch.

- Start with the [main menu controller plan](../in-progress/main-menu-controller.md). Extend controller support to the world map, seed chooser, and lawn in later work.
- Exercise seed selection, planting, shovel, plant food, pause, and return to the map. Keep controller logic testable against recorded UI and input states.
- Complete the OpenSL-facing services and verify XAudio2 playback on Xbox. Route CDN requests through WinRT HTTP, verify first-run OBB setup and recovery, and keep the OBB on disk while playing. Wire UWP suspend and resume events into the driver and verify persistence with a dedicated test save.

[Plans](../README.md)
