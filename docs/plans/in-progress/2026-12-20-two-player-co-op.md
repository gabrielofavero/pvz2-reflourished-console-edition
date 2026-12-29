# Two-player local co-op implementation plan

Status: **Implementation in progress. Build, native replay and console verification are deferred.** Created December 20, 2026.

## Goal and required behavior

Add drop-in, drop-out local co-op for two controllers on the same screen. Both players operate the existing level, seed bank, sun balance, Plant Food stock, cooldowns, pickups, objectives, and save. Player two does not get a separate economy or profile. Network multiplayer and versus are outside this plan.

| Context | Required behavior |
|---|---|
| Main menu, world select, level select, and other ordinary menus | Keep the existing UI and P1 control. P2 cannot navigate or activate these screens. |
| Plant selection before a level | A second controller joins with Start/Menu. Only the player whose turn it is can navigate and choose. Start with P1, then alternate after each successful plant pick until the selectable bank slots are filled. Corner color identifies the active player. |
| P2 joins after P1 has already picked plants | Preserve the existing choices and P1's current turn. P1's next successful pick hands control to P2; alternate thereafter. |
| Active gameplay | Both players move and act independently. P1 has green cursors; P2 has red cursors. Each selects a packet, plants, shovels, uses Plant Food, and uses the existing gameplay actions at their own target. |
| Shared seed packet | Both players may select the same packet. Actual planting still obeys its shared native cost, cooldown, stock, and placement rules. |
| Session continuity | Once P2 joins, retain membership through retry, win/loss, level transitions, maps, and the next level. Ordinary menus still belong to P1. Remove P2 only on dropout, confirmed controller disconnection, or session termination. |
| P2 pauses | Pause the shared board and show the pause menu with **Drop Out** replacing the exit-to-main-menu/save-exit action. Dropping out returns control to P1 without leaving the level. |
| P2 disconnects | Automatically drop P2 out, cancel only P2's pending actions, and return to solo play. Reconnection requires another Start/Menu press on an eligible screen. |

Here, “Start”/“play” means the controller's Menu/Start button, mapped today to `XBOX_PAD_MENU` / `GAME_MENU_MENU`. It does not mean A, View, or the title-screen Play button. The join press is consumed: joining never also pauses, chooses a plant, or starts the level.

## Visual contract

Use the supplied PNG assets directly; retain the SVGs as their source artwork.

| Element | P1 | P2 |
|---|---|---|
| Corners | [`corner.png`](../../../assets/cursor/corner.png) | [`corner-p2.png`](../../../assets/cursor/corner-p2.png) |
| Lawn arrow | [`arrow.png`](../../../assets/cursor/arrow.png) | [`arrow-p2.png`](../../../assets/cursor/arrow-p2.png) |

Initialize both players at the same lawn cell, arrow anchor, and gameplay seed packet when a co-op board starts. On a mid-level join, initialize P2 at P1's current cell, aim, and packet without copying held buttons, timers, a native drag, or a pending action. After initialization, movement and packet selection are independent.

When both players target the same lawn cell or the same gameplay seed packet, draw one combined corner frame with these exact colors:

| Corner | Color |
|---|---|
| Top left | Red / P2 |
| Top right | Green / P1 |
| Bottom left | Green / P1 |
| Bottom right | Green / P1 |

For coincident lawn arrows, draw the **left half green and right half red**, aligned to the same dimensions and anchor. This is intentionally one red corner and three green corners, not an even division. Draw the combined element once so draw order cannot hide either color. Draw separate full-color elements when targets differ.

Keep arrow positions independent during stick movement. A shared cell gets the combined corner frame; arrows combine only when their displayed positions coincide. Use a small display-space tolerance that scales with resolution to prevent flicker, without moving either logical aim. Use the same animation phase for coincident elements so the seam stays stable. Clip corresponding halves of the two full sprites; do not squeeze each full arrow into half the width. Inspect the sprites' bounds and transparent padding before choosing the common canvas.

Terminology/default for implementation: the pre-level **plant chooser** has one active focus, colored entirely for the current turn. Both players initially reference the same chooser position, and each may retain a position for their next turn, but the inactive chooser frame is hidden. The mixed seed frame applies to simultaneous **gameplay seed-bank selection**. This keeps the chooser's corner color an unambiguous turn indicator while honoring overlap on the lawn and shared gameplay packets.

## Current code and integration points

