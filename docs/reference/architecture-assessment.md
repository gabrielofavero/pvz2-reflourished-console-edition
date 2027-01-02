# Port architecture and scope assessment

Research snapshot: **December 20, 2026.**

Status: **Assessment and recommendations.** No architecture migration,
alternative backend, interpreter integration, or Gardendless prototype was
implemented or validated as part of this report.

## Assessment

There is not enough evidence to conclude that the current architecture was the
wrong choice. It is a technically demanding route, and the existing automated
test plan cannot establish how much engineering remains.

Automated testing can discover problems much faster than manual playthroughs.
It cannot guarantee that those problems are straightforward to fix, or that
reaching every level once establishes full compatibility. Before implementing
the entire test roadmap, run a bounded architecture evaluation.

For the actual Reflourished experience, the current recommendation is to
evaluate and strengthen this port. If the product can instead be a
controller-friendly PvZ2 experience with different content and behavior,
Gardendless deserves a serious feasibility comparison.

## What the current architecture buys and costs

Retaining the original game's implementation preserves Reflourished's plants,
zombies, bosses, campaign, and mechanics without recreating them individually.
The engineering cost is making that implementation execute correctly in an
environment it was not designed for.

The execution paths must be distinguished:

- **Darwin on Apple ARM64:** the game already uses the hardware's instruction
  architecture. The port converts executable format, adapts platform behavior,
  and prepares code hooks ahead of time. This is substantially different from
  translating ARM instructions to x64.
- **Darwin on Windows x64:** game code is translated with ScarletNX and cached.
  Its runtime also supports code changes through a live-code/JIT mechanism.
  Describing the whole desktop path as only lazy compilation is incomplete.
- **This Xbox port:** translated executable code and hooks must be prepared
  before execution under the current console design. A missing compiled
  dispatch destination stops execution instead of being translated on demand.

