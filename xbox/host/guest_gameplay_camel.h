/* Controller navigation for Camel Matching. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_CAMEL_H
#define PVZ2_GUEST_GAMEPLAY_CAMEL_H

enum {
    CAMEL_BOARD_LISTENERS = 0x3e8, CAMEL_LISTENER_STRIDE = 0x78, CAMEL_LISTENER_OBJECT = 0x18,
    CAMEL_TOUCH_TYPE = 0x23e7978, CAMEL_REFERENCE = 0x08, CAMEL_GROUND_Y = 0x1c, CAMEL_HEIGHT = 0x20,
    CAMEL_ACCEPTS_TOUCH = 0x44c, CAMEL_TOUCH_BOUNDS = 0xc4d9ac, CAMEL_TOUCH_DOWN = 0xb1c7f0,
    CAMEL_MODULE_PHASE = 0x78, CAMEL_PHASE_PLAY = 9,
};

static void gameplay_camel_mouse_hint(void *cpu, uint64_t board)
{
    if (!startup.input.menu_pad.device || startup.input.keyboard_prompts) return;
    if (!gameplay_native.camel_mouse_hint_shown) {
        if (menu_read_int(cpu, gameplay_native.camel_module + CAMEL_MODULE_PHASE) != CAMEL_PHASE_PLAY)
            return;
        const auto advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
        if (!advice || gameplay_advice_countdown_visible(cpu, advice))
            return;
        gameplay_native.camel_mouse_hint_shown = gameplay_force_advice(cpu, camel_mouse_hint.native_text);
    }
    if (gameplay_native.camel_mouse_hint_shown) gameplay_update_forced_advice(cpu, board);
}

struct gameplay_camel_target {
    uint64_t id, object;
    game_menu_rect bounds;
    int row;

    float x() const { return bounds.x + bounds.w * 0.5f; }
    float y() const { return bounds.y + bounds.h * 0.5f; }
};

static game_menu_rect gameplay_camel_surface(const game_gameplay_view &view, game_menu_rect bounds)
{
    const float sx = view.lawn.w / (view.columns * PLAY_GRID_CELL_W);
    const float sy = view.lawn.h / (view.rows * PLAY_GRID_CELL_H);
    return {view.lawn.x + (bounds.x - PLAY_GRID_LEFT) * sx,
            view.lawn.y + (bounds.y - PLAY_GRID_TOP) * sy, bounds.w * sx, bounds.h * sy};
}

template <typename Visitor>
static void gameplay_camel_targets(void *cpu, const game_menu_view &view, uint64_t only, Visitor visit)
{
    const auto &board = view.gameplay;
    const auto listeners = menu_read_pointer(cpu, board.board + CAMEL_BOARD_LISTENERS);
    uint64_t first;
    const unsigned count = listeners ? map_vector_size(cpu, listeners, CAMEL_LISTENER_STRIDE, 256, &first) : 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto object = menu_read_pointer(cpu, first + i * CAMEL_LISTENER_STRIDE + CAMEL_LISTENER_OBJECT);
        if (!menu_has_type(cpu, object, CAMEL_TOUCH_TYPE) || !menu_flag(cpu, object, CAMEL_ACCEPTS_TOUCH))
            continue;
        // A listener is registered before its sign rises out of the ground.
        if (menu_read_float(cpu, object + CAMEL_HEIGHT) < 0) continue;
        const auto id = menu_read_pointer(cpu, object + CAMEL_REFERENCE);
        if (!id || (only && id != only)) continue;
        game_menu_rect bounds;
        if (!gameplay_hud_bounds(cpu, object, CAMEL_TOUCH_BOUNDS, &bounds)) continue;
        const auto visible = game_menu_clip(gameplay_camel_surface(board, bounds), view.surface);
        if (visible.w <= 0 || visible.h <= 0) continue;
        const float y = menu_read_float(cpu, object + CAMEL_GROUND_Y);
        const int row = (int)game_grid_clamp(floorf((y - PLAY_GRID_TOP) / PLAY_GRID_CELL_H), 0, board.rows - 1.f);
        visit(gameplay_camel_target{id, object, bounds, row});
        if (only) return;
    }
}

static gameplay_camel_target gameplay_choose_camel(void *cpu, const game_menu_view &view,
                                                   const game_gameplay_controller &state, int dx, int dy)
{
    gameplay_camel_target current{}, next{}, fallback{};
    if (state.camel_panel)
        gameplay_camel_targets(cpu, view, state.camel_panel, [&](auto target) { current = target; });
    if (current.id && !dx && !dy) return current;

    const float origin_x = current.id ? current.x() : state.camel_x;
    const int origin_row = current.id ? current.row : state.camel_row;
    float next_score = 0, fallback_distance = 0;
    int next_lane_priority = 0;
    gameplay_camel_targets(cpu, view, 0, [&](auto target) {
        const int lane_delta = target.row - origin_row;
        const float x_delta = target.x() - origin_x;
        const int lanes = abs(lane_delta);
        const float distance = fabsf(x_delta);
        if (!current.id) {
            const float score = state.camel_had_panel ? distance + lanes * PLAY_GRID_CELL_W : target.x();
            if (!fallback.id || score < fallback_distance ||
                (score == fallback_distance && target.row < fallback.row)) {
                fallback = target;
                fallback_distance = score;
            }
            return;
        }
        // Up and down weigh one lane like one column of sideways travel.
        // Left and right prefer the current lane, then the nearest lane.
        if (dy ? lane_delta * dy <= 0 : x_delta * dx <= 0) return;
        const int lane_priority = dy ? 0 : lanes;
        const float score = dy ? distance + lanes * PLAY_GRID_CELL_W : distance;
        if (!next.id || lane_priority < next_lane_priority ||
            (lane_priority == next_lane_priority && score < next_score)) {
            next = target;
            next_lane_priority = lane_priority;
            next_score = score;
        }
    });
    return next.id ? next : current.id ? current : fallback;
}

static uint64_t gameplay_camel_sign_node(void *cpu, uint64_t root)
{
    if (!root) return 0;
    const auto definition = menu_read_pointer(cpu, root + 0x18);
    if (!definition) return 0;
    uint64_t frames, layers;
    const auto frame_count = map_vector_size(cpu, definition + 0x20, 0x38, 4096, &frames);
    const auto layer_count = map_vector_size(cpu, definition + 0x70, 0x24, 65536, &layers);
    const float frame = menu_read_float(cpu, root + 0x0c);
    if (!(frame >= 0 && frame < frame_count) || !layer_count) return 0;
    // PopAnim stores the active layer indices per frame. Other copies of the sign
    // node belong to different clips and can retain a transform from an old frame.
    uint64_t first, children;
    const auto count = map_vector_size(cpu, frames + 0x38 * (unsigned)frame, 4, 128, &first);
    const auto child_count = map_vector_size(cpu, root + 0x48, 0x40, 128, &children);
    constexpr std::string_view panel_name = "_zombie_egypt_camel_boards";
    for (unsigned i = 0; i < count; ++i) {
        const unsigned index = menu_read_int(cpu, first + i * 4);
        if (index >= layer_count) continue;
        const auto layer = layers + 0x24 * index;
        if (!menu_flag(cpu, layer, 6)) continue;
        const unsigned child = menu_read_int(cpu, layer);
        if (child >= child_count) continue;
        const auto node = menu_read_pointer(cpu, children + child * 0x40 + 8);
        const auto node_definition = menu_read_pointer(cpu, node ? node + 0x18 : 0);
        if (!node_definition) continue;
        // libc++ uses a long string here because this node name exceeds 22 bytes.
        const auto name = node_definition + 8;
        if ((menu_read_int(cpu, name) & 1) && menu_read_pointer(cpu, name + 8) == panel_name.size()) {
            const auto data = menu_read_pointer(cpu, name + 0x10);
            if (data && !memcmp(startup_host_ptr(cpu, data), panel_name.data(), panel_name.size())) return node;
        }
    }
    return 0;
}

static void gameplay_camel_animate_frame(void *cpu, uint64_t object, game_menu_rect &frame,
                                         const int32_t *source, const int32_t *dest)
{
    const auto animation = menu_reflected_object(cpu, object + 0xa8);
    const auto rig = menu_read_pointer(cpu, animation ? animation + 0x20 : 0);
    const auto sign = gameplay_camel_sign_node(cpu, menu_read_pointer(cpu, rig ? rig + 0x60 : 0));
    if (!sign) return;

    float joint[6], canvas[6];
    memcpy(joint, startup_host_ptr(cpu, sign + 0x30), sizeof joint);
    memcpy(canvas, startup_host_ptr(cpu, rig + 0x7c), sizeof canvas);
    // The fitted touch rectangle is in the sign's idle pose. Apply the live joint's
    // displacement in the native draw basis, including the camera and rig scale.
    constexpr float idle_x = 99.65f, idle_y = -94.8f;
    const float dx = joint[2] - idle_x, dy = joint[5] - idle_y;
    const float sx = (float)dest[2] / source[2], sy = (float)dest[3] / source[3];
    const float x = (canvas[0] * dx + canvas[1] * dy) * sx;
    const float y = (canvas[3] * dx + canvas[4] * dy) * sy;
    if (fabsf(x) < frame.w && fabsf(y) < frame.h) {
        frame.x += x;
        frame.y += y;
    }
}

static void gameplay_leave_camel(game_gameplay_controller &state, const game_gameplay_view &board)
{
    if (!state.camel_had_panel || !board.columns || !board.rows) return;
    const float column = (state.camel_x - PLAY_GRID_LEFT) / PLAY_GRID_CELL_W;
    state.column = (int)game_grid_clamp(floorf(column), 0, board.columns - 1.f);
    state.row = (int)game_grid_clamp((float)state.camel_row, 0, board.rows - 1.f);
    state.aim_x = state.column + 0.5f;
    state.aim_y = state.row + 0.5f;
    state.camel_had_panel = false;
    state.camel_panel = 0;
    state.camel_pickup_count = 0;
    state.collect_at = 0;
}

static void gameplay_present_camel(void *cpu, game_menu_view &view, const game_gameplay_controller &state,
                                   const int32_t *source, const int32_t *dest, bool after_draw,
                                   game_gameplay_cursor_view &cursor)
{
    if (state.board != view.gameplay.board || state.pointer_active || !state.camel_panel) return;
    gameplay_camel_targets(cpu, view, state.camel_panel, [&](auto target) {
        auto &play = view.gameplay;
        const auto panel = gameplay_camel_surface(play, target.bounds);
        cursor.cell = {panel.x + panel.w * 0.055f, panel.y - panel.h * 0.04f,
                     panel.w * 0.92f, panel.h * 0.88f};
        if (after_draw) gameplay_camel_animate_frame(cpu, target.object, cursor.cell, source, dest);
        cursor.aim_x = cursor.cell.x + cursor.cell.w * 0.5f;
        cursor.aim_y = cursor.cell.y;
        cursor.show_cursor = true;
    });
}

#endif