These are observations from the current checkout, not completed co-op support.

| Area | Current implementation | Planned change |
|---|---|---|
| Physical controllers | [`platform.cpp`](../../../xbox/host/platform.cpp) enumerates controllers but `xbox_pad_poll` returns one selected reading and lets activity transfer control. [`host.h`](../../../xbox/host/host.h) exposes one `xbox_pad`. | Return a roster with stable connection identities and independent readings; assign explicit P1/P2 roles. |
| Input delivery | [`game_surface_input.h`](../../../xbox/host/game_surface_input.h) produces one `menu_pad`; [`game_input.h`](../../../xbox/host/game_input.h) has one pad and a bounded guest event queue. | Carry both controllers, connection state, and per-device edges without merging buttons. Preserve an explicit routed pad for existing menu code. |
| Screen routing | [`guest_main_menu.h`](../../../xbox/host/guest_main_menu.h), especially `startup_update_main_menu`, computes one intent and dispatches by captured screen. | Recognize join eligibility, chooser turn ownership, pause ownership, and two gameplay intents before ordinary menu routing. |
| Persistent state | [`guest_startup.h`](../../../xbox/host/guest_startup.h) holds one gameplay controller and one set of gameplay touch fields. | Separate session membership from board-local player state and per-player touch/action state. |
| Gameplay controls | [`game_gameplay_controller.h`](../../../xbox/host/game_gameplay_controller.h) tracks one aim, packet, preview, and set of hold timers; [`game_gameplay.h`](../../../xbox/host/game_gameplay.h) publishes one cursor. | Store two independent controller states and two cursor presentations around one shared board snapshot. |
| Guest bridge | [`guest_gameplay_board.h`](../../../xbox/host/guest_gameplay_board.h) has one `gameplay_native` preview, a fixed `gameplay_drag_token`, token-based native cursor lookup, and a board-global pending cursor. | Parameterize player ownership and pointer tokens, isolate previews, and verify native pending-cursor behavior before implementing concurrent actions. |
| Gameplay dispatch | [`guest_gameplay.h`](../../../xbox/host/guest_gameplay.h), plus the board, HUD, collection, and mower helpers, apply one player's actions. | Create player-tagged intents and commit shared-board mutations in a defined order with live validation. |
| Plant chooser | [`guest_seed_chooser.h`](../../../xbox/host/guest_seed_chooser.h) captures native bank states and invokes `CHOOSER_CHOOSE_PLANT`. | Detect an accepted pick from native bank changes, switch turns once, and route only the active player. |
| Pause | [`guest_game_dialog.h`](../../../xbox/host/guest_game_dialog.h) captures native resume, restart, save-exit/exit-menu, and sliders. | Record who opened pause; replace both presentation and dispatch of the exit action for P2-owned pauses. |
| Cursor rendering | [`game_mouse_cursor.h`](../../../xbox/host/game_mouse_cursor.h) loads one corner/arrow pair and draws one lawn/seed focus. | Load P2 sprites, publish both players' focus, and compose overlaps without duplicate native focus. |
| Package assets | [`build-xbox-package.ps1`](../../../scripts/build-xbox-package.ps1) currently stages only the P1 corner/arrow. | Stage P2 sprites for Xbox and PC UWP and verify downstream packages contain them. |
| Replay coverage | [`aotprobe-screen-audit.h`](../../../tools/aotprobe-screen-audit.h) currently synthesizes device 1; [`screen-audit.ps1`](../../../scripts/screen-audit.ps1) runs silent saved-profile routes. | Add independent device timelines, connection changes, player-specific predicates, and co-op routes. |

## State and input ownership

Introduce a small session owner, for example `game_coop_session`, rather than placing membership inside `game_gameplay_controller`, which is reset when the board changes.

- Session state: P1 connection identity, optional P2 identity, joined flag, current chooser turn, chooser identity/generation, pause owner and originating screen, and connection generations.
- Per-player board state: existing grid/controller state, selected packet identity, native cursor/token, preview coordinates and saved drawing fields, previous buttons and repeat state, tool ownership, shovel/food/mower timers, pointer coordinates, and outstanding contact/action.
- Shared board state: current board identity/generation, grid and packet geometry, native sun/food/cooldown/stock reads, and an ordered action list. Keep the game authoritative for resources and placement; do not duplicate balances in the host.

