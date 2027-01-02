# Gameplay controller cursor

Reference for the future lawn-controls work in [Playable level and lifecycle](../plans/done/2026-12-14-playable-level-and-lifecycle.md). Match the feel of Replanted on the lawn using the supplied green artwork for Reflourished.

## What to match

The cursor has two independently positioned parts. The **arrow** shows the freely moving controller aim and comes to rest above the selected cell. The **four corner brackets** frame the selected cell. When a seed packet is held, the translucent plant preview shares that cell with the brackets. Confirm should resolve to the cell the player sees framed, even while the arrow is between cells or returning to its resting position.

| Behavior | Replanted reference |
| --- | --- |
| Breathe | The arrow and the bracket group each bob vertically on their own loop. The arrow stays pointed down. The four corners move together and keep their spacing. In the 264 × 274 crop, the arrow moves about 5 px peak to peak on a roughly 1 s loop, while the brackets move about 4 px peak to peak on a roughly 2 s loop. Keep those offsets visual so neither loop moves the hit point or the plant preview. |
| Free stick movement | The arrow can travel within a cell and away from its top-center anchor. The brackets and preview stay on the current cell until the aim maps to another one. The arrow keeps moving through the boundary while the brackets and preview switch cells together. |
| Sticky rest | When movement input is inactive, the arrow eases toward the current cell's anchor, centered above the top brackets. Fresh input takes over immediately from the current arrow position. Keep the idle bob running through this transition. |
| D-pad navigation | A direction press steps the selected cell immediately. Held input repeats. On a normal lawn, the arrow immediately re-anchors above each stepped-to cell, with the same idle animation there. Movement stops at the board edge. |

### Recording checkpoints

`cursor.mp4` is a 23.7 s, 30 fps close-up of the resulting motion and placement preview. The input paths above come from the installed build.

| Time | What to compare |
| --- | --- |
| 0.00–0.60 and 18.40–22.20 | The arrow rests at the horizontal center while both vertical loops run. The preview stays on the cell. |
| 3.80–4.40 | The arrow moves left through the space between cells. At about 3.93 s the brackets and preview are on the left cell while the arrow is still between the old and new anchors. It finishes above the left cell. |
| 4.80–6.20 | The arrow makes a large free excursion above the lawn. The left-cell brackets and preview stay in place. |
| 6.73–7.57 | Farther upward movement takes the brackets to a position partly outside the crop and the preview disappears. Both return to the visible lawn cell. Capture the full board to check where selection and placement validity change. |
| 10.00–10.80 and 16.80–18.40 | The cell changes before the arrow settles. The second sequence also shows fast left-right reversals without waiting for the arrow to settle. |
| 22.17–22.35 | The arrow, brackets, and preview all disappear. The trigger is unknown. |

## How Replanted drives it

The local Windows install at `D:\Games\Plants vs. Zombies - Replanted` reports version `1.2.1173`. The install contains the Unity IL2CPP binary and data. The following comes from `GameAssembly.dll`, `Replanted_Data/il2cpp_data/Metadata/global-metadata.dat`, and the `gamepadcursors` and `gamepadcursordefinitions` bundles under `Replanted_Data/StreamingAssets/aa`.

- `Source.Controllers.GamepadCursorController` has separate indicator and cell highlight objects and a resting offset between them. `Reloaded.Gameplay.GamepadCursor.UpdatePosition` maps a continuous pointer position into board grid coordinates. `Reloaded.Gameplay.CursorPreview` tracks its own grid coordinates for placement. The `A_GameplayCursorArrowLoop` and `A_GameplayCursorLoop` clips are assigned to separate arrow and highlight animators in the cursor bundle.
- With analog movement active, `_onMoveActionInProgress` feeds an input vector scaled by cursor speed to `_moveIndicator`. The indicator advances continuously within configured bounds. `_updateMousePosition` converts the indicator back into a gameplay position and updates the grid target as soon as the aim crosses a cell boundary.
- On release, `Update` advances the reset timer with game delta time and interpolates **from the current indicator position on each update** toward the highlight's position plus the resting offset. The blend factor is the elapsed reset time divided by `CursorResetTime`, clamped to 0–1. Both local player definitions set `CursorResetTime` to 2 s, and the repeated interpolation closes most of the gap well before that. Use this recurrence for the feel of the return. A fixed two-second tween from the release point produces a slower visible return.
- The D-pad path uses `UpdateGridPositionFromDelta` and immediately puts the indicator at the new highlight position plus the offset. It accepts the initial press and uses an unscaled repeat timer with a base interval of `0.5 s / indicatorSpeedScale`. The regular lawn path clamps the target to the grid. Replanted also has different handling for special board modes, so treat these notes as the normal lawn reference.

## Reflourished art and integration

| Art | Use |
| --- | --- |
| [Green arrow](../../assets/cursor/arrow-green.png) | Use the supplied 285 × 172 RGBA sprite. Preserve its aspect ratio and align the tip to the arrow's visual anchor. At rest, center it above the top edge of the selected cell's bracket frame. |
| [Green corner](../../assets/cursor/corner.png) | Use the supplied 62 × 53 RGBA top-left corner. Mirror it horizontally and vertically to make the other three corners while keeping their outside edges aligned to the cell. |
| [Four-corner layout](../../assets/cursor/IMAGE_UI_PACKETS_SELECT.png) | Use the assembled green frame as a visual reference. Size and position the four corners from the live cell rectangle so the stroke and corner proportions stay consistent across layouts. |

Keep the continuous aim, logical cell, and animated draw positions independent. Use the guest's live board geometry for aim-to-cell mapping and calculate placement from the same cell used by the brackets and preview. Draw with the same viewport transform as the host's existing [pointer input](../../xbox/host/game_surface_input.h) and [overlay](../../xbox/host/game_mouse_cursor.h). The [retired controller](legacy-controller/README.md) has examples of board inspection and guest touch delivery that can inform the integration.

Scale the green sprites and the bob distances against the live cell size. The clip's two cell centers are about 113 px apart, so its measured 5 px and 4 px bob distances are useful proportions for a first pass. Treat the supplied Modern Day mockup as the guide for green sprite size and spacing. Keep the anchor stable as the sprites breathe and use the guest's own placement validity to decide where the plant preview appears.

When gameplay controls are implemented, compare a slow stick sweep, release from within a cell, reversal during return, D-pad tap and hold at interior cells and board edges, and confirmation while the arrow is still moving. Capture a full-board run with an input trace to pin down stick deadzone, diagonal behavior, and HUD and board-edge transitions. Those details are outside the supplied crop.
