/* Controller hover on the board's native pickups. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_GAMEPLAY_COLLECT_H
#define PVZ2_GUEST_GAMEPLAY_COLLECT_H

enum {
    GAME_COLLECT_ITERATOR = 0x11beef0, GAME_COLLECT_ITERATOR_TYPE = 0x48,
    GAME_COLLECT_HAS_NEXT = 0x14ea3cc, GAME_COLLECT_REFERENCE = 0x14ea38c,
    GAME_COLLECT_NEXT = 0x14ea3b0, GAME_COLLECT_DESTROY = 0x14ea1fc,
    GAME_COLLECT_SUN_TYPE = 0x2395208, GAME_COLLECT_COIN_TYPE = 0x23bb9b8,
    GAME_COLLECT_FOOD_TYPE = 0x24250b8,
    GAME_COLLECT_FLAGS = 0x88, GAME_COLLECT_UNAVAILABLE = 0xd0, GAME_COLLECT_LEVEL_REWARD = 0x100,
    GAME_COLLECT_STATE = 0x90, GAME_COLLECT_IN_FLIGHT = 1,
    GAME_COLLECT_BOUNDS = 0xa0, GAME_COLLECT_POINTER = 0x64f804, GAME_COLLECT_HIT = 0x64f86c,
};

template <typename Matches>
static bool gameplay_find_pickup(void *cpu, Matches matches, uint64_t *found, bool unique = false)
{
    *found = 0;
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
    for (unsigned i = 0; i < 256 && menu_query(cpu, GAME_COLLECT_HAS_NEXT, iter_args, 1); ++i) {
        const uint64_t ref = menu_query(cpu, GAME_COLLECT_REFERENCE, iter_args, 1);
        const uint64_t object = ref ? menu_reflected_object(cpu, ref) : 0;
        if (object &&
            !(menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_UNAVAILABLE) &&
            menu_read_int(cpu, object + GAME_COLLECT_STATE) != GAME_COLLECT_IN_FLIGHT && matches(object)) {
            if (*found) {
                *found = 0;
                break;
            }
            *found = object;
            if (!unique) break;
        }
        fault = startup_guest_callback(cpu, step, iter_args, 1) != 0;
        if (fault) break;
    }
    return !startup_guest_callback(cpu, destroy, iter_args, 1) && !fault;
}

static bool gameplay_hover_collect(void *cpu, float aim_x, float aim_y)
{
    const uint64_t move = map_call_entry(GAME_COLLECT_POINTER);
    if (!move) return true;
    const gameplay_grid &grid = gameplay_native.grid;
    const int x = (int)((PLAY_GRID_LEFT + aim_x * PLAY_GRID_CELL_W) * grid.app_scale);
    const int y = (int)((PLAY_GRID_TOP + aim_y * PLAY_GRID_CELL_H) * grid.app_scale);
    const gameplay_pointer pointer = {gameplay_drag_token, 0, x, y, x, y, {}, GAME_TOUCH_MOVE};
    const uint64_t event = startup_guest_ptr(cpu, &pointer);
    uint64_t hovered;
    if (!gameplay_find_pickup(cpu, [&](uint64_t object) {
            if (!menu_has_type(cpu, object, GAME_COLLECT_SUN_TYPE) &&
                !menu_has_type(cpu, object, GAME_COLLECT_COIN_TYPE) &&
                !menu_has_type(cpu, object, GAME_COLLECT_FOOD_TYPE)) return false;
            const unsigned long long hit_args[] = {object, event};
            return (menu_query(cpu, GAME_COLLECT_HIT, hit_args, 2) & 1) != 0;
        }, &hovered)) return false;
    return !hovered || gameplay_pointer_event(cpu, move, hovered, GAME_TOUCH_MOVE, x, y);
}

static void gameplay_capture_level_reward(void *cpu, game_menu_view *view, uint64_t app, uint64_t board,
                                          const int32_t *source, const int32_t *dest)
{
    if (menu_read_int(cpu, board + PLAY_BOARD_PHASE) != PLAY_LEVEL_WON) return;
    gameplay_grid grid;
    if (!gameplay_read_grid(cpu, board, app, &grid)) return;

    uint64_t reward;
    if (!gameplay_find_pickup(cpu, [&](uint64_t object) {
            return (menu_read_int(cpu, object + GAME_COLLECT_FLAGS) & GAME_COLLECT_LEVEL_REWARD) != 0;
        }, &reward, true) || !reward) return;
    const uint64_t vtable = menu_read_pointer(cpu, reward);
    const uint64_t bounds_entry = menu_read_pointer(cpu, vtable ? vtable + GAME_COLLECT_BOUNDS : 0);
    if (!startup_has_code(bounds_entry)) return;
    int32_t bounds[4] = {};
    const unsigned long long args[] = {reward};
    if (startup_guest_callback_args(cpu, bounds_entry, args, 1, nullptr, startup_guest_ptr(cpu, bounds), nullptr) ||
        bounds[2] <= 0 || bounds[3] <= 0) return;

    const game_menu_rect rect = {(float)bounds[0], (float)bounds[1], (float)bounds[2], (float)bounds[3]};
    game_menu_target target = {};
    target.widget = reward;
    target.button = GAME_MENU_A;
    target.bounds = menu_surface_bounds(gameplay_board_bounds(grid, rect), source, dest);
    target.enabled = target.compact_prompt = 1;
    menu_register_control(view, target, view->surface);
    if (view->target_count) {
        view->screen = "level-reward";
        view->owner = view->input_owner = board;
    }
}

#endif
