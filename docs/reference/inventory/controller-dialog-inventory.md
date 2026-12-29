# Controller dialog inventory

Reflourished 1.5.0 controller adaptations, including dialog-like screens that
own input while open. Find the dialog by its in-game name or entry route. The
`screen` values in the notes are the names emitted by the desktop audit.
The inventory reflects the current adapter and records historical shortcuts
where they explain a change. Replay coverage is called out where it is known.

For shared rules and artwork placement, see the [dialog controller reference](../dialog-controller.md).
The [tap-to-advance inventory](tap-to-advance-inventory.md) lists individual
collectible notes and links to the campaign narration catalog.

## First launch, title and profiles

| Dialog or route | Controller behavior | Implementation notes |
| --- | --- | --- |
| Welcome | The name keyboard opens on first entry. After dismissal, focus starts at the name field. Down moves through Privacy and Cookie Policy, User Agreement, then Accept. A acts on the focused row. | The name uses green corners, the legal links use white text with their native globe art, and Accept uses the selected button face. Returning from the browser restores the originating link. Name validation still gates Accept. |
| Player-name keyboard | A on the name field opens the keyboard in Welcome, Add Player and Edit Profile. | The Xbox system keyboard owns input while open. Closing it restores name-field focus and sends the edited value through native validation. |
| Skip Base Game Content | Yes starts selected on the right. Left selects No and A activates the focused choice. | `skip-base-game` identifies the pinned Reflourished delegates for the applicable build. A held from Welcome cannot choose Yes. B has no choice action. |
| Select a Player | Up from title Play and then A opens the player list. Up/down moves between profiles. A opens the focused profile editor, Y opens Add Player and B closes. | `profiles` prefers the active profile when present. The pencil belongs to the selected row. Add Player has inline Y. |
| Add Player / new profile | Starts on the name field. Down reaches the primary action, A activates focus and B goes Back. | `new-profile` uses the profile editor without Delete. The primary action follows native name validation. |
| Edit Profile | Starts on the name field. Down selects Save, Left selects Delete and Right returns to Save. A acts on focus and B goes Back. | `profile-editor` uses name-field corners and selected button faces. The earlier direct Y for name and X for Delete were retired. |
| Delete Profile confirmation | Keep starts selected on the right. Left selects Delete and A activates the focused choice. | `delete-confirmation` resolves the native Delete and Keep delegates. Keep returns focus to Delete in the editor. A needs a fresh press, and B/X have no choice action. |
| Settings | Menu on the title opens Settings. Up/down selects rows, left/right adjusts Music or Sound FX, A activates the selected action or toggle, and B closes. | Prefers News and Updates. The native list backing provides the selection highlight and restores the row and scroll position after a child closes. The Notifications and frame-rate toggles are rows in this panel. |
| News and Updates article | A on the Settings row opens the article. The left stick scrolls continuously and B goes Back. | `news` is a separate Settings pane for input ownership. The B glyph sits on the native Back control. The title News route can open this pane through the announcements footer. |
| Title announcements | Opens from title News. Left/right browses cards, A follows the current card's link when available, Y opens News and Updates, and B dismisses. | `announcements` is a host overlay with its own input owner. Title controls and their News badge are suppressed while the overlay is foreground. |

Sources and replay routes are in the [main menu adapter](../../../xbox/host/guest_main_menu.h),
[title overlay renderer](../../../xbox/host/game_mouse_cursor.h),
[main menu controller plan](../../plans/done/2026-12-14-main-menu-controller.md) and
[screen audit manifest](../../../scripts/screen-audit-routes.json).

## Gameplay, objectives and rewards

Two-choice dialogs in this section use left/right on the D-pad or left stick.
A activates the selected face. B has no choice action in the named
confirmations.

