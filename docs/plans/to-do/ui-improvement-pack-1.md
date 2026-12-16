# UI Improvement Pack 1

## Phase 1 · Controller selection for primary and secondary buttons

Run these implementation prompts in order. Each has its own scope and acceptance checks. Add later parts as new prompts or phases as their requirements arrive.

The Phase 1 requirements below take precedence over the shortcut hints in the old mockups. The HTML illustrates the button states. Use `#FFF3B5` for selected text as requested. The mockups identify the screens, controls, and layout. [Button states](../../reference/button-states.html) · [Layout mockups](../../reference/layout-mockups/)

Phase 1 changes mockups **01–03, 09–10, 12, 23, 30, and 33** and qualifying controller adaptations found in code by Prompt 7. Preserve behavior and visuals for **04–08, 11, 13–22, 24–28, both 29 images, both 31 images, and 34**. **32** has no named mockup assignment. Scope each change to the confirmed screen or control, including when it shares a native dialog class with another screen.

### Prompt 1 · Add the controller-selected button state

1. Add an opt-in selected state for purple primary and brown secondary buttons. Show `#FFF3B5` label text and a subtle white layer over the rounded button face, below the label and its shadow. Keep existing artwork, borders, and foreground icons. Match the reference's ease-in-out pulse between 10% and 12% opacity, with 0.5 seconds in each direction. Show the effect while the button has controller focus and is idle. Preserve the native normal, pressed, and disabled behavior. [Button states](../../reference/button-states.html)
2. Use live widget identity and bounds for both drawing and input. Find a draw point where the pulse can sit below the label and tint the label independently. Check native text and price buttons before choosing the rendering path. Keep the existing green pulsating corners available for fields, legal rows, profile boxes, sliders, cards, and pots where later prompts call for them.
3. Use D-pad and left-stick navigation with the existing deadzone and repeat handling. Give each participating screen or dialog the default focus and directional links defined below. Unlisted directions leave focus where it is. Resolve **A** against the currently focused actionable target and call its existing native action once per press. Let the topmost modal or system keyboard own input and suppress held-input carryover during transitions. Store and Zen Garden continue to derive the highlighted button from their existing selection.
4. Keep prompt visibility independent from the action binding so an **A** action can work without an **A** PNG. Keep existing mouse and touch interactions. Reuse existing menu capture, controller dispatch, and green-corner drawing. [Menu state](../../../xbox/host/game_menu.h) · [Guest menu adapter](../../../xbox/host/guest_main_menu.h) · [Surface overlay](../../../xbox/host/game_mouse_cursor.h)

**Acceptance.** On a participating primary and secondary, verify normal, selected pulse, native press, and return to the correct state after release or a focus change. Confirm that the white layer stays within the face and beneath the label at 1080p and 4K. Check that an unrelated screen keeps its existing prompts and focus behavior.

### Prompt 2 · Welcome, Skip Base Game Content, and the title screen

**01 · Welcome.** Open the Xbox keyboard automatically when Welcome is first shown. After the keyboard closes, focus **Tap to Enter Name**, or the populated name field, with green corners. Move Down through **EA Privacy and Cookie Policy → EA User Agreement → Accept**, with Up taking the reverse path. Each legal row gets its own green corners spanning from its label through its globe icon. Keep their corner bounds separate at the full pulse extent. Move the first legal line up if needed to achieve clearance. **Accept** uses the selected button state when focused.

Remove every controller-button PNG from Welcome and retire the direct **Y**, **Menu**, and **View** bindings there. **A** reopens the keyboard, opens the focused legal link through the existing browser handoff, or activates **Accept**, according to focus. Keep the game’s name validation and Accept availability. Return to the name field after editing and keep the originating legal row focused on return from the browser when it is still available. Review the existing Welcome keyboard deferral when wiring automatic entry. [01 Welcome](../../reference/layout-mockups/01-welcome.jpg) · [Welcome keyboard and editor capture](../../../xbox/host/guest_main_menu.h)

**02 · Skip Base Game Content.** Default to **Yes** on the right. Left focuses **No** and Right returns to **Yes**. The selected primary or secondary pulses. Remove the **A** and **B** PNGs and the direct **B** action. **A** activates the focused choice. [02 Welcome prompt](../../reference/layout-mockups/02-welcome-prompt.jpg)

**03 · Title screen.** Default to **Play** with the selected button state. Up focuses the profile box with green corners. Down returns to **Play**. **A** opens Select a Player or starts Play according to focus. Remove the **A** and **Y** PNGs and retire the profile **Y** action. Settings, News, Activities, and other title icons retain their current prompts and shortcut buttons and stay outside this directional path. [03 Main menu](../../reference/layout-mockups/03-main-menu.jpg)

