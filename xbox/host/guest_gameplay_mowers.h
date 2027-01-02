/* Controller access to the board's manual mower perk. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_MOWERS_H
#define PVZ2_GUEST_GAMEPLAY_MOWERS_H

enum {
    MOWER_APP_HAS_PERK = 0x947870, MOWER_MANUAL_PERK = 25,
    MOWER_BOARD_LAUNCHES_LEFT = 0x388,
    MOWER_FIND_IN_ROW = 0x13b9358, MOWER_TYPE = 0x241ef70,
    MOWER_X = 0x18, MOWER_Y = 0x1c, MOWER_Z = 0x20, MOWER_FLAGS = 0x28,
    MOWER_STATE = 0x9c, MOWER_IDLE = 2, MOWER_HIDDEN = 0xc8,
    MOWER_TOUCH_CALLBACK = 0xc684f8, MOWER_HOLD_START = 0xd4, MOWER_HELD_CONTACT = 0xd8,
};

static uint64_t gameplay_current_mower(void *cpu, unsigned row)
{
    // The row lookup reads from the active entity registry.
    const unsigned long long args[] = {0, row};
    const uint64_t mower = menu_query(cpu, MOWER_FIND_IN_ROW, args, 2);
    return menu_has_type(cpu, mower, MOWER_TYPE) &&
           !(menu_read_int(cpu, mower + MOWER_FLAGS) & 4) &&
           !menu_flag(cpu, mower, MOWER_HIDDEN) &&
           menu_read_int(cpu, mower + MOWER_STATE) == MOWER_IDLE ? mower : 0;
}

static game_menu_rect gameplay_mower_world_bounds(void *cpu, uint64_t mower)
{
    /* The mower's touch handler compares an unscaled world rectangle. */
    return {menu_read_float(cpu, mower + MOWER_X) - 20,
            menu_read_float(cpu, mower + MOWER_Y) - menu_read_float(cpu, mower + MOWER_Z) - 60,
            45, 60};
}

static void gameplay_capture_mowers(void *cpu, game_menu_view *view, const int32_t *, const int32_t *)
{
    auto &play = view->gameplay;
    const uint64_t board = play.board;
    if (!board || !play.columns || !play.rows || menu_read_int(cpu, board + PLAY_BOARD_PHASE) != PLAY_PLAYING_LEVEL)
        return;
    const int launches = menu_read_int(cpu, board + MOWER_BOARD_LAUNCHES_LEFT);
    const uint64_t app = gameplay_lawn_app(cpu);
    const unsigned long long args[] = {app, MOWER_MANUAL_PERK};
    // The perk stays active after the board's one manual launch is spent.
    play.mower_enabled = launches > 0 || (app && (menu_query(cpu, MOWER_APP_HAS_PERK, args, 2) & 1));
    if (launches <= 0) return;

    // Project using the live lawn bounds so the ring stays on the mower through camera changes.
    const float scale_x = play.lawn.w / (PLAY_GRID_CELL_W * play.columns);
    const float scale_y = play.lawn.h / (PLAY_GRID_CELL_H * play.rows);
    for (unsigned row = 0; row < play.rows && row < GAME_PLAY_LANES; ++row) {
        const uint64_t mower = gameplay_current_mower(cpu, row);
        if (!mower) continue;
        const game_menu_rect world = gameplay_mower_world_bounds(cpu, mower);
        play.mower_lanes |= 1u << row;
        play.mowers[row] = {play.lawn.x + (world.x - PLAY_GRID_LEFT) * scale_x,
                            play.lawn.y + (world.y - PLAY_GRID_TOP) * scale_y,
                            world.w * scale_x, world.h * scale_y};
    }
}

static int gameplay_activate_mower(void *cpu, uint64_t board, unsigned row, uint64_t token = gameplay_drag_token)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t app = gameplay_lawn_app(cpu);
    if (!board || !app || menu_read_pointer(cpu, app + MENU_APP_BOARD) != board ||
        row >= GAME_PLAY_LANES || (int)row >= menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS + 4) ||
        menu_read_int(cpu, board + PLAY_BOARD_PHASE) != PLAY_PLAYING_LEVEL ||
        menu_read_int(cpu, board + MOWER_BOARD_LAUNCHES_LEFT) <= 0) return 1;

    const uint64_t mower = gameplay_current_mower(cpu, row);
    const uint64_t handler = map_call_entry(MOWER_TOUCH_CALLBACK);
    const uint64_t app_base = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
    if (!mower || !handler || !app_base || menu_read_pointer(cpu, mower + MOWER_HELD_CONTACT)) return 1;
    const float scale = menu_read_float(cpu, app_base + PLAY_APP_SCALE);
    if (!(scale > 0.04f && scale < 16.0f)) return 1;

    const game_menu_rect bounds = gameplay_mower_world_bounds(cpu, mower);
    const int x = (int)((bounds.x + bounds.w / 2) * scale);
    const int y = (int)((bounds.y + bounds.h / 2) * scale);
    if (!gameplay_pointer_event(cpu, handler, mower, GAME_TOUCH_DOWN, x, y, token)) return 0;

    // A has already been held for one second. Let the native update finish the
    // armed hold, consume the launch, and send the normal game events.
    if (menu_read_pointer(cpu, app + MENU_APP_BOARD) == board && gameplay_current_mower(cpu, row) == mower &&
        menu_read_pointer(cpu, mower + MOWER_HELD_CONTACT) == token) {
        const float held_since = menu_read_float(cpu, mower + MOWER_HOLD_START) - 1.001f;
        memcpy(startup_host_ptr(cpu, mower + MOWER_HOLD_START), &held_since, sizeof held_since);
    }
    return 1;
}

#endif
