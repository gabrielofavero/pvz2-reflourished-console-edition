/* Controller minecart movement for the pinned guest. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_RAIL_H
#define PVZ2_GUEST_GAMEPLAY_RAIL_H

enum {
    RAIL_BOARD_TERRAIN = 0x200, RAIL_TILE = 5, RAIL_COLUMNS = 9, RAIL_ROWS = 5,
    RAIL_FIND_CART = 0x708030, RAIL_CART_TYPE = 0x242ae50, RAIL_CART_ROW = 0x124,
    RAIL_CART_CONTACT = 0x130, RAIL_MOVE_CART = 0xd3d620,
};

static bool gameplay_rail_tile(void *cpu, const game_gameplay_view &board, int column, int row)
{
    return (unsigned)column < board.columns && (unsigned)column < RAIL_COLUMNS &&
           (unsigned)row < board.rows && (unsigned)row < RAIL_ROWS &&
           menu_read_int(cpu, board.board + RAIL_BOARD_TERRAIN + (column * RAIL_ROWS + row) * 4) == RAIL_TILE;
}

static uint64_t gameplay_rail_cart(void *cpu, int column, int row)
{
    const unsigned long long args[] = {(unsigned)column, (unsigned)row};
    const uint64_t cart = menu_query(cpu, RAIL_FIND_CART, args, 2);
    return menu_has_type(cpu, cart, RAIL_CART_TYPE) ? cart : 0;
}

static bool gameplay_rail_available(void *cpu, const game_gameplay_view &board)
{
    return !board.power_active && !board.tool_active && !board.aiming_plant &&
           map_call_entry(RAIL_FIND_CART) && map_call_entry(RAIL_MOVE_CART);
}

static uint64_t gameplay_find_rail_cart(void *cpu, const game_gameplay_view &board, int column, int row)
{
    if (!gameplay_rail_tile(cpu, board, column, row)) return 0;
    int first = row, last = row;
    while (gameplay_rail_tile(cpu, board, column, first - 1)) --first;
    while (gameplay_rail_tile(cpu, board, column, last + 1)) ++last;
    for (int distance = 0; distance <= last - first; ++distance) {
        if (row - distance >= first) {
            if (const auto cart = gameplay_rail_cart(cpu, column, row - distance)) return cart;
        }
        if (distance && row + distance <= last) {
            if (const auto cart = gameplay_rail_cart(cpu, column, row + distance)) return cart;
        }
    }
    return 0;
}

static bool gameplay_move_rail_cart(void *cpu, const game_gameplay_view &board,
                                    game_gameplay_controller &state, int from, int requested)
{
    // Limit the request to the contiguous rail. The guest handles blockers,
    // moves the plant stack and signals the tutorial through its usual delegate.
    int row = from;
    const int step = requested > from ? 1 : -1;
    while (row != requested && gameplay_rail_tile(cpu, board, state.column, row + step)) row += step;
    if (row != from) {
        const auto cell = gameplay_center_of_cell((unsigned)state.column, (unsigned)row);
        const float scale = gameplay_native.grid.app_scale;
        if (!gameplay_pointer_event(cpu, map_call_entry(RAIL_MOVE_CART), state.railcart,
                                    GAME_TOUCH_MOVE, (int)(cell.x * scale), (int)(cell.y * scale))) return false;
        const uint64_t app = gameplay_lawn_app(cpu);
        if (!app || menu_read_pointer(cpu, app + MENU_APP_BOARD) != board.board) {
            gameplay_suspend(state);
            return true;
        }
        row = menu_read_int(cpu, state.railcart + RAIL_CART_ROW);
    }
    state.row = row;
    if (row != requested) state.aim_y = row + 0.5f;
    return true;
}

#endif