**Acceptance.** With a disposable fresh profile, verify automatic keyboard entry and name-field focus after dismissal. Exercise each legal row with both input methods for navigation, verify the non-overlapping corners and browser return, and try both Skip choices on separate test profiles. Check that holding **A** from Welcome does not choose **Yes** in the next modal. On the title screen, verify the profile and Play paths and the existing direct icon shortcuts.

### Prompt 3 · Edit Profile and Delete confirmation

**09 · Edit Profile.** Default to the name field with green corners. Down selects the purple **Save** button. From **Save**, Left selects the brown **Delete** button and Up returns to the name field. Right from **Delete** returns to **Save**. **A** opens name entry, saves, or opens Delete confirmation according to focus. Restore name-field focus after closing the keyboard. Remove the **Y**, **X**, and **A** PNGs and retire the editor’s direct **Y** and **X** actions. Keep the existing **B** Back shortcut and its prompt. Preserve native name validation and the saved or deleted profile result. [09 Edit Profile](../../reference/layout-mockups/09-edit-profile.jpg)

**10 · Delete confirmation.** Apply the same two-choice interaction as **02**. Default to the purple **Keep** button on the right. Left selects the brown **Delete** button and Right returns to **Keep**. **A** activates the selected choice. Remove the **A** PNG and the secondary PNG, shown as **X** in the mockup. Retire the direct **X** action and give **B** no choice action in this confirmation. Require a fresh **A** press after the editor opens the modal. [10 Delete confirmation](../../reference/layout-mockups/10-edit-profile-prompt.jpg) · [Editor and confirmation capture](../../../xbox/host/guest_main_menu.h)

**Acceptance.** Use disposable profiles to exercise the keyboard, Save, Keep, and Delete. Verify that one held **A** cannot both open and act on confirmation, **X** cannot confirm deletion, and **B** still goes Back in the editor. When Keep returns to the editor, restore focus to **Delete** if it is still available.

### Prompt 4 · Replace the Store and Zen Garden A glyphs

**12 · Store.** Replace the **A** PNG on the selected offer’s primary price button with the selected button state. Keep the green corners around the offer and continue following the existing offer selection, scrolling, tabs, and purchase action. Use the selected label color for the price text and keep currency icons at their native colors. [12 Store](../../reference/layout-mockups/12-store.jpg) · [Store adapter](../../../xbox/host/guest_store.h)

**23 · Zen Garden and Sprouts shop.** Apply the same visual substitution to the focused pot’s primary action when it has a visible actionable button and to the selected Sprouts pack’s primary price button. Keep the green corners around the pot or pack and preserve the existing grid and shop navigation, action routing, tools, and other shortcuts. A pot that only has green corners keeps that indication. [23 Zen Garden](../../reference/layout-mockups/23-zen-garden-1.jpg) · [23 Sprouts shop](../../reference/layout-mockups/23-zen-garden-2.jpg) · [Zen Garden adapter](../../../xbox/host/guest_zen_garden.h)

**Acceptance.** Move between offers, pots, and packs. Verify that the pulse follows the visible primary action and the green corners continue following the existing selection. Check partially clipped Store offers, a Zen pot without a visible action button, and **A** dispatch to the same native target as before. Use test profiles for purchase flows.

### Prompt 5 · Select Continue in the single-button dialog

**30 · Gameplay Continue dialog.** On the gameplay dialog shown in mockup 30, default to the purple **Continue** button and replace its **A** PNG with the selected button state. Leave focus on **Continue** for every directional input. **A** advances through the existing action. Verify the live dialog and button before opting in so other single-button dialogs keep their existing behavior. [30 Continue dialog](../../reference/layout-mockups/30-dialog-example.jpg) · [Gameplay dialog adapter](../../../xbox/host/guest_game_dialog.h)

**Acceptance.** Open the Turbo tutorial dialog from the mockup. Verify the pulse on entry, fixed focus on D-pad and left-stick input, and one advance per **A** press. Check a different single-button game dialog for regressions.

### Prompt 6 · Navigate and resume from Pause

**33 · In-game Pause.** Open with the purple **Resume** button selected. Left moves from **Resume → Restart → Save and Exit**. Right follows the reverse path. Up from **Resume** selects **Music**. Down goes **Music → Sound FX → Resume**, and Up from **Sound FX** returns to **Music**. Keep the green corners and left/right adjustment on the two sliders. Use the selected button state on the focused action in the bottom row. [33 In-game Pause](../../reference/layout-mockups/33-in-game-pause.jpg)