Identify controllers by connection identity, not enumeration index or the count of attached pads. Enumeration reorder must not swap P1 and P2. Use new generations after removal/reconnection so stale queued events cannot attach to a new device or board. Track Start edges for unassigned controllers as well as assigned players; an unsuccessful join outside an eligible screen must not become a delayed join later.

Assign P1 through the normal initial controller activation. Once assigned, prevent an unjoined pad or joined P2 from stealing P1's role through ordinary activity. Additional controllers cannot join while P2 is present. If several unassigned pads press Start together, choose one deterministically and consume only the admitted join. Both roles must be usable on Xbox and the host used by desktop replays; inspect any portable input adapter separately before claiming portable support.

Route by the captured live screen:

1. Process confirmed disconnects and cancel invalid contacts/actions.
2. Accept a fresh Start edge from an unassigned controller only on the native plant chooser or an interactive gameplay board. Do not join through a pause, purchase dialog, reward screen, or other modal.
3. For a new join, consume the join edge and arm gameplay/chooser actions only after held controls are released or neutralized.
4. Route ordinary menus and progression dialogs to P1, the plant chooser to its active turn, a co-op pause to its recorded owner, and gameplay to both joined players.
5. Treat the first eligible pause edge as a shared barrier before either player's gameplay actions that frame. If both pause together, P1 wins the tie. Clear held actions on pause/resume so opening or closing pause cannot complete a shovel hold or plant unexpectedly.

Suspend/focus loss disables actions for both players and cancels active contacts without interpreting lack of focus as a disconnect. Re-enumerate on resume; keep P2 if still connected, drop out if actually removed. For P1 disconnection, pause safely and retain P1 ownership for the existing recovery flow; P2 must not inherit ordinary menu control. Rebinding after a reconnect must be explicit and discard stale input.

## Implementation phases

### 1. Establish native cursor feasibility and controller identities

- [x] Extend the poll interface and its callers to expose the full roster and per-device readings; preserve the current solo behavior through the routed P1 pad.
- [x] Add session membership, per-player edge tracking, and deterministic join/dropout transitions. Poll connection health even while menus, pause, or shell focus suppress gameplay input.
- [ ] Run the silent native probe with two distinct drag tokens. Verify rejection of overlapping native plant cursors and confirm that independent targets using the **same seed packet** work through the serialized adapter.
- [x] Inspect packet focus/held flags, cursor creation, the active-cursor list, board pending-cursor handling, deferred cleanup, and special tools. A token parameter alone is insufficient if native packet or board state still assumes one drag.
- [ ] Verify simultaneous shovel targeting and Plant Food actions against the real native callbacks, including the Day 3 tutorial shovel path. Record which calls require a serialized creation/commit scope.

Exit criterion: demonstrate independent targeting and player-scoped cancellation without resource duplication or one player's drag replacing the other's. If native same-packet drags need an adapter or a pinned guest hook, document and implement that change before expanding the UI. A permanently shared selected packet or a lock that prevents P2 aiming while P1 acts does not satisfy this feature. Host-side independent selection/preview with serialized native commits is acceptable only if it preserves all concurrent player behavior and native gameplay rules.

#### Phase 1 findings and replay

The Xbox and PC UWP surface polls all Windows Gaming Input pads. COM identity keeps each connection generation stable across enumeration reorder. A missing pad is confirmed by successful enumeration. A failed read or a focus change disarms controls until neutral. The first active pad owns P1. After a confirmed loss, recovery requires a fresh Menu press from a controller outside the P2 role. The two-device replay goes through the same tracker and session routing. The separate portable desktop runtime is outside this input path.

Static inspection of the cached `libPVZ2.so` with ELF build ID `75cb587d502fddab693ca569a0b8212061e8c0c0` found these constraints:

| Guest path | Result and required scope |
|---|---|
| Seed packet down (`0x12278a4`), plant cursor creation (`0x1227c88`), and board insertion (`0xabc2a0`) | Packet down checks native availability and flags at `packet+0x1c0`. The factory sets the packet draw state to 4 after successful insertion. The board scans the active list at `board+0x3f0` and rejects a second cursor of the same class, regardless of packet or token, subject to its special-class exceptions. |
| Cursor event (`0x760a98`), cancel (`0x760f6c`), and cleanup (`0xab6bb0`) | Motion and release check the cursor token at `cursor+0x30`. Cancel marks that cursor finished at `cursor+0x20`. The normal cleanup later erases finished list entries. Creation, movement, validation, release or cancellation, and deferred cleanup must coexist in a serialized guest-thread scope. The ordinary seed adapter checks the live packet and leaves existing native drags and pending tools alone. |
| Pending cursor (`board+0x408`) | The board can cancel and replace this single slot during insertion. A down event on an unbound pending cursor binds its token and promotes the pending object into the active list via `0xabc738`. Tool creation through this slot requires a serialized scope. The legacy Android touch queue still writes one contact. |
| Shovel and Plant Food | Ordinary shovel targets the live cell through `0x1460808`. Day 3 uses the shovel widget's native down callback followed by cursor motion and release, which also drives the lesson. Ordinary Plant Food uses `0xc34e8c`, resolves the live target and may update the shared stock. Both tools need live target validation and ordered commits, with the full Day 3 selection-to-release sequence serialized. |

The silent desktop audit accepts a terminal `gameplay:coop=<case>:coop-<case>` step. Append it to a route that opens the matching disposable fixture, with the source screen and predicates matching the prior step's destination. Run cases independently through `scripts/screen-audit.ps1` with a one-case routes file and the corresponding copied test profile. The cases are `membership`, `cursors` (standard bank, two ready ordinary packets, empty top-row columns 2 and 3), `shovel` (ordinary lawn with room for three fixture plants), `food` (ordinary lawn with room for two Peashooters), and `day3` (the live `tutorial3` shovel lesson with its pre-planted targets).

The probes check that the rejected second native drag leaves P1's cursor in place, P2's token can move and cancel in its own scope, and a same-packet second commit spends no sun. The tool probes submit two targets during one guest frame, check native food stock and shovel removal, and require the Day 3 lesson to advance. MSVC syntax checks cover the production callers and audit probe. The native cases require an authorized Windows desktop audit-probe build. Two physical controllers and Xbox disconnect behavior remain unverified.

#### Implementation handoff

The Xbox and Windows UWP path now routes both players through separate controller state on the same lawn. Co-op uses host cell, arrow, and packet indicators for targeting. The solo path keeps its native plant shadow. Co-op creates the native plant cursor only during a serialized commit. Conveyor and ordinary packets go through live bank membership and availability checks. Shared pending tools retain an owner, and native direct callbacks validate live shovel, food, mower, and rail targets. The Android queue uses the contact ID field at byte 4 for separate co-op gestures. A queued contact release can be replaced with a player-scoped cancel when an overlay opens or the controller drops out. Two-player contact behavior and special tool coverage still need native replay.

P2's red cursor is controller-only. The physical mouse and Xbox controller mouse use the single P1 pointer. If that pointer is clicking or dragging on the lawn, the host suspends controller actions until the gesture clears. With both controllers, two planting presses are separate actions at their respective targets. The host commits them in order against the same live board.

Chooser turns change on a new matching packet in the native bank's arriving or occupied state. The chooser uses its native filled count and capacity to keep the last successful picker in control when no more picks are possible. P2 pauses use the existing native Resume action and a host-routed Drop Out action for the exit slot. The original pause label is replaced during its native draw. Review the [accepted controller layouts](../done/2026-12-16-ui-improvement-pack-1.md) when verifying the co-op overlay and pause at 1080p and 4K.

The Xbox and PC UWP staging script includes the supplied P2 PNGs and checks their entries in the packaged payload. The portable desktop runtime uses its own Android controller adapter and has no co-op wiring here.

The [co-op audit catalog](../../../scripts/coop-audit-routes.json) adds native probes and scripted two-pad routes to the existing screen audit. In the replay format, `pads=frames/p1/p2` accepts `-` for idle, `off` for removal, and `+` between controls held together. The next connected step after `off` gives that pad a new generation. Reports include recent join, disconnect, pause, chooser, and planting events with token, target and board generation, as well as input and commit time and queue high-water mark.

Use the existing Day 2 and Day 3 disposable profiles for the session, pause, and tutorial cases. For the other routes, prepare a profile with the matching case's chooser or lawn as its title-screen continuation. The catalog describes the required ready packet, seed bank, or pre-planted tiles. Review the native cases separately from the visual and physical-controller acceptance matrix. Runtime replay, rendered evidence, package installation, and resource deltas remain pending.

### 2. Separate player state and commit shared actions safely