| Dialog or route | Default and controller behavior | Implementation notes |
| --- | --- | --- |
| Tutorial choice | Play Through on the right. Left reaches Skip Over. | `tutorial-choice` uses the native tutorial delegates. This is separate from the title's Skip Base Game Content choice. |
| Turbo tutorial Continue | Continue stays focused for directional input. A advances. | `turbo-tutorial` recognizes the native Continue delegate and uses the fixed selected face. |
| Zen Garden and other feature unlocks | A advances the sole Continue action. The button has inline A artwork and widens when the label needs room. | `feature-unlock` follows the native `FeatureUnlockDialog` adaptor and its named Continue control. The Zen Garden banner is `images/initial/ui/feature_unlock/feature_key_art_zen_garden.png` in the OBB's `UI_Feature_Unlock_Common` group. If the placeholder appears on an update, check that the `IMAGE_UI_FEATURE_UNLOCK_FEATURE_KEY_ART_ZEN_GARDEN` resource resolves in this dialog. |
| Level Objectives, pre-level or other Continue-only award | A advances the sole visible native button. | `level-award` can cover objectives and other award panels. The one-button path uses the shared inline action when the native button qualifies. |
| Completed Level Objectives with Travel Log | Continue on the right. Left focuses Travel Log and Right returns to Continue. A activates focus. | Also reported as `level-award`. Capture checks the award's live panel and native button IDs, including the alternate Continue ID. Focus highlights the Travel Log button separately from its red **!** badge. The Camel Matching desktop replay checked both focus states and Continue at 1080p and 4K. |
| New Plant award | Starts on Next Level. Left and Right move among Exit to Map, Zen Garden, Travel Log and Next Level in screen order. A activates the focused button. | `level-award` uses the native award buttons and skips unavailable choices. Exit to Map and Zen Garden are also reachable on other award panels that offer them. |
| Pause | Resume starts focused. Left moves to Restart and then Save and Exit or Exit to Menu, as available. Up reaches Music. Down moves through Music, Sound FX and Resume. | Left/right adjusts a focused slider. A activates the selected action. Menu and B resume from any focus. Resume retains its Menu artwork. The previous direct X/Y actions were retired. |
| Exit Level confirmation | Cancel on the left. Right selects Exit. | `pause-confirmation` with the native Exit Level delegates. A on Cancel returns to Pause. |
| Save and Exit confirmation | Cancel on the left. Right selects the exit action. | Uses the native leave/save delegates under `pause-confirmation`. The audit focus name for the affirmative action is `exit`. |
| Restart confirmation | Cancel on the left. Right selects Restart. | Uses the native Restart delegates under `pause-confirmation`. A on Cancel returns to Pause. |
| Endless Zone Start Level and results | Start Game or the applicable retry action starts selected. Left/right move among visible actions, including Save and Quit. A activates focus. | `danger-room-results` follows the live list of the current panel. Both native start IDs are supported. The panel takes input from the underlying card screen. |
| Exit Endless Zone confirmation | Cancel starts selected. Right selects Retire. | `pause-confirmation` uses the Endless Zone's separate native delegate pair. |
| Arena and Rift exit confirmations | Cancel starts selected. Right selects Forfeit. | `pause-confirmation` covers the native Joust and Rift pairs. Rift and its Zomboss variant use the same action delegates. |
| Continue without perks | Repick starts selected. Left/right follow the visible button order. | `perk-confirmation` handles both native Repick/Continue delegate pairs, including their reversed registration order. |
| Restart to continue a streak | No starts selected. Move to Yes to restart. | `streak-confirmation` uses the native Continue? delegate pair. |
| Defeat / Game Over with multiple actions | Retry is preferred. Left/right moves among the available entries in native order, Exit, optional Zen Garden, and Retry. | `level-defeat` uses the native button list and skips unavailable entries. The historical defeat replay exercised Retry. |
| Defeat / Game Over with only Continue | A activates Continue. | The one-entry defeat list keeps its own focus and uses the eligible single-button treatment. |
| Winning-board pickup and subsequent award | A collects the ready native reward. Each ensuing note, narration scene or award panel takes its own input. | `level-reward` is the pickup stage, including taco and note rewards. The following dialog uses its own route and readiness checks. |

See the [gameplay dialog adapter](../../../xbox/host/guest_game_dialog.h),
[reward pickup adapter](../../../xbox/host/guest_gameplay_collect.h),
[dialog choice fixture](../../../tools/test-dialog-choices.cpp) and
[pause confirmation routes](../../../scripts/confirmation-audit-routes.json).

## Purchases and chooser panels

