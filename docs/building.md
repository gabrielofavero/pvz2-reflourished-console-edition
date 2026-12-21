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

# Provision signing for a NEW Xbox development environment.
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
| Darwin | [v1.5.7](https://github.com/oenderg/Reflourished-Darwin/tree/v1.5.7), commit `c4a058fa6414325ec0407a1faab268645576205d` |
| Game | Reflourished **1.5.0**, mod library **1.5.0-R02**, OBB `main.675.com.ea.game.pvz2_rfl.obb` |
| APK and startup archive | [Darwin 1.5.7 Windows ARM64 portable ZIP](https://github.com/oenderg/Reflourished-Darwin/releases/tag/v1.5.7), SHA-256 locked in `build-lock.json` |
| OBB | Darwin's pinned [`data/game-1.5.0.json`](https://github.com/oenderg/Reflourished-Darwin/blob/v1.5.7/data/game-1.5.0.json), with exact size and SHA-256 |
| MSYS2 base | [2026-11-20](https://github.com/msys2/msys2-installer/releases/tag/2026-11-20), SHA-256 locked in `build-lock.json` |
| CLANG64 | All package versions from Darwin's `runtime/win/x64/msys2-clang64.txt`; clang/LLVM **23.1.5-1**, installed with `pacman -U` and package signature checks |
| ScarletNX | `f5c2fa84d52f75744739c3ad8edef79217f5a42c` plus Darwin's `runtime/win/x64/scarletnx/scarletnx.patch` |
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

The ARM64 ZIP is a small public container for the same Android APK and startup
archive used by the other Darwin builds. Setup extracts **only** `Game/pvz2.apk`
and `Game/1.5.0.main.tar`; it does not run or ship the ARM64 Windows application.
This avoids Darwin's private `build-inputs` draft release, which a public clone
cannot access. The APK in the public portable release already includes the
pinned R02 library. The original Android APK's overall hash may therefore
differ: all four extracted ARM64 library hashes must match Darwin's game pin.

The historical console headers and one recorded coverage set used the original
1.5.0-BASE mod library. The public bundle uses R02. Guest headers are regenerated
from its verified libraries; coverage addresses are added only when their
library hash matches. Do not carry BASE constructor or hook API addresses into
an R02 build by hand.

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
in place for inspection. A dependency checkout at another commit is rejected
without resetting or deleting it. Restore the pinned source or select a fresh
directory. If an upstream URL disappears, supply the same verified local file
or update the lock to a reviewed mirror; do not silently substitute newer data.

## Signing, identity and deployment

Windows uses `PvZ2Reflourished.DevPC`, with its existing development publisher
and save profile. Its unsigned development APPX is installed with
`Add-AppxPackage -AllowUnsigned` on Windows 11. The installer requests UAC consent
after building if the current shell is not elevated, then verifies the installed
identity, version and executable hash. Running from an elevated shell avoids
the extra prompt.

Xbox uses `PvZ2Reflourished`, publisher `CN=PvZ2ReflourishedPhase0`, and family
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
For a fresh development environment `-CreateNew` creates a key with the same
publisher and package family. Microsoft documents that Xbox Device Portal app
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
import-xbox -ConsoleIp xbox
```

The existing interactive commands remain available: dot-source `dev.ps1`, then
run `build-pc-uwp` or `build-xbox`. They install by default; `-PackageOnly` builds
without deployment. `build-pc` is the separate portable desktop host.

## Detached compatibility audits

Phase 0 provides a Windows PowerShell 5.1-compatible entry point and requires
Python 3.10 or later (already required by setup). It never builds or deploys
missing prerequisites. Dot-source from any directory; custom work roots use
the same build configuration as the other development commands:

```powershell
. 'D:\Gabriel\Documentos\Coding\games\pvz2-reflourished-xbox\dev.ps1' -WorkRoot D:\snx
audit-game -Suite smoke -ProfileRoot <checkpoint-root> -Obb <canonical-obb> `
  -StartupCdnArchive <canonical-startup-archive>
audit-game -Action Status -RunId <id>
audit-game -Action Report -RunId <id>
audit-game -Action Cancel -RunId <id>
audit-game -Action Resume -RunId <id>
```

The standalone `scripts/compatibility-audit.ps1` supports the same parameters
and structured receipt/status/report objects; `Run` is its internal supervisor
action. Start and Resume launch a hidden independent Python process, with a
startup handshake bounded to ten seconds. Closing the shell leaves the run
active. The receipt always distinguishes confirmed, unconfirmed, and failed
startup; launching successfully does not establish test success.

Large input hashes and resume verification run in detached preparation, with
heartbeat and byte progress in status. Cases start only after all hashes are
frozen/verified. A same-size input change can therefore block a resumed run
after its launch receipt; inspect status to distinguish launch from acceptance.
An interruption before initial hashes finish requires a new run, because the
original byte identities were not frozen yet.

Every receipt contains absolute dot-source and standalone commands, the run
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

Only the AOT backend, one worker, normal rate, and default seed policy `[0]`
are implemented. That policy does not inject a deterministic native RNG seed.
JIT, other seeds/concurrency, and `all-level-load`, `mechanics`, and `full`
produce explicit blocked results until their later phases exist. Empty,
manual, unknown, duplicate, and over-32-step route selections cannot pass.
Surface, case/stage timeouts, total time, artifact budget and parent-run
reference are configurable. The 2 GiB artifact default includes pinned
binaries and live scratch: increase it explicitly for larger inputs. Disk
preflight aggregates repository, work-root and TEMP budgets by volume and
reserves space for necessary private OBB/profile copies.

The supervisor freezes source/asset/fixture identities and pins host/guest
binaries in owned run storage (hard links on the same volume, verified copies
otherwise), holding read pins during execution. A source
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
tree cleanup, cancellation, resume, interrupted event recovery, changed-input
rejection, evidence limits, and fresh Windows PowerShell invocation outside
the repository. Reports are retained under the normal audit output directory.
On slow machines, run the complete integration pass detached rather than
keeping a foreground shell or AI turn open:

```powershell
audit-game -Suite self-test -Case integration -CaseTimeoutSeconds 1200 `
  -StageTimeoutSeconds 1200 -TotalTimeoutSeconds 1500
```

Its case evidence contains `validation.stderr.log` with individual unittest
results, and the normal terminal status records the test process exit code.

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
builds also execute the R02 sorting regression, even when reusing a cached
guest, and stop before packaging if any of its 99 sorting and layout cases fail. See
[crash preflight](reference/crash-preflight.md) for the gameplay dispatch failure,
the coverage checks, and saved-profile replay acceptance.