- [ ] Refactor helpers to accept a player context/token explicitly. Split the current shared native geometry cache from per-player cursor/preview state. Remove implicit lookups of `startup.gameplay_controller` from player-specific paths.
- [ ] Build both players' intents each frame, then execute native mutations on the existing guest execution path. Do not mutate guest state from parallel host threads.
- [ ] Order accepted actions by sample time, with a stable P1-before-P2 tie break. Before each commit, re-read the live packet, sun, cooldown, stock, tile/entity, and board generation; a shared frame snapshot must not authorize two spends.
- [ ] Preserve shared cooldowns: both may highlight the same packet, but if P1 plants it and starts recharge, P2's later commit follows native readiness rules. A failed commit leaves P2's selection usable and spends nothing.
- [ ] Give each shovel hold its own target, timer, device, and cancellation state. Cancel/restart it on that player's movement or mode change only. Two distinct targets can be removed in the same frame. Two holds on the same entity remove it once; a late completion must not accidentally remove a newly planted replacement or a different stacked target.
- [ ] Apply the same ownership and live validation to Plant Food, mower activation, pickup collection, conveyor stock, railcart drags, launchers, special seed tools, and power gestures. Both can target independently; shared native entities/resources are consumed once.
- [ ] Parameterize native pointer records and cursor lookup by unique player token. Audit the separate Android touch queue serializer as well: it currently writes a fixed single-contact record. Do not send both players through that record unchanged. Prefer native player-token dispatch where supported; otherwise implement and verify the actual guest contact encoding before routing concurrent gestures through it.
- [ ] Ensure preview shadow updates, restoration of pickup bounds, finished-cursor cleanup, cancellation, and sound/effect hooks operate on the intended player's cursor. Removing P2 must never clear P1's active preview.
- [ ] Global offers or dialogs opened by either player pause/suspend both gameplay action streams and use an explicit modal owner. Ordinary information/progression dialogs retain P1 control; dialog completion must not replay old actions.

Exit criterion: both players move, select, plant, shovel, and feed independently, including overlapping actions and same-packet selection, with correct native resource changes and no cross-player cancellation.

### 3. Add alternating plant selection

- [ ] Initialize each new chooser with P1's turn, whether P2 is already joined or joins later. Track chooser generation separately from session membership.
- [ ] Route movement, plant details, favorites, slot offers, undo, and confirmation to only the active player. Keep existing bindings and eligibility rules. Child dialogs launched from the chooser retain the initiating turn's ownership and return to that turn.
- [ ] Switch turns only after the native bank accepts a new selectable plant. Detect the specific bank/slot transition, including the existing arriving state, and acknowledge it once. Hover, failed picks, fixed/preselected slots, animation ticks, details, purchases, and cancellations do not consume turns.
- [ ] If P2 joins after some plants are chosen, keep P1 in control until P1's next accepted pick. Do not recalculate turns from the number of occupied slots.
- [ ] Keep pending pick acknowledgment tied to the chooser and requesting player so a late animation cannot switch twice, switch after dropout, or affect another level.
- [ ] Default undo policy: the active player can remove an eligible selected plant through the existing B action; removal does not change the turn. The next accepted addition hands off normally. Fixed plants remain protected.
- [ ] Stop alternating when no selectable slots remain, including when legal choices are exhausted. Preserve native Let's Rock eligibility; the player making the final pick retains control to start, undo, or inspect. A join after the bank is full does not force another pick or transfer the turn.
- [ ] On P2 dropout during P2's turn, hand control immediately to P1, preserving selected plants, valid focus, and scroll. Return to P1-only drafting until a fresh join.
- [ ] Color the visible chooser corners for the active player, including native focus paths that currently suppress the host corners. Neutralize input on turn handoff so held A or a held direction cannot act for the next player.

Exit criterion: a replay shows P1/P2/P1/P2 accepted picks, a late join followed by exactly one remaining P1 pick, inactive-player input being ignored, and immediate P1 recovery after dropout.

### 4. Render two cursors and update package inputs

