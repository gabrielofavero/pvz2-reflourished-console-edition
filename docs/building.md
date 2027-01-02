# Building on a new Windows PC

The supported build host is Windows 11 x64. The outputs are x64 UWP packages for
Windows and Xbox Developer Mode. A checkout on another PC does not need the old
PC's build cache, installed game, or save profile.

Install Git for Windows, Python 3.10 or later, and Visual Studio 2022 Build Tools
with **Desktop development with C++**, **C++ Universal Windows Platform support**
(the x64 Store CRT libraries), and **Windows SDK 10.0.26100.0**. Windows supplies
`curl.exe` and `tar.exe`. The bootstrap checks these prerequisites and names
missing components before compiling. Disable the Windows Store `python` alias
if it hides the real interpreter. A full Visual Studio installation also works.

From PowerShell in the repository:

```powershell
# Read-only prerequisite and disk-space check.
.\setup.ps1 -Mode Doctor

# Download and build all missing dependencies and game inputs.
.\setup.ps1

# Windows package only; installation is a separate option.
.\build.ps1 -Target Windows

# Provision signing using the existing public certificate (see below).
# If an existing trusted PFX is available, import it instead (see below).
.\scripts\setup-signing.ps1 -CreateNew

# Build both packages and install them (Windows may request UAC consent).
.\build.ps1 -Target Windows,Xbox -Install -ConsoleIp xbox
```

The build commands run setup automatically when inputs are missing. Setup is
also useful on its own to prepare a machine before building. To restore just
the game inputs and layout, use `setup.ps1 -Mode Assets`.
`build.ps1` completes all selected packages before installing; when both targets
are selected it verifies Xbox deployment before requesting Windows elevation.

Allow **36 GB free** for a cold build when everything shares one drive. This is
a conservative working budget, including ANGLE sources, Chromium's compiler,
object files, MSYS2 and its package cache, guest translation, two packages,
package staging, Windows installation and temporary space. Checks aggregate
requirements when paths share a drive. Do not delete personal files to make
space as part of a build.

Compiler concurrency is limited according to available physical memory, so an
8 GB PC does not launch a compiler for every logical CPU at once. Set
`PVZ2_BUILD_JOBS` to a positive integer to override that limit.
The ANGLE bootstrap initializes gsutil before concurrent downloads and enables
Git long paths for its child checkouts, without changing global Git settings.
Repeated setup checks the installed CLANG64 package versions and patched
ScarletNX pin before reusing the translator environment; it does not run a
rolling toolchain update when the required versions are already installed.

Choose another mounted drive if needed:

```powershell
.\setup.ps1 -WorkRoot E:\snx -Msys2Root E:\msys64
.\build.ps1 -Target Windows
```

These options relocate the work and MSYS2 paths. Place the checkout on that
drive as well to relocate ANGLE and APPX staging.

Paths are saved in ignored `out/build-config.json`. Explicit arguments override
`PVZ2_WORK_ROOT` / `PVZ2_MSYS2_ROOT`, which override the saved configuration.
The defaults are `snx` and `msys64` at the repository drive's root. The work and
MSYS2 paths must be short local ASCII paths without spaces or shell
metacharacters. depot_tools lives under `<WorkRoot>/depot_tools` because its
batch wrappers require a path without spaces. Repository paths may contain spaces. ANGLE's checkout and output
use `out/uwp-angle/`; moving the repository requires regenerating its build files.

## Sources and exact versions

[`build-lock.json`](../build-lock.json) is the top-level version lock. Updating
it is a deliberate compatibility change; the bootstrap never chooses a latest
game or compiler release.

