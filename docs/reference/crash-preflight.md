# Catching guest translation failures before deployment

The Xbox 0.16.88.0 gameplay stop was an AOT dispatch miss at
`libRFLib.so+0x2444c8` (`0x5a0002b2c4c8`). The console log recorded it during
`Native_onDrawFrame`, after 3,962 presented frames. Memory usage was 1,366 MB
against a 5,120 MB limit. The guest stopped because it had no compiled dispatch
entry for an indirect branch destination.

The branch belongs to a compact sorting switch. Its `CMP X8,#5; B.LS` guard
enters the switch 0x478 bytes away, outside the scanner's previous local search.
Compact tables also previously accepted only 32-bit local guards. Switch
discovery now shares the indexed forward guards used by word-offset tables and
accepts either selector width. On the pinned R02 inputs this discovers 90 more
tables and 515 destinations, including all five destinations of this switch.
A native probe using the old guest reproduced the exact logged address with
three records, without loading graphics, audio, or player data.
Checking that old DLL against the expanded seed set rejected it before
packaging: 420 of the 68,847 required entries were missing. This demonstrates
that the coverage gate catches these omissions once discovery supplies them.
Expanding the native test to 0–16 records then exposed a second compact switch
at `libRFLib.so+0x244e24`: a store separates its compare and guard, and a move
separates its offset addition and indirect branch. Discovery now accepts those
instructions while checking that the branch register and condition flags are
preserved.
Live testing of 0.16.89.0 subsequently stopped at
`libRFLib.so+0x27facc`, an anchor-layout switch with an FP move between compare
and guard. Nearby switches also schedule FP loads before table setup and FP
conversions before the branch. Discovery now recognizes these instructions
without treating vector-register destinations as integer-register writes;
FP comparisons and loads that write back an integer base remain rejected.

Earlier gameplay evidence used the BASE mod library. Bootstrap now pins R02;
`libRFLib.so` has SHA-256
`74e449394a3735d075a3f4bf86c2a1d53a8785d9fb413f4f5725440ccaae35ce`.
The build already rejects recorded coverage for a different library hash.
Passing a route on another revision does not establish coverage for this one.

## Checks that run with a guest rebuild

`scripts/build-guest.ps1` now runs `python tools/test-elf-image.py` before
translation. The 23 cases include distant 32-bit and 64-bit compact guards,
wrong-selector and wrong-entry rejection, and out-of-code destination rejection.
The test source is part of the UWP guest cache fingerprint.

The image builder seeds every discovered table destination for translation.
`tools/verify-aot-coverage.py` then loads the resulting DLL and requires a
non-null dispatch function for every required seed. Missing entries fail the
build before packaging. These two checks catch the observed failure and
regressions in its discovery pattern.

For a functional check on the pinned R02 library, run:

```powershell
./scripts/test-rfl-sort.ps1
```

This executes the actual translated sorting routine with 0–16 records in three
orders. It checks descending keys and associated short-string payloads in all
51 sorting cases. Another 48 cases execute anchor layout with every mode and
zero, even, odd, and negative dimensions, checking both returned floating-point
coordinates. This reproduced the exact `0x27facc` stop in the old guest.
It needs no save, OBB, graphics, or audio. The script validates the
library hash before using the fixture's function offset, retains concise logs,
and removes its compiled probe and objects in `finally`. The expanded test
found additional missing destinations before Xbox deployment.
The normal `build.ps1`, `build-xbox`, and `build-pc-uwp` paths run this check
before packaging, including when they reuse a cached guest. A failing case
stops packaging and deployment.

## Gameplay acceptance

Startup and main-menu checks cannot certify gameplay. Use the existing silent
desktop replay runner against the same guest DLL and memory image intended for
Xbox. Require verified destinations and native gameplay predicates, rather than
accepting a successful process exit or a screenshot alone:

```powershell
./scripts/screen-audit.ps1 -Replay -RequireVerified `
  -RoutesFile scripts/tutorial-audit-routes.json `
  -ProfileRoot out/tutorial-fixtures `
  -Obb C:/snx/inputs/reflourished-1.5.0/main.675.com.ea.game.pvz2_rfl.obb `
  -Route play-through,skip-over,sunflower,shovel
```

Use checkpoint saves matching each route. Missing saves fail this command;
they must not be counted as passes. Each case owns and removes its copied
profile and OBB. Repeat representative first-play, retry, reward, and level
transition routes after changing guest libraries, translator, hooks, or input
adaptation. Confirm the packaged result on Xbox too: desktop replay does not
test console CPU compatibility, UWP memory limits, or graphics presentation.

Static discovery only proves coverage for the patterns it understands. It
cannot guarantee that all indirect branches, dynamic callbacks, or gameplay
paths have been discovered. New stops need a native regression and a scanner
fix where possible, followed by expanded route coverage.

Normal package builds also save `switch-audit.json`, an independent inventory
of compact switch-shaped branches that the scanner cannot resolve. These are
review candidates, not proven missing targets: some may already be handled by
the translator or entered through other paths. The inventory makes remaining
unknowns visible before packaging. A release audit can require no unresolved
sites by running:

```powershell
python tools/audit-compact-switches.py C:/snx/dev-xbox-guest/pvz2_guest.img `
  C:/snx/dev-xbox-guest/symbols.json C:/snx/aot/layout.txt `
  --out out/switch-review.json --require-resolved
```

## Verified package

Signed Xbox package **0.16.90.0** was installed and its family
`PvZ2Reflourished_1c7sm03v380bp` verified on 2026-12-20 with the existing signing
certificate. The build passed all 23 scanner tests, 51 sorting cases, 48 anchor
cases, and coverage of 69,584 required entries, including 7,135 destinations
from 1,066 tables. This adds 208 tables and 1,285 destinations over the original
crashing guest. The native startup check passed too.

A two-minute console observation recorded 4,920 presented frames, no reported
guest fault, dispatch miss, or EGL error, and the retained 5,120 MB Game Mode
budget. No controller was connected during that final observation, so the
intro route still needs a hardware replay. The inventory lists 118 unresolved
review candidates. Package/deployment receipts are in `out/dev-xbox/`; native
and live evidence is in `out/crash-investigation/`. Automatic approval review
blocked manual deletion of private investigation probes; those scratch files
remain. Normal package staging and the superseded APPX were pruned by the build
workflow after installation verification.
