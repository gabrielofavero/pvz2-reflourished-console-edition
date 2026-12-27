# Controller navigation and dialog prompts

See the [controller dialog inventory](inventory/controller-dialog-inventory.md)
for per-dialog controls, entry routes and implementation notes.

Confirmation dialogs with two choices use left/right on the D-pad or left stick to
move focus and A to activate the selected button. Use the native selected button
appearance, without corner A/B shortcut badges. Exit Level, Save and Exit, Restart,
and two-button Store and Zen Garden confirmations start on Cancel. The tutorial
choice starts on Play Through. Level Objectives with a Travel Log button starts
on Continue. Use A on the focused choice, including Cancel.

Header close controls and tab shortcuts keep their controller glyphs.

Welcome's legal links use white text for controller focus, without corner markers.
The globe retains its original artwork. Opening either link restores focus on
return. Skip Base Game Content uses the pinned guest delegates, starts on Yes,
and requires a fresh A press after leaving Welcome. The title's News badge
hides with its button while a dialog or announcement covers the title controls.

For single-action dialogs with an inline prompt, put A before the native label.
Size the button for the
measured glyph, font space and label, retaining the content insets and at least
16% of the button height as padding on each side. Widen it around its existing
center only when needed, within the dialog width. Resize the native control and
any HotUIButton face together so artwork, content and hit bounds stay aligned.

Use the live widget bounds and the game surface transform for placement. The shared rules live in [the menu adapter](../../xbox/host/guest_main_menu.h) and [the controller overlay](../../xbox/host/game_mouse_cursor.h).

| Control | Placement |
| --- | --- |
| Tab pagination | Anchor **LB** to the outside edge of the leftmost visible tab and **RB** to the outside edge of the rightmost visible tab. Center each glyph vertically on its tab and leave a gap of 15% of the glyph height. The Activities and Thymed Events tab artwork extends past the right edge of its hit box, so include a right trim allowance of 8.5% of tab width. Fit both glyphs to the tighter margin when a tab is near the edge of the screen. Show pagination when at least two tabs can be reached. |
| Header X | Use the dialog-close anchor. Center **B** around 10% of the way across and 17% down the X button's bounds, keeping the X readable. The close and pagination glyphs use 3.6% of the game surface height. |
| Information | Draw **Menu** or **View** centered in the native info icon's bounds. Use **Menu** for dialog-wide information and **View** for the focused reward or offer. Hide the native badge during rendering in controller mode. The guest widget still receives input at its native position. |
| Level focus | Animate the four corners around the stage marker in place. Mark level rows explicitly so other rows can use the same corners with static spacing. |