| Input | Pin and source |
| --- | --- |
| Darwin | [v1.5.8](https://github.com/oenderg/Reflourished-Darwin/tree/v1.5.8), commit `42b0ab02e56af00652ef0b14fda1541e1c87fe28` |
| Game | Reflourished **1.5.0**, rebuilt mod library **1.5.0-R03** (timestamp **1797652291**), OBB `main.675.com.ea.game.pvz2_rfl.obb` |
| APK and startup archive | [Darwin 1.5.8 Windows ARM64 portable ZIP](https://github.com/oenderg/Reflourished-Darwin/releases/tag/v1.5.8), SHA-256 locked in `build-lock.json` |
| OBB | Darwin's pinned [`data/game-1.5.0.json`](https://github.com/oenderg/Reflourished-Darwin/blob/v1.5.8/data/game-1.5.0.json), with exact size and SHA-256 |
| MSYS2 base | [2026-11-20](https://github.com/msys2/msys2-installer/releases/tag/2026-11-20), SHA-256 locked in `build-lock.json` |
| CLANG64 | Package list from the separate Darwin v1.5.7 LLVM toolchain checkout; clang/LLVM **23.1.5-1**, installed with `pacman -U` and package signature checks |
| ScarletNX | `f5c2fa84d52f75744739c3ad8edef79217f5a42c` plus the Darwin v1.5.7 patch for the portable UWP AOT backend |
| ANGLE | `a9d273575638975f4f31aff9523c5194f36ecb61`, built for **winuwp/x64**, D3D11, CoreWindow, Store CRT |
| depot_tools | Commit locked in `build-lock.json`; automatic self-update disabled |
| zlib | **1.3.1**, official release archive with SHA-256 verification |
| Host toolchain | Visual Studio 2022 MSVC v143 and Windows SDK **10.0.26100.0** |

The console AOT backend also applies
[`patches/scarletnx/0001-portable-windows-aot.patch`](../patches/scarletnx/0001-portable-windows-aot.patch).
Windows AOT objects use an explicit `x86_64-w64-windows-gnu` target, selecting
LLVM's x86-64 baseline plus CX16 and generic instruction lowering. This applies
to translated game code and its runtime helpers. It prevents the build PC's
AVX2/AVX-512 features from becoming requirements of distributed packages. The
upstream JIT retains native CPU selection. The translator rebuilds and installs
the patched backend before linking, including on the warm `-ToolOnly` path;
the patch is included in the guest cache fingerprint.

The pinned ANGLE revision's Chromium build scripts default to SDK 10.0.28000.0.
[`patches/angle-uwp/0001-sdk-26100.patch`](../patches/angle-uwp/0001-sdk-26100.patch)
selects 10.0.26100.0 in both SDK selectors, selects its `NTDDI_WIN11_GE` API macro,
and skips copying desktop debugger/CRT
helpers for the UWP toolchain, whose CRT is supplied by VCLibs. The bootstrap reverses only this
recognized patch before a dependency sync and reapplies it afterwards. Other
local changes are preserved and reported on conflict. The local UWP toolchain
uses Chromium's clang-cl with explicit Store CRT/SDK library paths, standard
MSVC C++ libraries, and a separate GN dotfile registering its setup script.
Visual Studio is located with `vswhere`, including installations outside
Program Files. depot_tools' Python bootstrap runs explicitly before GN, while
its source self-update stays disabled.
Upstream UWP TLS code emits global-destructor warnings under Chromium's clang;
this third-party build keeps warnings visible without promoting them to errors.
When iterating the local graphics configuration after a successful dependency
sync, `scripts/build-uwp-angle.ps1 -SkipSync` reuses that checkout. Normal setup
performs the sync automatically.

Setup uses the pinned ARM64 ZIP or matching local files. It extracts only the
Android APK and startup data, including the Feastivus quest tables, into
`<WorkRoot>/inputs/reflourished-1.5.0/darwin-v1.5.8/`. Existing APK and
startup files stay at their original paths when the release pin changes.

The R03 release adds three mod hook sites. Guest builds regenerate their
headers and retain startup coverage whose recorded library hash still matches.
A normal `build-pc-uwp` or `build-xbox` refreshes stale default guest inputs
automatically. The existing LLVM compiler and UWP ANGLE pins keep the R03
migration independent of the desktop compiler and graphics changes upstream.

The OBB is downloaded from the versioned mirror URLs in the pinned game JSON,
then checked against its **1,435,484,160-byte** size and SHA-256. The startup
archive is taken from the hash-verified release bundle rather than a live CDN
URL whose contents could change. Setup records the actual asset hashes in
`out/bootstrap/assets.json`.

To use existing canonical inputs without moving or duplicating them:

```powershell
.\setup.ps1 -Apk 'E:\games\pvz2.apk' -Obb 'E:\games\main.675.com.ea.game.pvz2_rfl.obb' `
  -StartupCdnArchive 'E:\games\1.5.0.main.tar'
```

Downloads use partial files and publish only after verification. Failed partial
downloads are removed. A cached file with the wrong hash is rejected and left
in place for inspection. Setup advances a clean Darwin v1.5.7 checkout to the
v1.5.8 pin. Unexpected revisions and local changes are preserved. If an
upstream URL disappears, supply the same verified local file
or update the lock to a reviewed mirror; do not silently substitute newer data.

## Signing, identity and deployment

Windows uses `PvZ2Reflourished.DevPC`, with its existing development publisher
and save profile. Its unsigned development APPX is installed with
`Add-AppxPackage -AllowUnsigned` on Windows 11. The installer requests UAC consent
after building if the current shell is not elevated, then verifies the installed
identity, version and executable hash. Running from an elevated shell avoids
the extra prompt.

Xbox uses `PvZ2Reflourished`, the signing certificate subject as publisher, and family
**`PvZ2Reflourished_1c7sm03v380bp`**. Reuse the existing signing key when moving
between PCs:

```powershell
$password = Read-Host 'PFX password' -AsSecureString
.\scripts\setup-signing.ps1 -Pfx 'E:\private\existing-signing-key.pfx' -Password $password
```

Signing uses the current user's certificate store directly. The build exports
only the public `.cer`, never a PFX with a hard-coded password. The certificate's
subject must match the package publisher and it must contain a valid private key.
A lost private key cannot be reconstructed from source or a public certificate.
For a fresh development environment, copy the public certificate to
`out/dev-xbox/PvZ2Reflourished.cer` before running `-CreateNew`, or supply its
subject with `-Publisher`. The script checks the publisher ID against the Xbox family. Microsoft documents that Xbox Device Portal app
deployment does not require supplying the signing certificate separately;
Windows Desktop and IoT do. See the
[Device Portal app deployment API](https://learn.microsoft.com/en-us/windows/uwp/debug-test-perf/device-portal-api-core#install-an-app).
Do not confuse this signing certificate with the portal's HTTPS certificate.
The packager checks SignTool's result and the embedded signer. A self-signed
development certificate need not chain to a trusted root on the build PC;
Xbox installation performs package integrity and development trust validation.
The build does not add the development certificate to Windows' root store.

The Xbox must be in Developer Mode with Device Portal enabled. The existing
deployment helper targets `https://xbox:11443` by default; use `-ConsoleIp` for
another hostname or address. It verifies the installed identity and exact
version after the upload, and fails if the portal does not confirm deployment.
In Xbox Dev Home, open the installed game's **View details** and set **App type**
to **Game** for the larger memory budget. The app warns when launched in App mode.

The automatic version starts above the locked **0.16.85.0** baseline and the
installed/retained versions. `-Version X.Y.Z.0` supplies an explicit four-part
APPX version. Versions are recorded in manifests and `deployment.json` beside
the retained packages. The current signed Xbox APPX is retained until the new
one has been installed and verified; only then are superseded managed packages
removed. Build without installation to retain a pending signed package:

```powershell
.\build.ps1 -Target Xbox
# Later, from the development shell:
. .\dev.ps1
deploy-xbox -ConsoleIp xbox
```

Dot-source `dev.ps1` and run `build-xbox` or `build-pc-uwp` for AOT with the
JIT fallback. Use `build-xbox-aot` or `build-pc-uwp-aot` for AOT-only packages.
`build-xbox-jit` is an alias for `build-xbox`. The dev commands install by
default and accept `-PackageOnly` to skip deployment. `build.ps1` builds
AOT-only packages. `build-pc` is the separate portable desktop host.

Set these optional values in the checkout's `.env` to control build outputs.
Relative paths start at the checkout. See [`.env.example`](../.env.example).

| Setting | Purpose |
| --- | --- |
| `XBOX_BUILD_PATH` | Folder for a copy of the versioned APPX and its public `.cer`. |
| `WINDOWS_UWP_PATH` | Folder for a copy of the Windows `PvZ2Reflourished.appx`. |
| `BUILD_WINDOWS_PORTABLE_ZIP` | Set to `true` to zip the output of `build-pc`. Defaults to `false`. |
| `WINDOWS_PORTABLE_ZIP_PATH` | ZIP filename or destination folder. Defaults to `PvZ2Reflourished-x64-portable.zip` in the portable build folder. |

Package output settings leave the managed build directories available for
installation and deployment. Blank settings use the existing package paths.
The portable ZIP contains the built executable, runtime DLLs, and the staged
`Game/pvz2.apk` when available. Run `build-pc -Apk <path>` to stage an APK.

### Xbox saves

Quit Reflourished on the Xbox, then run these commands from PowerShell.

```powershell
. .\dev.ps1
export-xbox-save 'D:\Saves\Xbox Backup'
import-xbox-save 'D:\Saves\Xbox Backup'
```

Both commands take a folder and use `pp.dat` inside it. They transfer
`LocalState\No_Backup\pp.dat` through Device Portal.
Import asks for confirmation before replacing the Xbox save. It backs up the
existing file under `out/xbox-saves/backups/` and verifies the upload by reading
it back. Use `export-xbox-save -Path <folder> -Force` to
replace an existing local export. Both commands accept `-ConsoleIp` and `-Port`.

To run either command without a path, copy `.env.example` to `.env` in the
checkout and set `XBOX_SAVE_IMPORT_PATH` and `XBOX_SAVE_EXPORT_PATH` to your folders.
Relative paths in `.env` start at the checkout. Explicit paths take
precedence and resolve relative to your current PowerShell directory.

### Xbox logs

After dot-sourcing `dev.ps1`, `extract-logs-xbox` pulls the installed app's
LocalState files through Device Portal into `out\console\xbox-logs\<version>\`.
It retrieves available files including `host.log`, `host-report.json`, and
`jit-translations.log`. The early boot trace uses `host-boot.txt` in the
package's temporary folder. `-ConsoleIp`, `-Port`, `-PackageFullName`, and
`-OutDir` override the target and destination; `scripts/extract-logs-xbox.ps1`
is the standalone entry point.

To download the files manually, open `https://xbox:11443/`, choose
**File explorer** from the portal's tool menu, then **LocalAppData** -> the
`PvZ2Reflourished` package -> **LocalState**, and download the files. The
equivalent REST request is:

```powershell
$full = (curl.exe -k -sS "https://xbox:11443/api/app/packagemanager/packages" | ConvertFrom-Json).InstalledPackages |
    Where-Object PackageRelativeId -eq 'PvZ2Reflourished_1c7sm03v380bp!App' |
    Sort-Object { [version]"$($_.Version.Major).$($_.Version.Minor).$($_.Version.Build).$($_.Version.Revision)" } -Descending |
    Select-Object -First 1 -ExpandProperty PackageFullName
curl.exe -k -sS -o host.log "https://xbox:11443/api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname=$([uri]::EscapeDataString($full))&filename=host.log&path=%5CLocalState"
```

`host.log` is recreated at each launch and flushed line by line, so it can be
read while the app is running. JIT-enabled builds append to
`jit-translations.log`.

## Detached compatibility audits

### Content smoke campaign

The functional campaign uses the silent desktop audit probe. After refreshing
the probe for your cached guest, dot-source `dev.ps1` and use a disposable
checkpoint. A matching canonical v2 inventory avoids repeating discovery.

```powershell
. .\dev.ps1
run-audit
```

`run-audit` starts the entire content smoke campaign in the detached supervisor
and follows it from the terminal. It displays the current case, percentage,
pass, fail, timeout, and blocked counts, and a rough ETA once the inventory is
ready. `Gaps` counts blocked obligations with inventory or fixture dependencies.
It uses
`out/tutorial-fixtures/day2` by default. Supply `-ProfileRoot` for a different
checkpoint, `-InventoryFile` to reuse an inventory, or `-ZombieSeconds` to change
the observation window.

Press Ctrl+C to request a stop and return to PowerShell. When you run
`run-audit` again, choose Resume to keep finished cases, or Restart for a fresh
run with a new report. The interrupted case or batch can replay. Closing the
terminal leaves the supervisor running, and Resume can reconnect to it.
The terminal prints the run ID and report path.

```powershell
. .\dev.ps1
.\scripts\build-audit-probe.ps1 -OutputName aotprobe-content-smoke.exe
$fixture = 'out/tutorial-fixtures/day2'
$inventory = '<inventory run path>/cases/inventory/1/inventory.json'

./scripts/compatibility-audit.ps1 -Suite content-smoke -PlanOnly -ProfileRoot $fixture -InventoryFile $inventory
./scripts/compatibility-audit.ps1 -Suite content-smoke -Case calibration -ProfileRoot $fixture -InventoryFile $inventory
```

For a few-hour session, pick one scope per run and reuse the same inventory
and fixture for every part. The table gives a nine-run schedule for the
December 27 inventory. Run each part once and advance after it finishes.

| Focus | Scope arguments | Runs | Estimated time per run |
|---|---|---:|---|
| World levels | `-Focus worlds -Parts 3 -Part 1` through `-Part 3` | 3 | About 3½–4 hours for boots and observation |
| Minigames | `-Focus minigames` | 1 | 10–30 minutes |
| Plants and Plant Food | `-Focus plants` | 1 | 1½–2½ hours |
| Zombies | `-Focus zombies -Parts 4 -Part 1` through `-Part 4` | 4 | 2–3 hours |

The entity estimates assume three-second zombie windows and working batches.
Native failures or mode setup timeouts can add time.

```powershell
./scripts/compatibility-audit.ps1 -Suite content-smoke -Focus worlds -Parts 3 -Part 1 `
  -ProfileRoot $fixture -InventoryFile $inventory
```

Use `-PlanOnly` with the same scope arguments to see the case IDs, observation
budget and planned boots for that part. Use the same `-Parts` value throughout
a focus for a complete set of non-overlapping runs. Each part gets an independent
report and run ID. Keep the scope arguments when rerunning a batch ID with
`-Case`, or pass its exported rerun manifest. Omitting scope arguments runs the
entire campaign in a single job.

Omit `-InventoryFile` on an executable run to regenerate the frozen inventory
inside that run. An unscoped `-Case calibration` selects one world load, one plant and Plant
Food, one zombie, and one Arcade representative. Check that report before
starting the campaign. Use `-Case <id>` with IDs from `coverage.json` to reproduce
specific obligations in independent guest sessions. World and minigame cases
observe ten seconds of active gameplay. The zombie window accepts 1–60 seconds.
Plant placement earns its own result. The Plant Food result records a consumed
activation, a confirmed lack of ability, or an unverified activation.
The campaign starts each world level and minigame in its own guest session.
It batches compatible plant and zombie cases on a shared board and retries
unfinished obligations separately. The desktop executable is a development
tool. The Xbox package contains no content smoke entry point.

```powershell
./scripts/compatibility-audit.ps1 -Action Status -RunId '<run-id>'
./scripts/compatibility-audit.ps1 -Action Report -RunId '<run-id>'
./scripts/compatibility-audit.ps1 -Action Cancel -RunId '<run-id>'
./scripts/compatibility-audit.ps1 -Action Resume -RunId '<run-id>'
```

Return the run ID and `report.md` when the campaign finishes. `coverage.json`
records the plant and zombie definitions, aliases, map sources, deduplicated
minigame memberships, and evidence or present blocker for each obligation.
See the [campaign scope and inventory](plans/in-progress/2026-12-20-automated-compatibility-audit.md#content-smoke-campaign).

### Runner commands

The audit runner provides a Windows PowerShell 5.1-compatible entry point and requires
Python 3.10 or later (already required by setup). It never builds or deploys
missing prerequisites. Pass `-WorkRoot` directly to the script to override
the configured work root. Use the absolute script path from other directories.

```powershell
./scripts/compatibility-audit.ps1 -Suite smoke -WorkRoot D:\snx -ProfileRoot <checkpoint-root> -Obb <canonical-obb> `
  -StartupCdnArchive <canonical-startup-archive>
./scripts/compatibility-audit.ps1 -Action Status -RunId <id>
./scripts/compatibility-audit.ps1 -Action Report -RunId <id>
./scripts/compatibility-audit.ps1 -Action Cancel -RunId <id>
./scripts/compatibility-audit.ps1 -Action Resume -RunId <id>
```

The script returns structured receipt, status, and report objects. `Run` is its
internal supervisor action. Start and Resume launch a hidden independent Python process, with a
startup handshake bounded to ten seconds. Closing the shell leaves the run
active. The receipt always distinguishes confirmed, unconfirmed, and failed
startup; launching successfully does not establish test success.

Large input hashes and resume verification run in detached preparation, with
heartbeat and byte progress in status. Cases start only after all hashes are
frozen/verified. A same-size input change can therefore block a resumed run
after its launch receipt; inspect status to distinguish launch from acceptance.
An interruption before initial hashes finish requires a new run, because the
original byte identities were not frozen yet.

Every receipt contains absolute PowerShell management commands, the run
path under `out/compatibility-audit/<id>`, and a manual AI resume prompt.
Read `status.json`, `report.md` and `ai-handoff.md` on the next turn. There is
no configured automatic AI completion callback. Verify survival across an AI
turn on the first real replay; process detachment alone cannot prove that.

The initial smoke suite imports `settings`, `title-news`, and `play` from the
existing route catalog. `play` verifies board entry, not ordinary gameplay
completion. Use `-RoutesFile` and `-Case @('id','id')` for targeted existing
controller/gameplay routes with matching checkpoint profiles. Each case gets
a disposable profile; original player data is read only. `-Probe`, `-GuestDir`,
`-AngleDir`, `-Obb`, and `-StartupCdnArchive` override inputs. Saved asset paths
are reused for a matching work root. A profile must contain `No_Backup/pp.dat`
and either its startup archive or an explicit canonical archive override.

The AOT acceptance backend and explicit desktop JIT discovery backend use one
worker, normal pacing by default, and seed policy `[0]`. The seed policy
retains the native game's uncontrolled RNG.
Native RNG seed injection, concurrency, and `full` remain later-phase
work. The `all-level-load`, `all-level-play`, and `mechanics` suites are available. Empty,
manual, unknown, duplicate, and over-32-step route selections cannot pass.
Surface, case/stage timeouts, total time, artifact budget and parent-run
reference are configurable. The 2 GiB artifact default includes pinned
binaries and live scratch: increase it explicitly for larger inputs. Disk
preflight aggregates repository, work-root and TEMP budgets by volume and
reserves space for necessary private OBB/profile copies.

The supervisor freezes source/asset/fixture identities and pins host/guest
binaries as independent hash-verified copies in owned run storage, holding
read pins during execution. A preflight runs the silent guest guard and hook
self-test once before replaying cases. A rejected pair blocks the run and
preserves `probe-preflight.stdout.log` and `probe-preflight.stderr.log`. A source
or input change requires a new run. Resume retries interrupted/cancelled/blocked
attempts, preserves history, and skips completed tests. Each worker belongs to
a Windows kill-on-close job, so supervisor death stops its descendants. Status
recovers dead supervisor identities, truncated final events, and owned scratch
under an exclusive run lock. Cancel requests a cooperative stop; a two-second
grace period then closes only the owned job. Logs exceeding 8 MiB block further
work and remain intact, with an explicit finding rather than silent truncation.

Reports separate execution state from `pass`, `fail`, and `incomplete`.
Supervisor exit codes are 0 pass, 2 completed with test failures, 3 blocked,
4 cancelled, 5 interrupted (recovery), and 6 supervisor/management failure.
Status and Report are nonwaiting snapshots and return management success even
for failed tests. The PowerShell entry point throws on failed launch/preflight
after emitting the structured failure object. Desktop routes do not establish
full-game or packaged Xbox coverage; no Xbox build is produced by this command.

Silent failure-injection checks (no game assets or audio) are available via
`python tools/test-compatibility-audit.py`. They cover crash isolation, timeout,
tree cleanup, cancellation, resume, interrupted event recovery (including
Windows lock-release contention and concurrent recovery), changed-input
rejection, evidence limits, and fresh Windows PowerShell invocation outside
the repository. Reports are retained under the normal audit output directory.
On slow machines, run the complete integration pass detached rather than
keeping a foreground shell or AI turn open:

```powershell
./scripts/compatibility-audit.ps1 -Suite self-test -Case integration -CaseTimeoutSeconds 1200 `
  -StageTimeoutSeconds 1200 -TotalTimeoutSeconds 1500
```

Its case evidence contains `validation.stderr.log` with individual unittest
results, and the normal terminal status records the test process exit code.
Keep repository sources unchanged until this integration run finishes: its
nested test runs deliberately reject source fingerprint changes. Recovery
waits up to three seconds for a departing supervisor's lock and rereads the
state under that lock before changing results or removing owned scratch.
Snapshot readers share deletion and writers use Windows `ReplaceFileW` for
existing snapshots so concurrent status reads do not block publication. The
reader retries transient missing snapshots, and publication retries sharing
errors including Windows error 1175 without discarding the prior result. The
runner freezes and pins all DLLs beside the configured ANGLE libraries,
including their C++ runtime dependencies.
Repository fingerprint checks invoke Git with no console so a detached resume
does not inherit console-control events from its launching environment.

### Static content inventory

`tools/content_inventory.py` reads the canonical OBB and startup tar directly;
it does not extract archives or change profiles. It supports the pinned RSB v4,
pgsr Zstandard/stored data and RTON v1 formats. Install its small reader dependency
in an ignored project directory:

```powershell
python -m pip install --target out/content-inventory-deps -r tools/content-inventory-requirements.txt
. ./dev.ps1
./scripts/compatibility-audit.ps1 -Suite inventory -Obb '<canonical OBB>' -StartupCdnArchive '<canonical startup tar>' `
  -CaseTimeoutSeconds 1200 -StageTimeoutSeconds 300 -TotalTimeoutSeconds 3600
python tools/test-content-inventory.py
```

Use the normal receipt's `Status`, `Report`, `Cancel`, and `Resume` commands.
This suite runs detached through the same supervisor as smoke audits, freezes
archive/dependency hashes, reads the canonical inputs in place, and persists
progress during extraction and feature mapping. `-InventoryDependencies`
overrides the default `out/content-inventory-deps` package directory; the required
reader version is checked without installing it implicitly. Missing inputs
or dependencies produce a blocked preflight, without building the game.

The case evidence contains `inventory.json`, `inventory-summary.json` and
`inventory-report.md`, linked from the main run report. Extraction errors make
the discovery task fail while retaining its usable records and findings.
Runtime routes and levels verified remain zero even when discovery succeeds.
Cancellation/timeout and hard-kill recovery remove temporary publication files;
resumption retries unfinished discovery in a fresh attempt with the same frozen
inputs. A completed discovery attempt is retained rather than recomputed.
`tools/content_inventory.py` remains a synchronous library/CLI for small,
bounded fixtures; use the supervised suite for canonical assets.

The versioned output contract is `tools/content-inventory.schema.json` (v2,
with v1 report compatibility). Each effective file has provenance
and a digest; startup members override matching `packages/` paths from the OBB.
The inventory includes level load case IDs, referenced definitions, class-based
feature candidates, overrides, duplicates, extraction errors and unresolved
references. Comment-like objects without a class remain visible as unclassified
findings. Unknown encodings are extraction errors.
RTON resource references are supported as both values and object keys; key
references participate in dependency resolution and feature discovery. Identical
duplicate values are decoded and logged with their offsets. Conflicting values
are retained as ordered alternatives in duplicate-key findings, so discovery can
recover the rest of a record while native duplicate-key precedence remains open.
Direct level requests use paths relative to `packages/levels/`, including the
subdirectory where present, with the `.rton` suffix removed.
Map nodes, level transitions, quest definitions, and scheduled level-of-the-day
records supply explicit entry references. Hidden/disabled flags and schedule
timestamps are evidence only. No live clock or service is queried. Entries
without a reference or verified reachability stay unknown, and unavailable
level files have stable blocked discovery case IDs. The module and feature
matrix includes individual plant, zombie, grid-item and effect-object aliases
with unmapped candidates retained. Typed entity string fields and object UIDs
participate in reference resolution where their namespace is known.

### Desktop scenario setup (Phase 2)

`./scripts/compatibility-audit.ps1 -Suite scenario` uses `scripts/scenario-audit.json` and the
versioned scenario/fixture contract `tools/scenario-audit.schema.json`.
Use `-RoutesFile` for another scenario catalog. A scenario has a fixture and
ordered stages with a source assertion, action, destination assertion and
optional bounded repeat. `legacy_route` imports existing controller route
strings with their original native predicates. Expanded routes must fit the
probe's 32-step and 4,095-byte limits; invalid routes fail preflight.

```powershell
. ./dev.ps1
./scripts/build-audit-probe.ps1
./scripts/compatibility-audit.ps1 -Suite scenario -InventoryFile '<inventory.json from a canonical run>' `
  -ProfileRoot '<tutorial day-two checkpoint root>' -Obb '<canonical OBB>' `
  -StartupCdnArchive '<canonical startup tar>' -CaseTimeoutSeconds 180 `
  -StageTimeoutSeconds 120 -TotalTimeoutSeconds 3600 -ArtifactBudgetMB 4096
python tools/test-scenario-catalog.py -q
```

The probe must be rebuilt explicitly with `scenario-v1` support.
`build-audit-probe.ps1` reuses the existing guest cache and regenerates the
probe's private headers from that guest's symbols, stubs, and baked hook table.
It publishes the desktop executable only after its silent guest self-test
passes. This avoids using repository-generated headers from a different
translation. No new Xbox package is needed for this development control path.
`validate-scenario-v1` checks the compiled route without starting the guest.

Direct entry accepts unique decoded level IDs from the inventory, verifies its
OBB/startup hashes against the frozen audit inputs, and issues a single native
level transition on the main game thread after observing a stable title or
world-map state. The adapter pins the libPVZ2 build ID and entry prologue;
the supervisor records the precise guest image, DLL and probe SHA256 hashes.
An initialization assertion requires the requested board ID, positive native
board dimensions and captured narration, plant chooser or gameplay UI. A
tutorial scenario can instead declare `?ui=tutorial-choice/play-through` and
verify phase-four board identity and native dialog focus before taking the
controller action into gameplay. A different initialized board fails
immediately. Missing or ambiguous IDs are
blocked before guest execution. A load request with no qualifying native UI
within the budget times out. Controller routes retain their own assertions.

Fixtures are disposable copies of explicit checkpoints or fresh empty save
directories with the canonical startup archive. The default catalog includes
representative direct-entry candidates, a day-two controller-entry regression,
and a fresh onboarding/first-play route. A replay checkpoint can declare
`expected_saved_level`; the worker verifies the decoded save field before
launch and retains only level and tutorial-flag progression evidence from its
disposable save before and after the scenario. The day-two replay fixture
requires `tutorial2` and directly enters `tutorial1`; the separate normal
title entry proves that the checkpoint starts Tutorial 2. Fresh first-play
uses the native onboarding controller route and asserts the opening `intro1`
board with initialized 9-by-5 geometry, an intro phase, 50 sun and zero Plant
Food. Its `expected_created_level` also requires an absent initial save and a
newly decoded save with that level and empty tutorial flags. A constrained
checkpoint can declare `setup.resources.require` for native sun and Plant
Food preconditions; the route must assert the same quantities. Unlocked
checkpoint generation requires verified native progression after Skip Base
Game and remains a setup dependency. Generic completion flag
semantics and arbitrary seed, loadout, progression, tutorial, resource and
environment overrides remain explicit setup dependencies.
Every direct entry is tagged as assistance; using a checkpoint does not prove
its first-play or replay status. The report counts direct requests and initialized
level IDs separately from controller destinations, and grants no gameplay
completion coverage for an initialized board alone.
All runtime milestones remain `not-run`, reachability stays `unknown`, and
class tags grant no behavior coverage. String-based entity references and
numeric resource RTIDs still need semantic resolution. Keep generated metadata
under ignored `out/`; do not commit game assets or profile data.

### Inventory-driven level sweeps (Phase 3)

`all-level-load` generates one case for each effective level definition and each
unavailable level file. It starts with the representative boards and then
attempts every remaining uniquely addressable level. Ambiguous or unsafe IDs,
missing definitions and fixture dependencies are preserved in coverage and
recorded as case-local blocks. The loader uses the existing native entry path.
A crash or stage timeout does not prevent later independent cases.

```powershell
. ./dev.ps1
./scripts/build-audit-probe.ps1
./scripts/compatibility-audit.ps1 -Suite all-level-load -ProfileRoot '<day-two checkpoint>' `
  -Obb '<canonical OBB>' -StartupCdnArchive '<canonical startup tar>'
```

Without `-InventoryFile`, discovery runs first in the same detached supervisor.
The generated inventory is published and hashed before the supervisor freezes
its complete runtime case plan. Extraction errors remain findings and do not
suppress individually usable definitions. Supply an existing canonical
`-InventoryFile` to reuse its exact denominator. `-Case` selects stable inventory
case IDs, shown in `routes.json` and `coverage.json`. All other cases remain
outside that targeted run's execution and the full inventory denominator is
retained. The sweep defaults to a three-hundred-second per-level limit, a
240-second stage limit, a 30-minute discovery limit, a seven-day total attempt
budget and a 16 GiB artifact budget. Resume continues unfinished cases using
identical frozen inputs. The discovery case is retried if no complete inventory
was published. A completed run with unaddressable records reports incomplete
coverage.

`all-level-play` uses the same inventory cases and adds an `exercise` stage.
It observes intro and chooser state, chooses enabled packets, traverses the lawn
through the controller adapter, verifies native placement eligibility and
observes accepted placement, resource changes and removal of previously planted
cells. The existing controller's hover collection handles pickups. The conveyor
policy requires the native conveyor bank, and special-mode candidates require
an authored objective policy after initialization. Known prompts use bounded
controller actions. Unknown prompts, unavailable controls and action limits
produce explicit blocked or timed-out stages. The controller policy also attempts
pause/resume, natural win/reward/exit and native defeat/retry transitions. A
transition to another board records the observed successor ID. A successor's
intended identity still requires authored evidence. No outcome is forced.

```powershell
./scripts/compatibility-audit.ps1 -Suite all-level-play -InventoryFile '<inventory.json>' `
  -ProfileRoot '<day-two checkpoint>' -Obb '<canonical OBB>' `
  -StartupCdnArchive '<canonical startup tar>' -Case '<stable level case ID>' `
  -CaseTimeoutSeconds 900 -StageTimeoutSeconds 240 -GameplayIdleTimeoutSeconds 180
```

The per-case deadline, discovery limit, dialog/chooser/transition idle limit and
active gameplay idle limit are independent. `checkpoints.json` retains the
pending native condition, reached assertions and last meaningful observations.
Raw input pulses and rendering cannot reset the gameplay idle deadline. Native
board state changes, accepted placement and resource/entity changes can. A
stage timeout identifies missing expected progress and is distinct from a guest
fault. The default native RNG is uncontrolled; controller choices follow a
fixed policy. Metrics distinguish attempted and initialized IDs, accepted play,
natural wins, losses and verified transition milestones. Objective/wave counters,
full save/reload persistence and special objectives require further verified
native instrumentation and fixture scenarios. Existing controller routes plus
new authored pause, negative input and confirmation-decline routes provide
separate acceptance candidates.

### Mechanic, UI and interaction coverage (Phase 4)

`./scripts/compatibility-audit.ps1 -Suite mechanics` uses `scripts/mechanic-audit.json` and the
versioned `tools/mechanic-audit.schema.json` contract. It imports the existing
screen, tutorial, confirmation and structured scenario catalogs by route ID.
The tutorial checkpoint root is the **parent** of `day2`, `tutorial3`,
`egypt2`, and the other named lesson fixtures. Missing checkpoints and manual
screen routes remain explicit case-local dependencies. The suite also attempts
selected lessons by verified native level entry from the day-two checkpoint,
retaining the original native lesson assertions and marking entry as assisted.
A missing expected prompt or placement precondition yields an incomplete case.

The suite requires the exact canonical `-InventoryFile`. It retains every
inventory feature and every authored behavior requirement, including features
without a mapped or addressable level. Feature links require a matching native
level context and exact reached assertion or native gameplay event. Construction,
activation, transition and consequence evidence are distinct. An accepted plant
placement does not establish the individual plant species or its attack effect.
Partial attempts and failed confirmations remain visible. Repeated confirmation
routes use the same fixture and inputs to flag inconsistent outcomes. Ordinary
and conveyor gameplay use the Phase 3 native controller policy and real outcomes.
Reward pickup, wave/objective counters, character-specific abilities, complete
save/reload persistence, console lifecycle and co-op remain explicitly tracked
until native telemetry or the applicable fixture is available.

```powershell
. ./dev.ps1
./scripts/compatibility-audit.ps1 -Suite mechanics -InventoryFile '<canonical v2 inventory.json>' `
  -ProfileRoot out/tutorial-fixtures -Obb '<canonical OBB>' `
  -StartupCdnArchive '<canonical startup tar>' -ExplorationSeed 0
```

`-GeneratedCases` caps inventory-prioritized ordinary/conveyor candidates
(default 8, maximum 64). `-ExplorationCases` caps seeded reversible UI paths
(default 4, maximum 16). `-ExplorationSeed` determines controller path and
candidate tie-breaking; native RNG stays uncontrolled. UI exploration joins
validated title-to-title paths only, preserving context-sensitive Back behavior.
The runner checks each actual native destination before continuing. The planned
route/seed and actual checkpoints provide the replay trace. Authored combinations
cover planting followed by pause/resume and repeated native restart. All routes
run at normal rate. `-Case` selects stable IDs from `routes.json`; unselected
cases and the complete inventory denominator remain visible in coverage.

Use `-PlanOnly` for a bounded static plan and gap report without launching the
guest. It does not award native coverage. With an existing long audit active,
`-AfterRunId <run-id>` queues the detached mechanic, scenario, or smoke supervisor until that run is
terminal and its process has exited. The queue freezes the authored catalog,
controller plan and control scripts, reuses verified predecessor input hashes
where available, and independently verifies every recorded runtime input hash
before launching. Use the predecessor's retained `pinned/guest`, `pinned/probe`
and `pinned/angle` directories for its exact translated guest and probe. The
queued run retains its own original source fingerprint and frozen controls even
if later work edits the repository. A missing or changed pinned input blocks
execution. The runtime budget starts after predecessor release. Status, cancel
and resume work through the same durable receipt, and no automatic AI resumption
is implied.

```powershell
./scripts/compatibility-audit.ps1 -Suite mechanics -InventoryFile '<canonical v2 inventory.json>' `
  -ProfileRoot out/tutorial-fixtures -Obb '<canonical OBB>' `
  -StartupCdnArchive '<canonical startup tar>' -AfterRunId '<active run-id>' `
  -GuestDir '<active run>/pinned/guest' -Probe '<active run>/pinned/probe/aotprobe.exe' `
  -AngleDir '<active run>/pinned/angle'
python tools/test-mechanic-catalog.py -q
```

`coverage.json` contains one entry per feature and behavior requirement,
including explicit evidence and gap status, candidate/selected case outcomes,
family denominators, and inconsistent confirmation groups. The brief report
summarizes these counts and links the durable evidence. Unavailable level
record discovery and packaged Xbox certification remain separate obligations.

## Outputs and cleanup

Canonical downloaded inputs live under `<WorkRoot>/inputs/reflourished-1.5.0`.
The guest layout and four verified libraries are under `<WorkRoot>/aot`.
Translator/guest/probe builds reuse the usual `<WorkRoot>/dev-xbox-*` paths.
Windows and Xbox share one guest build. A receipt checks its source fingerprint,
generated headers and output hashes before reuse; changing any tracked guest
input or losing an output forces a rebuild.
Dependency sources and download caches are reusable build inputs, not player
data. Do not copy or remove profiles to bootstrap a build.

Final packages use `out/dev-pc-uwp/` and `out/dev-xbox/`; pending Xbox packages
use `out/dev-xbox/pending/`. Package staging and private extraction directories
are removed by their owning scripts. Logs, version/hash receipts and screenshots
may be retained as concise evidence. Keep release/rollback packages outside the
managed development package directory if they must survive normal pruning.

## Bootstrap validation

These checks use synthetic inputs and do not require downloading game files:

```powershell
python tools/test-bootstrap-assets.py
.\tools\test-build-environment.ps1
```

They cover library hash validation before publishing outputs, repeatable layout
generation, preserving the source APK, rejection of missing/corrupt libraries,
preserving a previous valid layout, cached-download integrity, interrupted
download cleanup, unsupported work paths, expected nonzero Git status, and
preserving a dependency checkout at the wrong revision. Native probe results and the
startup check for a real build are recorded under `out/bootstrap/`.

After building the translator, `tools/test-aot-cpu.py --help` lists the three
tool paths for the CPU regression check (`snxtl`, CLANG64 `clang`, and
`llvm-objdump`). It translates a small ARM64 vector guest and disassembles its
complete DLL, including runtime helpers, rejecting AVX/BMI instructions. On
the Intel build host the original translator fails this check with AVX-512
instructions; the patched backend passes with 9,656 instructions inspected.

The reconstructed toolchain and public R02 inputs produced both **0.16.86.0**
packages on 2026-12-20. Windows installation verified the package family,
version and host hash, then reached the main menu with over 1,800 presented
frames and no reported guest fault. Xbox Device Portal confirmed installation
of `PvZ2Reflourished_1c7sm03v380bp` at the same version. Game Mode testing then
found a startup fault in the first game constructor: the original AOT backend
had inherited the build PC's instruction set, including AVX2 in that constructor.
The portable AOT patch above corrects the target selection. Xbox **0.16.87.0**
was subsequently installed and verified on Xbox Series S in Game Mode with a
5 GB memory limit. It reached the main menu at 3840x2160 with 240 presented
frames, no reported guest fault and no EGL error. The installed family remained
`PvZ2Reflourished_1c7sm03v380bp`; the signing certificate was reused.
The fixed guest also passed all 1,087 constructors and 453 hooks in the local
startup check. These are
build/install and startup checks, not a full
gameplay regression audit. Deployment hashes and versions are recorded beside
each retained APPX, and live Xbox reports are saved in `out/console/`.

Guest rebuilds now run the switch-discovery regression suite. Normal package
builds also execute the R03 sorting regression, even when reusing a cached
guest, and stop before packaging if any of its 99 sorting and layout cases fail. See
[crash preflight](reference/crash-preflight.md) for the gameplay dispatch failure,
the coverage checks, and saved-profile replay acceptance.

### AOT completeness and JIT discovery

`build-xbox` and `build-pc-uwp` request the `codeGeneration` capability. On
startup the host executes a small generated function to check permission. Look for
`JIT: fallback enabled` in `host.log`. AOT dispatch misses in verified guest
executable sections can then compile to x64 on demand. The fallback handles
integer instructions, common loads and stores, branches and calls, and signed
32-bit integer to single-precision `SCVTF`. It
keeps up to 2,048 blocks per launch. Unsupported instructions and failed
allocations retain the guest stop and log the failing PC.

The host appends addresses, instruction counts and generated byte counts to
`LocalState\jit-translations.log`. Each launch records the hashes of the guest
image and DLL. Collect the log before replacing your local guest build.
`extract-logs-xbox` retrieves it alongside `host.log` and
`host-report.json`; the direct request is:

```powershell
./scripts/xbox-run.ps1 -JitLogPath out/console/jit-translations.log
python tools/xbox_jit.py D:/snx/dev-xbox-guest out/console/jit-findings.json --log out/console/jit-translations.log
python tools/aot_audit.py review out/console/jit-findings.json out/reviewed-hints --select 1
```

Choose the finding IDs from the collected report. The collector deduplicates
addresses from matching launches and checks executable section boundaries.
Pass the reviewed directory to `scripts/build-guest.ps1 -Hints` for an AOT
rebuild, then replay the affected route. The desktop audit's JIT backend
continues to use ScarletNX.

The developer probe emits immediate native stop records with the service number,
PC, caller LR, current route context and final hook count. Unsupported services,
undefined instructions, breakpoints, unhandled hook requests and AOT dispatch
misses fail their case. Offline service records retain the intentionally empty
Android broadcast, Google Play, cloud account, reminders, Synergy and
Crashlytics behavior. The partial records identify Android log formatting and
the baked-trampoline `mprotect` path. These partial and offline observations are
visible in evidence without causing an automatic case failure. Other services
retain their real implementations or the existing unsupported-call stop.

| Service area | Implementation and remaining audit obligations |
|---|---|
| Files, directories, random, math, compression | Host-backed implementations in `guest_storage.h`, `guest_stdio.h`, `guest_math.h`, and `guest_zlib.h`; verify real reads, writes, EOF, error and persistence paths. |
| Graphics, input, audio | ANGLE and the shared controller adapter; the desktop audio sink is silent and completes PCM buffers according to sample duration so OpenSL callbacks still run. Xbox presentation, audio and lifecycle need packaged acceptance. |
| Threads and JNI | Native callbacks and host thread state are implemented for recognized calls; unexpected JNI slots and unsupported service calls stop execution. Signal dispositions and Android log formatting are partial. |
| Network and platform accounts | Recognized offline operations return the documented unavailable/empty state. Real supported HTTP and socket paths still require explicit behavior tests. |
| Inline hooks and executable protection | Baked slot/trampoline operations validate dispatch coverage. Executable protection is emulated only for recognized baked trampoline storage; other requests stop. |

Build the desktop-only probe and lazy translation bridge against the existing
pinned guest and translator. The bridge is never packaged or loaded by the AOT
acceptance lane. It uses the same controller adapter, native host and baked
image, starting from the existing AOT seed entries and invoking ScarletNX's
instrumented JIT for missing destinations. A JIT lookup during native callback
validation is recorded separately from a dispatch that actually executed.

```powershell
./scripts/build-audit-probe.ps1
./scripts/build-audit-jit.ps1
python tools/aot_audit.py identity D:/snx/dev-xbox-guest out/guest-identity.json
. ./dev.ps1
./scripts/compatibility-audit.ps1 -Suite scenario -Case menu-entry -Backend jit `
  -ProfileRoot out/tutorial-fixtures -AotIdentity out/guest-identity.json `
  -CaseTimeoutSeconds 900 -StageTimeoutSeconds 600 -TotalTimeoutSeconds 3600
```

Use the configured work root in these examples. New guest builds generate
`aot-identity.json` automatically. Older cached images can reconstruct an
identity by verifying every executable segment against the image bytes; the
report labels this reconstruction because the older build receipt lacks full
library hashes. A mismatched guest or missing JIT bridge blocks preflight.
Use `-AfterRunId` to queue behind an existing supervisor. JIT success grants
JIT exploratory evidence and requires a separate AOT replay for acceptance.

Collect persisted attempt logs with their exact guest identity, merge JIT and
AOT discoveries, and select findings for review. Offsets are accepted only in
aligned, file-backed executable ranges. An unmapped stop remains visible.

```powershell
python tools/aot_audit.py collect out/compatibility-audit/<run-id> out/guest-identity.json out/native-findings.json
python tools/aot_audit.py merge out/merged-findings.json out/native-findings.json out/other-findings.json
python tools/aot_audit.py review out/merged-findings.json out/reviewed-hints --select 1 4
```

For manual upstream desktop captures, run `jit-snapshot <LibDir> <snapshot.json>`
before launching the instrumented desktop runtime with `TL_X64_MISS_LOG` set,
using the same libraries and isolated test data. Use
`jit-collect <snapshot.json> <LibDir> <runtime.log> <miss.log> <case-id> <findings.json>`
afterward. The collector checks unchanged library hashes and unique matching
load geometry, rejects ambiguous ranges, and attributes discoveries to the
provided case ID. The manual capture is discovery evidence.

`build-guest.ps1 -Hints <reviewed-hints>` checks the reviewed library SHA256s
against the actual baked library bytes, validates the hint files and includes
all reviewed offsets in the mandatory static dispatch-entry gate. Unmodified
upstream JIT libraries and baked AOT variants can have different hashes. A
reviewed hint must match the translation inputs. Historical raw hint files
require the explicit `-AllowUnverifiedHints` switch. Re-run the original case
through `./scripts/compatibility-audit.ps1 -Backend aot` using the rebuilt guest and matched probe to
verify behavior. Keep structural scanner fixes and isolated native regressions
for newly discovered patterns.

### Audit performance and resource budgets

Phase 6 records job accounting and sampled system and GPU resources in
`performance.json`, `cases/<case-id>/<attempt>/resources.json`, and the
incremental status and results. The Windows job measures peak private commit,
user/kernel CPU seconds and logical I/O transfer counters for the worker and
its descendants. Optional WDDM counters sample matching job PIDs, including
GPU engine utilization (sum of engine percentages), dedicated memory and
shared memory. Unsupported counters and absent instances remain explicit.
Sampled peaks and throughput cover case execution time; queue and input
preparation wall time are included separately in the run report.

Use `-CaseMemoryBudgetMB` to enforce a Windows job commit limit; zero keeps
measurement enabled without a job commit ceiling. `-ArtifactBudgetMB`
includes pinned binaries, retained reports/logs, and temporary scratch.
The runner checks the remaining budget against actual disk headroom on the
repository, work-root and TEMP volumes and reserves private OBB, archive and
profile copies before starting each case. Attempt-specific TEMP, TMP,
LOCALAPPDATA and APPDATA are removed with the disposable profile. Canonical
OBB inputs using the configured expansion path are read directly. Reports
retain explicit evidence-budget failures, including logs that exceed the cap.

The Phase 6 desktop probe records monotonic startup and teardown milestones
and cumulative frame input, queue, draw, capture, swap, pacing, OBB reads and
decompression counters. `-Surface 640x360` provides a modest physical rendering surface
for measurement. The guest uses a virtual display at the supported art tier,
with viewport, scissor and controller input mapped to the actual drawable.
Offscreen guest textures retain their native dimensions. The 720p, 1080p and 4K surfaces remain available for their
respective coverage. `-Pacing unpaced` is an explicit bounded scenario/smoke
experiment that removes the desktop present sleep while retaining real clocks,
rendering, controller callbacks and native simulation. It requires a Phase 6
probe. Normal pacing remains the default; compare the selected native outcomes
before using the experiment for a broader purpose.

```powershell
./scripts/build-audit-probe.ps1 -OutputName aotprobe-phase6.exe
. ./dev.ps1
# Use matching fixture, inventory, archive, and probe paths for each run.
./scripts/compatibility-audit.ps1 -Suite scenario -Case ordinary,menu-board-entry,pause-resume `
  -Surface 640x360 -Pacing normal -CaseMemoryBudgetMB 4096 `
  -Probe '<work-root>/dev-xbox-probe/aotprobe-phase6.exe' `
  -ProfileRoot '<checkpoint>' -InventoryFile '<inventory.json>' `
  -StartupCdnArchive '<canonical startup tar>'
```

Run a matched `-Pacing unpaced` experiment at the same surface after the normal
reference finishes. For a rendering-size comparison, vary only `-Surface`
with normal pacing. `-AfterRunId` serializes routes behind existing work.

```powershell
python tools/audit_performance.py out/compatibility-audit/<normal-id> out/compatibility-audit/<experiment-id> --out out/performance-comparison.json
```

The comparison requires completed runs with the same frozen source, inputs,
case definitions and execution policy. Both attempts must pass and retain
matching native milestones and progression evidence to report representative
behavioral equivalence. All concurrent guest execution remains gated on actual
CPU, memory, GPU, storage and cross-process isolation measurements.

### Full compatibility campaign and repeatable failure triage

Use the completed canonical inventory as the full campaign's denominator. The
profile root for `full` and `mechanics` contains the named checkpoint folders
(`day2`, `egypt3`, and others). One load-plus-play case per inventory definition
records initialization and gameplay milestones independently; the authored
mechanic, UI, tutorial, transition and replay catalog runs alongside it. An
unsupported special policy or missing checkpoint remains a reported gap.

```powershell
. ./dev.ps1
./scripts/compatibility-audit.ps1 -Suite full -PlanOnly -InventoryFile '<inventory.json>' -ProfileRoot out/tutorial-fixtures
./scripts/compatibility-audit.ps1 -Suite full -InventoryFile '<inventory.json>' -ProfileRoot out/tutorial-fixtures `
  -Probe '<matching desktop probe>' -GuestDir '<matching guest>' `
  -AotIdentity '<guest identity.json>' -StartupCdnArchive '<canonical startup tar>' `
  -CaseMemoryBudgetMB 4096 -ArtifactBudgetMB 16384 -TotalTimeoutSeconds 604800
```

Use `-AfterRunId` to serialize the campaign behind another audit. `PlanOnly`
validates the static plan and reports its complete denominator. Actual runtime
coverage is established only by recorded milestones and outcomes.

For accelerated gameplay experiments, use `-GameplaySpeed maximum` with the
matching speed-enabled desktop probe. Ordinary and conveyor policies select
the maximum native fast-forward slider on disposable profiles, then activate
and verify the native Fast Forward HUD button where available. Reports record
the selected speed and active-button observations; loading and initialization
still run at their actual measured rate.

`scripts/warm-audit-routes.json` contains opt-in experiments for requesting a
second level through the native command while the guest remains running. The
load chain verifies the previous board before requesting its replacement; the
play chain requires a native board-free menu after the first outcome. These
scenarios establish session-reuse behavior before applying it to a broad sweep.

`report.md`
links `coverage.json`, `results.json`, `performance.json`, and `triage.json`.
The latter groups repeated stop signatures by backend, verified module hash,
location and service, while preserving distinct case assertions and context.
Entry-context addresses cannot establish a dispatch miss. Terminal groups
export `triage/<finding-id>/rerun.json` with up to five reproducible samples
and `hint-candidates.json` for explicit review through `tools/aot_audit.py`.

```powershell
./scripts/compatibility-audit.ps1 -Action Triage -RunId '<terminal-run-id>'
./scripts/compatibility-audit.ps1 -RerunManifest 'out/compatibility-audit/<run-id>/triage/<finding-id>/rerun.json' `
  -GuestDir '<rebuilt guest dir>' -Probe '<matching probe>' -AotIdentity '<matching identity>'
./scripts/compatibility-audit.ps1 -Action Triage -RunId '<new-run-id>' -BaselineRunId '<previous-terminal-run-id>'
```

A rerun freezes a fresh attempt, retains the original selected case definitions
and compares context against its parent. Known/new/fixed/inconclusive findings
require matching case and input context. Changed artifacts are recorded, and
verified fixes require fresh successful attempts. A historical interrupted
report can be triaged with `-AotIdentity` when the identity matches its frozen
binaries. Other faults remain visible as unmapped or entry context.

### Smoke gate and optional packaging check

Default `smoke` now includes settings round trip, controller board entry,
pause/resume, and ordinary native gameplay through a natural outcome and
transition. Supply the disposable `day2` checkpoint and matching inventory.
Explicit legacy `-Case settings,play` or `-RoutesFile` selections retain the
previous controller-only behavior. The measured threshold must be calibrated
on a reliable, uninterrupted normal-rate AOT smoke run. Use the same source,
probe, guest binaries and archive inputs for the gate.

```powershell
./scripts/compatibility-audit.ps1 -Suite smoke -ProfileRoot out/tutorial-fixtures/day2 -InventoryFile '<inventory.json>' `
  -Probe '<matching probe>' -GuestDir '<guest dir>' -StartupCdnArchive '<canonical startup tar>'
./scripts/compatibility-audit.ps1 -Action Gate -RunId '<passed smoke run>' -GateMaxSeconds <measured-ceiling>
build-xbox -SmokeRunId '<passed smoke run>' -SmokeMaxSeconds <measured-ceiling>
```

The gate reports exit 2 for verified test/time-ceiling failures and exit 3 for
incomplete evidence or mismatched artifacts. Optional packaging gating checks
the actual candidate guest and assets before packaging. Existing static/native
build gates remain mandatory. The measured smoke gate awaits runtime calibration
before becoming mandatory.

### Packaged Xbox acceptance

The `xbox` suite freezes the selected signed APPX hash, checks installed package
family and version through Device Portal, and reads live telemetry using
`xbox-run.ps1`. It leaves the installed game and current system audio settings
undisturbed. Run it with the retained package and configured console reachable:

```powershell
./scripts/compatibility-audit.ps1 -Suite xbox -XboxPackage '<signed Xbox APPX>' -ConsoleIp xbox
```

The captured `console-assessment.json` and `console-live.json` link observed
startup, presentation, memory and input activity to the verified package.
Gameplay, transitions, controller consequences and lifecycle still require
representative real hardware observations. An optional `-XboxObservations`
JSON supplies those manual observations in an explicit matching-package file:

```json
{
  "schema": 1,
  "family": "PvZ2Reflourished_1c7sm03v380bp",
  "version": "<installed version>",
  "package_sha256": "<verified package hash>",
  "checks": {
    "input": {"outcome": "passed", "evidence": "<actual controller behavior>"},
    "gameplay": {"outcome": "passed", "evidence": "<actual gameplay case>"},
    "transition": {"outcome": "passed", "evidence": "<actual level/reward transition>"},
    "lifecycle": {"outcome": "passed", "evidence": "<actual suspend/resume observation>"}
  }
}
```

The runner reports manual evidence separately and requires matched identity.
A telemetry-only observation leaves game/lifecycle acceptance incomplete.

### Recurring local execution

The standalone `scripts/compatibility-audit.ps1` works from a local Task
Scheduler or CI job with explicit canonical inputs. Add `-SkipIfBusy` to
serialize scheduled starts and skip a launch while an audit supervisor is live.
The command returns a durable receipt, and the supervisor continues after the
scheduler invocation exits. A busy skip grants zero runtime credit. Configure
Task Scheduler with the workspace's absolute script path and the desired
schedule; no recurring task is registered by default. Missing assets, graphics
or fixture prerequisites remain explicit blocked results. The manual handoff
prompt remains available until a verified local AI completion integration exists.

## Completion notifications

Set `NTFY_URL=/your-topic` in the ignored repository-root `.env` to receive
ntfy notifications. A slash-prefixed topic uses ntfy.sh. You can also use a full
HTTP or HTTPS topic URL. The process environment overrides the file. Omit the
setting or leave it empty to disable notifications.

Standalone build scripts report completion or failure. Development UWP builds
report once per target, and Xbox deployment and Windows UWP installation report
separately after version verification. Notification failures are warnings and
preserve the build or deployment result.

To send a handoff manually, run
`./scripts/send-ntfy.ps1 -Title 'Short outcome' -Message 'Handoff details'`.
ntfy accepts up to 4,096 UTF-8 bytes in the body and 1 KB in the title.
See the [ntfy publishing limits](https://docs.ntfy.sh/publish/#limitations).
