/* Local co-op intent capture and native board commits. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_COOP_H
#define PVZ2_GUEST_GAMEPLAY_COOP_H

static constexpr uint64_t gameplay_coop_token(unsigned player)
{
    return gameplay_drag_token + player;
}

static game_gameplay_controller &gameplay_coop_player(unsigned player)
{
    return player ? startup.gameplay_second : startup.gameplay_controller;
}

static void gameplay_coop_trace(const char *kind, unsigned player, uint64_t device, double now,
                                uint64_t packet = 0, int column = -1, int row = -1)
{
    auto &coop = startup.coop;
    auto &event = startup.coop_trace[coop.trace_count++ % (sizeof startup.coop_trace / sizeof *startup.coop_trace)];
    event = {device, gameplay_coop_token(player), packet, now, kind, column, row,
             coop.generation, coop.turn, player, coop.pause_owner};
}

static bool gameplay_coop_contact(unsigned player, unsigned action, int x, int y, double now)
{
    auto &contact = startup.coop_touch[player];
    auto &queue = startup.input;
    if (action == GAME_TOUCH_MOVE && queue.count) {
        auto &last = queue.events[queue.count - 1];
        if (last.type == GAME_INPUT_TOUCH && last.action == GAME_TOUCH_MOVE && last.touch_id == player + 2) {
            last.x = contact.x = x;
            last.y = contact.y = y;
            last.time = now;
            return true;
        }
    }
    if ((action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE) &&
        queue.count >= sizeof queue.events / sizeof *queue.events - 2) return false;
    auto *event = game_input_push(&queue, GAME_INPUT_TOUCH, action);
    if (!event) return false;
    event->touch_id = player + 2;
    event->x = x;
    event->y = y;
    event->previous_x = contact.down ? contact.x : x;
    event->previous_y = contact.down ? contact.y : y;
    event->time = now;
    contact.x = x;
    contact.y = y;
    contact.down = action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE;
    if (!contact.down) contact.cancel = contact.release = false;
    return true;
}

static void gameplay_coop_cancel_contact(unsigned player, double now)
{
    auto &contact = startup.coop_touch[player];
    // Remove undispatched motion and presses for this contact. Even if the
    // remaining queue is full, retain the release and retry it next frame.
    auto &queue = startup.input;
    const auto end = queue.events + queue.count;
    queue.count = (unsigned)(std::remove_if(queue.events, end, [&](const game_input_event &event) {
        return event.type == GAME_INPUT_TOUCH && event.touch_id == player + 2;
    }) - queue.events);
    if (!contact.down && !(queue.touches_down & (1u << (player + 2)))) return;
    contact.down = true;
    contact.cancel = true;
    gameplay_coop_contact(player, GAME_TOUCH_CANCEL, contact.x, contact.y, now);
}

static bool gameplay_coop_external_input()
{
    const auto &input = startup.input;
    if (input.pointer_busy) return true;
    for (unsigned i = 0; i < input.count; ++i)
        if (input.events[i].type != GAME_INPUT_TOUCH || input.events[i].touch_id < 2) return true;
    return false;
}

static void gameplay_coop_suspend(double now)
{
    for (unsigned player = 0; player < 2; ++player) {
        gameplay_coop_cancel_contact(player, now);
        gameplay_suspend(gameplay_coop_player(player));
    }
}

static bool gameplay_coop_leave(void *cpu, uint64_t device, double now)
{
    auto &coop = startup.coop;
    gameplay_coop_cancel_contact(1, now);
    startup.gameplay_second = {};
    coop.active = false;
    if (coop.power_owner == device) coop.power_owner = 0;
    if (coop.tool_owner != device) return true;
    coop.tool_owner = 0;
    const auto app = gameplay_lawn_app(cpu);
    const auto board = app ? menu_read_pointer(cpu, app + MENU_APP_BOARD) : 0;
    if (!board || board != coop.board) return true;
    const auto pending = menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR);
    const auto owned = pending && pending == coop.tool_cursor ? pending :
        gameplay_active_controller_cursor(cpu, board, gameplay_coop_token(1));
    coop.tool_cursor = 0;
    return gameplay_cancel_native_cursor(cpu, owned);
}

struct gameplay_coop_intent {
    game_menu_pad pad;
    game_gameplay_input input;
    gameplay_camel_target camel;
    uint64_t packet, shovel, food, rail;
    unsigned pressed, player;
    int column, row, rail_step;
};

static gameplay_coop_intent gameplay_coop_read(void *cpu, const game_menu_view &view, unsigned player,
                                                const game_menu_pad &pad, unsigned pressed)
{
    auto &state = gameplay_coop_player(player);
    const auto &board = view.gameplay;
    gameplay_coop_intent action{};
    action.pad = pad;
    action.pressed = pressed;
    action.player = player;
    if (board.camel_matching) {
        if (!pad.enabled || pad.mouse_mode) return action;
        const auto intent = game_menu_read_pad(&startup.coop_gameplay_edges[player], &pad, board.board);
        action.camel = gameplay_choose_camel(cpu, view, state, intent.adjust, intent.step);
        state.camel_panel = action.camel.id;
        if (action.camel.id) {
            state.camel_x = action.camel.x();
            state.camel_row = action.camel.row;
            state.camel_had_panel = true;
        }
        state.pointer_active = false;
        action.input.activity = intent.adjust || intent.step || pressed;
        return action;
    }
    gameplay_leave_camel(state, board);
    const auto old_power = state.power;
    const auto owner = startup.coop.tool_owner;
    const bool other_tool = owner ? pad.device != owner : player != 0;
    action.input = gameplay_read_input(state, board, pad, pressed, false, false, other_tool);
    int direction = !!(pressed & (1u << GAME_MENU_RT)) - !!(pressed & (1u << GAME_MENU_LT));
    state.power = direction ? gameplay_cycle(board.power_mask, GAME_PLAY_POWERS, old_power, direction) :
        old_power < GAME_PLAY_POWERS && (board.power_mask & (1u << old_power)) ? old_power : board.power_index;
    action.column = state.column;
    action.row = state.row;
    if (!pad.enabled || pad.mouse_mode || state.pointer_active) return action;
    if (board.power_active || board.tool_active ||
        state.column != state.gesture_column || state.row != state.gesture_row)
        state.gesture_button = GAME_MENU_BUTTONS;
    if (!board.power_active && !board.tool_active && !startup.coop_touch[player].down) {
        const unsigned button = gameplay_lawn_gesture_button(cpu, board, state.column, state.row, pressed);
        if (button != GAME_MENU_BUTTONS) {
            state.gesture_button = button;
            state.gesture_column = state.column;
            state.gesture_row = state.row;
        }
    }
    if (board.seed_count) action.packet = board.seed_ids[state.seed];
    if (board.power_active || (board.tool_active && !other_tool) || action.column < 0) return action;
    if (action.input.feed) action.food = gameplay_plant_at_cell(cpu, action.column, action.row);
    if (board.shovel_enabled && (pressed & (1u << GAME_MENU_B))) {
        state.shovel_plant = gameplay_plant_at_cell(cpu, action.column, action.row);
        state.shovel_start = pad.time;
        state.shovel_device = pad.device;
    }
    if (state.shovel_plant) {
        if (gameplay_plant_at_cell(cpu, action.column, action.row) != state.shovel_plant) {
            gameplay_cancel_shovel(state);
        } else {
            state.shovel_progress = game_grid_clamp((float)(pad.time - state.shovel_start), 0, 1);
            if (state.shovel_progress >= 1) {
                action.shovel = state.shovel_plant;
                gameplay_cancel_shovel(state);
            }
        }
    }
    constexpr float rail_deadzone = 0.38f;
    direction = (pad.right_y < -rail_deadzone) - (pad.right_y > rail_deadzone);
    if (gameplay_rail_available(board))
        action.rail_step = game_grid_repeat(direction, false, pad.time, state.rail_direction, state.rail_repeat_at);
    if (action.rail_step && !state.shovel_plant && !state.holding_food && !action.input.activity)
        action.rail = gameplay_find_rail_cart(cpu, board, action.column, action.row);
    return action;
}

static bool gameplay_coop_gesture(void *cpu, const game_menu_view &view, const gameplay_coop_intent &action,
                                  unsigned button, bool power = false)
{
    const unsigned player = action.player;
    const auto &pad = action.pad;
    const auto &board = view.gameplay;
    auto &contact = startup.coop_touch[player];
    const auto &state = gameplay_coop_player(player);
    const bool own = contact.down && contact.board == board.board && contact.device == pad.device;
    if (contact.down && (!own || contact.button != button || contact.power != power || contact.cancel)) {
        gameplay_coop_cancel_contact(player, pad.time);
        return true;
    }
    if (contact.release) {
        gameplay_coop_contact(player, GAME_TOUCH_UP, contact.x, contact.y, pad.time);
        return true;
    }
    const float col = game_grid_clamp(power ? state.aim_x : state.column + 0.5f, 0.05f, board.columns - 0.05f);
    const float row = game_grid_clamp(power ? state.aim_y : state.row + 0.5f, 0.05f, board.rows - 0.05f);
    const int x = (int)(board.lawn.x + col * board.lawn.w / board.columns);
    const int y = (int)(board.lawn.y + row * board.lawn.h / board.rows);
    const auto mask = 1u << button;
    bool down = (pad.buttons & mask) != 0;
    constexpr unsigned snowball_next_launch = 0xf0;
    if (own && power && board.power_snowball && !down && pad.time - contact.started < 0.5 &&
        menu_read_float(cpu, board.power_snowball + snowball_next_launch) == contact.snowball_time) down = true;
    if (own) {
        if (!down) {
            contact.release = true;
            contact.x = x;
            contact.y = y;
            gameplay_coop_contact(player, GAME_TOUCH_UP, x, y, pad.time);
        }
        else if (x != contact.x || y != contact.y) gameplay_coop_contact(player, GAME_TOUCH_MOVE, x, y, pad.time);
        return true;
    }
    if ((action.pressed & mask) && gameplay_coop_contact(player, GAME_TOUCH_DOWN, x, y, pad.time)) {
        contact.device = pad.device;
        contact.board = board.board;
        contact.button = button;
        contact.power = power;
        contact.started = pad.time;
        if (power && board.power_snowball)
            contact.snowball_time = menu_read_float(cpu, board.power_snowball + snowball_next_launch);
        if (!power && !startup.coop.tool_owner) startup.coop.tool_owner = pad.device;
    }
    return true;
}

struct gameplay_coop_commits {
    uint64_t shovel, rail, camel, food;
    unsigned mowers;
    int placed_column, placed_row;
    bool placement_pending;
    bool barrier;
};

static void gameplay_coop_modal(const game_menu_view &view, uint64_t device)
{
    auto &coop = startup.coop;
    coop.modal_owner = device;
    coop.modal_board = view.gameplay.board;
    coop.modal_source = view.input_owner;
    coop.modal_seen = false;
    coop.modal_wait_frames = 0;
    coop.resume_wait[0] = coop.resume_wait[1] = true;
}

static bool gameplay_coop_power_button(const game_menu_view &view, const gameplay_coop_intent &action)
{
    const auto &state = gameplay_coop_player(action.player);
    const auto &bounds = view.gameplay.keyboard_hud[GAME_KEY_POWER_Z - GAME_KEY_SHOVEL + state.power];
    auto &queue = startup.input;
    const int x = (int)(bounds.x + bounds.w / 2), y = (int)(bounds.y + bounds.h / 2);
    if (bounds.w <= 0 || bounds.h <= 0 || queue.count > sizeof queue.events / sizeof *queue.events - 2 ||
        startup.coop_touch[action.player].down) return false;
    gameplay_coop_modal(view, action.pad.device);
    startup.coop.power_owner = action.pad.device;
    // A tap on a native power button owns a separate contact and has no
    // intermediate move. Both records fit before either is queued.
    for (const auto phase : {GAME_TOUCH_DOWN, GAME_TOUCH_UP}) {
        auto *event = game_input_push(&queue, GAME_INPUT_TOUCH, phase);
        event->touch_id = action.player + 2;
        event->x = event->previous_x = x;
        event->y = event->previous_y = y;
        event->time = action.pad.time;
    }
    return true;
}

static bool gameplay_coop_commit(void *cpu, const game_menu_view &view, const gameplay_coop_intent &action,
                                 gameplay_coop_commits &done)
{
    const auto &pad = action.pad;
    const auto &board = view.gameplay;
    const auto app = gameplay_lawn_app(cpu);
    auto &coop = startup.coop;
    auto &state = gameplay_coop_player(action.player);
    const auto token = gameplay_coop_token(action.player);
    if (!pad.enabled || pad.mouse_mode || !app || done.barrier ||
        menu_read_pointer(cpu, app + MENU_APP_BOARD) != board.board || gameplay_board_paused(cpu, board.board))
        return true;

    if (board.power_active && (action.pressed & gameplay_power_cancel_buttons)) {
        if (coop.power_owner && coop.power_owner != pad.device) return true;
        done.barrier = true;
        gameplay_coop_cancel_contact(action.player, pad.time);
        return gameplay_cancel_power(cpu, board.board);
    }

    if (action.input.buy_food && board.food_widget) {
        const auto entry = map_call_entry(GAME_HUD_FOOD_BUY);
        const unsigned long long args[] = {board.food_widget};
        if (!entry || !menu_flag(cpu, board.food_widget, GAME_HUD_FOOD_BUY_ENABLED)) return true;
        gameplay_coop_modal(view, pad.device);
        done.barrier = true;
        gameplay_coop_suspend(pad.time);
        gameplay_food_offer(cpu, board.food_widget, false);
        return !startup_guest_callback_parallel(cpu, entry, args, 1);
    }
    const auto *shortcut = gameplay_hud_shortcut(view, action.pressed & ~game_coop_menu_button);
    if ((action.pressed & (1u << GAME_MENU_X)) && (!shortcut || !shortcut->inline_glyph) &&
        state.power < GAME_PLAY_POWERS && board.power_widgets[state.power] &&
        !menu_flag(cpu, board.power_widgets[state.power], GAME_HUD_POWER_DISABLED)) {
        done.barrier = gameplay_coop_power_button(view, action);
        return true;
    }
    if (shortcut) {
        gameplay_schedule_hud_tap(view, *shortcut);
        startup.menu_tap_automatic = true;
        done.barrier = true;
        return true;
    }
    if (board.camel_matching) {
        if (action.camel.id && action.camel.id != done.camel && (action.pressed & (1u << GAME_MENU_A))) {
            const auto entry = map_call_entry(CAMEL_TOUCH_DOWN);
            const float scale = gameplay_native.grid.app_scale;
            done.camel = action.camel.id;
            if (entry && !gameplay_pointer_event(cpu, entry, action.camel.object, GAME_TOUCH_DOWN,
                (int)(action.camel.x() * scale), (int)(action.camel.y() * scale), token)) return false;
        }
        return gameplay_collect_camel_drops(cpu, state, pad.time, token);
    }
    const auto pending = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
    const auto &contact = startup.coop_touch[action.player];
    if (contact.down && !contact.power && !board.power_active)
        return gameplay_coop_gesture(cpu, view, action, contact.button);
    if (pending && (board.tool_active || pending == coop.tool_cursor) &&
        (coop.tool_owner ? coop.tool_owner == pad.device : action.player == 0)) {
        if (action.pressed & (1u << GAME_MENU_B)) return gameplay_cancel_native_cursor(cpu, pending);
        return !action.input.confirm || gameplay_apply_plant(cpu, board.board, state.seed, action.column, action.row,
                                                             GAME_PLAY_USE_TOOL, token);
    }
    if (board.power_active) {
        if (coop.power_owner && coop.power_owner != pad.device) return true;
        if (board.power_toss)
            return action.column < 0 || !action.input.confirm || gameplay_toss_zombie(cpu, board.power_toss, state, token);
        if (action.column >= 0) return gameplay_coop_gesture(cpu, view, action, GAME_MENU_A, true);
        gameplay_coop_cancel_contact(action.player, pad.time);
        return true;
    }
    if (action.column < 0) {
        const auto mower = action.input.launch_mower ? gameplay_current_mower(cpu, action.row) : 0;
        if (!mower || !done.mowers) return true;
        if (!gameplay_activate_mower(cpu, board.board, action.row, token)) return false;
        if (gameplay_current_mower(cpu, action.row) == mower &&
            menu_read_pointer(cpu, mower + MOWER_HELD_CONTACT) == token) --done.mowers;
        return true;
    }
    if (action.food && action.food != done.food &&
        gameplay_can_feed_cell(cpu, board.board, action.column, action.row) &&
        gameplay_plant_at_cell(cpu, action.column, action.row) == action.food) {
        done.food = action.food;
        gameplay_coop_trace("feed", action.player, pad.device, pad.time, 0, action.column, action.row);
        return gameplay_feed_cell(cpu, action.column, action.row);
    }
    if (action.shovel && action.shovel != done.shovel && (!pending || gameplay_board_level(cpu, board.board) != "tutorial3") &&
        gameplay_plant_at_cell(cpu, action.column, action.row) == action.shovel) {
        done.shovel = action.shovel;
        gameplay_coop_trace("shovel", action.player, pad.device, pad.time, 0, action.column, action.row);
        if (!gameplay_shovel_cell(cpu, board.board, action.column, action.row, token)) return false;
        if (gameplay_find_controller_cursor(cpu, board.board, true, token)) {
            const auto cleanup = map_call_entry(PLAY_BOARD_CLEANUP);
            const unsigned long long args[] = {board.board};
            if (cleanup && startup_guest_callback_parallel(cpu, cleanup, args, 1)) return false;
        }
        return true;
    }
    if (action.rail && action.rail != done.rail &&
        gameplay_find_rail_cart(cpu, board, action.column, action.row) == action.rail &&
        !menu_read_pointer(cpu, action.rail + RAIL_CART_CONTACT)) {
        done.rail = action.rail;
        return gameplay_move_rail_cart(cpu, board, state, action.rail, action.rail_step, token);
    }
    if (contact.down) {
        gameplay_coop_cancel_contact(action.player, pad.time);
        return true;
    }
    // A lawn gesture can open the singleton native tool. Let the
    // first contact resolve before sending the next player's queued press.
    if (state.gesture_button != GAME_MENU_BUTTONS) {
        if (!pending && (!coop.tool_owner || coop.tool_owner == pad.device)) {
            auto start = action;
            start.pressed |= 1u << state.gesture_button;
            if (!gameplay_coop_gesture(cpu, view, start, state.gesture_button)) return false;
            if (contact.down) state.gesture_button = GAME_MENU_BUTTONS;
        }
        return true;
    }
    if (!state.pointer_active && !gameplay_collect_near_aim(cpu, state, pad.time, state.aim_x, state.aim_y, token))
        return false;
    if (action.input.confirm && action.packet && !pending && !state.shovel_plant && !state.holding_food) {
        if (done.placement_pending && action.column == done.placed_column && action.row == done.placed_row)
            return true;
        const auto result = gameplay_commit_seed(cpu, board.board, token, action.packet, state.seed,
                                                 action.column, action.row);
        gameplay_coop_trace(result == gameplay_seed_commit_result::released ? "seed-release" :
                            result == gameplay_seed_commit_result::skipped ? "seed-rejected" : "seed-fault",
                            action.player, pad.device, pad.time, action.packet, action.column, action.row);
        const auto tool = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
        if (tool) {
            coop.tool_cursor = tool;
            coop.tool_owner = pad.device;
        }
        if (result == gameplay_seed_commit_result::released && !tool &&
            !gameplay_plant_at_cell(cpu, action.column, action.row)) {
            done.placement_pending = true;
            done.placed_column = action.column;
            done.placed_row = action.row;
        }
        return result != gameplay_seed_commit_result::fault;
    }
    return true;
}

static game_menu_pad coop_unblock_gameplay_pad(game_menu_pad pad, unsigned player)
{
    auto &wait = startup.coop.resume_wait[player];
    if (!wait) return pad;
    const auto *sample = startup.input.controllers.find(pad.device);
    if (!sample || (sample->armed && !sample->active)) wait = false;
    else pad.enabled = false;
    return pad;
}

static bool gameplay_coop_update(void *cpu, const game_menu_view &view, const game_menu_pad &primary,
                                 game_menu_intent primary_intent)
{
    const auto started = startup_timing_now();
    const auto &board = view.gameplay;
    auto &coop = startup.coop;
    auto &p1 = startup.gameplay_controller;
    auto &p2 = startup.gameplay_second;
    if (!coop.active || p2.board != board.board) {
        if (!gameplay_cancel_preview(cpu, p1)) return false;
        gameplay_cancel_touch(primary.time);
        if (p1.board != board.board) {
            p1 = {};
            p1.board = board.board;
            p1.column = board.camel_matching ? (int)board.columns / 2 : 0;
            p1.row = board.camel_matching ? (int)board.rows / 2 : 0;
            p1.aim_x = p1.column + 0.5f;
            p1.aim_y = p1.row + 0.5f;
        }
        p2 = {};
        p2.board = p1.board;
        p2.column = p1.column;
        p2.row = p1.row;
        p2.aim_x = p1.aim_x;
        p2.aim_y = p1.aim_y;
        p2.seed = gameplay_seed_index(p1, board);
        p2.conveyor_seed = p1.conveyor_seed;
        p2.power = p1.power;
        p2.camel_panel = p1.camel_panel;
        startup.coop_gameplay_edges[0] = startup.coop_gameplay_edges[1] = {};
        coop.active = true;
    }
    if (gameplay_coop_external_input() || !board.columns || !board.rows) {
        gameplay_coop_suspend(primary.time);
        return true;
    }
    const auto pending = menu_read_pointer(cpu, board.board + PLAY_BOARD_PENDING_CURSOR);
    if (pending) coop.tool_cursor = pending;
    else if (!startup.coop_touch[0].down && !startup.coop_touch[1].down)
        coop.tool_cursor = coop.tool_owner = 0;
    if (!board.power_active && !coop.modal_owner) coop.power_owner = 0;

    const auto *sample = game_coop_secondary(startup.input.coop, startup.input.controllers);
    game_menu_pad p2_pad = {};
    p2_pad.time = primary.time;
    if (sample) p2_pad = coop_unblock_gameplay_pad(sample->pad, 1);
    const auto *p1_sample = startup.input.controllers.find(startup.input.coop.primary);
    const auto p1_pressed = p1_sample && primary.enabled ? p1_sample->pressed : primary_intent.pressed;
    const gameplay_coop_intent actions[] = {
        gameplay_coop_read(cpu, view, 0, primary, p1_pressed),
        gameplay_coop_read(cpu, view, 1, p2_pad, p2_pad.enabled ? sample->pressed : 0),
    };
    for (const auto &action : actions) {
        if (!action.pad.enabled || action.pad.mouse_mode) gameplay_coop_cancel_contact(action.player, primary.time);
        if (action.input.activity) startup.menu_activity = 1;
    }
    const unsigned first = sample && p1_sample && sample->stamp && p1_sample->stamp &&
        sample->stamp < p1_sample->stamp ? 1 : 0;
    gameplay_coop_commits done{};
    done.mowers = (unsigned)(std::max)(0, menu_read_int(cpu, board.board + MOWER_BOARD_LAUNCHES_LEFT));
    gameplay_food_offer(cpu, board.food_widget, p1.food_progress > 0 || p2.food_progress > 0);
    const bool committed = gameplay_coop_commit(cpu, view, actions[first], done) &&
                           gameplay_coop_commit(cpu, view, actions[1 - first], done);
    ++coop.samples;
    coop.elapsed_us += startup_timing_now() - started;
    coop.queue_high_water = (std::max)(coop.queue_high_water, startup.input.count);
    return committed;
}

#endif
