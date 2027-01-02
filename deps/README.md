# Dependencies

The source dependencies are ignored nested checkouts, not submodules. Their exact
revisions are recorded in [`build-lock.json`](../build-lock.json).

- `deps/reflourished-darwin/`: Reflourished-Darwin v1.5.8, used for the game
  compatibility pin, hooks, and Zstandard decoder.
- `deps/reflourished-darwin-llvm/`: Darwin v1.5.7's CLANG64 package list and
  ScarletNX patch for the Xbox AOT toolchain.
- `out/uwp-angle/angle/`: ANGLE at the locked revision, built for x64 UWP with
  CoreWindow and D3D11. Desktop ANGLE release DLLs cannot replace this build.
- `<WorkRoot>/ScarletNX/`: the pinned recompiler source with Darwin's patch.

Run `setup.ps1` from the repository root to restore dependencies, public game
inputs, the translator and UWP ANGLE. See [the build guide](../docs/building.md)
for prerequisites, disk requirements, input hashes, signing and deployment.

`scripts/bootstrap-deps.ps1` restores the two Darwin checkouts. Its optional `-IncludeAngle`
restores the ANGLE source in `deps/angle/` for source inspection; the UWP build
uses the independent checkout under `out/uwp-angle/`. The helper verifies existing
revisions and advances the clean previous game pin. It preserves local changes
and does not edit `.gitmodules`.

APK, OBB, extracted libraries, private keys and player data are never committed.
Canonical inputs stay at the paths selected in ignored `out/build-config.json`.
