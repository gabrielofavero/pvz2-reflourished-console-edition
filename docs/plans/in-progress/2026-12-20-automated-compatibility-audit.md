# Automated compatibility audit implementation plan

Status: **In progress. The content smoke campaign supersedes exhaustive level playthroughs.**
Created December 20, 2026. Updated December 27, 2026.

## Content smoke campaign

Use `run-audit` from `dev.ps1` to start or resume the full content smoke campaign
with terminal progress, or `audit-game -Suite content-smoke` for scriptable
or focused runs. Ctrl+C requests a durable stop. Restart keeps the previous
report and creates a fresh run. The older
`all-level-load`, `all-level-play`, `mechanics`, and `full` suites remain
available for targeted investigation and historical comparisons. The phase
records below describe that earlier work.

| Obligation | Discovery rule | Runtime evidence |
|---|---|---|
| World level | Unique native level IDs linked from the campaign world maps, including tutorial and hidden worlds. The main Travel Log map is included. The `travellog_*` event/replay maps are listed separately. | Exact native board ID followed by at least 10 real seconds of continuous, unpaused active gameplay. |
| Minigame | One representative for a repeated, identified native minigame module or Arcade mode. Endless Arcade variants get their own representative. Map nodes without a known mode identity retain their individual level cases. | Same 10-second observation, with every grouped level ID listed under its representative. |
| Plant | Every distinct native `TypeName` from effective plant definitions, including specialized `PlantType` subclasses. Retain source records, aliases, framework, and home world. | The native placement registers at the selected empty cell and the board remains active for two more seconds. Plant Food evidence records consumption, confirmed inapplicability, or a specific unverified outcome. |
| Zombie | Every distinct native `TypeName` from effective zombie definitions. Retain aliases and source records, including level-local variants. | The native registry resolves the type, the spawn returns an instance, and the board runs for `-ZombieSeconds` (default 3). The disposable probe session clears the board's entities at batch teardown. |

The December 27 canonical inventory decoded 4,714 effective RTON files and
found 4,374 level definitions. The smoke plan contains **613 individually
selected world levels, 13 minigame representatives, 676 plant IDs, and 2,644
zombie IDs** across 20 campaign maps. It also retains 27 unresolved world
references and 12 zombie registry or fixture dependencies. A type with no
unique global registry definition is a fixture gap.
Aliased or customized records sharing a native type name remain visible in
the inventory. A passing global type case covers the globally resolved type.
Terrain-dependent plants, scripted zombies, and mode-specific setup may need
additional fixtures. A plant's permanently disabled native Plant Food capability
establishes inapplicability. Missing data or a refused activation leaves Plant
Food unverified while retaining placement evidence.

