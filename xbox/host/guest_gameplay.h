/* Connect the controller's lawn selections to the active guest board. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_H
#define PVZ2_GUEST_GAMEPLAY_H

#include "guest_gameplay_board.h"
#include "guest_gameplay_collect.h"
#include "guest_gameplay_mowers.h"
#include "guest_gameplay_rail.h"
#include "guest_gameplay_hud.h"
#include "guest_tutorial_advice.h"

#include "guest_gameplay_camel.h"

static bool gameplay_mouse_aim(const game_gameplay_view &board, float &x, float &y)
{
    const auto &mouse = startup.input.menu_mouse;
    if (!mouse.active || !board.columns || !board.rows || board.lawn.w <= 0 || board.lawn.h <= 0)
        return false;
    const float w = board.lawn.w / board.columns, h = board.lawn.h / board.rows;
    x = (mouse.x - board.lawn.x) / w;
    y = (mouse.y - board.lawn.y) / h;
    return true;
}

static game_menu_rect gameplay_mouse_cell(const game_gameplay_view &board, int &column, int &row)
{
    column = row = -1;
    const auto &mouse = startup.input.menu_mouse;
    float x, y;
    if (!game_menu_hit(board.lawn, mouse.x, mouse.y) || !gameplay_mouse_aim(board, x, y)) return {};
    const float w = board.lawn.w / board.columns, h = board.lawn.h / board.rows;
    column = (std::min)((int)x, (int)board.columns - 1);
    row = (std::min)((int)y, (int)board.rows - 1);
    return {board.lawn.x + column * w, board.lawn.y + row * h, w, h};
}

static bool gameplay_collect_near_aim(void *cpu, game_gameplay_controller &state, double now, float x, float y,
                                     uint64_t token = gameplay_drag_token)
{
    if (now < state.collect_at) return true;
    state.collect_at = now + 0.06;
    return gameplay_hover_collect(cpu, x, y, token);
}

static bool gameplay_collect_near_mouse(void *cpu, const game_menu_view &view, game_gameplay_controller &state,
                                        double now)
{
    const auto &mouse = startup.input.menu_mouse;
    // Let queued clicks and drags reach their native targets first.
    if (startup.input.count || startup.gameplay_power_touch || !game_menu_hit(view.surface, mouse.x, mouse.y))
        return true;
    float x, y;
    // Pickups can fall above the lawn. Convert the point without rounding or clamping to a tile.
    return !gameplay_mouse_aim(view.gameplay, x, y) || gameplay_collect_near_aim(cpu, state, now, x, y);
}

static void menu_capture_gameplay(void *cpu, game_menu_view *view, uint64_t board,
                                  const int32_t *source, const int32_t *dest, bool after_draw)
{
    if (!gameplay_capture_board(cpu, view, board, source, dest)) return;
    view->screen = "gameplay";
    view->owner = view->input_owner = board;
    auto &state = startup.gameplay_controller;
    auto &play = view->gameplay;
    const auto &pad = startup.input.menu_pad;
    play.mouse_legend = pad.enabled && pad.mouse_mode && !view->modal;
    play.coop = startup.input.coop.secondary != 0;
    const auto &second = startup.gameplay_second;
    if (play.camel_matching) {
        if (game_controller_prompts(startup.input) || startup.input.keyboard_prompts)
            gameplay_present_camel(cpu, *view, state, source, dest, after_draw, play);
        if (play.coop) gameplay_present_camel(cpu, *view, second, source, dest, after_draw, play.second);
    } else {
        gameplay_capture_mowers(cpu, view, source, dest);
        if (!startup.input.menu_pad.mouse_mode) gameplay_present_cursor(play, state);
        if (play.coop) gameplay_present_cursor(play, play.second, second);
        play.rail_hint = gameplay_rail_available(play) &&
            ((play.show_cursor && gameplay_rail_tile(cpu, play, state.column, state.row)) ||
             (play.second.show_cursor && gameplay_rail_tile(cpu, play, second.column, second.row)));
    }
    gameplay_capture_hud(cpu, view, source, dest, state.board == board ? state.power : 0);
    if (startup.input.menu_pad.mouse_mode && state.board == board && state.mouse_mode) {
        play.food_holding = state.food_progress > 0;
        play.food_progress = state.food_progress;
        if (state.shovel_plant) {
            int column, row;
            play.cell = gameplay_mouse_cell(play, column, row);
            play.shovel_holding = column >= 0;
            play.shovel_progress = state.shovel_progress;
        }
    }
    gameplay_align_seed_focus(cpu, view->gameplay.seed_focus, gameplay_seed_index(state, view->gameplay), source, dest);
    if (play.coop) gameplay_align_seed_focus(cpu, play.second.seed_focus, gameplay_seed_index(second, play), source, dest);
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

static bool gameplay_collect_with_key(void *cpu)
{
    const uint64_t move = map_call_entry(GAME_COLLECT_POINTER);
    if (!move) return true;
    uint64_t handles[gameplay_max_pickups];
    unsigned count = 0;
    if (!gameplay_visit_pickups(cpu, [&](uint64_t object, uint64_t ref) {
            if (!(menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_LEVEL_REWARD) &&
                gameplay_ordinary_pickup(menu_read_pointer(cpu, object) - kGuestModules[2].base))
                handles[count++] = menu_read_pointer(cpu, ref);
            return true;
        })) return false;
    // Collection can mutate the pool. Resolve each handle after the iterator closes.
    const float scale = gameplay_native.grid.app_scale;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t object = menu_reflected_object(cpu, startup_guest_ptr(cpu, handles + i));
        int32_t bounds[4];
        if (gameplay_pickup_available(cpu, object) && gameplay_pickup_bounds(cpu, object, bounds) &&
            !gameplay_pointer_event(cpu, move, object, GAME_TOUCH_MOVE,
                                    (int)((bounds[0] + bounds[2] * 0.5f) * scale),
                                    (int)((bounds[1] + bounds[3] * 0.5f) * scale))) return false;
    }
    return true;
}

static bool gameplay_keyboard_action(void *cpu, const game_menu_view &view, const game_menu_pad &pad,
                                     unsigned keys)
{
    for (unsigned key = 0; key < GAME_KEY_COLLECT; ++key) {
        if (!(keys & (1u << key))) continue;
        const auto bounds = game_play_key_bounds(view, key);
        if (bounds.w <= 0 || bounds.h <= 0) continue;
        // Send the same native tap as a mouse or touch selection. A packet or tool
        // can then remain in hand for the player's next click on the lawn.
        auto &state = startup.gameplay_controller;
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return false;
        state.pointer_active = true;
        for (const unsigned action : {GAME_TOUCH_DOWN, GAME_TOUCH_UP}) {
            auto *event = game_input_push(&startup.input, GAME_INPUT_TOUCH, action);
            event->x = event->previous_x = (int)(bounds.x + bounds.w * 0.5f);
            event->y = event->previous_y = (int)(bounds.y + bounds.h * 0.5f);
            event->time = pad.time;
        }
        startup.menu_activity = 1;
        return true;
    }
    return !(keys & (1u << GAME_KEY_COLLECT)) || gameplay_collect_with_key(cpu);
}

static bool gameplay_toss_zombie(void *cpu, uint64_t power, const game_gameplay_controller &state,
                                 uint64_t token = gameplay_drag_token)
{
    // PowerupFlickZombie handles a release over 25 board units as one toss.
    // Its airborne check sends an already lifted zombie off the right edge.
    constexpr unsigned toss_pointer_handler = 0x13c3828;
    const uint64_t pointer = map_call_entry(toss_pointer_handler);
    if (!pointer) return false;
    const float scale = gameplay_native.grid.app_scale;
    const int x = (int)((PLAY_GRID_LEFT + state.aim_x * PLAY_GRID_CELL_W) * scale);
    const int y = (int)((PLAY_GRID_TOP + state.aim_y * PLAY_GRID_CELL_H) * scale);
    if (!gameplay_pointer_event(cpu, pointer, power, GAME_TOUCH_DOWN, x, y, token)) return false;
    return gameplay_pointer_event(cpu, pointer, power, GAME_TOUCH_UP,
                                  x + (int)(32 * scale), y - (int)(32 * scale), token);
}

static unsigned gameplay_lawn_gesture_button(void *cpu, const game_gameplay_view &board,
                                             int column, int row, unsigned pressed)
{
    constexpr unsigned buttons = (1u << GAME_MENU_A) | (1u << GAME_MENU_RS);
    if (!(pressed & buttons) || column < 0 || row < 0) return GAME_MENU_BUTTONS;
    // The seedless cannon challenge owns lawn taps, including its pre-placed cannons.
    const bool activate = board.cannon_minigame || gameplay_manual_plant_at_cell(cpu, column, row);
    const unsigned button = activate ? GAME_MENU_A : GAME_MENU_RS;
    return pressed & (1u << button) ? button : GAME_MENU_BUTTONS;
}

static void gameplay_update_touch_at(const game_menu_pad &pad, unsigned button, bool pressed, bool down,
                                     int x, int y, bool power = false)
{
    if (startup.gameplay_power_touch) {
        if (!down) gameplay_touch(GAME_TOUCH_UP, x, y, pad.time);
        else if (x != startup.gameplay_touch_x || y != startup.gameplay_touch_y)
            gameplay_touch(GAME_TOUCH_MOVE, x, y, pad.time);
    } else if (pressed && gameplay_touch(GAME_TOUCH_DOWN, x, y, pad.time)) {
        startup.gameplay_touch_button = button;
        startup.gameplay_lawn_touch = !power;
    }
}

static void gameplay_update_board_touch(void *cpu, const game_gameplay_view &view, const game_menu_pad &pad,
                                        unsigned button, bool pressed, bool power = false)
{
    bool down = (pad.buttons & (1u << button)) != 0;
    // Snowballs fire on the next guest update after touch-down. A quick tap
    // must survive that update, including the native delay between shots.
    constexpr unsigned next_launch_time = 0xf0;
    if (power && view.power_snowball) {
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
    const float col = game_grid_clamp(power ? state.aim_x : state.column + 0.5f,
                                    0.05f, view.columns - 0.05f);
    const float row = game_grid_clamp(power ? state.aim_y : state.row + 0.5f,
                                    0.05f, view.rows - 0.05f);
    const int x = (int)(view.lawn.x + col * view.lawn.w / view.columns);
    const int y = (int)(view.lawn.y + row * view.lawn.h / view.rows);
    gameplay_update_touch_at(pad, button, pressed, down, x, y, power);
}

static int gameplay_update_level_reward(void *cpu, const game_menu_view &view, const game_menu_pad &pad,
                                        unsigned pressed)
{
    auto &state = startup.gameplay_controller;
    const auto &play = view.gameplay;
    gameplay_cancel_touch(pad.time);
    state.rail_direction = 0;
    state.rail_repeat_at = 0;
    if (!gameplay_cancel_preview(cpu, state)) return 0;
    if (state.board != play.board) {
        state = {};
        state.board = play.board;
        state.aim_x = state.aim_y = 0.5f;
    }
    gameplay_leave_camel(state, play);
    if (startup.input.count) state.pointer_active = true;
    if (pad.mouse_mode || !pad.enabled || startup.input.pointer_busy || startup.input.count ||
        !gameplay_pickup_available(cpu, play.reward)) {
        gameplay_suspend(state);
        return 1;
    }
    // Carry the visible arrow tip over from gameplay as the cursor becomes free.
    if (!state.reward) state.aim_y -= 0.5f;
    state.reward = play.reward;
    const float x = state.aim_x, y = state.aim_y;
    const bool moved = gameplay_move_free_cursor(state, play, view.surface, pad);
    const bool confirm = (pressed & (1u << GAME_MENU_A)) != 0;
    if (moved || confirm) {
        state.pointer_active = false;
        startup.menu_activity = 1;
    }
    // A uses the reward's native rectangle. Cursor movement can use the hover assist.
    const float padding = confirm ? 0 : pickup_padding;
    if (state.pointer_active ||
        !gameplay_cursor_reached_reward(play.reward_bounds, x, y, state.aim_x, state.aim_y,
                                        padding / PLAY_GRID_CELL_W, padding / PLAY_GRID_CELL_H)) return 1;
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
    const bool pointer_active = startup.input.pointer_busy || startup.input.count != 0;
    const bool mouse_active = startup.input.menu_mouse.active;
    if (pad.enabled && !pointer_active && startup.input.keyboard_shortcuts)
        return gameplay_keyboard_action(cpu, view, pad, startup.input.keyboard_shortcuts);
    if (pad.enabled && !pointer_active && board.power_active &&
        (intent.pressed & ~pad.key_pressed & gameplay_power_cancel_buttons)) {
        gameplay_cancel_touch(pad.time);
        startup.menu_activity = 1;
        return gameplay_cancel_power(cpu, board.board);
    }
    if (pad.key_pressed & (1u << GAME_MENU_B)) {
        // Escape closes a held native tool or pauses the lawn. Controller B
        // retains its shovel and tool-cancel actions.
        if (board.tool_active && pad.enabled && !pointer_active) {
            const auto cursor = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
            const auto cancel = map_call_entry(PLAY_CURSOR_CANCEL);
            const unsigned long long args[] = {cursor};
            if (cursor && cancel) return !startup_guest_callback_parallel(cpu, cancel, args, 1);
        }
        intent.pressed = (intent.pressed & ~(1u << GAME_MENU_B)) | (1u << GAME_MENU_MENU);
    }
    if (board.camel_matching) {
        if (state.board != board.board) {
            state = {};
            state.board = board.board;
            state.column = board.columns / 2;
            state.row = board.rows / 2;
            state.aim_x = state.column + 0.5f;
            state.aim_y = state.row + 0.5f;
            state.pointer_active = startup.input.keyboard_prompts;
        }
        if (mouse_active && !gameplay_collect_near_mouse(cpu, view, state, pad.time)) return 0;
        if (pad.mouse_mode || !pad.enabled || pointer_active) {
            if (pad.mouse_mode || pointer_active) state.pointer_active = true;
            gameplay_suspend(state);
            if (pad.mouse_mode && pad.enabled && !pointer_active) {
                if (const auto *action = gameplay_hud_shortcut(view, intent.pressed))
                    gameplay_schedule_hud_tap(view, *action);
            }
            return 1;
        }
        const auto panel = gameplay_choose_camel(cpu, view, state, intent.adjust, intent.step);
        state.camel_panel = panel.id;
        if (panel.id) {
            state.camel_x = panel.x();
            state.camel_row = panel.row;
            state.camel_had_panel = true;
        }
        if (intent.step || intent.adjust || intent.pressed) {
            state.pointer_active = false;
            startup.menu_activity = 1;
        }
        if (const auto *action = gameplay_hud_shortcut(view, intent.pressed)) {
            gameplay_schedule_hud_tap(view, *action);
            return 1;
        }
        if (panel.id && (intent.pressed & (1u << GAME_MENU_A))) {
            // The Camel listener handles touch-down. Address the selected zombie directly
            // so overlapping panels cannot intercept the controller press.
            const uint64_t entry = map_call_entry(CAMEL_TOUCH_DOWN);
            const float scale = gameplay_native.grid.app_scale;
            return !entry || gameplay_pointer_event(cpu, entry, panel.object, GAME_TOUCH_DOWN,
                                                    (int)(panel.x() * scale), (int)(panel.y() * scale));
        }
        return mouse_active || state.pointer_active || gameplay_collect_camel_drops(cpu, state, pad.time);
    }
    if (state.board == board.board) gameplay_leave_camel(state, board);
    if (state.food_widget)
        gameplay_food_offer(cpu, state.food_widget, false);
    if (state.mouse_mode != pad.mouse_mode) {
        gameplay_cancel_touch(pad.time);
        gameplay_suspend(state);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
    }
    // A held lawn gesture belongs to the device and board that started it.
    if (startup.gameplay_power_touch && (state.device != pad.device || state.board != board.board)) {
        gameplay_cancel_touch(pad.time);
        gameplay_suspend(state);
        return 1;
    }
    const auto input = gameplay_read_input(state, board, pad, intent.pressed, pointer_active, startup.input.keyboard_prompts);
    if (mouse_active && !gameplay_collect_near_mouse(cpu, view, state, pad.time)) return 0;
    if (input.activity) startup.menu_activity = 1;
    if (!pad.enabled || pointer_active || startup.input.count) {
        gameplay_cancel_touch(pad.time);
        return gameplay_cancel_preview(cpu, state);
    }
    int column = state.column, row = state.row;
    if (pad.mouse_mode) gameplay_mouse_cell(board, column, row);
    const bool rail_available = !pad.mouse_mode && gameplay_rail_available(board) && !startup.gameplay_power_touch &&
        gameplay_rail_tile(cpu, board, state.column, state.row);
    const int direction = rail_available ? (intent.right_scroll > 0) - (intent.right_scroll < 0) : 0;
    const int rail_step = game_grid_repeat(direction, false, pad.time, state.rail_direction, state.rail_repeat_at);
    if (startup.gameplay_power_touch && startup.gameplay_lawn_touch) {
        const unsigned button = startup.gameplay_touch_button;
        const auto &mouse = startup.input.menu_mouse;
        if (pad.mouse_mode)
            gameplay_update_touch_at(pad, button, false, (pad.buttons & (1u << button)) != 0,
                                     mouse.x, mouse.y);
        else
            gameplay_update_board_touch(cpu, board, pad, button, false);
        return 1;
    }
    if (input.feed && !board.power_active && !board.tool_active &&
        gameplay_can_feed_cell(cpu, board.board, column, row)) {
        gameplay_cancel_shovel(state);
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        return gameplay_feed_cell(cpu, (unsigned)column, (unsigned)row);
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

    if (const auto *action = gameplay_hud_shortcut(view, intent.pressed)) {
        gameplay_cancel_shovel(state);
        gameplay_cancel_touch(pad.time);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        gameplay_schedule_hud_tap(view, *action);
        return 1;
    }

    if (pad.mouse_mode && board.power_active) return 1;
    if (board.power_active && state.column >= 0) {
        if (board.power_toss) {
            gameplay_cancel_touch(pad.time);
            return !input.confirm || gameplay_toss_zombie(cpu, board.power_toss, state);
        }
        gameplay_update_board_touch(cpu, board, pad, GAME_MENU_A, input.confirm, true);
        return 1;
    }
    gameplay_cancel_touch(pad.time);
    if (rail_step && !input.activity && !state.shovel_plant && !state.holding_food) {
        const auto cart = gameplay_find_rail_cart(cpu, board, state.column, state.row);
        if (cart && !menu_read_pointer(cpu, cart + RAIL_CART_CONTACT)) {
            if (!gameplay_cancel_preview(cpu, state) ||
                !gameplay_move_rail_cart(cpu, board, state, cart, rail_step)) return 0;
            if (!state.input_active) return 1;
            state.pointer_active = false;
            startup.menu_activity = 1;
        }
    }
    if (!pad.mouse_mode && state.pointer_active) return 1;
    if (!pad.mouse_mode && state.column < 0) {
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        return !input.launch_mower || gameplay_activate_mower(cpu, board.board, (unsigned)state.row);
    }
    if (board.aiming_plant && (intent.pressed & (1u << GAME_MENU_B))) {
        const auto cursor = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
        const auto cancel = map_call_entry(PLAY_CURSOR_CANCEL);
        const unsigned long long args[] = {cursor};
        return !cancel || !cursor || !startup_guest_callback_parallel(cpu, cancel, args, 1);
    }
    if (pad.mouse_mode && column < 0) {
        gameplay_cancel_shovel(state);
        return 1;
    }
    if (board.tool_active)
        return !input.confirm || gameplay_apply_plant(cpu, board.board, state.seed, state.column, state.row, GAME_PLAY_USE_TOOL);

    // A activates manual plants before the selected seed packet can claim the press.
    const unsigned gesture = gameplay_lawn_gesture_button(cpu, board, column, row,
                                                          intent.pressed & ~pad.key_pressed);
    if (gesture != GAME_MENU_BUTTONS) {
        gameplay_cancel_shovel(state);
        if (!gameplay_cancel_preview(cpu, state)) return 0;
        if (pad.mouse_mode) {
            const auto &mouse = startup.input.menu_mouse;
            state.device = pad.device;
            gameplay_update_touch_at(pad, gesture, true, true, mouse.x, mouse.y);
        } else {
            gameplay_update_board_touch(cpu, board, pad, gesture, true);
        }
        return 1;
    }

    const bool shovel_pressed = board.shovel_enabled && (intent.pressed & (1u << GAME_MENU_B));
    if (shovel_pressed || state.shovel_plant) {
        const auto plant = gameplay_plant_at_cell(cpu, column, row);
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
        return gameplay_shovel_cell(cpu, board.board, column, row);
    }

    if (pad.mouse_mode) return 1;
    if (!mouse_active && !gameplay_collect_near_aim(cpu, state, pad.time, state.aim_x, state.aim_y)) return 0;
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

#include "guest_gameplay_coop.h"

#endif
