/* Grid selection and continuous gameplay aim. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_GAMEPLAY_CONTROLLER_H
#define PVZ2_GAME_GAMEPLAY_CONTROLLER_H

#include "game_grid_cursor.h"

constexpr unsigned gameplay_max_pickups = 256;

struct game_pickup_timer {
    uint64_t id;
    double ready_at;
};

struct game_gameplay_controller : game_grid_cursor {
    uint64_t board, preview_seed, conveyor_seed, shovel_device, shovel_plant, reward, food_widget, food_device;
    uint64_t camel_panel;
    float camel_x;
    int camel_row;
    bool camel_had_panel;
    game_pickup_timer camel_pickups[gameplay_max_pickups];
    unsigned camel_pickup_count;
    int rail_direction;
    double rail_repeat_at;
    unsigned seed, power;
    int preview_column, preview_row;
    int gesture_column, gesture_row;
    unsigned gesture_button = GAME_MENU_BUTTONS;
    double hold_start, collect_at, shovel_start, food_start;
    bool holding_mower, preview_ready, holding_food, mouse_mode;
    float hold_progress, shovel_progress, food_progress;
};

typedef struct {
    bool activity, launch_mower, confirm, feed, buy_food;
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

static inline void gameplay_cancel_shovel(game_gameplay_controller &state)
{
    state.shovel_plant = 0;
    state.shovel_progress = 0;
}

static inline void gameplay_suspend(game_gameplay_controller &state)
{
    state.input_active = false;
    state.camel_pickup_count = 0;
    state.holding_mower = false;
    state.hold_progress = 0;
    gameplay_cancel_shovel(state);
    state.holding_food = false;
    state.food_progress = 0;
    state.gesture_button = GAME_MENU_BUTTONS;
    state.rail_direction = 0;
    state.rail_repeat_at = 0;
}

static inline game_gameplay_input gameplay_read_input(game_gameplay_controller &state, const game_gameplay_view &board,
                                                     const game_menu_pad &pad, unsigned pressed, bool pointer_active,
                                                     bool keyboard = false, bool other_tool = false)
{
    game_gameplay_input input{};
    if (state.board != board.board) {
        state = {};
        state.board = board.board;
        state.aim_x = state.aim_y = 0.5f;
        state.pointer_active = keyboard;
    }
    state.mouse_mode = pad.mouse_mode;
    if (pointer_active || pad.mouse_mode) state.pointer_active = true;
    if (!pad.enabled || pointer_active) {
        gameplay_suspend(state);
        return input;
    }

    const int first = !board.aiming_plant && board.mower_enabled && (board.mower_lanes || state.column < 0) ? -1 : 0;
    const int previous_column = state.column, previous_row = state.row;
    const bool moved = !pad.mouse_mode && game_grid_move(state, pad, first, board.columns, board.rows);
    const bool tool = board.tool_active && !other_tool;
    constexpr double food_tap_seconds = 0.25, food_hold_seconds = 1.0;
    const bool food_down = (pad.buttons & (1u << GAME_MENU_Y)) != 0;
    if (state.holding_food) {
        if (state.food_device != pad.device || board.power_active || tool ||
            (pressed & ((1u << GAME_MENU_MENU) | (1u << GAME_MENU_X) | (1u << GAME_MENU_VIEW) |
                        (1u << GAME_MENU_B) | (1u << GAME_MENU_RS))) ||
            (state.food_widget && state.food_widget != board.food_widget)) {
            state.holding_food = false;
        } else if (!food_down) {
            input.feed = pad.time - state.food_start < food_tap_seconds;
            state.holding_food = false;
        } else if (board.food_widget && pad.time - state.food_start >= food_hold_seconds) {
            input.buy_food = true;
            state.holding_food = false;
        }
    }
    if ((pressed & (1u << GAME_MENU_Y)) && !board.power_active && !tool) {
        state.holding_food = true;
        state.food_start = pad.time;
        state.food_device = pad.device;
        state.food_widget = board.food_widget;
    }
    state.food_progress = state.holding_food && board.food_widget &&
        pad.time - state.food_start >= food_tap_seconds ?
        game_grid_clamp((float)((pad.time - state.food_start - food_tap_seconds) /
                               (food_hold_seconds - food_tap_seconds)), 0.001f, 1) : 0;
    if (!(pad.buttons & (1u << GAME_MENU_B)) || !board.shovel_enabled || board.power_active ||
        tool || state.column != previous_column || state.row != previous_row ||
        state.shovel_device != pad.device)
        gameplay_cancel_shovel(state);

    state.power = board.power_index;
    if (pressed & (1u << GAME_MENU_RT)) state.power = gameplay_cycle(board.power_mask, GAME_PLAY_POWERS, state.power, 1);
    if (pressed & (1u << GAME_MENU_LT)) state.power = gameplay_cycle(board.power_mask, GAME_PLAY_POWERS, state.power, -1);
    if (pad.mouse_mode) return input;

    if (board.conveyor || board.seed_count) state.seed = gameplay_seed_index(state, board);
    if (board.seed_count) {
        if (pressed & (1u << GAME_MENU_RB)) state.seed = (state.seed + 1) % board.seed_count;
        if (pressed & (1u << GAME_MENU_LB)) state.seed = (state.seed + board.seed_count - 1) % board.seed_count;
    }
    state.conveyor_seed = board.conveyor && board.seed_count ? board.seed_ids[state.seed] : 0;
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

static inline void gameplay_present_cursor(const game_gameplay_view &view, game_gameplay_cursor_view &cursor,
                                           const game_gameplay_controller &state)
{
    if (state.board != view.board || state.pointer_active || !view.columns || !view.rows) return;
    const float w = view.lawn.w / view.columns, h = view.lawn.h / view.rows;
    const int column = (int)game_grid_clamp((float)state.column, -1, (float)(view.columns - 1));
    const int row = (int)game_grid_clamp((float)state.row, 0, (float)(view.rows - 1));
    cursor.show_cursor = true;
    cursor.cell = {view.lawn.x + w * column, view.lawn.y + h * row, w, h};
    cursor.aim_x = view.lawn.x + w * state.aim_x;
    cursor.aim_y = view.lawn.y + h * (state.aim_y - 0.5f);
    cursor.shovel_holding = state.shovel_plant != 0;
    cursor.shovel_progress = state.shovel_progress;
    cursor.food_holding = state.food_progress > 0;
    cursor.food_progress = state.food_progress;
    if (view.seed_count) {
        const unsigned seed = gameplay_seed_index(state, view);
        cursor.packet = view.seed_ids[seed];
        if (view.coop || !(view.seed_native_focus & (1u << seed))) cursor.seed_focus = view.seeds[seed];
    }
    if (column < 0 && state.hold_progress > 0 && (view.mower_lanes & (1u << row))) {
        cursor.mower_hold = view.mowers[row].w > 0 ? view.mowers[row] : cursor.cell;
        cursor.hold_progress = state.hold_progress;
    }
    cursor.animation_time = state.last_time;
}

static inline void gameplay_present_cursor(game_gameplay_view &view, const game_gameplay_controller &state)
{
    gameplay_present_cursor(view, view, state);
}

static inline bool gameplay_move_free_cursor(game_gameplay_controller &state, const game_gameplay_view &view,
                                             game_menu_rect surface, const game_menu_pad &pad)
{
    const bool entering = !state.input_active || state.device != pad.device;
    const float dt = entering ? 0.0f : (float)fmin(0.05, fmax(0.0, pad.time - state.last_time));
    state.device = pad.device;
    state.input_active = true;
    state.last_time = pad.time;
    if (entering) state.stick_armed = false;

    float x = (float)(((pad.buttons & GAME_MENU_RIGHT) != 0) - ((pad.buttons & GAME_MENU_LEFT) != 0));
    float y = (float)(((pad.buttons & GAME_MENU_DOWN) != 0) - ((pad.buttons & GAME_MENU_UP) != 0));
    float magnitude = sqrtf(pad.x * pad.x + pad.y * pad.y);
    constexpr float deadzone = 0.22f;
    if (magnitude <= deadzone) state.stick_armed = true;
    float speed = 4.0f;
    if (!x && !y) {
        if (!state.stick_armed || magnitude <= deadzone) return false;
        x = pad.x / magnitude;
        y = -pad.y / magnitude;
        speed = 6.5f * fminf(1, (magnitude - deadzone) / (1 - deadzone));
    } else if (x && y) {
        x *= 0.70710678f;
        y *= 0.70710678f;
    }

    const float w = view.lawn.w / view.columns, h = view.lawn.h / view.rows;
    state.aim_x = game_grid_clamp(state.aim_x + x * speed * dt, (surface.x - view.lawn.x) / w,
                                (surface.x + surface.w - 1 - view.lawn.x) / w);
    state.aim_y = game_grid_clamp(state.aim_y + y * speed * dt, (surface.y - view.lawn.y) / h,
                                (surface.y + surface.h - 1 - view.lawn.y) / h);
    return dt > 0;
}

static inline bool gameplay_cursor_reached_reward(const game_menu_rect &bounds, float x, float y,
                                                  float next_x, float next_y, float padding_x, float padding_y)
{
    if (bounds.w <= 0 || bounds.h <= 0) return false;
    const float right = bounds.x + bounds.w, bottom = bounds.y + bounds.h;
    if (next_x >= bounds.x && next_x < right && next_y >= bounds.y && next_y < bottom) return true;
    if (padding_x <= 0 || padding_y <= 0) return false;

    // A drop can appear inside the assisted area of an idle cursor. Apply the assist only
    // when the player steers toward the reward, including a sweep across the padded edge.
    const float dx = next_x - x, dy = next_y - y;
    const float toward_x = game_grid_clamp(x, bounds.x, right) - x;
    const float toward_y = game_grid_clamp(y, bounds.y, bottom) - y;
    if (toward_x * dx + toward_y * dy <= 0) return false;

    const float origin[] = {x, y}, delta[] = {dx, dy};
    const float low[] = {bounds.x - padding_x, bounds.y - padding_y};
    const float high[] = {right + padding_x, bottom + padding_y};
    float enter = 0, exit = 1;
    for (unsigned axis = 0; axis < 2; ++axis) {
        if (!delta[axis]) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) return false;
            continue;
        }
        const float a = (low[axis] - origin[axis]) / delta[axis];
        const float b = (high[axis] - origin[axis]) / delta[axis];
        enter = fmaxf(enter, fminf(a, b));
        exit = fminf(exit, fmaxf(a, b));
        if (enter > exit) return false;
    }
    return true;
}

#endif