**A** triggers the focused bottom-row action. **Pause/Menu** and **B** resume directly from any focus in the Pause dialog. Keep the existing Pause/Menu hint on **Resume** for its direct shortcut. Remove the **X** and **Y** PNGs and retire their direct actions. Restart and Save and Exit use their existing native confirmation flows, which own input while open. [Pause and confirmation capture](../../../xbox/host/guest_game_dialog.h)

**Acceptance.** Verify the default on each new pause, both directions across the button row, and the full slider path. Verify that **Pause/Menu** and **B** resume even while a slider or destructive action is selected, and that **A** on **Resume** does the same. Check **X** and **Y** are inert in Pause, both confirmations still work, and a held button cannot activate a second modal or leak into gameplay. Check slider changes silently through telemetry or a silent sink.

### Prompt 7 · Find and migrate additional button adaptations

1. Audit the current controller code for purple primary and brown secondary buttons that still use an **A**, **B**, **X**, or **Y** glyph as a direct shortcut. Trace `GAME_MENU_A`, `GAME_MENU_B`, `GAME_MENU_X`, and `GAME_MENU_Y` from action registration through prompt drawing. Check both dialog-level targets and actions attached to a selected row or card, including compact and custom prompt paths. Inspect generic dialog handlers and their live variants, including tutorial choices, gameplay confirmations, purchases, defeat, and awards. Verify the actual button face and action in the running screen or replay before treating a binding as a match. [Menu capture and dispatch](../../../xbox/host/guest_main_menu.h) · [Gameplay dialogs](../../../xbox/host/guest_game_dialog.h) · [Prompt rendering](../../../xbox/host/game_mouse_cursor.h)
2. Compare the findings with the Phase 1 mockup scope. Apply this prompt to confirmed adaptations outside the named changes and explicit exclusions. Dedicated shortcuts for back, close, HUD icons, and other controls keep their existing behavior. For shared dialog classes, use the live dialog or action identity to target the confirmed variant.
3. Apply the shared selected state and remove the glyph for each migrated action. If a list, grid, or card already owns selection, let its focused item drive the button pulse and keep its green corners where present. Auto-select a single eligible button. For multiple buttons without existing focus, choose a deterministic default that preserves the existing primary intent and favors a non-destructive option in confirmations. Define the D-pad and left-stick paths from the live layout. Route **A** to the focused action and retire any direct face-button binding it replaces. Keep native callbacks, mouse and touch behavior, and modal input ownership.

**Acceptance.** Record each added screen or dialog variant, the buttons migrated, the previous shortcuts, and the new default focus and navigation. Verify that **A** invokes each focused action once, the replaced shortcuts are inactive, and shared handlers leave excluded variants alone. Check both the single-button and multiple-button paths where found.

### Prompt 8 · Verify Phase 1 and deploy the signed build

Run the changed-screen acceptance checks and sample unchanged screens with shared menu or dialog code. Use silent replays where available and verify controller behavior on Xbox at 1080p and 4K. Capture an idle and pressed state and at least two points in the pulse so layering and animation can be reviewed. Check focus and input after keyboard dismissal, browser return, controller reconnect, and closing child dialogs.

Follow the repo’s free-space and scratch cleanup instructions for builds and replays. Keep the signed Xbox APPX available, deploy via `scripts/xbox-run.ps1 -Deploy -Launch -Report`, and verify the installed Developer Mode version and the changed screens. Record the package version, verification evidence, and any blockers. If deployment is unavailable, record the blocker and the signed APPX path. [Build and deployment handoff](../../HANDOFF.md) · [Build and scratch instructions](../../../AGENTS.md)

## Phase 2 · Inwards button icons

Move the existing Xbox glyph into the label or instruction on mockups **06, 11, 14, 15, 27, 28, and both 29 images**. Keep the current bindings, activation conditions, navigation, and native actions. Other controller hints keep their current placement. In these prompts, `(A)`, `(Y)`, and `(X)` stand for Xbox button images.

### Prompt 9 · Lay out button glyphs inline with text

1. Reuse the current Xbox glyph art. Size the visible glyph to the rendered letter height while preserving its aspect ratio. Vertically align it with the visible text on the same line. Use the active font’s normal space advance between the glyph and each adjacent word.
2. Measure the glyph, spaces, and label with the active font and scale as one group. For a button, center that entire group horizontally within its live content bounds and keep it on the native label line. For a text element, align the composed line as the native instruction is aligned. Use live layout and clipping so the content tracks moving, scrolling, or resized controls.
3. Make inline placement opt-in at the specified controls. Suppress the old corner glyph when the inline glyph is present. Preserve native button artwork, text style, hit targets, and existing focus indicators. Keep the layout reusable for icon-before-text labels and a glyph between text runs. [Menu targets](../../../xbox/host/game_menu.h) · [Current glyph renderer](../../../xbox/host/game_mouse_cursor.h)

