# Reflourished tutorial and prompt coverage

Target PvZ2: Reflourished 1.5.0-BASE on Xbox. The controller has to complete each required lesson, and any instruction shown during that lesson has to describe the available Xbox controls. The inventory comes from the configured OBB and `1.5.0.main.tar`, with startup-archive overrides taking precedence. Public references explain the campaign and mod release. EA's *Replanted* remasters the original PvZ and is a separate title. [Reflourished developer channel](https://www.youtube.com/channel/UCDjmnBC-MkKqa982JHKFUww) · [Ancient Egypt campaign index](https://reflourished.fandom.com/wiki/Ancient_Egypt) · [EA Replanted FAQ](https://www.ea.com/games/plants-vs-zombies/plants-vs-zombies-replanted/faq)

## Scripted lessons and unique controls

| Priority | Level or route | Controller work and replay acceptance |
|---|---|---|
| P0 | Player's House `tutorial1` | Complete the tutorial-choice dialog, plant in the allowed lane with A, collect sun by moving over it, and plant again. Verify **Skip Over** with a separate profile. |
| P0 | Player's House `tutorial2` | Select Peashooter and Sunflower with LB/RB, plant both, and move through every newly opened lane. |
| P0 | Player's House `tutorial3` | Follow the shovel lesson and remove each required plant with the controller. Check the input and text against the current hold-B behavior. |
| P0 | Player's House `tutorialmines` | Plant Potato Mine, collect the scripted coin, and advance through the reward and taco cutscene. The level chain links here from `tutorial3`. The archive also contains `tutorial4` and `tutorial5` copies. |
| P0 | Ancient Egypt 1 `egypt1` | Continue the first-play narration, play the first Egypt board, and accept its reward. |
| P0 | Ancient Egypt 2 `egypt2` | Continue Dave's dialogue with A, move to the marked plant, and press Y to apply Plant Food in one action. Verify the inline Y in the instruction, the Pause and Plant Food HUD badges, and the transition to the regular level. Check that pressing Y on an empty tile or with an empty meter leaves the stock and cursor alone. Cover dropped-leaf collection and retry. |
| P0 | Ancient Egypt 3 `egypt3` | Exercise the scripted Plant Food purchase. Check the plus shortcut, native confirmation or offer, declining it, and the disabled-purchases setting. Use a disposable profile for purchases. |
| P0 | Ancient Egypt 5 `egypt5` | Complete its Power Ups demo on first play and replay. Inspect each displayed power and its actual guest gesture before assigning the button prompt. |
| P0 | Pirate Seas 3, 11 and 20 `pirate3/11/20` | Exercise the Coconut Cannon tutorial and its repeated variants. Select the cannon or target as directed and verify launch, decline or retry behavior where available. Equivalent level data appears in `epicquest_gemjam_02`, `lod_jay_053`, `lod_214`, and `lod_382`. |
| P0 | Wild West 1 `cowboy1` | Move the railcart across lanes and plant or use a packet on it while keeping selection tied to the active cart. Verify D-pad and stick behavior. |
| P0 | Far Future 17 `future17` | Plant Magnifying Grass and trigger its manual fire action. Verify the selected tile and the sun cost after each activation. |
| P0 | Big Wave Beach 23 `beach23` | Aim and fire Banana Launcher with the controller and verify the tutorial accepts the shot. |
| P0 | Fairytale Forest 2 and 8 `fairytale2`, `fairytale8` | Audit the explicit Day 2 tutorial module and Day 8's cauldron prompt. Record the module's required actions before finalizing their bindings. |
| P0 | Roman Gardens 1 `roman1` | Replay its introduction and the explicit Zomboid tutorial through the first required action. |
| P1 | Ancient Egypt 7 `egypt7`, Wild West 12 `cowboy12` | Audit the visible objective and special tutorial advice. Identify whether it accepts A, waits for an action, or times out. |
| P1 | Arcade and event modes | Check the first-entry routes for `arcade/izombie_tutorial1`–`9` and `arcade/vasebreaker_tutorial` plus the `1`–`3` variants. Verify which are reachable in 1.5.0, then replay representative conveyor, Last Stand, and survival routes. Cover breaking a vase, placing a zombie, starting the wave, and claiming the reward. [Reflourished I, Zombie showcase](https://www.youtube.com/channel/UCDjmnBC-MkKqa982JHKFUww) · [Travel Log index](https://reflourished.fandom.com/wiki/Travel_Log) |

## Campaign narration and wave messages

Days below come from the level files' `FirstIntroNarrative`, `FirstOutroNarrative`, `ReplayIntroNarrative`, `ReplayOutroNarrative`, and `WaveStartMessage` fields. These are prompts to inspect. The fields alone establish neither mandatory input nor current map availability. Verify action-gated and timed banners in the running game.

| Level prefix | First intro | First outro | Replay intro / outro | Wave message |
|---|---|---|---|---|
| `egypt` | 1, 4–5, 8, 11, 15, 18, 25–26, 29–30, 35 | 8, 12, 25, 35 | 5 intro | 31 |
| `pirate` | 1, 5, 8, 11, 14, 16, 20, 25–26, 29–30, 35 | 4, 11, 20, 25, 35 | 11, 20 both | — |
| `cowboy` | 1, 6–9, 16, 25–26, 28–32, 35 | 3, 25, 35 | — | 27–29, 31–32, 34 |
| `future` | 1, 4, 6, 8, 11, 15, 17, 21, 25–26, 29–30, 35 | 4, 25, 35 | — | 3, 7–12, 14, 17–18, 20–21, 23–24, 26–27, 29–34 |
| `dark` | 1, 4–5, 9–10, 13, 16, 20–22, 25–27, 30 | 12, 20, 30 | — | 3–4, 8–13, 15–19, 21–29 |
| `beach` | 1–3, 8, 16, 18, 21, 23, 32–33, 37–39, 42 | 20, 32, 37, 42 | — | 4–6, 8–9, 11–16, 18–20, 22–25, 27–30, 33–34, 37–39, 41 |
| `iceage` | 1–3, 5, 7, 10, 16, 18, 21, 25, 30–31, 35–37, 40 | 20, 30, 40 | — | — |
| `lostcity` | 1–4, 16–17, 22, 32–34, 37–38, 42 | 20, 32, 42 | — | 2, 4, 7, 10–11, 13, 16, 19–20, 22, 24, 26–28, 33–36, 40–41 |
| `eighties` | 1–3, 16–17, 22, 27, 32–33, 37, 39–40, 42 | 15, 20, 32, 42 | — | — |
| `dino` | 1–2, 6, 8–9, 16–17, 21, 23, 32–33, 35–37, 40–41, 43–45, 48 | 15, 20, 32, 40, 48 | — | 36, 38, 40–41, 44, 46–47 |
| `modern` | 1–3, 5, 8–9, 11, 16–17, 19, 21–24, 35, 37, 42, 48–50 | 15, 20, 49–50 | — | 36, 42, 45, 47, 49 |
| `holiday` | 1–13, 18–20, 22, 24–31, 35–36, 41–42, 45–52 | 18, 20, 36, 42, 47–52 | — | 2, 5–6, 9, 14, 18–19, 21–22, 24, 28–31, 34, 38, 40–43, 45–47 |
| `steam` | 1–3, 5–6, 10–11, 14, 16–19, 21, 23–26, 29, 32, 35 | 16, 20, 32, 35 | — | 1–31 |
| `carnival` | 1–7, 9–11, 13, 16–19, 22–24, 26–29, 31–32 | 16, 20, 28, 31–32 | — | 12, 19–21, 23, 25–26, 28, 30–31 |
| `roman` | 1–16 | 7, 9, 11, 16 | — | 7–8, 10–16 |

## Replanted controller reference

| Adventure route | What to compare |
|---|---|
| 1-1 and 1-2 | The first planting, sun pickup, and Sunflower prompts. Check which action dismisses each prompt and how it highlights the active seed or lawn tile. |
| 1-5, 2-5 and 4-5 | The Shovel and Wall-nut Bowling, Whack-a-Zombie, and Vasebreaker. Check how the game explains a temporary tool and restores the normal lawn controls when the minigame ends. |
| After 5-4 | The first Zen Garden visit, where tutorial dialogue gates the next interaction. EA fixed a progression blocker for this route in patch 1.5.1. |
| 1-10, 2-10, 3-10, 4-10 and 5-10 | Conveyor finales and the Zomboss fight. Check tool changes and any prompts that stay on screen while the board accepts input. |

The [Adventure playthrough](https://www.youtube.com/watch?v=vKMuO7hyXEQ) provides visual reference for these routes. Compare button wording and tutorial timing against the [PopCap Xbox manual](https://static-www.ec.popcap.com/support.popcap.com/sites/support.popcap.com/files/PvZ_Xbox360_Manual.pdf#page=5), the [Replanted controller support FAQ](https://www.ea.com/games/plants-vs-zombies/plants-vs-zombies-replanted/faq), and the [Zen Garden patch notes](https://forums.ea.com/discussions/plants-vs-zombies-replanted-en/pvz-replanted-patch-v1-5-1/13084472).

## Implementation and verification

### Current implementation

- A shared controller-copy table now covers 116 native catalog keys: lawn lessons, campaign interaction dialogue, Power Up help, map and reward instructions, and Zen Garden lessons. Native localization receives readable button names before layout, so banners, help popups and advice that cannot draw an inline glyph still describe the controller. Lawn advice uses the same copy with the existing inline button images when available. Narrative control tags and unrelated story text are preserved. The wording uses the port's English locale. The late-level messages and their bindings still need to be checked together in the running game.
- Narration checks native advance eligibility and leaves action-gated dialogue to gameplay. The board can capture input during the listed scripted intros when the lesson HUD is present.
- Y checks the tile and available Plant Food before changing the preview. Right-stick click sends a native board touch. Holding it sends drag movement for touch interactions. Tilt the right stick up or down on a rail tile to step its mine cart along the track. A submits the target when a recognized launcher cursor is active. Last Stand retains its HUD shortcut.
- The PC audit accepts saved-profile routes, gameplay predicates, held controls, repeatable narration advances, and 1080p or 4K surfaces. It cleans each copied profile at exit.
- `tools/test-tutorial-text.cpp` verifies every controller-copy entry through the actual localization hook without video or audio: UTF-32 return ownership, termination and capacity, readable glyph fallback, unique keys, exact button tokens, preserved narrative tags, and unrelated-key passthrough. A catalog comparison found every replacement key in all six startup catalogs and verified that narrative control tags were unchanged.
- A silent 720p PC smoke test booted with the Day 2 profile and completed Title → Settings → Title. It recorded 307 draw callbacks with no guest faults or AOT dispatch misses. The smoke test stopped at the title screen. Gameplay lessons still need their own replays.

### Saved-profile audit

The [tutorial catalog](../../../scripts/tutorial-audit-routes.json) contains 27 checkpoint routes. Each profile directory needs a `No_Backup/pp.dat` save positioned so Play opens the indicated lesson. The route descriptions specify any required packet, stock, or tile setup. Each replay uses its own disposable copy. Missing saves appear in the report and fail `-RequireVerified`.

```powershell
$obb = Join-Path $env:LOCALAPPDATA 'PvZ2 Reflourished/sdcard/Android/obb/com.ea.game.pvz2_rfl/main.675.com.ea.game.pvz2_rfl.obb'
./scripts/screen-audit.ps1 -Replay -RoutesFile scripts/tutorial-audit-routes.json -ProfileRoot out/tutorial-fixtures -Obb $obb -Surface 1920x1080 -RouteTimeoutSeconds 1200 -RequireVerified
```

The probe can search for a planted tile with D-pad presses, hold a contact while moving, and check native advice keys, tile occupancy, offer state, launcher aim, and changes in sun or Plant Food. The glyph route checks the inline Y bounds and disables the pad during the same advice message. Visual review and native lesson completion still need separate evidence. A power expiring alone cannot establish a successful hit.

The startup archive has six byte-identical locale catalogs containing all 116 mapped keys. The Mirror lesson uses a held right-stick press and movement, the Cauldron takes Plant Food with Y, and Roman Gardens 1 describes planting Zomboids to start growth. Neither startup event schedule directly names the four listed cannon variants or the Arcade tutorial paths. Their availability remains unconfirmed. Power Pinch copy names the power without inventing a controller binding; its multi-contact gesture remains an input-support task.

### Build 0.16.76.0

Device Portal confirmed installation of the signed x64 APPX. The silent desktop replay of the available `day2` save reached `tutorial2` at phase 5 with 50 sun and no Plant Food. RB selected packet 1, LB returned to packet 0, and Down moved from row 0 to row 1. The route passed at 1920×1080 (566 draw callbacks) and 3840×2160 (620 draw callbacks), both with zero guest faults and dispatch misses. The other 25 routes require additional checkpoint saves. Console gameplay and visual inspection remain open.

### Build 0.16.80.0

Device Portal confirmed installation of the signed x64 APPX as `PvZ2Reflourished_1c7sm03v380bp`, version `0.16.80.0`. The signed package is retained in `out/dev-xbox/`, with a deployment record in `controller-tutorial-text-deployment.json`. The guest DLL and memory image match the verified 0.16.79.0 package; this update changes the host's tutorial localization and rendering copy. The silent text/ABI fixture passed for all 116 entries, and the catalog comparison verified every key and narrative control tag against all six shipped catalogs.

### PC UWP build 0.16.84.0 — shovel lesson

The shovel intro now enables lawn input from `UIShovel` while its sun counter is hidden. It shows the green tile corners, Pause and shovel B badges, and an inline B in the hold-to-dig instruction. The advice matcher accepts the resolved English shovel text as well as catalog keys. Hidden seed banks no longer publish packet focus or LB/RB hints.

Holding B during `tutorial3` performs the native shovel selection and drag release, so the lesson receives its selection event and advances after the three removals. Ordinary gameplay keeps its existing shovel path. Plant occupancy now uses the native shovel's plant-manager lookup and grid-coordinate ABI; the previous query selected a different entity category.

The silent controller replay passed at 1920×1080 and 3840×2160, with 1,583 and 1,569 draw callbacks respectively and no guest faults or dispatch misses. It verified D-pad and stick navigation, visible cursor and button prompts, hidden packets during the intro, inline B bounds, a short B hold that leaves the plant intact, plant counts 3 → 2 → 1 → 0, and advancement from phase 4 to phase 5. Captures from the actual host overlay were inspected, including the hold indicator. A disposable copy of the Day 2 fixture, with tutorial event 2 marked complete, opened the native Day 3 lesson; the original player saves were preserved. The Day 2 seed-selection regression also passed, and the silent text fixture passed all 116 catalog keys plus resolved shovel advice.

Windows registered `PvZ2Reflourished.DevPC_wns4bc77s9tde`, version `0.16.84.0`. The installed executable matched the built host. A process-muted UWP launch reached the main menu with 480 presented frames and no faults; the prior audio-session mute state was restored at exit. The retained PC package is `out/dev-pc-uwp/PvZ2Reflourished.appx`, with its version and executable hash in `shovel-controller-deployment.json`. Replay reports, PNG evidence and smoke telemetry are under `out/shovel-controller/`. Disposable profiles, generated probes, raw frames and superseded PC packages were removed. Xbox packaging and deployment were outside this run's scope.

### PC UWP build 0.16.85.0 — dispatch crash

The reported 0.16.84.0 stop was an AOT dispatch miss at `libPVZ2.so+0x71d744` (`0x5a00008d9744`), reached during gameplay after a reward transition. Its bounded relative jump table schedules `mov w0, #1` between the signed table load and offset addition. Switch discovery previously rejected that immediate-move alias, leaving this branch without a required dispatch entry.

The scanner now accepts an ORR-immediate move from WZR/XZR when it preserves the switch registers. Seven switch-discovery tests passed, including the observed instruction sequence and rejection of moves that overwrite the table or offset. The regenerated guest verified all 68,375 required dispatch entries, including 5,852 targets from 856 jump tables. A silent native regression reproduced the exact missing address with the old DLL's two-record case; the replacement completed all six record counts with correctly ordered records and no dispatch misses.

An extended silent replay from a disposable copy of the actual Day 2 save passed seed selection, a queued native board touch and 2,400 held-input frames of D-pad and stick movement. It completed 3,114 draw callbacks with no guest faults or dispatch misses. The replay preserved the original player save.

PC version `0.16.85.0` was installed as `PvZ2Reflourished.DevPC_wns4bc77s9tde`; its installed guest DLL matched the verified build. The process-muted UWP smoke run reached the main menu with 2,880 presented frames and no faults, and the previous session mute state was restored. Local crash logs, before/after native regression output, coverage results and deployment records are under `out/pc-crash-71d744/`. The retained package is `out/dev-pc-uwp/PvZ2Reflourished.appx`. Private DLL/profile copies and generated regression probes were removed after verification.

### Remaining verification

- Run the saved-profile routes with matching checkpoints. Start with Egypt Days 2, 3 and 5, including empty-tile and empty-stock checks, retry, the Plant Food offer and decline, disabled purchases, and each power's native gesture. Multi-touch powers still need investigation.
- Complete both onboarding paths and the later campaign and Arcade lesson replays. Verify railcart selection follows the cart, the native cannon and launcher outcomes, Magnifying Grass sun cost, and the specific Fairytale and Roman actions. Confirm event variants are reachable before treating them as covered.
- Inspect prompt wording, glyph placement and readable button-name fallback at 1080p and 4K, including any locale overrides.

1. Extend the existing [screen audit](../../../scripts/screen-audit.ps1) with a saved-profile route for each required gesture. Use first-play and replay profiles, feed physical button states into the controller handler, and record the native tutorial transition, consumed item, or completed action. Start with Egypt Days 2, 3 and 5.
2. Audit the [board capture](../../../xbox/host/guest_gameplay_board.h), [narration capture](../../../xbox/host/guest_game_dialog.h), and [HUD targets](../../../xbox/host/guest_gameplay_hud.h) against each scripted prompt. Advance dialogue with A, leave timed copy on screen for its native duration, and keep the board interactive when a prompt waits for a gameplay action. Preserve real modal dialogs and the native visibility and eligibility checks on their controls.
3. Make each touch-gesture instruction describe the action the controller performs. Check button labels, wrapping and legibility at 1080p and 4K, including native text when no inline image is available. Check the shipped locale catalogs and any locale overrides the port provides.
4. Cross-reference additional quest and event files against world maps and schedules. The static scan covered 4,398 merged level resource paths. Native code, dynamic tutorials, and inactive event variants still need route verification. Deduplicate variants by their module and required gesture before replaying first-entry and repeat paths.
5. On Xbox, verify a first-play prompt, a retry and an ordinary level with the same HUD action. Record the APPX version and native progress evidence alongside the screen audit. Use an isolated, silent replay for every desktop route.

### Phase 4 durable mechanic integration

The mechanic audit imports `scripts/tutorial-audit-routes.json` by stable route
ID and retains the existing checkpoint definitions and native assertions.
`./scripts/compatibility-audit.ps1 -Suite mechanics -ProfileRoot out/tutorial-fixtures -InventoryFile
<canonical-inventory.json>` runs these routes with the same disposable profiles
and records exact reached predicates. The selected assisted variants enter
matching native levels from the day-two checkpoint; their original tutorial
preconditions still apply. A missing lesson state or checkpoint remains an
explicit gap. Planting, stock changes, railcart occupancy, cannon advice,
launcher aim and other native consequences have separately labeled evidence.
Activation or power expiry alone does not establish projectile damage. The
mechanic coverage report includes gaps for tutorial, board, menu and entity
features, and the separate co-op and Xbox lifecycle obligations. See the
[Phase 4 audit runner](../../building.md#mechanic-ui-and-interaction-coverage-phase-4).
