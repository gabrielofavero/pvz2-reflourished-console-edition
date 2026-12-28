# Tap-to-advance screen inventory

This inventory covers Reflourished 1.5.0 screens where a tap advances the
scene itself. The configured OBB provides the note definitions and level
reward references. The startup archive provides the effective English
narration keys. The level references identify routes for runtime verification.

## Full-screen collectible notes

All 15 definitions in `packages/collectabletypes.rton` that specify
`NoteNarrative` use the shared narration manager. The route starts when the
player collects the note after winning the level for the first time.

The adapter recognizes notes started by either a collectible pickup or the
award screen. A note can own input while its award screen is still the native
modal. When the current line accepts a click, the controller shows the A glyph
in the upper-left and sends one native advance per press. The note passes
control back to the reward flow when it finishes.

| Screen | Reward ID | First reward route in the assets |
| --- | --- | --- |
| Ancient Egypt zombie note | `note_egypt` | Ancient Egypt Day 7, `egypt7`. This is the reported screen, identified by `NARRATIVE_EGYPT_ZOMBIENOTE_1`. |
| Pirate Seas zombie note | `note_pirate` | Pirate Seas Day 7, `pirate7` |
| Wild West zombie note | `note_cowboy` | Wild West Day 7, `cowboy7` |
| Far Future zombie note | `note_future` | Far Future Day 7, `future7` |
| Dark Ages zombie note | `note_dark` | Dark Ages Day 9, `dark9` |
| Big Wave Beach zombie note | `note_beach` | Big Wave Beach Day 15, `beach15` |
| Frostbite Caves zombie note | `note_iceage` | Frostbite Caves Day 15, `iceage15` |
| Lost City zombie note | `note_lostcity` | Lost City Day 15, `lostcity15` |
| Neon Mixtape Tour zombie note | `note_eighties` | The asset scan found only the definition. Reachability remains unverified. |
| Holiday Mashup zombie note | `note_holiday` | Holiday Mashup Day 17, `holiday17` |
| Steam Ages zombie note | `note_steam` | Steam Ages Day 15, `steam15` |
| Carnival zombie note | `note_carnival` | Carnival Day 15, `carnival15` |
| Roman Gardens zombie note | `note_roman` | Roman Gardens Day 15, `roman15` |
| LOAM blueprints | `loam_blueprints` | Carnival Day 28, `carnival28` |
| Fairytale treasure | `fairytale_treasure` | Fairytale epic quest Day 25, `quests/epicrealms/fairytale/fairytale25` |

## Other presentations checked

| Screen family | Controller path |
| --- | --- |
| World-map conversations, including map tutorials, world unlocks and scripted banners | The live narration manager handles A. Banner prompts use the existing corner glyph. |
| Lawn narration, including first-play and replay intros and outros, tutorial speech, scripted rewards and event narration | A advances click-ready lines through the narration manager. Speech bubbles show the A artwork inside the continue instruction. The [campaign narration catalog](../../plans/done/2026-12-17-controller-tutorial-coverage.md#campaign-narration-and-wave-messages) lists level candidates. |
| Arcade narration, including scripted Vasebreaker introductions | The native Vasebreaker narration action uses the same manager as lawn narration. Route-by-route replay remains unverified. |
| Lawn tutorials that wait for planting, shoveling or Plant Food | The tutorial's required lawn action advances the scene. Narration marked `{NO_CLICK}` leaves that input route available. |
| Timed wave messages, auto-advancing lines and fades | Native timing controls the transition. A is only offered when the native manager reports that it accepts a click. |
| Winning-board pickup, including taco and note rewards | The gameplay adapter routes A to the native reward pickup when it can be collected. The following narration or award owns its own input. |
| Labeled Continue and multi-choice dialogs | The dialog adapter uses the visible native button or the focused choice. See the [controller dialog inventory](controller-dialog-inventory.md). |

The asset scan recognizes the notes' three speaker profiles as banner styles.
This includes the Dave and Penny icons and the narrator used in Fairytale
treasure.

The silent controller fixture covers a note started by a pickup, a note that
owns the native modal, and a note layered over the award that started it. It
also checks the native advance readiness gate, input ownership on dismissal,
and the inline prompt used by ordinary speech bubbles. [Narration transition fixture](../../../tools/test-narration-transition.cpp)
