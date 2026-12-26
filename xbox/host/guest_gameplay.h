/* Connect the controller's lawn selections to the active guest board. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_H
#define PVZ2_GUEST_GAMEPLAY_H

#include "guest_gameplay_board.h"
#include "guest_gameplay_collect.h"
#include "guest_gameplay_mowers.h"
#include "guest_gameplay_rail.h"
#include "guest_gameplay_hud.h"
#include "guest_tutorial_advice.h"

static void menu_capture_gameplay(void *cpu, game_menu_view *view, uint64_t board,
                                  const int32_t *source, const int32_t *dest)
{
    if (!gameplay_capture_board(cpu, view, board, source, dest)) return;
    view->screen = "gameplay";
    view->owner = view->input_owner = board;
    auto &state = startup.gameplay_controller;
    gameplay_capture_mowers(cpu, view, source, dest);
    gameplay_present_cursor(view->gameplay, state);
    gameplay_capture_hud(cpu, view, source, dest, state.board == board ? state.power : 0);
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

static bool gameplay_toss_zombie(void *cpu, uint64_t power, const game_gameplay_controller &state)
{
    // PowerupFlickZombie handles a release over 25 board units as one toss.
    // Its airborne check sends an already lifted zombie off the right edge.
    constexpr unsigned toss_pointer_handler = 0x13c3828;
    const uint64_t pointer = map_call_entry(toss_pointer_handler);
    if (!pointer) return false;
    const float scale = gameplay_native.grid.app_scale;
    const int x = (int)((PLAY_GRID_LEFT + state.aim_x * PLAY_GRID_CELL_W) * scale);
    const int y = (int)((PLAY_GRID_TOP + state.aim_y * PLAY_GRID_CELL_H) * scale);
    if (!gameplay_pointer_event(cpu, pointer, power, GAME_TOUCH_DOWN, x, y)) return false;
    return gameplay_pointer_event(cpu, pointer, power, GAME_TOUCH_UP,
                                  x + (int)(32 * scale), y - (int)(32 * scale));
}

static void gameplay_update_board_touch(void *cpu, const game_gameplay_view &view, const game_menu_pad &pad,
                                        unsigned button, bool pressed)
{
    bool down = (pad.buttons & (1u << button)) != 0;
    // Snowballs fire on the next guest update after touch-down. A quick tap
    // must survive that update, including the native delay between shots.
    constexpr unsigned next_launch_time = 0xf0;
    if (button == GAME_MENU_A && view.power_snowball) {
        const float next = menu_read_float(cpu, view.power_snowball + next_launch_time);
        if (pressed && !startup.gameplay_power_touch) {
            startup.snowball_launch_time = next;
            startup.snowball_press_time = pad.time;
        } else if (startup.gameplay_power_touch && !down && next == startup.snowball_launch_time &&
                   pad.time - startup.snowball_press_time < 0.5) {
            down = true;
        }
    }
    const auto &state = startup.gameplay_controller;
    const float col = game_grid_clamp(button == GAME_MENU_A ? state.aim_x : state.column + 0.5f,
                                    0.05f, view.columns - 0.05f);
    const float row = game_grid_clamp(button == GAME_MENU_A ? state.aim_y : state.row + 0.5f,
                                    0.05f, view.rows - 0.05f);
    const int x = (int)(view.lawn.x + col * view.lawn.w / view.columns);
    const int y = (int)(view.lawn.y + row * view.lawn.h / view.rows);
    if (startup.gameplay_power_touch) {
        if (!down) gameplay_touch(GAME_TOUCH_UP, x, y, pad.time);
        else if (x != startup.gameplay_touch_x || y != startup.gameplay_touch_y)
            gameplay_touch(GAME_TOUCH_MOVE, x, y, pad.time);
    } else if (pressed && gameplay_touch(GAME_TOUCH_DOWN, x, y, pad.time)) {
        startup.gameplay_touch_button = button;
    }
}

static int gameplay_update_level_reward(void *cpu, const game_menu_view &view, const game_menu_pad &pad,
                                        unsigned pressed)
{
    auto &state = startup.gameplay_controller;
    const auto &play = view.gameplay;
    gameplay_cancel_touch(pad.time);
    state.railcart = 0;
    if (!gameplay_cancel_preview(cpu, state)) return 0;
    if (state.board != play.board) {
        state = {};
        state.board = play.board;
        state.aim_x = state.aim_y = 0.5f;
    }
    if (startup.input.count) state.pointer_active = true;
    if (!pad.enabled || startup.input.count || !gameplay_pickup_available(cpu, play.reward)) {
        gameplay_suspend(state);
        return 1;
    }
    // Carry the visible arrow tip over from gameplay as the cursor becomes free.
    if (!state.reward) state.aim_y -= 0.5f;
    state.reward = play.reward;
    const float x = state.aim_x, y = state.aim_y;
    const bool moved = gameplay_move_reward_cursor(state, play, view.surface, pad);
    const bool confirm = (pressed & (1u << GAME_MENU_A)) != 0;
    if (moved || confirm) {
        state.pointer_active = false;
        startup.menu_activity = 1;
    }
    if (state.pointer_active ||
        (!confirm && !gameplay_cursor_reached_reward(play, x, y, state.aim_x - x, state.aim_y - y))) return 1;
    const uint64_t entry = map_call_entry(GAME_COLLECT_POINTER);
    return !entry || gameplay_pointer_event(cpu, entry, play.reward, GAME_TOUCH_DOWN,
                                           play.reward_touch_x, play.reward_touch_y);
}

static int menu_update_gameplay(void *cpu, const game_menu_view &view, const game_menu_pad &pad,
                                game_menu_intent intent)
{
    auto &state = startup.gameplay_controller;
    const auto &board = view.gameplay;
    if (board.level_won) return gameplay_update_level_reward(cpu, view, pad, intent.pressed);
    const bool pointer_active = startup.input.count != 0;
    if (state.food_widget)
        gameplay_food_offer(cpu, state.food_widget, false);
    // A held lawn gesture belongs to the device and board that started it.
    if (startup.gameplay_power_touch && (state.device != pad.device || state.board != board.board)) {
        gameplay_cancel_touch(pad.time);
        gameplay_suspend(state);
        return 1;
    }
    if (state.railcart && (state.board != board.board || state.device != pad.device || pointer_active ||
        !pad.enabled || !gameplay_rail_available(cpu, board) ||
        !gameplay_rail_tile(cpu, board, state.column, state.row) ||
        gameplay_rail_cart(cpu, state.column, state.row) != state.railcart ||
        menu_read_pointer(cpu, state.railcart + RAIL_CART_CONTACT))) state.railcart = 0;
    if (state.railcart && (intent.pressed & (1u << GAME_MENU_B))) {
        state.railcart = 0;
        state.holding_food = false;
        state.food_progress = 0;
        state.aim_y = state.row + 0.5f;
        startup.menu_activity = 1;
        return gameplay_cancel_preview(cpu, state);
    }
    const int previous_row = state.row;
    auto lawn_pad = pad;
    if (state.railcart) {
        lawn_pad.x = 0;
        lawn_pad.buttons &= ~(GAME_MENU_LEFT | GAME_MENU_RIGHT);
    }
    const auto input = gameplay_read_input(state, board, lawn_pad, intent.pressed, pointer_active);
    if (input.activity) startup.menu_activity = 1;
    if (!pad.enabled || pointer_active) {
        gameplay_cancel_touch(pad.time);
        return gameplay_cancel_preview(cpu, state);
    }
    if (startup.gameplay_power_touch && startup.gameplay_touch_button == GAME_MENU_RS) {
        gameplay_update_board_touch(cpu, board, pad, GAME_MENU_RS, false);
        return 1;
    }
    if (state.railcart && state.row != previous_row) {
        if (!gameplay_cancel_preview(cpu, state) ||
            !gameplay_move_rail_cart(cpu, board, state, previous_row, state.row)) return 0;
        if (!state.railcart) return 1;
    }
    if (state.railcart) {
        // Clamp continuous stick aim at short track ends as well as the lawn edges.
        const float center = state.row + 0.5f;
        const float top = gameplay_rail_tile(cpu, board, state.column, state.row - 1) ? (float)state.row : center;
        const float bottom = gameplay_rail_tile(cpu, board, state.column, state.row + 1) ? state.row + 1.0f : center;
        state.aim_x = state.column + 0.5f;
        state.aim_y = game_grid_clamp(state.aim_y, top, bottom);
    }

    if (input.feed && !board.power_active && !board.tool_active &&
        gameplay_can_feed_cell(cpu, board.board, state.column, state.row)) {
        gameplay_cancel_shovel(state);
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        return gameplay_feed_cell(cpu, (unsigned)state.column, (unsigned)state.row);
    }
    if (input.buy_food && board.food_widget) {
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        const unsigned long long args[] = {board.food_widget};
        const uint64_t buy = map_call_entry(GAME_HUD_FOOD_BUY);
        return !buy || !startup_guest_callback_parallel(cpu, buy, args, 1);
    }
    if (state.food_progress > 0) {
        gameplay_cancel_shovel(state);
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        gameplay_food_offer(cpu, board.food_widget, true);
        return 1;
    }

    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &action = view.targets[i];
        if (!action.enabled || !(intent.pressed & (1u << action.button)) ||
            action.anchor == GAME_MENU_SHOVEL_PROMPT ||
            action.button == GAME_MENU_LT || action.button == GAME_MENU_RT ||
            action.button == GAME_MENU_Y) continue;
        gameplay_cancel_shovel(state);
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = action.widget;
        startup.menu_tap_button = action.button;
        return 1;
    }

    if (board.power_active && state.column >= 0) {
        if (board.power_toss) {
            gameplay_cancel_touch(pad.time);
            return !input.confirm || gameplay_toss_zombie(cpu, board.power_toss, state);
        }
        gameplay_update_board_touch(cpu, board, pad, GAME_MENU_A, input.confirm);
        return 1;
    }
    gameplay_cancel_touch(pad.time);
    if (state.pointer_active) return 1;
    if (state.column < 0) {
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        return !input.launch_mower || gameplay_activate_mower(cpu, board.board, (unsigned)state.row);
    }
    if (board.aiming_plant && (intent.pressed & (1u << GAME_MENU_B))) {
        const auto cursor = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
        const auto cancel = map_call_entry(PLAY_CURSOR_CANCEL);
        const unsigned long long args[] = {cursor};
        return !cancel || !cursor || !startup_guest_callback_parallel(cpu, cancel, args, 1);
    }
    if (board.tool_active)
        return !input.confirm || gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, GAME_PLAY_USE_TOOL);

    if (!state.railcart && input.confirm && gameplay_rail_available(cpu, board)) {
        const uint64_t cart = gameplay_find_rail_cart(cpu, board, state.column, state.row);
        if (cart && !menu_read_pointer(cpu, cart + RAIL_CART_CONTACT)) {
            gameplay_cancel_shovel(state);
            if (!gameplay_cancel_preview(cpu, state)) return 0;
            state.railcart = cart;
            state.aim_x = state.column + 0.5f;
            state.aim_y = state.row + 0.5f;
            return gameplay_move_rail_cart(cpu, board, state, menu_read_int(cpu, cart + RAIL_CART_ROW), state.row);
        }
    }

    // The board handles right-stick taps and drags on usable plants and props.
    if (!state.railcart && (intent.pressed & (1u << GAME_MENU_RS))) {
        gameplay_cancel_shovel(state);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        gameplay_update_board_touch(cpu, board, pad, GAME_MENU_RS, true);
        return 1;
    }

    const bool shovel_pressed = board.shovel_enabled && (intent.pressed & (1u << GAME_MENU_B));
    if (shovel_pressed || state.shovel_plant) {
        const auto plant = gameplay_plant_at_cell(cpu, state.column, state.row);
        if (shovel_pressed && plant) {
            state.shovel_plant = plant;
            state.shovel_start = pad.time;
            state.shovel_device = pad.device;
        } else if (plant != state.shovel_plant) {
            gameplay_cancel_shovel(state);
        }
    }
    if (state.shovel_plant) {
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        const double elapsed = pad.time - state.shovel_start;
        constexpr double shovel_hold_seconds = 1.0; // Replanted ShovelHoldTime for both players.
        if (elapsed < shovel_hold_seconds) {
            state.shovel_progress = game_grid_clamp((float)(elapsed / shovel_hold_seconds), 0, 1);
            return 1;
        }
        gameplay_cancel_shovel(state);
        return gameplay_shovel_cell(cpu, board.board, state.column, state.row);
    }

    if (pad.time >= state.collect_at) {
        state.collect_at = pad.time + 0.06;
        if (!gameplay_hover_collect(cpu, state.aim_x, state.aim_y)) return 0;
    }
    if (!board.seed_count) return gameplay_cancel_preview(cpu, state);
    const uint64_t seed = board.seed_ids[state.seed];
    const bool ready = (board.seed_ready & (1u << state.seed)) != 0;
    if (!input.confirm && state.preview_seed == seed && state.preview_column == state.column &&
        state.preview_row == state.row && state.preview_ready == ready) return 1;

    const unsigned action = input.confirm ? GAME_PLAY_PLANT : GAME_PLAY_PREVIEW;
    if (!gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, action)) return 0;
    // A rejected placement keeps the native drag alive, including Intensive Carrot's revival ghosts.
    // Keep it cancellable until the guest actually releases the packet.
    state.preview_seed = input.confirm && !gameplay_native.preview ? 0 : seed;
    state.preview_column = state.column;
    state.preview_row = state.row;
    state.preview_ready = ready;
    return 1;
}

#endif