| Dialog or route | Controller behavior | Implementation notes |
| --- | --- | --- |
| Plant Food HUD offer | Hold Y to reveal the native offer and invoke its purchase action at one second when available. | Uses the live plus-button eligibility. A quick Y tap still applies Plant Food. The HUD offer and any resulting confirmation are separate input paths. [HUD adapter](../../../xbox/host/guest_gameplay_hud.h) |
| In-level price confirmation, including the scripted Plant Food offer | A confirms the price and B uses the separate header X. | `purchase-confirmation` matches one native list action plus a separate X. The price uses the selected face. Ancient Egypt Day 3 is a documented Plant Food route. |
| In-level plant purchase receipt | A activates Continue. | `purchase-receipt` recognizes the Continue callback type rather than using the visible label as its identity. The native label can receive the inline A treatment. |
| Seed Chooser | Directions select plants, A acts on the focused packet, and X starts the level when Let's Rock is enabled. | `plant-select` covers the chooser and its subpanels. Let's Rock has inline X only while enabled. The seed bank and grid have distinct focus paths. |
| Seed Chooser Plant Details | Y enters an actionable Details pane, directions move among offers and the heart, A activates focus and B returns to the chooser. | Prefers Upgrade, then Buy, then the leftmost available offer, then the heart. The pane owns input until closed or a child dialog takes priority. Return restores selection and scroll, or returns to the corresponding seed-bank slot. |
| Bonus Seed Slot | RT opens the slot panel. Rent starts selected if available. Left selects Buy and A activates focus. | Uses the remaining action if one disappears and clears offer focus if both disappear. The old direct stick-click offer bindings were retired. |
| Store shelf | Directions select an offer. A activates its price or opens its category, View opens available offer info, LB/RB change tabs and B closes. | The focused offer drives the price pulse. Nested dialogs own input and the shelf retains focus for return. |
| Store Bundle Details / offer info | View opens details. A activates the selected price, B closes and the D-pad or stick can scroll long details. | `store-dialog` matches the native offer content. The close action belongs to the visible header control. |
| Store price confirmation | A activates the selected price and B closes using the separate X when present. | Shares the shop dialog adapter with Sprouts. The single native list action drives the selected face. |
| Store receipt | A activates the selected Continue to return to the shelf. | Uses the single list action while the Store owns the parent route. |
| Store two-choice confirmation | Cancel starts selected. Left/right moves between Cancel and Confirm and A activates focus. | Both native button IDs must resolve in the active list. B has no choice action. |
| Zen Garden Sprouts shop | Y opens the shop. Directions select a card, A activates its price and B closes. | `zen-sprouts` waits for the entrance animation to settle so overlapping cards cannot create misleading focus. |
| Sprouts price confirmation | A activates the selected price. B closes an available native close control. | `zen-dialog` uses the shared shop adapter while the Sprouts shop is present. |
| Sprouts receipt | A activates the selected Continue to return to the shop. | Uses the single list action while Sprouts owns the parent route. |
| Zen Garden Purchase Empty Slot | A on the eligible pot opens the offer. A confirms the five-gem price and B closes. | The compact visible X is the B target. The full-panel outside-tap control is separate. Closing preserves selection on the pot. |
| Zen Garden two-choice confirmation | Cancel starts selected. Left/right moves between Cancel and Confirm and A activates focus. | Shares the Store choice handling. B has no choice action. |

See the [seed chooser](../../../xbox/host/guest_seed_chooser.h),
[gameplay dialogs](../../../xbox/host/guest_game_dialog.h),
[Store](../../../xbox/host/guest_store.h) and [Zen Garden](../../../xbox/host/guest_zen_garden.h)
adapters and the [UI improvement record](../../plans/done/2026-12-16-ui-improvement-pack-1.md).

## Map, activities, Almanac and Arcade