- [ ] Publish two player cursor views with a joined/visible flag, cell, aim, selected packet identity and bounds, independent hold progress, and player color. Capture shared native board geometry once.
- [ ] Extend corner rendering to choose a sprite per corner. Implement the exact mixed frame for a shared cell or packet and two full-color frames for different targets.
- [ ] Load `arrow-p2.png` and `corner-p2.png` alongside P1 assets, preserving their alpha and aspect ratios. Use proposed packaged names `Assets/LawnArrowP2.png` and `Assets/SelectionCornerP2.png`, consistently in staging and loading.
- [ ] Compose split arrows from aligned sprite halves. Preserve independent sticky aim, D-pad stepping, idle animation, and hit coordinates described in the existing [cursor reference](../../reference/gameplay-cursor.md).
- [ ] Audit native seed-packet focus artwork/skin caching. In co-op, suppress or adapt a native single-player green highlight that would hide P2's red selection or the mixed frame. Keep native packet readiness/selection logic intact; prefer host overlay changes when sufficient.
- [ ] Check the seed packet artwork/resource package if native focus cannot be adapted in the host. Identify its canonical input and resource keys before editing; do not assume `assets/cursor/seeds.png` is the runtime focus source merely from its filename. Record any required resource rebuild and guest-layout consequences.
- [ ] Update the Xbox/PC UWP asset staging in `scripts/build-xbox-package.ps1`. Inspect any seed/base APPX used by a local development or repack workflow and regenerate it if it supplies old assets. `scripts/play-pc.ps1` repacks a supplied Xbox APPX, so it must receive the new package. No tracked script currently exposes a separate “seed package” parameter; locate any external seed artifact before claiming it was updated.
- [ ] Verify P2 assets in the final package and in the installed runtime. A missing P2 sprite must fail package validation rather than silently leave P2 invisible.

Exit criterion: screenshots at 1080p and 4K show separate green/red lawn and packet cursors, exact shared-target corner colors, a clean split arrow, active chooser turn colors, and stable transitions into/out of overlap.

### 5. Implement pause ownership, dropout, and session continuity

- [ ] Record which joined player opens the native pause menu, including a pause opened during that player's chooser turn. Pause is a turn-screen exception: either joined player may open it, while only the active drafter can change plant selection.
- [ ] P1-owned pause keeps the existing actions. P2-owned pause changes the native exit label and activation to **Drop Out**; intercept the underlying action so neither controller input nor a pointer click can invoke the old save-exit/exit-menu callback. Resume, settings, and other available pause actions keep their existing meanings.
- [ ] The opener owns pause navigation; the other player's input cannot activate its actions. Restore the original label, dispatch, focus, and prompts on close so later P1 pauses are unchanged. Preserve the pause owner through child confirmations such as Restart.
- [ ] Dropout clears P2's role, queued intents, native contact/preview, holds, modal ownership, cursor view, and remembered chooser focus. It preserves P1 state, chosen plants, the board, shared resources, and save progress.
- [ ] Selecting Drop Out closes a P2-owned pause and resumes P1's previous screen. If P2 disconnects while its pause/child dialog is open, remove P2 and transfer safe dialog control to P1 without automatically accepting a confirmation. A P1-owned pause remains open when P2 disconnects.
- [ ] Distinguish confirmed device removal from a transient reading/enumeration failure. Use removal notifications or successful roster refreshes to confirm absence; the current poller's refresh interval is 250 ms. On the first confirmed absence, drop P2 immediately and record the detection time.
- [ ] Keep the P2 role through next-level creation, retry, returning to maps/title, and suspend/resume while its controller remains connected. Reset each new board's cursor state, start both together, and reset each new chooser to P1's turn. Do not persist co-op membership in player saves or auto-join after a process restart.

Exit criterion: P2 can join once, complete a level, let P1 navigate to the next level, and play there without joining again. Explicit dropout and controller power-off each restore solo control without leaving the board or stranding a modal.

### 6. Validate and deliver

Extend the existing silent fixtures and replay harness rather than inventing an unrelated runner. Add proposed `tools/test-coop-session.cpp`, native action coverage, and `scripts/coop-audit-routes.json` as implementation needs become concrete. The replay format needs independently addressed devices, simultaneous held controls, join/disconnect/reconnect events, and per-player state predicates; the current single-device route format cannot establish concurrency.

