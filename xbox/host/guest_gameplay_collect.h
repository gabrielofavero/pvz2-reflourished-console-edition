/* Controller hover on the board's native pickups. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_COLLECT_H
#define PVZ2_GUEST_GAMEPLAY_COLLECT_H

enum {
    GAME_COLLECT_ITERATOR = 0x11beef0, GAME_COLLECT_ITERATOR_TYPE = 0x48,
    GAME_COLLECT_HAS_NEXT = 0x14ea3cc, GAME_COLLECT_REFERENCE = 0x14ea38c,
    GAME_COLLECT_NEXT = 0x14ea3b0, GAME_COLLECT_DESTROY = 0x14ea1fc,
    GAME_COLLECT_TICKET_TYPE = 0x2388a48, GAME_COLLECT_SUN_TYPE = 0x2395208,
    GAME_COLLECT_GEM_TYPE = 0x2399d48, GAME_COLLECT_COIN_TYPE = 0x23bb9b8,
    GAME_COLLECT_SUN_BOMB_TYPE = 0x23c96b0, GAME_COLLECT_PRESENT_TYPE = 0x23ca528,
    GAME_COLLECT_FOOD_TYPE = 0x24250b8,
    GAME_COLLECT_CROWN_TYPE = 0x242c6c8, GAME_COLLECT_MINT_TYPE = 0x24bbd68,
    GAME_COLLECT_SPROUT_TYPE = 0x24d5ce0,
    GAME_COLLECT_FLAGS = 0x88, GAME_COLLECT_UNAVAILABLE = 0xd0, GAME_COLLECT_LEVEL_REWARD = 0x100,
    GAME_COLLECT_STATE = 0x90, GAME_COLLECT_IN_FLIGHT = 1,
    GAME_COLLECT_SUN_BOMB_FALLING = 0x1c8,
    GAME_COLLECT_CACHED_BOUNDS = 0x58, GAME_COLLECT_BOUNDS_FLAGS = 0x68, GAME_COLLECT_BOUNDS_VALID = 4,
    GAME_COLLECT_BOUNDS = 0xa0, GAME_COLLECT_POINTER = 0x64f804, GAME_COLLECT_HIT = 0x64f86c,
};

// Replanted pads its controller pickup rectangle by 100 units on an 80-unit tile.
static constexpr float pickup_padding = 1.25f * PLAY_GRID_CELL_W;

static bool gameplay_pickup_available(void *cpu, uint64_t object)
{
    return object && !(menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_UNAVAILABLE) &&
           menu_read_int(cpu, object + GAME_COLLECT_STATE) != GAME_COLLECT_IN_FLIGHT;
}

template <typename Visit>
static bool gameplay_visit_pickups(void *cpu, Visit visit)
{
    const uint64_t construct = map_call_entry(GAME_COLLECT_ITERATOR);
    const uint64_t step = map_call_entry(GAME_COLLECT_NEXT);
    const uint64_t destroy = map_call_entry(GAME_COLLECT_DESTROY);
    if (!construct || !step || !destroy) return true;
    const uint64_t registry = menu_read_pointer(cpu, kGuestModules[2].base + MENU_REFLECTION_SLOT);
    const unsigned long long pool_args[] = {registry, GAME_COLLECT_ITERATOR_TYPE};
    if (!registry || !menu_query(cpu, MENU_REFLECTION_TYPE, pool_args, 2)) return true;

    alignas(16) uint64_t iterator[4] = {};
    const uint64_t iter = startup_guest_ptr(cpu, iterator);
    const unsigned long long create_args[] = {0, GAME_COLLECT_ITERATOR_TYPE};
    if (startup_guest_callback_args(cpu, construct, create_args, 2, nullptr, iter, nullptr)) return false;

    const unsigned long long iter_args[] = {iter};
    bool fault = false;
    for (unsigned i = 0; i < gameplay_max_pickups && menu_query(cpu, GAME_COLLECT_HAS_NEXT, iter_args, 1); ++i) {
        const uint64_t ref = menu_query(cpu, GAME_COLLECT_REFERENCE, iter_args, 1);
        const uint64_t object = ref ? menu_reflected_object(cpu, ref) : 0;
        if (gameplay_pickup_available(cpu, object) && !visit(object, ref)) break;
        fault = startup_guest_callback(cpu, step, iter_args, 1) != 0;
        if (fault) break;
    }
    return !startup_guest_callback(cpu, destroy, iter_args, 1) && !fault;
}

template <typename Matches>
static bool gameplay_find_pickup(void *cpu, Matches matches, uint64_t *found, bool unique = false)
{
    *found = 0;
    return gameplay_visit_pickups(cpu, [&](uint64_t object, uint64_t) {
        if (!matches(object)) return true;
        if (*found) {
            *found = 0;
            return false;
        }
        *found = object;
        return unique;
    });
}

static bool gameplay_ordinary_pickup(uint64_t type)
{
    switch (type) {
    case GAME_COLLECT_SUN_TYPE:
    case GAME_COLLECT_COIN_TYPE:
    case GAME_COLLECT_FOOD_TYPE:
    case GAME_COLLECT_GEM_TYPE:
    case GAME_COLLECT_TICKET_TYPE:
    case GAME_COLLECT_MINT_TYPE:
    case GAME_COLLECT_CROWN_TYPE:
    case GAME_COLLECT_SPROUT_TYPE:
    case GAME_COLLECT_PRESENT_TYPE:
        return true;
    default:
        return false;
    }
}

static bool gameplay_pickup_bounds(void *cpu, uint64_t pickup, int32_t (&bounds)[4])
{
    const uint64_t vtable = menu_read_pointer(cpu, pickup);
    const uint64_t entry = menu_read_pointer(cpu, vtable ? vtable + GAME_COLLECT_BOUNDS : 0);
    const unsigned long long args[] = {pickup};
    return startup_has_code(entry) &&
           !startup_guest_callback_args(cpu, entry, args, 1, nullptr, startup_guest_ptr(cpu, bounds), nullptr) &&
           bounds[2] > 0 && bounds[3] > 0;
}

static bool gameplay_collect_camel_drops(void *cpu, game_gameplay_controller &state, double now,
                                       uint64_t token = gameplay_drag_token)
{
    const uint64_t move = map_call_entry(GAME_COLLECT_POINTER);
    if (!move || now < state.collect_at) return true;
    state.collect_at = now + 0.06;

    constexpr double pickup_delay = 0.5;
    game_pickup_timer visible[gameplay_max_pickups];
    unsigned count = 0, ready = 0;
    uint64_t pickup = 0;
    if (!gameplay_visit_pickups(cpu, [&](uint64_t object, uint64_t ref) {
            const uint64_t type = menu_read_pointer(cpu, object) - kGuestModules[2].base;
            if ((menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_LEVEL_REWARD) ||
                !gameplay_ordinary_pickup(type)) return true;

            // The reflected ID includes the generation, even if a new coin reuses the same object slot.
            const auto id = menu_read_pointer(cpu, ref);
            if (!id) return true;
            double ready_at = now + pickup_delay;
            for (unsigned i = 0; i < state.camel_pickup_count; ++i)
                if (state.camel_pickups[i].id == id) {
                    ready_at = state.camel_pickups[i].ready_at;
                    break;
                }
            if (ready_at <= now && (!pickup || ready_at < visible[ready].ready_at)) {
                ready = count;
                pickup = object;
            }
            visible[count++] = {id, ready_at};
            return true;
        })) return false;

    state.camel_pickup_count = count;
    memcpy(state.camel_pickups, visible, count * sizeof *visible);
    if (!pickup) return true;
    // Use the native hover handler after closing the iterator. Collection can remove its object.
    state.camel_pickups[ready].ready_at = now + pickup_delay;
    int32_t bounds[4] = {};
    if (!gameplay_pickup_bounds(cpu, pickup, bounds)) return true;
    state.collect_at = now;
    const float scale = gameplay_native.grid.app_scale;
    return gameplay_pointer_event(cpu, move, pickup, GAME_TOUCH_MOVE,
        (int)((bounds[0] + bounds[2] * 0.5f) * scale),
        (int)((bounds[1] + bounds[3] * 0.5f) * scale), token);
}

static bool gameplay_hover_collect(void *cpu, float aim_x, float aim_y, uint64_t token = gameplay_drag_token)
{
    const uint64_t move = map_call_entry(GAME_COLLECT_POINTER);
    if (!move) return true;
    const gameplay_grid &grid = gameplay_native.grid;
    const float board_x = PLAY_GRID_LEFT + aim_x * PLAY_GRID_CELL_W;
    const float board_y = PLAY_GRID_TOP + aim_y * PLAY_GRID_CELL_H;
    const int x = (int)(board_x * grid.app_scale);
    const int y = (int)(board_y * grid.app_scale);
    const gameplay_pointer pointer = {token, 0, x, y, x, y, {}, GAME_TOUCH_MOVE};
    const uint64_t event = startup_guest_ptr(cpu, &pointer);

    uint64_t nearby = 0, bomb = 0;
    float nearest_distance = 0, nearby_x = 0, nearby_y = 0;
    uint64_t hovered;
    if (!gameplay_find_pickup(cpu, [&](uint64_t object) {
            // Interactive seed packets and level rewards have separate input paths.
            if (menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_LEVEL_REWARD) return false;
            const uint64_t type = menu_read_pointer(cpu, object) - kGuestModules[2].base;
            if (type == GAME_COLLECT_SUN_BOMB_TYPE) {
                // The guest clears this field on landing. Collecting earlier detonates the bomb.
                if (menu_read_int(cpu, object + GAME_COLLECT_SUN_BOMB_FALLING)) return false;
            } else if (!gameplay_ordinary_pickup(type)) {
                return false;
            }
            const unsigned long long hit_args[] = {object, event};
            const bool hit = (menu_query(cpu, GAME_COLLECT_HIT, hit_args, 2) & 1) != 0;
            if (hit && type != GAME_COLLECT_SUN_BOMB_TYPE) return true;
            if (!(menu_read_int(cpu, object + GAME_COLLECT_BOUNDS_FLAGS) & GAME_COLLECT_BOUNDS_VALID))
                return false;

            // The native hit test refreshes this rectangle when the pickup moves.
            const uint64_t bounds = object + GAME_COLLECT_CACHED_BOUNDS;
            const float left = (float)menu_read_int(cpu, bounds);
            const float top = (float)menu_read_int(cpu, bounds + 4);
            const int width = menu_read_int(cpu, bounds + 8);
            const int height = menu_read_int(cpu, bounds + 12);
            if (width <= 0 || height <= 0) return false;
            if (type == GAME_COLLECT_SUN_BOMB_TYPE) {
                // Require a native hit in the middle half of each axis. A direct hit
                // on ordinary sun takes priority even if the bomb was visited first.
                if (hit && !bomb && fabsf(board_x - (left + width * 0.5f)) <= width * 0.25f &&
                    fabsf(board_y - (top + height * 0.5f)) <= height * 0.25f)
                    bomb = object;
                return false;
            }
            if (board_x < left - pickup_padding || board_x >= left + width + pickup_padding ||
                board_y < top - pickup_padding || board_y >= top + height + pickup_padding) return false;

            const float dx = board_x - game_grid_clamp(board_x, left, left + width);
            const float dy = board_y - game_grid_clamp(board_y, top, top + height);
            const float distance = dx * dx + dy * dy;
            if (!nearby || distance < nearest_distance) {
                nearby = object;
                nearest_distance = distance;
                nearby_x = left + width * 0.5f;
                nearby_y = top + height * 0.5f;
            }
            return false;
        }, &hovered)) return false;
    if (hovered) return gameplay_pointer_event(cpu, move, hovered, GAME_TOUCH_MOVE, x, y, token);
    if (bomb) return gameplay_pointer_event(cpu, move, bomb, GAME_TOUCH_MOVE, x, y, token);
    // The native pointer handler checks the hit again, so send the pickup's center.
    return !nearby || gameplay_pointer_event(cpu, move, nearby, GAME_TOUCH_MOVE,
        (int)(nearby_x * grid.app_scale), (int)(nearby_y * grid.app_scale), token);
}

static void gameplay_capture_level_reward(void *cpu, game_menu_view *view, uint64_t app, uint64_t board,
                                          const int32_t *source, const int32_t *dest)
{
    if (menu_read_int(cpu, board + PLAY_BOARD_PHASE) != PLAY_LEVEL_WON) return;
    auto &play = view->gameplay;
    play.board = board;
    play.level_won = true;
    view->owner = view->input_owner = board;
    gameplay_grid grid;
    if (!gameplay_read_grid(cpu, board, app, &grid)) return;

    uint64_t reward;
    if (!gameplay_find_pickup(cpu, [&](uint64_t object) {
            return (menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_LEVEL_REWARD) != 0;
        }, &reward, true) || !reward) return;
    int32_t bounds[4] = {};
    if (!gameplay_pickup_bounds(cpu, reward, bounds)) return;

    gameplay_capture_lawn(play, grid, source, dest);
    play.reward = reward;
    play.reward_bounds = {(bounds[0] - PLAY_GRID_LEFT - pickup_padding) / PLAY_GRID_CELL_W,
                          (bounds[1] - PLAY_GRID_TOP - pickup_padding) / PLAY_GRID_CELL_H,
                          (bounds[2] + 2 * pickup_padding) / PLAY_GRID_CELL_W,
                          (bounds[3] + 2 * pickup_padding) / PLAY_GRID_CELL_H};
    // The native pointer callback still expects a point inside the pickup's hit rectangle.
    play.reward_touch_x = (int)((bounds[0] + bounds[2] * 0.5f) * grid.app_scale);
    play.reward_touch_y = (int)((bounds[1] + bounds[3] * 0.5f) * grid.app_scale);
    view->screen = "level-reward";

    const auto &state = startup.gameplay_controller;
    if (state.board != board || state.reward != reward || !state.input_active || state.pointer_active) return;
    play.show_cursor = true;
    const float w = play.lawn.w / play.columns, h = play.lawn.h / play.rows;
    const float column = game_grid_clamp(floorf(state.aim_x), 0, (float)(play.columns - 1));
    const float row = game_grid_clamp(floorf(state.aim_y + 0.5f), 0, (float)(play.rows - 1));
    play.cell = {play.lawn.x + column * w, play.lawn.y + row * h, w, h};
    play.aim_x = play.lawn.x + state.aim_x * w;
    play.aim_y = play.lawn.y + state.aim_y * h;
}

#endif