Sources: [Darwin architecture](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/ARCHITECTURE.md),
[Windows x64 implementation](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/runtime/win/x64/husk-tl-x64.c),
[pinned runtime's compilation/cache implementation patch](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/v1.5.7/runtime/win/x64/scarletnx/scarletnx.patch),
and the local [coverage-loop explanation](../../scripts/close-loop.ps1).

Several recent local failures involved general translation discovery defects,
including ordinary sorting and anchor-layout switches. One correction
discovered 515 additional destinations. This is encouraging because a shared
fix can improve many screens and levels. It does not establish how many other
defect families remain. See the [recorded crash analysis](crash-preflight.md).

The other work remains significant: host services, memory behavior, graphics,
threading, storage, controller adaptation, and platform lifecycle. Removing
dispatch misses would not establish correctness in those areas.

## Alternatives

| Approach | Potential benefit | Main uncertainty |
|---|---|---|
| Improve the current AOT port | Preserves actual Reflourished and existing implementation work. | Whether translation and host compatibility defects converge under broader testing. |
| Adopt newer Darwin/ScarletNX components | Could reduce compiler complexity and build time. | Suitability for the packaged Xbox execution path; integration and regression cost. |
| Add an interpreter fallback to AOT | Could turn missing compiled destinations into slower execution with diagnostics. | Compatible implementation, execution correctness, state transfer, and performance. |
| Use an older Reflourished version | Potentially fewer mechanics and mod-specific problems. | Still requires ARM-to-x64 execution and version-specific hooks and fixtures. |
| Port Gardendless through a web runtime | Removes this project's ARM translation layer. | Different game implementation; Xbox memory, performance, controls, and persistence need proving. |
| Reimplement Reflourished in another engine | Direct control over gameplay and platform support. | Likely a substantially larger project, including content and behavior fidelity. |

These are engineering judgments based on the evidence below, not measured
implementation estimates or promises of lower total effort.

## Newer Darwin and ScarletNX components

The local [build lock](../../build-lock.json) pins Darwin 1.5.7 and its earlier
ScarletNX revision. Upstream subsequently merged a change on December 10, 2026
replacing LLVM with ScarletNX's own x64 backend.

The author reported much faster initial translation and smaller downloads.
The pull request also describes limited validation, including smoke tests and
gameplay in an ARM64 Windows VM running x64 through emulation; real x64 testing
was still listed as outstanding in the change description.

This makes the newer backend worth evaluating before considering a full
rewrite. Faster translation and successful desktop startup do not establish
complete static coverage or suitability for the Xbox package/loader model.
Do not treat an upstream version bump as an automatic fix or update the pins
without a separate compatibility evaluation.

Source: [Darwin pull request #57](https://github.com/oenderg/Reflourished-Darwin/pull/57).

Changing the Darwin runtime/backend and changing the Reflourished content/code
version are separate decisions. Evaluate their benefits and migration costs
independently.

## AOT with an interpreter fallback

A possible architectural improvement is to retain compiled code for normal
execution and interpret a guest path when its compiled destination is absent.
In principle, this could replace a fatal dispatch miss with slower correct
execution and a diagnostic identifying the missing destination.

This would execute the original behavior rather than return a fake successful
result. It could also help discover paths to compile into a subsequent build.

However, no existing interpreter has been established here as a compatible
drop-in component. The evaluation must cover guest register/memory state,
floating point, callbacks, threading, exceptions or nonlocal returns where
used, transitions back to AOT, and the relevant instruction set. Interpretation
of a frequently used path could be too slow, especially on Xbox One.

This is a design proposal, not a verified implementation recommendation. It
would address missing translations; it would not fix incorrect host services,
invalid native bindings, or memory corruption.

## Gardendless as an alternative

The official Gardendless project describes a PvZ2 rewrite using web
technologies, including Cocos. Hosting that implementation could remove this
project's ARM-to-x64 translation problem and make some adaptation work easier
to inspect and modify.

It does not establish equivalence to the full Reflourished campaign and
mechanics. A separate community mod explicitly ports Reflourished's balance to
Gardendless, which is a narrower claim than a complete Reflourished conversion.
Do not assume a published web build also supplies a complete Cocos authoring
project ready for native Xbox export; that would need separate verification.

Sources: [official Gardendless website repository](https://github.com/Gzh0821/pvzg_site)
and [community Reflourished balance mod](https://github.com/Biazonx/PvZ-GE-Reflourished).

### Xbox hosting feasibility

Microsoft's current WebView2 documentation explicitly covers Xbox UWP,
including remote debugging in Developer Mode. Therefore a web-hosting
prototype has a documented platform route and need not begin by porting an
entire browser engine.

Some older Xbox documentation still says WebView2 is unavailable. Use the
current WebView2-specific guidance and verify the actual console/runtime
combination rather than relying on that older statement.

Sources: [WebView2 in WinUI 2 UWP](https://learn.microsoft.com/en-us/microsoft-edge/webview2/get-started/winui2)
and [Xbox WebView2 remote debugging](https://learn.microsoft.com/en-us/microsoft-edge/webview2/how-to/remote-debugging-xbox).

### Resource and product risks

Gardendless publishes 12 GB minimum and 16 GB recommended system RAM.
Microsoft documents a 5 GB foreground UWP game budget on Xbox, with a smaller
budget for apps. The local port has also recorded a 5 GB Game Mode budget.

System RAM requirements are not the same as measured application working set,
so this comparison does not prove that Gardendless cannot fit. It makes
representative on-console measurements essential before describing it as the
simpler route. Include browser subprocesses and graphics/resource costs when
measuring the actual hosting model.

Sources: [Gardendless requirements](https://raw.githubusercontent.com/Gzh0821/pvzg_site/main/src/en/guide/requirement.md),
[Microsoft Xbox UWP resource limits](https://learn.microsoft.com/en-us/previous-versions/windows/uwp/xbox-apps/system-resource-allocation),
and the local [build and console validation notes](../building.md).

The prototype would also need to establish controller input, ordinary and
heavy gameplay performance, offline assets, save persistence, and
suspend/resume. Xbox Series results would not establish Xbox One performance.

## Older Reflourished versions

Downgrading is not a strong architectural escape without evidence of a specific
benefit. Darwin's migration notes state that `libPVZ2.so` stayed identical
between Reflourished 1.4.0 and 1.5.0. An older mod could therefore retain
translation problems in the same underlying game engine while requiring
different hooks, assets, address bindings, and test fixtures.

An older release might reduce some mod-specific behavior or content. That is
a hypothesis to measure against representative failures, not a reason to
assume the port becomes straightforward.

Source: [Darwin game-version migration notes](https://raw.githubusercontent.com/oenderg/Reflourished-Darwin/main/docs/NEW-GAME-VERSION.md).

## Recommended next scope: bounded architecture evaluation

Do not commit to the entire [automated compatibility audit roadmap](../plans/in-progress/2026-12-20-automated-compatibility-audit.md)
before establishing that the execution architecture is becoming reliable.
Use only the minimum runner and reporting infrastructure needed to produce
repeatable evidence for this evaluation.

1. **Evaluate the current port with a small, diverse corpus.** Include ordinary
   gameplay, a boss, a conveyor level, a special mechanic, a later world, a
   complex screen, and win/retry/reward transitions. Compare matching scenarios
   against the pinned upstream Darwin build where practical, controlling asset
   revisions, initial saves, and input differences.
2. **Classify failures and measure convergence.** Separate missing AOT targets,
   incorrect translations, host behavior, input adaptation, platform-specific
   failures, and upstream-reproducible defects. Track whether general fixes
   eliminate groups of failures or each new scenario demands a substantial
   new compatibility implementation. Count root-cause groups as well as cases.
3. **Evaluate newer backend and fallback options separately.** Establish
   whether they reduce fatal translation gaps without introducing a larger
   runtime project. Keep the currently working build available for comparison.
4. **Prototype Gardendless on Xbox only if that product is acceptable.** Measure
   actual gameplay, memory, frame times, controller input, and save persistence
   before committing to a migration. Booting a title screen is insufficient.

Agree on an effort budget and required evidence before each experiment.
This report does not estimate a completion date; remaining failure volume,
defect diversity, and alternative-platform performance have not been measured.

### Decision criteria

- Favor the existing approach if shared structural fixes clear many cases,
  unexplained failure groups decline as the corpus expands, and console
  behavior fits the required performance and resource budgets.
- Reconsider the execution strategy if uncommon paths remain fatal with no
  practical coverage/fallback strategy, or broader testing repeatedly uncovers
  fundamental runtime incompatibilities requiring extensive bespoke work.
- Favor Gardendless only if its content/product tradeoff is acceptable and a
  representative console prototype demonstrates a materially simpler viable
  path. Avoid replacing known translation work with unmeasured browser and
  memory work.

Long experiments must follow `AGENTS.md`: use detached scripts, incremental
results, final reports, and an AI handoff; end the AI turn while the run
continues. Expose the eventual workflow through `dev.ps1` as specified in the
audit plan. Automatic AI resumption requires a verified local integration;
the manual resume path remains required.

## Limits of this assessment

The online research and local crash records support evaluating the current
approach before abandoning it. They do not prove upstream Darwin is completely
stable, the current AOT path will converge, an interpreter integration is
practical, or Gardendless will run within Xbox limits.

The immediate deliverable should be measured feasibility and a documented
architecture decision. The large test suite becomes valuable once it supports
a credible execution strategy; building it alone cannot make that strategy
credible.
