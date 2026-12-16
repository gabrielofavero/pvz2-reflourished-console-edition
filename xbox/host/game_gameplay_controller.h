/* Grid selection and continuous gameplay aim. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_GAMEPLAY_CONTROLLER_H
#define PVZ2_GAME_GAMEPLAY_CONTROLLER_H

#include "game_grid_cursor.h"

struct game_gameplay_controller : game_grid_cursor {
    uint64_t board, preview_seed, conveyor_seed;
    unsigned seed, power;
    int preview_column, preview_row;
    double hold_start, collect_at;
    bool holding_mower, preview_ready;
    float hold_progress;
};

typedef struct {
    bool activity, launch_mower, confirm;
} game_gameplay_input;

static inline unsigned gameplay_cycle(unsigned mask, unsigned count, unsigned current, int direction)
{
    if (!mask || !count) return 0;
    unsigned i = current % count;
    for (unsigned checked = 0; checked < count; ++checked) {
        i = (i + count + direction) % count;
        if (mask & (1u << i)) return i;
    }
    return current;
}

static inline unsigned gameplay_seed_index(const game_gameplay_controller &state, const game_gameplay_view &board)
{
    if (board.conveyor && state.conveyor_seed) {
        for (unsigned i = 0; i < board.seed_count; ++i) {
            if (board.seed_ids[i] == state.conveyor_seed) return i;
        }
    }
    if (!board.seed_count) return 0;
    return state.seed < board.seed_count ? state.seed : board.seed_count - 1;
}

static inline void gameplay_suspend(game_gameplay_controller &state)
{
    state.input_active = false;
    state.holding_mower = false;
    state.hold_progress = 0;
}

static inline game_gameplay_input gameplay_read_input(game_gameplay_controller &state, const game_gameplay_view &board,
                                                     const game_menu_pad &pad, unsigned pressed, bool pointer_active)
{
    game_gameplay_input input{};
    if (state.board != board.board) {
        state = {};
        state.board = board.board;
        state.aim_x = state.aim_y = 0.5f;
    }
    if (pointer_active) state.pointer_active = true;
    if (!pad.enabled || pointer_active) {
        gameplay_suspend(state);
        return input;
    }

    const int first = board.mower_enabled && (board.mower_lanes || state.column < 0) ? -1 : 0;
    const int previous_column = state.column, previous_row = state.row;
    const bool moved = game_grid_move(state, pad, first, board.columns, board.rows);

    if (board.conveyor || board.seed_count) state.seed = gameplay_seed_index(state, board);
    if (board.seed_count) {
        if (pressed & (1u << GAME_MENU_RB)) state.seed = (state.seed + 1) % board.seed_count;
        if (pressed & (1u << GAME_MENU_LB)) state.seed = (state.seed + board.seed_count - 1) % board.seed_count;
    }
    state.conveyor_seed = board.conveyor && board.seed_count ? board.seed_ids[state.seed] : 0;
    state.power = board.power_index;
    if (pressed & (1u << GAME_MENU_RT)) state.power = gameplay_cycle(board.power_mask, GAME_PLAY_POWERS, state.power, 1);
    if (pressed & (1u << GAME_MENU_LT)) state.power = gameplay_cycle(board.power_mask, GAME_PLAY_POWERS, state.power, -1);

    const bool can_launch = state.column < 0 && (board.mower_lanes & (1u << state.row));
    const bool down = (pad.buttons & (1u << GAME_MENU_A)) != 0;
    const bool press = (pressed & (1u << GAME_MENU_A)) != 0;
    if (!down || !can_launch || state.column != previous_column || state.row != previous_row) state.holding_mower = false;
    if (press && can_launch) {
        state.holding_mower = true;
        state.hold_start = pad.time;
    }
    state.hold_progress = state.holding_mower ? game_grid_clamp((float)(pad.time - state.hold_start), 0, 1) : 0;
    if (state.hold_progress >= 1) {
        input.launch_mower = true;
        state.holding_mower = false;
        state.hold_progress = 0;
    }
    input.confirm = press && state.column >= 0;
    input.activity = moved || pressed;
    if (input.activity) state.pointer_active = false;
    return input;
}

static inline void gameplay_present_cursor(game_gameplay_view &view, const game_gameplay_controller &state)
{
    if (state.board != view.board || state.pointer_active || !view.columns || !view.rows) return;
    const float w = view.lawn.w / view.columns, h = view.lawn.h / view.rows;
    const int column = (int)game_grid_clamp((float)state.column, -1, (float)(view.columns - 1));
    const int row = (int)game_grid_clamp((float)state.row, 0, (float)(view.rows - 1));
    view.show_cursor = true;
    view.cell = {view.lawn.x + w * column, view.lawn.y + h * row, w, h};
    view.aim_x = view.lawn.x + w * state.aim_x;
    view.aim_y = view.lawn.y + h * (state.aim_y - 0.5f);
    if (view.seed_count) {
        const unsigned seed = gameplay_seed_index(state, view);
        if (!(view.seed_native_focus & (1u << seed))) view.seed_focus = view.seeds[seed];
    }
    if (column < 0 && state.hold_progress > 0 && (view.mower_lanes & (1u << row))) {
        view.mower_hold = view.mowers[row].w > 0 ? view.mowers[row] : view.cell;
        view.hold_progress = state.hold_progress;
    }
    view.animation_time = state.last_time;
}

#endif