The silent desktop probe issues bounded, layout-checked native operations and
activates required intro/seed chooser controls directly when the level presents
them. Each result records the native action and measured window. Four level
checks or up to ten entity checks can share a guest boot. The runner retries
unfinished obligations in independent probes after a partial batch. A batch
fault retains its evidence even if a later singleton passes. `coverage.json`
contains each obligation and its source records, and `report.md` summarizes
outcomes. Separate controller, AOT/JIT, and Xbox acceptance evidence still
applies. See the terminal commands in the [build guide](../../building.md#content-smoke-campaign).

With three-second zombie windows, the executable plan budgets 15,508 seconds
of active observation and about 492 guest boots before retries. Representative
cold boots took about 51–56 seconds to reach the title. Allow roughly 14–20
hours on this PC if batches generally succeed. Mode-specific setup, native
faults and individual fallback attempts can add time. The initial calibration
takes about five to seven minutes including input preparation.

For independent sessions, use three parts for `-Focus worlds`, one run each for
`-Focus minigames` and `-Focus plants`, and four parts for `-Focus zombies`.
`-Part` and `-Parts` partition a focus deterministically before batching. All nine
reports together cover the same inventory obligations as the single campaign.
Keep the same frozen inventory and part count across a focus. World levels and
zombie families are ordered by their inventory world when available. A part's
report records its scope, cold-boot count, and observation budget. Plant placement
and Plant Food share the plant run and retain separate results.

The audit runner now has `scripts/compatibility-audit.ps1`, the `audit-game` development
command, and a Python 3.10+ Windows supervisor. See the
[build guide](../../building.md#detached-compatibility-audits) for its current
supported scope and `tools/test-compatibility-audit.py` for silent failure
injection. Deterministic seed injection, concurrent workers,
and exhaustive mechanic suites remain later-phase work and report blocked.
Phase 3 now supports inventory-driven level-load and gameplay sweeps.
The smoke catalog currently verifies menu transitions and board entry;
ordinary gameplay completion is not established by the default routes.
Survival across the end of an AI turn requires a real run and subsequent-turn
inspection; launcher-exit survival alone does not complete that acceptance.

Runner acceptance follow-up: recovery now retries the Windows run lock for
up to three seconds after supervisor exit and rereads state under the lock,
preserving a concurrent recovery's terminal result. A silent subprocess
regression verifies lock contention and the state recheck. The earlier
integration attempt also rejected source changes during execution as designed;
rerun integration with stable sources before marking acceptance complete.
The real replay survived AI turn end and finished with two failed menu routes;
the evidence identified missing ANGLE sidecar DLLs in the pinned execution tree.
The runner now pins those dependencies, and snapshot publication uses Windows
ReplaceFileW with delete-sharing readers after an integration run exposed
MoveFileEx access-denied failures. Targeted regressions pass; full integration
and real replay acceptance still require terminal reports from the corrected run.

Phase 1 now has `tools/content_inventory.py`, bounded format readers, a v1 JSON
schema and synthetic regression fixtures. It reads the canonical OBB/startup
without extraction and publishes effective records, override provenance, stable
case IDs, reference resolution, candidate feature obligations and explicit gaps.
The initial generated report is under ignored `out/content-inventory-phase1/`.
Inventory is static evidence only; scenario entry and broad runtime coverage
remain unimplemented. Numeric resource IDs and non-RTID entity strings still
need semantic resolution; duplicate keys and unclassified objects stay visible.
The initial canonical-input execution found 4,714 effective RTON files, 4,332
level records, 308 candidate features and 55 startup overrides. It retained 54
parse errors, 66 level files without an available definition, 218 duplicate
aliases and 7,631 unresolved/ambiguous references. These counts are discovery
evidence, with zero runtime coverage; the generated inventory passed its v1 schema.

Inventory execution now uses `audit-game -Suite inventory` with the same durable
receipt/status/cancel/resume contract as replay audits. It freezes canonical
archive and Zstandard dependency hashes, publishes extraction/mapping progress,
and retains compact JSON plus a concise summary in per-attempt evidence. Runtime
coverage stays zero; extraction errors fail the discovery task without discarding
its records. The standalone CLI is for bounded fixtures. This closes the earlier
canonical regeneration timeout's need for supervised execution. A synthetic
detached inventory regression passes. The latest integration report exposed
Windows error 1175 and brief missing snapshots during replacement; bounded
retry now covers both. Full integration acceptance still requires a passing
terminal report; Phase 2 scenario entry remains unimplemented.
The bounded full regression attempt reached its 115-second limit. It also
identified a resume-time Git console-control exit; fingerprint subprocesses
now run without a console, and the focused cancellation/resume regression
passes. Continue full regression acceptance through the detached integration
case rather than increasing a foreground wait budget.

The subsequent detached integration run `20261221T210317Z-dda105b1de`
completed successfully: all 13 runner regressions passed. Canonical inventory
run `20261221T210302Z-01615bbe17` completed with 54 extraction errors and
preserved its coverage report. Investigation split those errors into 30 RTID
object-key encodings and 24 duplicate-key ambiguities. RTON object keys now
support the same named, numeric and null resource-reference encodings as values;
the inventory follows resource references appearing as keys as well as values.
All 30 affected canonical records decode with the fix, recovering 30 level
definitions; their bytes match the previous inventory's per-record hashes.
Five silent inventory regressions pass. Duplicate-key ambiguities remain errors
until their semantics can be established. Re-run canonical discovery to publish
the updated denominator; real controller replay acceptance remains pending.

Phase 1 delivery: canonical run `20261221T211309Z-6f55b1ef85` completed with
4,714 effective files, 4,690 decoded files and 4,362 level records. Of its 24
duplicate-key errors, 21 files decode when duplicate values are identical;
hash-matched targeted verification recovered 11 additional level definitions.
The three conflicting records remain explicit extraction errors (`IgnoreMouseInput`,
`BaseDamage`, and `#comment`). Inventory v2 records these findings, explicit
WorldData map nodes, map-list flags, quest and scheduled event references, level
transitions, named entity and UID references, individual entity/module
obligations, unavailable-level case IDs, and evidence-backed reference status.
Every runtime milestone remains untested, unverified native module support and
reachability remain unknown, and no static exclusion is asserted without evidence.
Seven inventory regressions and the detached inventory fixture passed, and both
the v2 fixture and prior canonical v1 report validate against the schema.
The final canonical v2 run publishes the updated denominator and remaining gaps
through the detached audit supervisor. The initial smoke run
`20261221T211312Z-acc84ee65d` retained one passed route and was blocked by a file
sharing violation during scratch cleanup; this remains a separate acceptance gap.

Phase 2 implementation: `audit-game -Suite scenario` uses the same durable
supervisor, the v1 authored catalog and fixture schema, and the desktop probe's
explicit `scenario-v1` mode. It checks unique decoded level IDs and archive
provenance, imports legacy controller routes, and validates bounded stages
before launch. The probe queues native level transitions between frames and
asserts the actual board ID, dimensions and captured native UI. Direct entry
is assisted initialization evidence only; the controller path remains intact.
The shipping host has no new scenario control entry point.

Native investigation of libPVZ2 SHA256
`d3ceccfaba3b6949f5778860d011b4f16bffd26db151f5f06b4bef07a68b5d15`
(baked library `4bd6efeb0f03174e44bdc252f579bb8e32b29becd1606c3f982a3b0ff701382a`)
identified the map launch tail call at `+0x7aaf1c`, the native development
command call at `+0x11cccac`, and their transition routine `+0xcad7cc`.
The routine receives the manager in x0, a libc++ narrow string reference in
x1, and entry mode in w2. The native map path invokes mode zero, the development
command uses mode one. The probe uses mode zero, checks the existing pinned
GNU build ID and routine prologue, confirms translated dispatch availability,
and obtains the initialized manager through the native singleton slot at
`+0x2512458`. It calls on the main thread between frames from a stable title/map
UI without a live board. Runtime acceptance of that lifecycle is pending.

The representative IDs are `egypt6`, `tutorial1`, `egypt8`, `egypt25`, and
`egypt18` from the usable canonical v1 inventory. The catalog also includes the
existing settings and day-two controller-entry predicates, and a fresh-save
onboarding candidate. Explicit first-play/replay comparison, unlocked and
constrained profile generation, and native configuration of seed, loadout,
progression, tutorial, resources and environment remain setup dependencies.
The final v2 canonical inventory run `20261221T212926Z-c135a3e414` was blocked
by a duplicate `kind` argument for an unresolved entry reference. Phase 2's
inventory prerequisite exposed this defect; the finding now retains its
original entry kind and has a regression. The canonical v2 denominator still
requires regeneration. Bounded scratch cleanup retries transient Windows
sharing errors. Four scenario catalog, seven inventory and two focused runner
regressions pass. The rebuilt silent probe accepts the authored route format
and rejects mismatched IDs, unsafe IDs and invalid entry screens in parser checks.

Phase 2 acceptance follow-up: run `20261221T222208Z-0f1c9b37db` stopped all
eight executable cases before startup and retained four explicit fixture
dependencies. Its failure was shared infrastructure: the rebuilt probe used
repository-generated RFLib hook API addresses from a different translation.
The matching cached guest places `A64HookFunction` at `0x5a0002b14814`, whereas
the repository header used `0x5a0002b149dc`. The guard passed but the hook
self-test failed at the mismatched entry. `scripts/build-audit-probe.ps1`
now regenerates private headers from the existing guest metadata using the
shared header generator and verifies the candidate before publication. The
corrected probe passes the guard, host call, hook replacement and trampoline
self-test. Shared audit preflight rejects the previous probe and accepts the
corrected pair before running any cases. Historical hard-linked probe copies
from older runs could change during rebuilding; their recorded hashes remain
the source of truth. The supervisor now retains independent verified copies
and the mutation regression passes. The representative runtime cases still
require a corrected detached run.

Corrected run `20261221T222833Z-0e5e2e24ac` verified the settings round trip
and its worker independently verified real controller entry to `tutorial2`
with the first seed selected. The supervisor preserved the former pass but
interrupted the latter attempt during worker scratch deletion: artifact sizing
enumerated a file which disappeared before its stat call. The runner now
samples each file once, tolerates disappearing files and directories during
sampling, and persists an already-published worker result before cleanup or
when recovering a terminated supervisor. Genuine access failures remain
blocking. A targeted disappearing-file regression, a published-result
recovery regression and the crash/timeout/continuation regression pass.
Direct initialization and progression variants remain pending.

The bounded ordinary-level run `20261221T225342Z-6a85ed28af` reached the
title but rejected the loader before issuing a request. The original function
prologue is displaced by a baked mod hook at `0x5a0000e697cc`. The cached image's
five dispatch instructions and original prologue at trampoline `0x5a0002f72e80`
were checked against its generated hook metadata. The probe now validates
either the original entry or the matching baked dispatch, checks translated
trampoline/replacement coverage, and calls the normal entry so the installed
hook is respected. Specific lifecycle, ABI and callback failures are reported.
All 66 files of the day-two checkpoint retain their frozen SHA256 hashes.

The corrected bounded ordinary-level run `20261221T225706Z-d26139a710`
completed and passed. The normal hooked native transition requested `egypt6`;
the board reported the matching ID in phases 1, 3 and 4 and captured its
narration UI, yielding `initialized/egypt6`. No guest fault, dispatch miss,
undefined instruction or breakpoint was reported. Both runtime request and
initialization counts were one, and the case's scratch cleanup finished. A
native callback fault after a request is classified as a case failure so
independent levels remain eligible. The representative tutorial, conveyor,
boss and special-objective checks and first-play/replay fixture obligations
remain open pending the detached acceptance reports.

Representative run `20261221T225931Z-6294de18b0` finished with six passed
cases, two timeouts and four explicit fixture dependencies. Native direct
initialization passed for `egypt6`, `egypt8` (conveyor), `egypt25` (boss) and
`egypt18` (special objective), and both controller routes passed. Direct
`tutorial1` reached its phase-four native Tutorial Choice dialog; the
generic initialized predicate lacked that UI case. The authored tutorial and
replay scenarios now explicitly assert the matching board, phase, choice
dialog and Play Through focus. The tutorial case additionally verifies
controller entry to gameplay; the replay case ends at the initialization UI.

The fresh-save route created the welcome profile and reached the mod's skip
confirmation. Read-only inspection of the owned probe found native callbacks
`libRFLib+0x3bac04` and `+0x3b75c4`. The cached baked library SHA256 is
`9be4b844e6b3c1f61096a2891801b7245700c9a59ddd91c17fce618b120a237a`;
both callbacks have translated entry points and matching native instructions.
The desktop-only build selects that BASE delegate pair by hash, while the
shipping R02 host keeps its original offsets. The onboarding route explicitly
allows the recognized profile list or title after the confirmation, using B
only when needed and then requiring title and tutorial choice.

The catalog folds first-play fixture generation into the fresh onboarding
case and validates the replay checkpoint's saved level `tutorial2` before
allowing a request for `tutorial1`. This same checkpoint entered Tutorial 2
through the native title Play controller route in the representative run.
Read-only `PlayerInfo` progression evidence retains the saved level and raw
tutorial flags before and after each disposable scenario, without player
names or identifiers. This records a progressed-checkpoint replay and an empty
first-play fixture; generic level completion flags and new checkpoint
generation for unlocked or constrained variants remain explicit dependencies.

Focused checks using previously verified guest artifacts reached fresh native
player creation and the correct skip confirmation, producing an empty
tutorial flag list. The progressed-checkpoint replay requested `tutorial1`,
observed board phase one, and saved `tutorial1` with its prior raw tutorial
flags `[23, 22]` intact. Both checks exhausted their deliberately short time
budgets, so their partial results are retained without a pass. A short
supervised replay `20261221T231720Z-8bfdd6d54d` exhausted its budget while
hashing input binaries, before testing gameplay. A subsequent 640×360
diagnostic did not reach title within its short budget and grants no coverage.
The fresh scenario now uses explicit native focus/active-control assertions
for onboarding, leaving existing imported routes' settling checks intact.
The subsequent durable run `20261221T232834Z-e042f8e9c6` formally passed
the replay scenario. Its checkpoint saved `tutorial2` before the native
request and `tutorial1` afterward, retaining raw tutorial flags `[23, 22]`.
The fresh attempt reached native onboarding and the actual opening board
`intro1`; the older route expected the wrong destination and was cancelled.
Read-only observation of that run recorded the real 9-by-5 board, 50 sun,
zero Plant Food, and an empty tutorial flag list. The corrected authored
route requires the native `intro1` board, initialized geometry, an observed
intro phase, initial resources and a newly created save with empty tutorial
flags. The bounded real worker validation
`out/phase2-focused-validation/verified-fresh-20261221T233724Z/result.json`
passed all nine milestones and the native save assertions. It retained the
replay run's verified guest inputs and used the rebuilt desktop probe.

**Phase 2 representative acceptance:**

| Obligation | Verified evidence |
|---|---|
| Ordinary, conveyor, boss, special objective | `egypt6`, `egypt8`, `egypt25`, `egypt18` initialized in `20261221T225931Z-6294de18b0`. |
| Tutorial | Direct `tutorial1` initialization and native Tutorial Choice focus passed in `20261221T232834Z-e042f8e9c6`. |
| Wrong/missing ID | Compiled/native route validation rejects mismatched IDs; inventory preflight blocks unavailable or ambiguous IDs. |
| First-play and replay | Fresh `intro1` with empty flags; replay `tutorial2` to `tutorial1` with flags `[23, 22]`. |
| Real controller entry | Settings round trip and title-to-`tutorial2` passed in `20261221T225931Z-6294de18b0`. |
| Original data | All 66 source checkpoint files retain their frozen SHA256 hashes. Fresh profiles and replay writes are disposable. |

The runs used matching guest and canonical archive identities, with probe
revisions recorded per run. These are representative initialization and
native progression results. The constrained scenario declares natural sun
and Plant Food preconditions; the day-two title entry already observed
phase five, 50 sun and zero Plant Food. Unlocked fixture generation still needs
verified native progression after Skip Base Game and is reported blocked.
Arbitrary seed, loadout, progression,
tutorial, resource and environment injection remain explicit setup dependencies.
The separate tutorial gameplay action remains a later runtime obligation.

Phase 3 delivery: `all-level-load` and `all-level-play` generate stable cases
for the complete inventory, including explicit unavailable-definition cases and
ambiguous or unsafe native IDs. With no `-InventoryFile`, the same detached
supervisor regenerates canonical v2 metadata, freezes its provenance and expands
the run manifest before runtime entry. Static extraction findings remain visible.
Representative cases are ordered first, and local setup or gameplay policy
blocks and individual guest failures preserve independent case eligibility.
The generated-plan, provenance, unavailable-record, and idle-progress regressions
pass. The rebuilt development-only probe passes its guest/hook self-test and
validates the authored scenario routes. Existing crash/timeout continuation and
worker-result recovery regressions also pass.

The optional gameplay sweep uses ordinary and conveyor policies driven through
the native controller adapter, including enabled seed-chooser selection, native
packet readiness and placement predicates, pickup collection, accepted plants,
observed cell removal, resource state, pause/resume, real outcomes, reward exit
and retry. Special objectives require an authored policy. Pending stage and
native progress evidence survive timeout. Input-only activity and frame count do
not grant gameplay progress. No forced outcomes are included. Existing and new
controller routes supply pause/resume, declined exit/restart, attempted invalid
placement, unavailable seed and exit/re-entry candidates. The gameplay policies
and authored candidates still need real behavioral acceptance, and wave/objective
counter telemetry, verified save/reload persistence, and specific chained-level
expectations remain explicit gaps. Initialization and natural completion remain
separate coverage metrics. Full sweep results are reviewed through the durable
status/report handoff after the supervisor finishes; static discovery is not
compatibility evidence.

A bounded ordinary-play attempt `20261222T003437Z-697b05190f` confirmed
launcher startup and exhausted its 115-second total input-preparation budget
while hashing the cached guest DLL on the saturated repository drive. No probe
was launched and no gameplay coverage is granted. A separate canonical-v1 plan
verification generated all 4,398 obligations (4,362 level records and 36
unavailable definitions), with 3,424 executable and 974 setup-blocked cases.
Both generated suite grammars passed the compiled probe's validation. The next
full sweep regenerates canonical v2 in the same durable supervisor and uses a
larger I/O-aware runtime budget. This is the first full sweep, with its runtime
acceptance still pending.


Phase 3 canonical v2 discovery in run `20261222T003743Z-91a91014e9`
finished and froze 4,373 level records, 25 unavailable level definitions, 6,246
feature candidates and 1,822 unmapped feature candidates. It decoded 4,711 of
4,714 effective files, retained three conflicting extraction errors, 277
duplicate level identities and 3,498 unresolved references. The detached
supervisor expanded to 4,399 total cases including its discovery case and is
executing the full load sweep. Source and binary provenance remain recorded per
run. This discovery does not grant runtime feature coverage.

Phase 4 delivery enables `audit-game -Suite mechanics` with the existing
controller probe, the versioned mechanic catalog and an assertion-bound feature
matrix. It imports all existing tutorial and confirmation routes, screen routes
including manual gaps, and selected Phase 2/3 scenarios. Additional assisted
lesson candidates preserve the original native gameplay preconditions rather
than inventing profile state. A seeded policy selects a bounded set of ordinary
and conveyor candidate levels by uncovered static tags, and reversible
controller exploration favors new asserted states without joining ambiguous
Back paths. Authored combinations exercise placement followed by pause/resume
and repeated restart. Independent normal-rate repeat cases flag inconsistent
outcomes. Evidence distinguishes construction, activation, transition and
behavior; exact native milestones or recorded real outcome events are required.
Missing checkpoints, individual unbound feature/ability telemetry, unsupported
mode predicates, reward pickup, save/reload, Xbox lifecycle and the separate
[co-op plan](../to-do/2026-12-20-two-player-co-op.md) remain explicit gaps.

The canonical v2 mechanic plan enumerates the complete 6,246-feature denominator
and 60 behavior requirements across seven families. Native entry initialization
cannot grant ability evidence. New synthetic regressions cover inventory
completeness, partial/malformed evidence, generic native board attribution,
confirmation inconsistency, reproducible exploration, frozen input provenance
and serialization behind an existing audit. The existing scenario and inventory
regressions also pass. The mechanic supervisor supports `-PlanOnly` for static
review and `-AfterRunId` to wait for a predecessor to finish without overlapping
guest workers. Queued runs use independently verified frozen controls, authored
route bytes and exact input identities; the Phase 3 active artifacts remain
intact. Real gameplay and console acceptance will be tracked in the detached
runtime report. This phase creates no new shipping package.

Phase 5 extends the desktop probe with immediate guest PC/LR, service,
unsupported-call, offline, partial-service, hook and dispatch-stop records.
Unsupported and fault records fail the case, and a killed worker retains
complete emitted lines. The audit report counts distinct host findings and
the evidence collector correlates stops with stage, last action, final hook
count, exact guest DLL/image identity, library-relative offsets and case IDs.
Offline Android/Google Play/cloud/reminder/Synergy/Crashlytics behavior and
partial logging/trampoline-protection semantics are documented in the build
guide. This instrumentation is compiled out of the shipping host.

`tools/aot_audit.py` creates library identities, collects recorded AOT and
JIT destinations, groups and merges findings and exports explicitly selected
reviewed hints. It validates exact library hashes and aligned file-backed
executable destinations against the actual baked build inputs. The normal
guest build includes reviewed offsets in the required dispatch gate; legacy
unverified hint files require an explicit opt-in. The existing 23 scanner
regressions and native preflight remain mandatory. Older guest identities
reconstructed from matched executable bytes are labelled accordingly.

The development-only JIT bridge uses ScarletNX's lazy compilation service
with the existing translated seed entries and the shared controller/scenario
interface. It is loaded only by an explicit JIT route mode. JIT callback
lookups, executed JIT destinations and normal AOT passes are separate evidence;
the AOT route has no JIT fallback. The detached supervisor freezes the bridge,
dependencies, guest identity and executable ranges and requires a native
bridge self-test. AOT and JIT acceptance still require separate actual cases.
Full host-service behavior and the earlier broad sweep remain pending. The
existing crash-preflight document retains the old-known-bad and fixed native
switch regression evidence.

The Phase 5 focused checks passed the three evidence regressions, all 23
scanner, eight scenario-catalog and nine mechanic-catalog regressions. The
rebuilt probe passed guard, host-call and native hook/trampoline tests against
the cached guest. Publication to the default probe was denied while earlier
artifacts were in use, so the verified development probe was published as
`aotprobe-phase5.exe` alongside the existing one. The five cached ELF
executable segments match the frozen guest image; the reconstructed identity
and incremental findings export are under `out/phase5-aot/`. Earlier runs did
not emit Phase 5 service records, so their empty findings do not establish
service coverage. The development-only bridge and runtime checks are tracked
separately from console package acceptance.

The pinned ScarletNX bridge built successfully and its silent native test
confirmed an initially empty dispatch slot was populated by lazy translation
and executed an ARM64 function returning 42 at the expected guest return PC.
Bridge SHA256 `ef549ca6cb91b08ed1cd806fcb0d5524ba482efd84c5547f3170b0b25ba52ea3`;
probe SHA256 `be27b3e2bd1fe0dee7016875e1dc71da988fb47fe0f33e6a263b3b1fdc341bd6`.
Representative AOT and JIT routes are queued serially after preceding work
through the durable supervisor. Full guest JIT-route behavior and discovery
of a live missing destination remain runtime acceptance obligations.

Phase 6 introduces Windows job accounting for per-attempt CPU time, peak
private commitment, I/O transfer counters and active process identities.
Available system memory/commit and per-volume disk headroom are sampled, with
optional enforced job commitment limits. WDDM performance counters sample GPU
engine utilization and dedicated/shared memory for the owned job's PIDs when
available. Captures distinguish missing GPU instances and unsupported counters
from measured values. `performance.json` aggregates execution-only throughput
and resource peaks, while each case retains its own measurements, preparation
costs and native timing evidence. These are sampled metrics and do not assert
physical disk throughput or concurrent worker capacity.

The desktop probe measures guest image/preflight, initial surface, loading and
route milestones, frame input/queue/draw/capture, ANGLE swap, pacing time,
expansion reads/decompression and teardown. Normal pacing remains the default.
The explicit 640x360 surface and experimental `-Pacing unpaced` mode retain
real clocks, native calls and rendering and omit only the desktop present
sleep. Unpaced runs require the updated probe's capability acknowledgment.
`tools/audit_performance.py` compares completed, provenance-matched runs at
one changed surface or pacing parameter and checks native milestones before
granting representative behavioral equivalence. The comparison cannot establish
identical simulation or complete visual coverage.

Every attempt uses isolated TEMP/TMP and application-data paths in its owned
scratch, avoiding cross-case cache and profile writes. Canonical OBB paths
remain direct reads; known private copies and pending pinned artifacts are
reserved against remaining artifact headroom before allocating them. Retained
files count against the budget, and terminal evidence is checked for growth.
Explicit startup archive overrides avoid copying the fixture archive twice.
The supervisor reuses unchanged log observations, preserving timeout semantics
and reducing unnecessary reads. Existing verified package and pinned run
artifacts remain available. Concurrent guest workers remain blocked until
measured resource and cross-process isolation acceptance.

The Phase 6 probe was built and its native guard/host-call/hook verification
passed (`aotprobe-phase6.exe`, SHA256
`028ed08c505b3c618eb5ea0f9c2dd09bfc7507682a320c2215ed120fda262197`). The PC
then froze and rebooted. Owned-process identity checks recovered the interrupted
level sweep at 5 passed, 27 failed and 4,367 not run; the queued mechanic and
Phase 5 scenario runs were also recovered as interrupted. Completed evidence
and pinned inputs were retained and disposable scratch removed. The bounded
post-reboot regressions passed all three comparison cases and five runner
cases (private attempt environment, job accounting, copy and disk budgets,
crash/timeout continuation and explicit log flood handling). The earlier
isolation run also completed with two successful measured attempts. The next
validation uses bounded one-worker normal and experimental game routes with
an enforced case memory ceiling, avoiding restart of the multi-day sweep
until the resource baseline is available.

Phase 7 adds the complete `full` campaign over the frozen inventory, selecting
one combined load-and-play obligation for every effective or unavailable level
definition and every authored/generated mechanic/UI route, including the
remaining scenario catalog. This preserves separate initialization, gameplay,
outcome and transition evidence while avoiding an extra launch solely to count
initialization. Special objectives and missing fixtures retain explicit gaps.
Canonical static plan `20261222T021230Z-38757b1ea4` enumerated 4,504 obligations
(4,398 level cases and 106 mechanic/UI cases), all selected, with the complete
6,246-feature and 60-requirement denominators. It was a plan-only execution.

Reports now include native controller reachability, fixture variants, observed
and passed route transitions, mechanic evidence tiers, exact artifact hashes,
resource measurements and remaining obligations. `triage.json` groups native
stops by backend, library hash, location and service where available, retaining
distinct case assertions and evidence links. Terminal groups export bounded
rerun manifests and hash-bound hint candidates for review. `-BaselineRunId` records matched
case-context classifications, and a `-RerunManifest` starts fresh execution with
explicit parent provenance. Fixed status requires a fresh qualifying pass.
The Phase 3 interrupted sweep has three real finding groups. Twenty-five cases
share a guest fault with entry context `libPVZ2.so+0x166c038`, while one case
retains the interrupted worker's failure and another the inventory extraction
errors. The entry offset is contextual evidence and no dispatch hint was
generated from it. [Triage](../../../out/compatibility-audit/20261222T003743Z-91a91014e9/triage.json).

Default regression smoke selects the menu, controller board entry, pause/resume
and ordinary natural-outcome route. Explicit legacy screen routes remain
available. `audit-game -Action Gate` requires a completed, uninterrupted,
normal-rate AOT smoke run with native gameplay, an explicit measured active
time ceiling and matching source/guest/archive identities. Optional
`build-xbox -SmokeRunId ... -SmokeMaxSeconds ...` checks the candidate before
packaging alongside the existing mandatory scanner and native gates. Automatic
mandatory runtime gating awaits reliable measured smoke acceptance. The
`xbox` suite freezes a signed package's hash and uses Device Portal to verify
the installed version/family and capture native telemetry with explicit
gameplay, input, transition and lifecycle gaps. Matching manual hardware
observations can accompany the telemetry. No shipping package was rebuilt.

`-SkipIfBusy` serializes recurring scheduled starts and skips live audits, while the
manual receipt and report workflow remains available. No recurring task or
automatic AI callback is registered. Journal reads now reuse complete
append-only records between updates, revalidating on recovery; broad reports
reuse the supervisor's frozen manifest to reduce repeated disk I/O.

Focused tests passed the triage, baseline, rerun, smoke gate, full plan and
incremental-journal fixtures; previous scenario, mechanic, JIT evidence and
performance comparison regressions also passed. Four synthetic Xbox assessment
checks verified incomplete telemetry, matched manual observations, mismatched
package evidence and native faults. The full game run and smoke calibration
are next, serially queued behind the existing Phase 6 comparisons with the
same one-worker 4 GiB job commitment ceiling. Native seed injection, concurrent
guest capacity, exhaustive feature behavior and actual console acceptance remain
tracked gaps.


## Goal

Find port crashes, missing translated code, unsupported host behavior, and
progression blockers before the player's normal playthrough encounters them.
Build a script-driven suite that inventories the pinned game's content, loads
levels and scenarios, exercises mechanics and transitions, and leaves durable
evidence that a later AI turn can analyze without watching the run.

Track the campaign obligations in the content smoke inventory. Separate
discovery, initialization, observed behavior, and console verification in the
coverage report. Keep authored completion and controller routes for focused
regressions.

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

The launcher and inventory are implemented with the limits described
above. Phase 2 adds a bounded development scenario interface; its runtime
acceptance and profile configuration dependencies remain open. Optional AI
completion integration remains proposed.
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

## Durable execution and AI handoff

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
| `content-smoke` | World levels and deduplicated minigames observed in gameplay for ten seconds, plant placement and Plant Food, and timed zombie spawn checks. Detached execution. |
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

1. Deliver the audit runner, including the `dev.ps1` `audit-game` entry point, with
   existing short routes and failure-injection workers. Establish detached
   execution and report handoff before any long sweep.
2. Deliver inventory and reliable scenario entry. Publish the initial coverage
   denominator and setup gaps before claiming broad compatibility.
3. Validate a representative content smoke calibration, then run the content
   smoke campaign in the background. Analyze its report on a later turn and
   turn failure groups into focused regressions.
4. Add gameplay policies, mechanic/UI scenarios, and outcome transitions in
   batches prioritized by uncovered features and historical crashes.
5. Expand JIT discovery/AOT acceptance and host-service instrumentation. Measure
   safe acceleration and worker concurrency after baseline behavior is stable.
6. Add recurring execution, baseline comparisons, and optional verified local
   AI completion integration. Maintain the manual resume workflow throughout.

The implementation is ready when long runs finish without an active AI turn,
leave recoverable incremental and final reports, and can be cancelled/resumed
safely; every scoped content obligation has evidence or an explicit gap;
known failures are caught before deployment; and representative console
verification remains tied to the actual installed build. No claim of exhaustive
interaction coverage is required or justified.