| Coverage | Required evidence |
|---|---|
| Solo regression | Menus, maps, chooser, planting, shovel tutorial, Plant Food, pause, rewards, and profile/save behavior remain usable with P1 alone. |
| Role assignment | Controller reorder, unjoined input, third-controller Start, two simultaneous join attempts, reconnect generations, and P1 removal never swap roles or grant P2 menu authority. |
| Join timing | Start on menus does nothing; Start on chooser/gameplay joins once; held Start does not pause; joining while other controls are held does not cause a pick or tool action. |
| Draft | New chooser, late join, odd/even slot counts, fixed plants, rejected pick, arriving-slot animation, undo, full bank, no legal choices, child dialog, P2 dropout on its turn, and next-level reset. |
| Independent actions | Different and identical packet selections; different tiles and same tile; independent preview movement/cancellation; simultaneous shovels, Plant Food, pickups, mower holds, and one player canceling while the other commits. |
| Shared-state races | Only enough sun for one plant; one remaining food, conveyor item, or mower; two actions on one plant; invalid placement; recharge after the first commit; tutorial-limited placement. Check native counts and resource deltas, not just cursor movement. |
| Visuals | Green/red alone, shared cell, shared packet, split arrow, free aim within one cell, overlap separation, independent progress indicators, native packet focus suppression, chooser turn color, and missing-asset failure at 1080p/4K. |
| Pause/dropout | P1 and P2 pause variants, simultaneous pause, resume with held controls, pointer activation of Drop Out, dropout during preview/hold/drag, power-off while paused or in a chooser dialog, and P1 pause after P2 pause. |
| Session lifecycle | Win, loss, retry, map navigation, next chooser/board, suspend/resume, disconnect while shell owns focus, explicit rejoin, process restart, and preserved player saves. |
| Native stability | No guest faults, dispatch misses, stale cursor references, leaked active contacts, duplicate effects/spends, or unbounded queue growth under repeated joins and dropouts. |

Record player slot, connection generation, join/dropout reason, active turn, pause owner, cursor token, packet identity, board generation, target, and accepted/rejected action reason in bounded diagnostic telemetry. Measure dual-input frame cost and event queue high-water mark against solo play. Test that a full queue cannot lose a release/cancel and leave either player holding a tool.

Before packaging, guest compilation, or screen audits, check free space on the repository drive, configured work-root drive, and `%TEMP%` drive. Budget for canonical OBB reads, necessary private copies, package staging, APPX, guest artifacts, and per-case replay output. Keep APK/OBB/startup archive/signing inputs/player data at their canonical locations. Use a distinct ignored scratch directory per case and `try/finally` to clean copied OBBs, profiles, raw frames, probes, and temporary package contents after saving concise evidence. Verify stale outputs are inactive and regenerable before removing them.

Keep automated checks silent. Prefer PCM/sample capture, telemetry, or a silent sink; if playback is unavoidable, mute only the test process or route it silently. Do not change system volume/mute. Run the existing Plant Food, narration, dialog, and relevant controller regressions after refactoring their state paths.

For every newly produced build, deploy to the configured accessible development environment and verify the installed version. For Xbox, retain the current verified signed APPX until the replacement is verified, then install through `scripts/xbox-run.ps1` using the trusted certificate and required identity:

```powershell
# Substitute the actual built artifact and its manifest version.
./scripts/xbox-run.ps1 -ConsoleIp xbox -Package <signed-appx-path> `
    -Deploy -Launch -Report -ExpectedVersion <built-version> `
    -Pfn PvZ2Reflourished_1c7sm03v380bp
```

Verify installed identity `PvZ2Reflourished`, family `PvZ2Reflourished_1c7sm03v380bp`, exact version, and two physical controllers on the console. Desktop synthesis alone cannot validate Xbox power-off detection or physical controller ownership. Save deployment/version records in `out/dev-xbox/`, retain the verified APPX, and prune superseded staging/packages only after verification unless kept for release/rollback. If deployment is blocked, record the blocker and exact retained build path.

## Completion criteria

- [ ] All requested behaviors and the acceptance matrix have native/runtime evidence, including true simultaneous unplanting and independent same-packet selection.
- [ ] Two-controller Xbox verification passes for join, alternating selection, concurrent gameplay, P2 pause/dropout, controller power-off, and next-level continuity.
- [ ] Co-op does not alter ordinary menu control, duplicate shared resources, corrupt saves, or leave stuck contacts after dropout.
- [ ] The signed package contains both P2 assets, is deployed when accessible, and has a verified identity/version record; limitations or blocked checks are stated explicitly.
- [ ] Update the root README's current co-op exclusion when the feature is delivered, with the supported local co-op scope and tested platforms. Keep this planning-only change separate from any claim that multiplayer already exists.
