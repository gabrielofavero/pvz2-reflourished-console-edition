/* Connect the controller's lawn selections to the active guest board. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_GAMEPLAY_H
#define PVZ2_GUEST_GAMEPLAY_H

#include "guest_gameplay_board.h"
#include "guest_gameplay_collect.h"
#include "guest_gameplay_mowers.h"
#include "guest_gameplay_hud.h"

static void menu_capture_gameplay(void *cpu, game_menu_view *view, uint64_t board,
                                  const int32_t *source, const int32_t *dest)
{
    if (!gameplay_capture_board(cpu, view, board, source, dest)) return;
    view->screen = "gameplay";
    view->owner = view->input_owner = board;
    auto &state = startup.gameplay_controller;
    gameplay_capture_mowers(cpu, view, source, dest);
    gameplay_capture_hud(cpu, view, source, dest, state.board == board ? state.power : 0);
    gameplay_present_cursor(view->gameplay, state);
    gameplay_align_seed_focus(cpu, view->gameplay.seed_focus, gameplay_seed_index(state, view->gameplay), source, dest);
}

static bool gameplay_touch(unsigned action, int x, int y, double now)
{
    // A controller gesture must release its touch before a physical pointer takes over.
    auto &queue = startup.input;
    const unsigned count = queue.count;
    game_input_event *event = game_input_push(&queue, GAME_INPUT_TOUCH, action);
    if (!event) return false;
    if (action == GAME_TOUCH_CANCEL && count) {
        memmove(queue.events + 1, queue.events, count * sizeof *event);
        event = queue.events;
        *event = {};
        event->type = GAME_INPUT_TOUCH;
        event->action = action;
    }
    event->x = x;
    event->y = y;
    event->previous_x = action == GAME_TOUCH_DOWN ? x : startup.gameplay_touch_x;
    event->previous_y = action == GAME_TOUCH_DOWN ? y : startup.gameplay_touch_y;
    event->time = now;
    startup.gameplay_touch_x = x;
    startup.gameplay_touch_y = y;
    startup.gameplay_power_touch = action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE;
    return true;
}

static void gameplay_cancel_touch(double now)
{
    if (startup.gameplay_power_touch)
        gameplay_touch(GAME_TOUCH_CANCEL, startup.gameplay_touch_x, startup.gameplay_touch_y, now);
}

static int gameplay_cancel_preview(void *cpu, game_gameplay_controller &state)
{
    if (!state.preview_seed) return 1;
    state.preview_seed = 0;
    return gameplay_apply_plant(cpu, state.board, state.seed, state.column, state.row, GAME_PLAY_CANCEL);
}

static void gameplay_update_power(const game_gameplay_view &view, const game_menu_pad &pad, bool confirm)
{
    const bool down = (pad.buttons & (1u << GAME_MENU_A)) != 0;
    const auto &state = startup.gameplay_controller;
    const float col = game_grid_clamp(state.aim_x, 0.05f, view.columns - 0.05f);
    const float row = game_grid_clamp(state.aim_y, 0.05f, view.rows - 0.05f);
    const int x = (int)(view.lawn.x + col * view.lawn.w / view.columns);
    const int y = (int)(view.lawn.y + row * view.lawn.h / view.rows);
    if (startup.gameplay_power_touch) {
        if (!down) gameplay_touch(GAME_TOUCH_UP, x, y, pad.time);
        else if (x != startup.gameplay_touch_x || y != startup.gameplay_touch_y)
            gameplay_touch(GAME_TOUCH_MOVE, x, y, pad.time);
    } else if (confirm) {
        gameplay_touch(GAME_TOUCH_DOWN, x, y, pad.time);
    }
}

static int menu_update_gameplay(void *cpu, const game_menu_view &view, const game_menu_pad &pad,
                                game_menu_intent intent)
{
    auto &state = startup.gameplay_controller;
    const auto &board = view.gameplay;
    const bool pointer_active = startup.input.count != 0;
    const auto input = gameplay_read_input(state, board, pad, intent.pressed, pointer_active);
    if (input.activity) startup.menu_activity = 1;
    if (!pad.enabled || pointer_active) {
        gameplay_cancel_touch(pad.time);
        return gameplay_cancel_preview(cpu, state);
    }

    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &action = view.targets[i];
        if (!action.enabled || !(intent.pressed & (1u << action.button)) ||
            action.button == GAME_MENU_LT || action.button == GAME_MENU_RT) continue;
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = action.widget;
        startup.menu_tap_button = action.button;
        return 1;
    }

    if (board.power_active && state.column >= 0) {
        gameplay_update_power(board, pad, input.confirm);
        return 1;
    }
    gameplay_cancel_touch(pad.time);
    if (state.pointer_active) return 1;
    if (state.column < 0) {
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        return !input.launch_mower || gameplay_activate_mower(cpu, board.board, (unsigned)state.row);
    }
    if (board.tool_active)
        return !input.confirm || gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, GAME_PLAY_USE_TOOL);
    if (pad.time >= state.collect_at) {
        state.collect_at = pad.time + 0.06;
        if (!gameplay_hover_collect(cpu, state.aim_x, state.aim_y)) return 0;
    }
    if (!board.seed_count) return gameplay_cancel_preview(cpu, state);
    if (input.confirm) {
        state.preview_seed = 0;
        return gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, GAME_PLAY_PLANT);
    }

    const uint64_t seed = board.seed_ids[state.seed];
    const bool ready = (board.seed_ready & (1u << state.seed)) != 0;
    if (state.preview_seed == seed && state.preview_column == state.column && state.preview_row == state.row &&
        state.preview_ready == ready) return 1;
    state.preview_seed = seed;
    state.preview_column = state.column;
    state.preview_row = state.row;
    state.preview_ready = ready;
    return gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, GAME_PLAY_PREVIEW);
}

#endif