**Acceptance.** Check that the visible glyph matches the letter height, spacing reads as a normal space, and the combined group is centered without duplicate glyphs or text at 1080p and 4K.

### Prompt 10 · Move A into Activities and event Play buttons

**06 · Activities.** Render the currently selected card’s Play action as **(A) PLAY**. Keep the glyph with the same card that receives **A** as selection and scrolling change. Other visible cards retain **PLAY** until selected. Keep the existing green corners and tab shortcuts. [06 Activities](../../reference/layout-mockups/06-activities.jpg) · [Activity card capture](../../../xbox/host/guest_main_menu.h)

**14–15 · Event details.** Render the bottom Play button as **(A) PLAY** in both the Penny’s Challenge and Backyard Brain Bowl examples when Play is available for the current stage. Keep the existing stage selection and the native **A** action. [14 Event example](../../reference/layout-mockups/14-event-example-1.jpg) · [15 Event example](../../reference/layout-mockups/15-event-example-2.jpg) · [Event details adapter](../../../xbox/host/guest_event_details.h)

**Acceptance.** Move between activity cards and scroll the list, then open both event layouts and change stages. Verify the inline glyph belongs to the actionable Play button and **A** still launches the same card or stage.

### Prompt 11 · Move Y into world Review and Play Event

**11 · World map.** Render the selected world’s review control as **(Y) Review**. The current adapter treats Review as part of the selected world’s artwork. Find the live label or artwork draw path so the combined group can be centered and the original label is drawn only once. Keep the native Review hit area and the **Y** action as the carousel moves between worlds. [11 World map](../../reference/layout-mockups/11-world-map.jpg) · [Map adapter](../../../xbox/host/guest_map_menu.h)

**27 · Level selector.** Render the bottom event banner’s action as **(Y) PLAY EVENT**. Center the group in the button inside the banner. Keep the event timer and description in their own layout and preserve the existing **Y** action and banner availability. [27 Level selector](../../reference/layout-mockups/27-level-selector.jpg)

**Acceptance.** Navigate between worlds, open Review with **Y**, and launch the event from the level selector’s banner with **Y**. Confirm that the glyph stays with the live control and the banner’s other content stays in place.

### Prompt 12 · Put A inside the narration instruction

**28 · Gameplay narration.** Change the speech bubble’s instruction from **TAP TO CONTINUE** to **PRESS (A) TO CONTINUE** where the controller hint is shown. Keep the bubble’s dialogue and the existing **A** advance action. Remove the old glyph from the bubble corner. [28 Narration example](../../reference/layout-mockups/28-dialog-example.jpg) · [Narration adapter](../../../xbox/host/guest_game_dialog.h)

Use an instruction template with a named button placeholder. Render that placeholder as an inline glyph in the same layout pass as the surrounding text. Measure and center the complete line in the instruction area, with one normal font space on each side of the glyph in English. Let the template control the token’s position so translated text and future instructions can place it elsewhere. Use the game’s existing localization path for the wording and preserve any existing touch-only instruction and touch-to-advance behavior.

**Acceptance.** Advance through several lines and bubble positions. Verify one inline glyph, legible and centered instruction text, and one advance per **A** press. Check a reordered template or longer supported translation to verify placement follows the token and available space.

### Prompt 13 · Move X into the enabled Let’s Rock button

**29 · Plant selector, full and empty.** On the bottom-right primary button, render **(X) LET'S ROCK!** when the game enables it. In the disabled state, show only the centered **LET'S ROCK!** with its existing disabled styling. Use the live native enabled state for the label layout. Keep the existing **X** binding and its availability rules. [29 Plant selector, empty](../../reference/layout-mockups/29-plant-selector-empty.jpg) · [29 Plant selector, full](../../reference/layout-mockups/29-plant-selector-full.jpg) · [Seed chooser adapter](../../../xbox/host/guest_seed_chooser.h)

**Acceptance.** Fill and unfill the seed roster. Verify that the glyph appears and disappears as the native button enables and disables, and that each label remains centered. Check that **X** starts the level only when the game allows it.

### Prompt 14 · Verify Phase 2 and deploy the signed build

Run the acceptance checks for **06, 11, 14, 15, 27, 28, and both 29 states** at 1080p and 4K. Verify spacing and centering against the live font, check the enabled and disabled seed chooser states, and confirm the existing shortcuts still reach their native actions. Sample a Phase 1 pulsing button and a control with an external glyph to catch shared renderer regressions. Use the silent replay, scratch cleanup, signed build deployment, and Xbox version verification steps from Prompt 8.