| Dialog or route | Controller behavior | Implementation notes |
| --- | --- | --- |
| World Preview / Review | Y opens the current world's available Review action. B closes the preview. | `world-preview` prefers the live X and can call the native close action when the X target is unavailable. The map Review label has inline Y. |
| Map unlock popup with View in Almanac | A opens the Almanac when the button is visible and laid out. B dismisses the popup. | Identifies the localized View in Almanac action, removes camera translation from the live bounds and lays out inline A. The map selection corners sit behind the popup. |
| Travel Log / Activities, Daily, World, Epic and Events | X opens Activities from the title when available. LB/RB change tabs, up/down selects cards, A claims or plays the focused card and B closes. | `quests` shares a frame across tabs and stores selection by tab. Play uses inline A, while Claim keeps its own prompt. Card badge art stays above the focus outline. |
| Travel Log / Activities opened from a level award | Uses the same LB/RB tabs, up/down card selection, A card action and B close as Activities elsewhere. An empty tab still supports tab switching and closing. | `quests` takes input while it covers the award. Closing it returns to the award. |
| Select Event | LS press opens the picker when the map reports active events. Left/right changes card, A opens the selected event and B closes. | `select-event` is a host modal with its own input owner. It routes selection through the corresponding live map event widget. |
| Thymed Event Details | LB/RB switches available tabs, left/right browses stages, A plays, Menu opens event info, View opens the focused reward and B closes. | `event-details` remembers stage focus by track. The stage marker drives the outline and scrolling. Play uses inline A. Bumper artwork appears when multiple tabs are reachable. |
| Thymed Event info / stage reward info | Open with Menu for event-wide info or View for the focused reward. B closes the active info popup. | The info popup uses its own modal owner and `event-reward-info` audit label. On the parent, button artwork occupies the native info icon bounds. |
| Almanac, Plants / Zombies / Power-Ups | LB/RB changes tabs, directions browse entries, the right stick scrolls applicable descriptions, and B closes. | The controller follows the native preview or power card. Plants uses native entry corners. Zombies and Power-Ups use the adapter's focus outline. |
| Arcade Box | LT opens the box from the map when available. Up/down moves the selector, A chooses Vasebreaker or I, Zombie, and B closes. | `arcade` captures the visible native root and selector. |
| Vasebreaker and I, Zombie level or pack panel | Left/right browses levels and packs, A starts the focused level or Endless option, View opens the focused pack reward and B goes Back. | `arcade-levels` follows live native availability. Y, X and LT open available power-up info. |
| Arcade power-up tooltip | B dismisses the tooltip. | `arcade-power-info` uses the tooltip's native touch layer. The B binding has no extra prompt and takes priority over the covered mode panel. |

See the [map](../../../xbox/host/guest_map_menu.h),
[event details](../../../xbox/host/guest_event_details.h),
[Activities](../../../xbox/host/guest_main_menu.h),
[Almanac](../../../xbox/host/guest_almanac.h) and [Arcade](../../../xbox/host/guest_arcade.h)
adapters.

## Narration, notes and tutorial help

| Presentation | Controller behavior | Implementation notes |
| --- | --- | --- |
| Click-ready speech bubbles | A advances one ready line. Controller mode shows the A artwork inside the continue instruction. | The narration manager determines readiness. Inline rendering follows the actor currently drawing, including when a native advance replaces it mid-frame. This covers lawn, map, scripted Arcade and Zen Garden conversations using that manager. |
| Top and bottom narration banners | A advances click-ready lines. Banners use the existing corner prompt where visible. | Timed lines follow native timing. Blackout can hide the prompt while preserving the native advance gate. |
| Full-screen collectible notes | A advances a ready line, with the usual upper-left prompt when shown. | The adapter recognizes both pickup-started and award-started notes. A note can own input while the award remains the native modal. The [note catalog](tap-to-advance-inventory.md#full-screen-collectible-notes) lists all 15 definitions and their known routes. |
| Action-gated lessons and help copy | Perform the indicated gameplay action. Lawn advice uses inline artwork on supported instructions. | Narration with `{NO_CLICK}` leaves gameplay input available. The tutorial catalog distinguishes text adaptations, timed messages and routes checked in play. |

See the [narration adapter](../../../xbox/host/guest_game_dialog.h),
[tutorial advice adapter](../../../xbox/host/guest_tutorial_advice.h),
[tutorial coverage catalog](../../plans/done/2026-12-17-controller-tutorial-coverage.md) and
[narration transition fixture](../../../tools/test-narration-transition.cpp).

## Shared fallback and coverage boundaries

- The generic gameplay and unknown-modal paths can offer A when the active
  native tree has exactly one visible supported button and that button is
  actionable. The shared inline renderer can fit the glyph into the native
  button label. A multi-action dialog needs a matching focus or shortcut
  adapter before it gets controller actions.
- Build Version and Help are reachable via Settings rows. Their child
  surfaces and any further dialogs need individual verification. The
  screen audit records their entry actions. Likewise, the Arcade pack reward
  has a verified source binding on its parent panel, while its child
  presentation has no dedicated adapter identified in this inventory.
- The source sweep checked the Pause dialog factory and both perk-selection
  paths in the pinned guest. Console and visual verification of the mode-specific
  pairs still requires the corresponding game modes and saved state.
- The retired controller sampled pixels to guess a Continue button on
  Objectives and similar panels, and offered a stick-click cursor toggle.
  The current controller uses live widget identity and native callbacks.
  The older shortcut maps and early main-menu mockups are historical
  references. [Legacy implementation](../legacy-controller/README.md)
