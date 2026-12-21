# Automated compatibility audit implementation plan

Status: **In progress — Phase 0 implementation and acceptance validation.**
Created December 20, 2026. Updated December 21, 2026.

Phase 0 now has `scripts/compatibility-audit.ps1`, the `audit-game` development
command, and a Python 3.10+ Windows supervisor. See the
[build guide](../../building.md#detached-compatibility-audits) for its current
supported scope and `tools/test-compatibility-audit.py` for silent failure
injection. Broad suites, JIT, deterministic seed injection, concurrent workers,
inventory and scenario setup remain later-phase work and report blocked.
The smoke catalog currently verifies menu transitions and board entry;
ordinary gameplay completion is not established by the default routes.
Survival across the end of an AI turn requires a real run and subsequent-turn
inspection; launcher-exit survival alone does not complete that acceptance.

## Goal

Find port crashes, missing translated code, unsupported host behavior, and
progression blockers before the player's normal playthrough encounters them.
Build a script-driven suite that inventories the pinned game's content, loads
levels and scenarios, exercises mechanics and transitions, and leaves durable
evidence that a later AI turn can analyze without watching the run.

Attempt every discovered level and track every identified feature. Do not
claim that one playthrough exhausts all interactions or that desktop success
certifies Xbox compatibility. Separate discovery, initialization, actual
behavior, completion, and console verification in the coverage report.

## Existing foundation and gaps

| Foundation | Reuse and limitation |
|---|---|
| [Screen audit runner](../../../scripts/screen-audit.ps1) | Reuses the translated guest and silent desktop probe, verifies route destinations, records faults, and exports AOT hints. It currently runs synchronously and writes aggregate reports at the end; add supervision and incremental persistence before long sweeps. |
| [Probe and route interpreter](../../../tools/aotprobe.c), [audit adapter](../../../tools/aotprobe-screen-audit.h) | Already drive the shared controller adapter and inspect native level, phase, planting, resource, and tutorial state. Extend these instead of building an unrelated screenshot-clicking system. The current route representation has bounded step storage; add structured scenarios and loops without silently truncating routes. |
| [Screen routes](../../../scripts/screen-audit-routes.json), [tutorial routes](../../../scripts/tutorial-audit-routes.json), [confirmation routes](../../../scripts/confirmation-audit-routes.json) | Import existing scenarios and acceptance predicates. Some entries are manual, and many tutorial routes require checkpoint profiles; catalog entries are not evidence of execution. |
| [Static dispatch verification](../../../tools/verify-aot-coverage.py), [crash preflight](../../reference/crash-preflight.md) | Keep the required-seed build gate and native regressions. Static discovery establishes coverage only for patterns it recognizes. |
| [Desktop coverage loop](../../../scripts/close-loop.ps1) | Collect hash-matched JIT destinations for AOT seeding; replay against AOT to establish compatibility. |
| [Build environment](../../../scripts/build-environment.ps1) | Resolve the configured work root and canonical assets; reuse disk-space accounting and normal caches. Do not introduce another hard-coded work-root resolver. |
| [Development commands](../../../dev.ps1) | Add the public `audit-game` command alongside the existing build/play commands. Forward to the standalone audit script using the already resolved repository and work-root configuration. |

The Phase 0 launcher is implemented with the limits described above. Inventory,
scenario setup API, structured scenario format, and completion integration
below remain proposed work, not existing capabilities.
Implementation must inspect the current code and preserve unrelated local edits.

## Architecture and scope

```mermaid
flowchart TD
    Assets[Canonical OBB and startup overrides] --> Inventory[Content inventory]
    Inventory --> Cases[Versioned scenarios and coverage obligations]
    Cases --> Supervisor[Detached local audit supervisor]
    Supervisor --> Workers[Isolated case processes]
    Workers --> Results[Incremental results and evidence]
    Results --> Reports[Summary, coverage, failure groups, AI handoff]
    Reports --> Resume[Later AI turn: supported callback or user prompt]
    Resume --> Regressions[Focused fixes and regression cases]
```

Keep two desktop execution lanes: JIT exploration for discovering code paths,
and AOT acceptance using the exact guest DLL/image and matching host/adapter
revision intended for Xbox. Label native function probes, direct level entry,
assisted gameplay, controller routes, and packaged Xbox checks separately.
Keep rendering when game behavior depends on it. Do not replace GLES with
success-returning placeholders to make a broad sweep appear healthy.

## Phase 0 — Durable execution and AI handoff

Implement this first. Reuse a few existing replay routes to validate the runner
before attempting broad content exploration.

### Script interface

Add `scripts/compatibility-audit.ps1` with `Start`, `Run`, `Status`, `Cancel`,
`Resume`, and `Report` actions. `Run` is the supervisor entry point; `Start`
launches it independently and returns promptly. Provide PowerShell 5.1-compatible
behavior or explicitly check and document an additional interpreter dependency.

Proposed commands, available only after implementation:

```powershell
# Launch a bounded smoke suite and return a receipt immediately.
./scripts/compatibility-audit.ps1 -Action Start -Suite smoke

# Read a snapshot; these commands must not wait for the suite to finish.
./scripts/compatibility-audit.ps1 -Action Status -RunId <id>
./scripts/compatibility-audit.ps1 -Action Report -RunId <id>

# Cancel cooperatively, then stop only owned children if the grace period expires.
./scripts/compatibility-audit.ps1 -Action Cancel -RunId <id>

# Resume unfinished cases with the same frozen inputs and scenario definitions.
./scripts/compatibility-audit.ps1 -Action Resume -RunId <id>

# Broad sweeps remain background script work.
./scripts/compatibility-audit.ps1 -Action Start -Suite all-level-load
./scripts/compatibility-audit.ps1 -Action Start -Suite full
```

Accept explicit configuration for case selection, seed set, surface, worker
count, case/stage timeouts, total time budget, artifact budget, guest backend,
and input locations. Resolve defaults through the existing build configuration.
Never start builds implicitly just because a test prerequisite is missing.
Return a clear blocked result and concrete prerequisite instead.

### Required dev.ps1 entry point

Expose the complete workflow through `dev.ps1`, following its existing
dot-sourced function convention. Add `audit-game` as a thin wrapper around
`scripts/compatibility-audit.ps1`; keep supervision, persistence, and report
logic in the standalone script so both entry points behave identically.

Proposed developer commands, available only after implementation:

```powershell
. ./dev.ps1

# Start is the default action and returns promptly with a run receipt.
audit-game -Suite smoke
audit-game -Suite all-level-load
audit-game -Suite full

# Manage an existing run without waiting for completion.
audit-game -Action Status -RunId <id>
audit-game -Action Report -RunId <id>
audit-game -Action Cancel -RunId <id>
audit-game -Action Resume -RunId <id>
```

- Expose public actions `Start`, `Status`, `Report`, `Cancel`, and `Resume`,
  defaulting to `Start` with the `smoke` suite. Keep `Run` as the standalone
  supervisor's internal action. `Resume` launches detached and returns promptly
  just like `Start`.
- Resolve the script from `$pvz2Dev.Root` and forward the configured
  `$pvz2Dev.WorkRoot` and other applicable resolved paths. Expose the suite,
  case filters, run ID, backend, seed, surface, worker count, timeout, budget,
  and input overrides needed by the standalone interface. Preserve explicitly
  supplied values and argument arrays; avoid command-string construction.
- Preserve structured receipt/status output and propagate launch/preflight
  failures. Do not make the wrapper wait for the supervisor, trigger an
  implicit build/deployment, or change the caller's current directory.
- Print and persist copyable developer commands in receipts and AI handoffs,
  including the absolute dot-source command needed in a fresh PowerShell
  session. Retain the standalone script commands for environments that do not
  load development functions. Do not depend on functions or variables inherited
  from the launching shell inside the detached supervisor.
- Document `audit-game` with the other development commands in the build guide.
  Verify custom work roots and invocation from outside the repository.

**Acceptance:** start a short audit through `audit-game`, then use a fresh
PowerShell session to inspect its report, cancel a separate running case, and
resume an interrupted run. The dev wrapper and standalone entry point produce
the same run/report contract, and the supervisor survives the original shell.

### Process ownership and persistence

- Launch a hidden standalone interpreter with explicit working directory,
  safely quoted arguments, and stdout/stderr redirection. Do not use a
  session-owned `Start-Job`, a lingering tool session, or model polling as the
  execution mechanism. Verify that the process survives the launching session
  and the end of an AI turn in the real execution environment.
- Allocate a unique run ID and create the receipt and initial status before
  launch. Bound the startup handshake to 30 seconds; record startup failure or
  an unconfirmed launch explicitly. A launcher exit code proves launch only,
  never suite success. Slow startup must remain inspectable on a later turn.
- Store supervisor/worker PIDs with process start times and run ownership.
  Protect a run with an exclusive lock. Use Windows process ownership/job-object
  handling so a timed-out worker's descendants are stopped without killing
  another game instance; cancellation must not act on a reused PID.
- Run each case in a fresh worker process. A guest crash must not kill the
  supervisor or prevent independent cases from running. Stop the suite on
  shared infrastructure failures such as disk exhaustion or invalid inputs.
- Freeze the suite, expanded case list, fixture identities, configuration,
  repository revision plus dirty-source fingerprint, and binary/asset hashes.
  Pin immutable guest/host artifacts using the existing cache or owned staging
  and protect them from concurrent build cleanup. Record package version when
  applicable. Do not overwrite normal build outputs during a run.
- Persist each result before starting the next case. Use single-writer event
  aggregation, atomic JSON replacement, flushed NDJSON events, and recovery of
  a truncated final event. Never require the original AI conversation to
  reconstruct progress.
- Publish heartbeat and case/stage progress from the supervisor. Identify stale
  heartbeats using both process identity and liveness, not elapsed time alone.
  On power loss or a hard kill, a later status/recovery command marks the run
  interrupted, preserves completed results, and reconciles owned scratch.
- Resume without rerunning completed cases. Preserve the attempt history;
  retry the interrupted case in a fresh process. Reject changed input hashes
  or scenario definitions and require a new run for changed code. Record a
  parent-run reference when a new build reruns selected failures.

### Required artifacts

Use ignored `out/compatibility-audit/<run-id>/` as the durable run directory.

| Artifact | Contract |
|---|---|
| `receipt.json` | Run ID, absolute run path, launch time, process identity, startup confirmation, and exact status/cancel/resume commands. |
| `run.json` | Schema version, frozen inputs, hashes, backend, source fingerprint, suite/case manifest, seed/time policy, and limits. No credentials or signing secrets. |
| `status.json` | Atomic snapshot of run state, heartbeat, progress counts, active cases, last persisted event, and final exit code when available. |
| `events.ndjson` | Timestamped lifecycle, stage, action, result, cleanup, and completion events. Worker concurrency cannot interleave malformed records. |
| `results.json` | Reconstructable aggregate of case attempts and verified milestones, refreshed incrementally. |
| `report.md` | Concise human/AI summary, outcome, coverage denominators, failure groups, blocked obligations, provenance, and links to selected evidence. Refresh periodically and on terminal states; label partial reports. |
| `coverage.json` | Discovered content/features, reachability status, planned obligations, observed events, tested milestones, and omissions. |
| `ai-handoff.md` | Exact report paths, a bounded analysis procedure, important failures, and a copyable user resume prompt. Write an initial handoff before launch and finalize it afterward. |
| `cases/<case-id>/<attempt>/` | Bounded case log, action trace, native-state checkpoints, failure screenshot when available, and concise diagnostic evidence. Scratch is separate and disposable. |

Run state: `starting`, `running`, `cancelling`, `completed`, `blocked`, `failed`,
`cancelled`, or `interrupted`. A `completed` run means execution finished; it
can still contain failed tests. Report a separate overall verdict of `pass`,
`fail`, or `incomplete`. Define exit codes for the supervisor, including
completed-with-test-failures, blocked infrastructure, cancellation, and interruption.

Case outcomes must distinguish `passed`, `failed`, `blocked`, `timed-out`,
`cancelled`, `interrupted`, and `not-run`. Keep the achieved milestones even
when later stages fail. A missing save, unsupported setup operation, unknown
reachability, or empty case selection must never produce a coverage pass.

### AI execution contract

Apply the repository's [long-run instructions](../../../AGENTS.md). Once a run
has started, the AI reports its receipt and ends the turn. It must not spend
tokens repeatedly checking progress, keeping a wait tool alive, or narrating
idle time. Ending the turn leaves the supervisor running.

The handoff must include a prompt such as:

> Analyze compatibility audit `<run-id>` at `<absolute-run-path>`. Read
> `status.json`, `report.md`, and `ai-handoff.md` first. If it is still active,
> report status and end the turn without waiting. If terminal, summarize
> failures and coverage gaps, then continue the previously authorized work.

Manual resumption is required and always available. Optional automatic AI
resumption requires a supported local agent completion callback that can read
this workspace. Capability-check and prove that integration with a short run
before advertising it. Do not assume a terminal process, toast, Task Scheduler
job, or cloud automation can inject a turn into the original conversation or
access local files. Local scheduling can run the tests without resuming AI.

When an integration exists, emit one deduplicated terminal notification per
run attempt, including failures and cancellation, with run ID and report path.
The callback performs bounded report analysis; it does not poll the running
suite with a model. Record notification failure without invalidating test
results, and leave the manual prompt usable. Test callback retry/idempotency.
If no integration exists, say automatic resumption is unavailable and finish
with the manual prompt. Do not create a schedule as part of writing this plan.

**Acceptance:** a short real replay survives launcher exit and AI turn end;
a subsequent turn can identify its outcome from disk alone. Crash, timeout,
cancellation, supervisor termination, and resume preserve completed results.
A fake worker can exercise process/report failure paths without loading the
game. No active model or tool polling is needed for execution to finish.

## Phase 1 — Content inventory and coverage obligations

Add a Python inventory tool and schema under `tools/`, reusing available asset
readers where appropriate. Read canonical inputs directly. Decode the pinned
formats and record the effective source of each record; startup overrides
take precedence over OBB copies. Do not infer behavior solely from filenames.

- Enumerate level IDs, worlds, modes, objectives, entity references, board
  modules, special tiles, tutorials, narratives, rewards, and transitions.
- Follow referenced definitions and record unresolved references, duplicate
  identities, parse errors, and unknown module types as findings. Do not
  silently discard data that the inventory cannot interpret.
- Separate files discovered, content referenced, and content proven reachable.
  Classify unused/legacy and event-dependent entries with evidence and explicit
  exclusions; unknown reachability stays visible. Freeze date/time/event
  assumptions where necessary rather than contacting live services.
- Generate stable case IDs and a feature-to-case matrix. Mark mechanic tags
  inferred from data as candidates until native observations establish use.
- Keep asset bytes and personal profiles out of committed manifests. Store
  generated inventories in the run and commit only schemas, extraction logic,
  supported metadata, and reusable authored scenario definitions.

**Acceptance:** every effective level record is listed or has an extraction
error; overrides, unresolved references, unreachable entries, and unknown
features are visible. Inventory alone grants no runtime coverage.

## Phase 2 — Reliable level and scenario setup

Add a versioned development-only scenario interface to the desktop probe and
native bridge. Investigate the pinned game's normal level-loading APIs first;
validate function addresses, ABI, and lifecycle against the matching library
hash. Queue requests on the game thread at valid lifecycle points. Do not jump
into arbitrary guest functions from the supervisor or mutate live board memory
to pretend a load succeeded.

- Request a level by stable ID through native loading, confirm the actual
  board's ID, and verify initialization and required UI state.
- Prepare disposable first-play, replay, unlocked, and constrained profiles.
  Automate fixture generation through verified game APIs where possible. If
  checkpoint creation is not supported, report a dependency instead of
  requiring the user to manually play hundreds of levels without tracking it.
- Configure seeds, loadout, progression flags, tutorial state, resources, and
  environment through explicit validated setup operations. Tag assistance
  such as extra resources or invulnerability in every resulting case.
- Preserve a second entry mode that navigates the real title/map/menu routes
  with physical controller-state injection and native acceptance predicates.
- Use data-driven stage/action/assertion scenarios with bounded repeats and
  limits. Import existing route syntax without weakening its verified
  destination checks. Version scenario and fixture schemas.
- Keep test controls absent from shipping packages or inactive by default
  behind an explicit development configuration; verify production isolation.

**Acceptance:** directly load and verify representative ordinary, tutorial,
conveyor, boss, and special-objective levels. Reject a wrong/missing level.
Confirm first-play/replay differences and retain at least one real menu-entry
route. Original player data is unchanged.

## Phase 3 — Broad level sweeps and meaningful progress

Generate an initialization case for every discovered effective level. For each
eligible case, progress through bounded stages: load, intro, chooser, active
board, gameplay, outcome, reward, exit, and subsequent entry where applicable.
Record unsupported stages and case-specific expectations explicitly.

Add a simple deterministic policy for ordinary boards: select valid packets,
plant in legal cells, collect resources, and advance recognized dialogue.
Conveyor and special modes use separate policies. An unknown prompt or mechanic
creates a blocked obligation with evidence, not an endless A-button loop.

Track native stage transitions, objective/wave changes, entity actions, accepted
inputs, and simulation progress. Rendering frames and process liveness alone
cannot prove progress. Use stage-specific budgets; legitimate pauses, intros,
and timed advice must not be mistaken for deadlocks. Log the last meaningful
state and pending expected condition on timeout.

Distinguish real wins/losses from forced outcomes. A forced win can exercise a
reward transition but does not establish wave, combat, objective, or boss
coverage. Add win/reward/map return, loss/retry, pause/resume, exit/re-entry,
save/reload, and chained-level routes where applicable. Include negative
conditions such as unavailable resources, invalid placement, and declined offers.

**Acceptance:** `all-level-load` attempts every planned level or reports why it
cannot. One crashing case does not stop independent cases. A sustained frame
loop with no expected progress is reported. Gameplay completion remains a
separate metric from initialization and assisted transition success.

## Phase 4 — Mechanic, UI, and interaction coverage

Maintain authored scenarios alongside generated cases. Prioritize features
without evidence and cases that cover several untested features. Expand the
existing tutorial plan instead of duplicating its checkpoint catalog.

| Family | Required behavior to exercise |
|---|---|
| Plants | Legal/illegal placement, attack or support behavior, damage/death, shovel, Plant Food, manual activation, upgrades/transformations where present. |
| Zombies and bosses | Spawn, movement, attack, damage/death, native abilities, relevant status effects, boss phases and summons. |
| Board mechanics | Railcarts, launchers, water/tides, ice, portals, power tiles, conveyors, cauldrons, and other discovered board modules. |
| Modes and objectives | Ordinary waves, timed/survival, Last Stand, Vasebreaker, I, Zombie, and other modes actually present; success and failure conditions. |
| Menus and screens | Profiles, settings, maps, quests/events, Almanac, store, Zen Garden, Arcade, dialogs, empty/disabled states, confirmation and return paths. |
| Tutorials and input | First-play/replay prompts, action-gated advice, gesture acceptance, controller focus, held-button transitions, and unavailable/empty-stock cases. |
| Lifecycle | Repeated retries, level chains, save/reload, surface recreation, and supported suspend/resume. Exercise platform lifecycle on the relevant packaged target. |

Verify native consequences: a projectile spawned or hit, a plant removed, a
resource spent once, a boss phase changed, or a tutorial accepted its action.
Merely spawning an entity grants construction coverage, not ability coverage.
Use compatible environments for entities and label synthetic combinations;
invalid sandbox combinations must not be presented as broken shipped levels.

Add bounded combinations where interaction matters, followed by seeded
state-aware exploration that favors new states/features. Start with meaningful
pairs and known risky sequences instead of a Cartesian product of all content.
Record action traces even with a fixed seed; threads and clocks can prevent
bit-for-bit replay. Mark flaky results and preserve every failing attempt.
Keep a normal-rate confirmation lane for accelerated or synthetic findings.

**Acceptance:** every inventory feature has observed evidence or an explicit
gap. Scripts verify representative special actions, outcomes, and controller
routes. Co-op obligations integrate with the separate co-op plan when that
feature is implemented; solo passes do not certify concurrent input.

## Phase 5 — AOT and host-service completeness

- Keep static seed verification, scanner regressions, and native function
  probes ahead of packaging. Expand structural discovery when a crash exposes
  a missing switch/indirect-target pattern; avoid a growing address-only fix list.
- Run exploratory scenarios under the instrumented desktop JIT where the
  scenario interface is supported. Record module-relative destinations and
  exact library hashes. Do not assume the existing AOT probe can use JIT
  unchanged; add and validate that adapter explicitly.
- Aggregate JIT and AOT-dispatch-miss hints with source case IDs. Review and
  validate destinations, rebuild through the normal build path, and rerun AOT
  scenarios. Never enable JIT fallback in AOT acceptance to hide a miss.
- Audit host services and hooks, classifying real implementations, intentional
  offline behavior, partial implementations, and unexpected placeholders.
  Add strict audit-mode findings for unsupported calls and suspicious fallback
  paths. Approved offline behavior needs documented semantics; do not fail all
  intentionally unavailable network operations indiscriminately.
- Correlate each stop with backend, guest PC, module offset, service, stage,
  hook state, and case trace. Add native regressions for isolated defects and
  broader gameplay regressions for the original trigger.

**Acceptance:** demonstrate that an old known-bad guest is rejected by the
appropriate test, and a fixed guest passes it. Wrong-library hints/fixtures
are rejected. JIT success, seed presence, and executed AOT behavior are reported
as different evidence; a dispatch entry alone does not prove correct execution.

## Phase 6 — Speed, isolation, and resource control

Measure startup, loading, simulation, rendering, and teardown costs before
choosing optimizations. Remove avoidable frame pacing where supported and use
a modest rendering surface for broad sweeps. Keep representative 1080p/4K
checks for layout/rendering; smaller surfaces do not establish visual coverage.

Preserve ordinary simulation increments. If acceleration requires virtual time,
route relevant clocks consistently and validate worker waits, animations,
scripted timers, and input holds. Do not increase the time delta blindly or
skip render callbacks required for game behavior. Compare native milestones
against normal-rate runs before enabling a speed mode by default.

Start with one worker. Increase concurrency only after measuring memory, CPU,
GPU, storage, and cross-process isolation. Separate writable profiles, working
directories, ports, logs, and environment per worker. Record actual throughput
and resource peaks rather than promising a speedup.

Before launch and as the run grows, check free space on repository, configured
work-root, and TEMP drives; aggregate budgets when they share a volume. Include
OBB copies, worker count, retained builds/packages, logs, screenshots, and crash
evidence. Prefer canonical OBB/startup reads. Any necessary private input copy
belongs in owned ignored scratch and is removed after use.

Use per-case `try/finally` for profiles, OBB copies, raw frames, unpacked package
data, temporary probes, and AOT variants. Add supervisor and next-run recovery
for cleanup that `finally` cannot perform after a hard kill. Verify absolute
containment, reparse points, process ownership, and inactivity before deletion.
Never clean active runs or the currently retained deployment package.

Bound evidence retention: keep concise passing results, selected failure
screenshots, bounded logs/traces and optional capped dumps. Delete raw frames
after saving evidence. Report cleanup failures and halt new work before disk
exhaustion. Prune only inactive regenerable scratch; retain final reports and
failure evidence until an explicit retention policy permits removal.

**Acceptance:** no cross-case profile writes, artifact collision, silent log
truncation, or unchecked growth. Cancellation and hard-kill recovery remove
owned scratch while preserving evidence. Acceleration matches selected
normal-rate behavior, and configured concurrency fits measured resource budgets.

## Phase 7 — Reports, triage, and regression gates

The first page of `report.md` must answer: what ran, what failed, what remains
untested, whether execution finished, and which exact artifacts were tested.
Show elapsed time, throughput, resource peaks, assistance/speed mode, and
remaining cases. Keep detailed data in linked JSON and per-case evidence.

Report coverage with explicit denominators: discovered records; reachable and
unknown levels; levels attempted/initialized/played/completed; mechanics
constructed/activated/verified; screens and transitions verified; and
first-play/replay variants. Keep excluded, blocked, timed-out, flaky, cancelled,
and not-run obligations visible. Never turn the executed subset's pass rate
into a claim of full-game coverage.

Group failures by backend and likely cause, such as module hash + fault offset
or unsupported service + relevant context. Preserve distinct assertions and
sample repro cases; a shared program counter does not always prove one root
cause. Export a small rerun manifest and hint set for each group. Mark new,
known, fixed, and inconclusive findings against a matching baseline; do not
reuse prior passes across changed input fingerprints without an explicit policy.

Define suites:

| Suite | Purpose and execution |
|---|---|
| `smoke` | Bounded startup, ordinary gameplay, controller action, and transition regressions; establish a measured short budget. |
| `all-level-load` | Every discovered effective level's load/initialization obligations, with explicit reachability/setup gaps. Detached execution. |
| `mechanics` | Authored feature, tutorial, mode, and host-service scenarios. Detached when above the short-run budget. |
| `full` | All broad level, mechanic, menu, outcome, and transition obligations with defined seeds and total budget. Detached execution. |
| Targeted rerun | Cases selected from a previous failure group, with old/new artifact provenance and fresh evidence. |
| Xbox acceptance | Installed identity/version, representative actual gameplay and transitions, graphics/input/lifecycle, and memory evidence on connected hardware. |

Keep existing static/native build gates mandatory. Add a stable measured smoke
gate after it is reliable; run broader sweeps independently rather than making
every edit wait for a full campaign. A local scheduler or CI with the assets
and graphics support can run overnight suites without a model. A headless CI
agent lacking those prerequisites must report blocked execution.

Xbox package identity, signing, retention, and automatic deployment follow
`AGENTS.md`. After a successful Xbox rebuild, deploy the verified package when
the existing connected console is active and reachable unless instructed
otherwise; verify installed identity/version and report deployment outcome.
Associate desktop evidence with artifact hashes and console evidence with the
installed package. Passing desktop tests cannot certify Xbox One, memory
limits, CPU compatibility, packaged storage, or presentation on their own.

**Acceptance:** a later AI turn can triage the summary and a small set of
linked evidence without rereading the full logs or original conversation.
Regressions are reproducible with a script, coverage gaps remain visible, and
build/deployment gates distinguish test failures from incomplete infrastructure.

## Delivery order and final acceptance

1. Deliver Phase 0, including the `dev.ps1` `audit-game` entry point, with
   existing short routes and failure-injection workers. Establish detached
   execution and report handoff before any long sweep.
2. Deliver inventory and reliable scenario entry. Publish the initial coverage
   denominator and setup gaps before claiming broad compatibility.
3. Run the first full level-load sweep in the background. Analyze it on a later
   turn and turn failure groups into focused regressions.
4. Add gameplay policies, mechanic/UI scenarios, and outcome transitions in
   batches prioritized by uncovered features and historical crashes.
5. Expand JIT discovery/AOT acceptance and host-service instrumentation. Measure
   safe acceleration and worker concurrency after baseline behavior is stable.
6. Add recurring execution, baseline comparisons, and optional verified local
   AI completion integration. Maintain the manual resume workflow throughout.

The implementation is ready when long runs finish without an active AI turn,
leave recoverable incremental and final reports, and can be cancelled/resumed
safely; every discovered level and feature has evidence or an explicit gap;
known failures are caught before deployment; and representative console
verification remains tied to the actual installed build. No claim of exhaustive
interaction coverage is required or justified.
