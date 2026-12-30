/* Board and seed-bank input for the pinned guest. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_BOARD_H
#define PVZ2_GUEST_GAMEPLAY_BOARD_H

#include <string_view>

enum {
    PLAY_BOARD_DIMENSIONS = 0xd8, PLAY_BOARD_PHASE = 0xe0, PLAY_BOARD_LEVEL = 0xe8,
    PLAY_BOARD_FOOD_COUNT = 0x140, PLAY_PLANT_AT_CELL = 0x9b9c18, PLAY_APPLY_FOOD_AT_POSITION = 0xc34e8c,
    PLAY_PLANT_MANAGER = 0x256ad20,
    PLAY_PLANT_GROUP_MEMBERS = 0x88, PLAY_PLANT_FRAMEWORK = 0x80,
    PLAY_PLANT_TYPE_HANDLE = 0x110, PLAY_PLANT_TYPE_NAME = 0x08,
    PLAY_BOARD_ACTIVE_CURSORS = 0x3f0, PLAY_BOARD_PENDING_CURSOR = 0x408,
    PLAY_BOARD_CAMERA = 0x460, PLAY_BOARD_PAUSE_REGISTRY = 0x6c8,
    PLAY_BOARD_MODULE_MANAGER = 0x3e0, PLAY_FIND_LEVEL_MODULE = 0xa84a1c,
    PLAY_CAMEL_MODULE_CLASS = 0x256f3f8, PLAY_CAMEL_MODULE_TYPE = 0x2394a58,
    PLAY_CANNON_MODULE_CLASS = 0x2573110, PLAY_CANNON_MODULE_TYPE = 0x23ac8a0,
    PLAY_CAMPAIGN_INTRO = 4, PLAY_PLAYING_LEVEL = 5, PLAY_LEVEL_WON = 7,
    PLAY_BOARD_ANY_PAUSED = 0x7dec64,
    PLAY_APP_SCALE = 0x980,
    PLAY_GET_BANK = 0xaa1be8, PLAY_BANK_CHILDREN = 0x78, PLAY_BANK_SIZE = 0x1f8,
    PLAY_CONVEYOR_BANK = 0x23b4600,
    PLAY_PACKET_SEED = 0x24b2940, PLAY_PACKET_TOOL = 0x23af1f0, PLAY_PACKET_BOOST = 0x24bbfd0,
    PLAY_PACKET_FLAGS = 0x1c0, PLAY_PACKET_LOCKED = 0x1d1, PLAY_PACKET_EVENT = 0x90,
    PLAY_PACKET_AVAILABLE = 0x170, PLAY_UI_SHOWN = 0x90,
    PLAY_PACKET_DRAW_STATE = 0xe0, PLAY_PACKET_FOCUSED = 0x80, PLAY_PACKET_NATIVE_FOCUS = 4,
    PLAY_PACKET_SKIN_KEY = 0x1a8, PLAY_PACKET_SKIN_CACHE = 0x256dd20, PLAY_PACKET_FIND_SKIN = 0x137e3c4,
    PLAY_PACKET_SKIN_FOCUS_SIZE = 0xe8, PLAY_PACKET_SKIN_FOCUS_POSITION = 0xf0,
    PLAY_CURSOR_EVENT = 0x760a98, PLAY_CURSOR_CANCEL = 0x760f6c, PLAY_BOARD_CLEANUP = 0xab6bb0,
    PLAY_CURSOR_PLANT = 0x2491a60, PLAY_CURSOR_POSITION = 0x08, PLAY_CURSOR_PICKUP = 0x10,
    PLAY_CURSOR_SHOVEL = 0x24d8b60,
    PLAY_CURSOR_FINISHED = 0x20, PLAY_CURSOR_TOKEN = 0x30, PLAY_CURSOR_PLANT_IMAGE = 0x40,
    PLAY_CURSOR_PLACEMENT_ALLOWED = 0x10c6600,
    PLAY_PLANT_IMAGE_PARENT = 0x68, PLAY_PLANT_ROW_OFFSET = 0xd4,
    PLAY_BOARD_DRAW_AIM_CROSS = 0xaba7f4,
    PLAY_PLANT_EFFECTS = 0x9bb5d8, PLAY_SOUND_EVENT = 0xa38d18, PLAY_SOUND_MANAGER = 0x256a180,
    PLAY_WWISE_POST_SOUND = 0x167855c, PLAY_PLANT_SOUND_RETURN = 0x9bb6a0,
    PLAY_PLANT_SOUND_NAME = 0x1bc14fa,
    PLAY_SHOVEL_PLANT_AT_POSITION = 0x1460808,
    PLAY_GRID_LEFT = 200, PLAY_GRID_TOP = 160, PLAY_GRID_CELL_W = 64, PLAY_GRID_CELL_H = 76,
    PLAY_PLANT_FIRST_ROW_Y = 212,
};

typedef struct {
    float app_scale, camera_scale, pivot_x, pivot_y, board_x, board_y;
    unsigned columns, rows;
} gameplay_grid;

typedef struct {
    uint64_t packet;
    game_menu_rect bounds, surface;
    bool ready;
} gameplay_seed_slot;

static struct {
    uint64_t board, cursor, packet, bank, camel_module, cannon_module;
    gameplay_grid grid;
    uint64_t seeds[GAME_PLAY_SEEDS];
    uint64_t slot_handles[GAME_PLAY_SEEDS], slot_packets[GAME_PLAY_SEEDS];
    game_menu_rect bounds[GAME_PLAY_SEEDS];
    int32_t preview_position[2], preview_draw_position[2], pickup_bounds[4];
    bool preview, camel_mouse_hint_shown;
    unsigned seed_count, seed_ready;
} gameplay_native;

static uint64_t gameplay_lawn_app(void *cpu)
{
    return menu_read_pointer(cpu, menu_read_pointer(cpu, kGuestModules[2].base + MENU_APP_SLOT));
}

static bool gameplay_read_grid(void *cpu, uint64_t board, uint64_t app, gameplay_grid *grid)
{
    if (!app || !board) return false;
    const int columns = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS);
    const int rows = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS + 4);
    if (columns <= 0 || columns > 32 || rows <= 0 || rows > GAME_PLAY_LANES) return false;
    const float app_scale = menu_read_float(cpu, app + PLAY_APP_SCALE);
    const float camera_scale = menu_read_float(cpu, board + PLAY_BOARD_CAMERA);
    const float pivot_x = menu_read_float(cpu, board + PLAY_BOARD_CAMERA + 4);
    const float pivot_y = menu_read_float(cpu, board + PLAY_BOARD_CAMERA + 8);
    if (!(app_scale > 0.04f && app_scale < 16.0f) || !(camera_scale > 0.04f && camera_scale < 16.0f) ||
        !(pivot_x > -100000.0f && pivot_x < 100000.0f) || !(pivot_y > -100000.0f && pivot_y < 100000.0f))
        return false;
    *grid = {app_scale, camera_scale, pivot_x, pivot_y,
             (float)menu_read_int(cpu, board + MENU_WIDGET_BOUNDS),
             (float)menu_read_int(cpu, board + MENU_WIDGET_BOUNDS + 4),
             (unsigned)columns, (unsigned)rows};
    return true;
}

static game_menu_rect gameplay_board_bounds(const gameplay_grid &grid, const game_menu_rect &bounds)
{
    /* Invert the board camera and app input scales to publish bounds in widget space. */
    const float scale = grid.app_scale * grid.camera_scale;
    return {grid.pivot_x + grid.camera_scale * (grid.board_x - grid.pivot_x) + bounds.x * scale,
            grid.pivot_y + grid.camera_scale * (grid.board_y - grid.pivot_y) + bounds.y * scale,
            bounds.w * scale, bounds.h * scale};
}

static void gameplay_capture_lawn(game_gameplay_view &view, const gameplay_grid &grid,
                                  const int32_t *source, const int32_t *dest)
{
    view.columns = grid.columns;
    view.rows = grid.rows;
    const game_menu_rect lawn = {PLAY_GRID_LEFT, PLAY_GRID_TOP, (float)(PLAY_GRID_CELL_W * grid.columns),
                                 (float)(PLAY_GRID_CELL_H * grid.rows)};
    view.lawn = menu_surface_bounds(gameplay_board_bounds(grid, lawn), source, dest);
}

static bool gameplay_packet_visible(void *cpu, uint64_t packet)
{
    if (!packet) return false;
    const uint64_t type = menu_read_pointer(cpu, packet) - kGuestModules[2].base;
    return (type == PLAY_PACKET_SEED || type == PLAY_PACKET_TOOL || type == PLAY_PACKET_BOOST) &&
        (*(const uint8_t *)startup_host_ptr(cpu, packet + PLAY_UI_SHOWN) & 1) != 0;
}

static bool gameplay_packet_ready(void *cpu, uint64_t packet)
{
    const unsigned selectable = *(const uint8_t *)startup_host_ptr(cpu, packet + PLAY_PACKET_FLAGS) & 0x29;
    if (!selectable || menu_flag(cpu, packet, PLAY_PACKET_LOCKED)) return false;
    const uint64_t vtable = menu_read_pointer(cpu, packet);
    const uint64_t entry = menu_read_pointer(cpu, vtable + PLAY_PACKET_AVAILABLE);
    const unsigned long long args[] = {packet};
    unsigned long long result = 0;
    return startup_has_code(entry) && !startup_guest_callback_result(cpu, entry, args, 1, &result) && (result & 1);
}

static bool gameplay_packet_has_focus(void *cpu, uint64_t packet)
{
    // The native packet renderer draws its own corners for either selection state.
    return (menu_read_int(cpu, packet + PLAY_PACKET_FLAGS) & PLAY_PACKET_FOCUSED) ||
           menu_read_int(cpu, packet + PLAY_PACKET_DRAW_STATE) == PLAY_PACKET_NATIVE_FOCUS;
}

static bool gameplay_packet_focus_bounds(void *cpu, uint64_t packet, game_menu_rect &bounds)
{
    if (!menu_has_type(cpu, packet, PLAY_PACKET_SEED)) return false;

    const auto base = kGuestModules[2].base;
    const auto scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
    const float scale = scale_source ? menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE) : 0;
    if (!(scale > 0 && scale <= 16)) return false;

    // Match the seed packet renderer's local translation and its skin's focus frame.
    bounds.x += (int)(-7 * scale);
    bounds.y += (int)(-4 * scale);
    const auto cache = menu_read_pointer(cpu, base + PLAY_PACKET_SKIN_CACHE);
    const unsigned long long args[] = {cache, packet + PLAY_PACKET_SKIN_KEY};
    const auto skin = cache ? menu_read_pointer(cpu, menu_query(cpu, PLAY_PACKET_FIND_SKIN, args, 2)) : 0;
    if (skin) {
        const int width = menu_read_int(cpu, skin + PLAY_PACKET_SKIN_FOCUS_SIZE);
        const int height = menu_read_int(cpu, skin + PLAY_PACKET_SKIN_FOCUS_SIZE + 4);
        if (width > 0 && height > 0) {
            bounds.x += menu_read_int(cpu, skin + PLAY_PACKET_SKIN_FOCUS_POSITION);
            bounds.y += menu_read_int(cpu, skin + PLAY_PACKET_SKIN_FOCUS_POSITION + 4);
            bounds.w = (float)width;
            bounds.h = (float)height;
        }
    }
    return true;
}

static void gameplay_align_seed_focus(void *cpu, game_menu_rect &focus, unsigned seed,
                                      const int32_t *source, const int32_t *dest)
{
    if (focus.w <= 0) return;
    auto bounds = gameplay_native.bounds[seed];
    if (gameplay_packet_focus_bounds(cpu, gameplay_native.seeds[seed], bounds))
        focus = menu_surface_bounds(bounds, source, dest);
}

static void gameplay_skip_aim_cross(void *cpu, unsigned long long)
{
    cpu_u64(cpu, SNX_CPU_PC, cpu_x(cpu)[30]);
}

static void gameplay_planting_effects(void *cpu, unsigned long long pc)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t manager = menu_read_pointer(cpu, base + PLAY_SOUND_MANAGER);
    startup.gameplay_sounded_plant = 0;
    if (manager) {
        // The plant emitter can still be initializing. Post the cue on the global emitter.
        const unsigned long long args[] = {manager, base + PLAY_PLANT_SOUND_NAME, 0};
        unsigned long long playing = 0;
        if (!startup_guest_callback_result(cpu, base + PLAY_SOUND_EVENT, args, 3, &playing) && playing)
            startup.gameplay_sounded_plant = cpu_x(cpu)[3];
    }
    ((void (*)(void *, unsigned long long))startup.gameplay_native_plant_effects)(cpu, pc);
}

static void gameplay_placement_post_sound(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    // The placement routine also posts a positional copy during the native visual effects.
    if (x[2] && x[2] == startup.gameplay_sounded_plant &&
        x[30] == kGuestModules[2].base + PLAY_PLANT_SOUND_RETURN) {
        startup.gameplay_sounded_plant = 0;
        x[0] = 0;
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.gameplay_native_post_sound)(cpu, pc);
}

static void gameplay_update_plant_shadow(void *cpu, uint64_t board);

static std::string_view gameplay_board_level(void *cpu, uint64_t board)
{
    const auto *level = (const uint8_t *)startup_host_ptr(cpu, board + PLAY_BOARD_LEVEL);
    if (level[0] & 1) return {};
    return {reinterpret_cast<const char *>(level + 1), size_t(level[0] >> 1)};
}

static bool gameplay_hud_visible(void *cpu, uint64_t widget);

static uint64_t gameplay_level_module(void *cpu, uint64_t board, unsigned class_slot, unsigned vtable)
{
    const auto manager = menu_read_pointer(cpu, board + PLAY_BOARD_MODULE_MANAGER);
    const auto type = menu_read_pointer(cpu, kGuestModules[2].base + class_slot);
    const unsigned long long args[] = {manager, type};
    const auto module = manager && type ? menu_query(cpu, PLAY_FIND_LEVEL_MODULE, args, 2) : 0;
    return menu_has_type(cpu, module, vtable) ? module : 0;
}

static bool gameplay_board_paused(void *cpu, uint64_t board)
{
    const uint64_t pause = menu_read_pointer(cpu, board + PLAY_BOARD_PAUSE_REGISTRY);
    const unsigned long long args[] = {pause};
    return pause && menu_query(cpu, PLAY_BOARD_ANY_PAUSED, args, 1);
}

static bool gameplay_capture_board(void *cpu, game_menu_view *view, uint64_t board,
                                   const int32_t *source, const int32_t *dest)
{
    if (!board) return false;
    const uint64_t app = gameplay_lawn_app(cpu);
    if (board != gameplay_native.board) {
        gameplay_native = {};
        gameplay_native.board = board;
    }
    const int phase = menu_read_int(cpu, board + PLAY_BOARD_PHASE);
    if (phase != PLAY_CAMPAIGN_INTRO && phase != PLAY_PLAYING_LEVEL) return false;
    gameplay_native.camel_module = gameplay_level_module(cpu, board, PLAY_CAMEL_MODULE_CLASS, PLAY_CAMEL_MODULE_TYPE);
    const bool camel_matching = gameplay_native.camel_module != 0;
    if (phase == PLAY_CAMPAIGN_INTRO && !camel_matching) {
        const auto level = gameplay_board_level(cpu, board);
        const char *ready_widget;
        if (level == "egypt2" || level == "egypt3") ready_widget = "UIPlantfood";
        else if (level == "egypt4" || level == "egypt5") ready_widget = "UIPowerupHolder";
        // The shovel lesson hides the sun counter until its pre-planted lawn is cleared.
        else if (level == "tutorial3") ready_widget = "UIShovel";
        else if (level.size() > 8 && level.substr(0, 8) == "tutorial") ready_widget = "UISunBank";
        else if (level == "pirate3" || level == "pirate11" || level == "pirate20" ||
                 level == "cowboy1" || level == "future17" || level == "beach23" ||
                 level == "fairytale2" || level == "fairytale8" || level == "roman1")
            ready_widget = "UIPauseButton";
        else return false;
        // The Plant Food lesson hides the sun counter while its own HUD is interactive.
        const uint64_t widget = map_hud_widget(cpu, ready_widget);
        if (!widget || !(menu_read_int(cpu, widget + PLAY_UI_SHOWN) & 1)) return false;
    }
    if (gameplay_board_paused(cpu, board)) return false;

    gameplay_grid *grid = &gameplay_native.grid;
    if (!gameplay_read_grid(cpu, board, app, grid)) return false;
    game_gameplay_view *play = &view->gameplay;
    play->board = board;
    play->camel_matching = camel_matching;
    gameplay_capture_lawn(*play, *grid, source, dest);
    if (camel_matching) return true;
    const unsigned long long args[] = {board};
    const uint64_t bank = menu_query(cpu, PLAY_GET_BANK, args, 1);
    play->conveyor = menu_has_type(cpu, bank, PLAY_CONVEYOR_BANK);
    if (bank != gameplay_native.bank) {
        gameplay_native.bank = bank;
        memset(gameplay_native.slot_handles, 0, sizeof gameplay_native.slot_handles);
        memset(gameplay_native.slot_packets, 0, sizeof gameplay_native.slot_packets);
    }
    // Hidden banks retain visible packet flags while the shovel intro is running.
    const bool bank_visible = bank && gameplay_hud_visible(cpu, bank);
    unsigned count = bank_visible ? *(const uint8_t *)startup_host_ptr(cpu, bank + PLAY_BANK_SIZE) : 0;
    uint64_t children = 0;
    const unsigned size = bank ? map_vector_size(cpu, bank + PLAY_BANK_CHILDREN, 8, 64, &children) : 0;
    if (count > size) count = size;
    if (count > GAME_PLAY_SEEDS) count = GAME_PLAY_SEEDS;
    gameplay_seed_slot slots[GAME_PLAY_SEEDS];
    for (unsigned index = 0; index < count; ++index) {
        const uint64_t location = children + index * 8;
        const uint64_t handle = menu_read_pointer(cpu, location);
        auto &cached = gameplay_native.slot_packets[index];
        if (handle != gameplay_native.slot_handles[index] || !cached) {
            gameplay_native.slot_handles[index] = handle;
            cached = handle ? menu_reflected_object(cpu, location) : 0;
        }
        const uint64_t packet = cached;
        game_menu_rect bounds;
        if (!gameplay_packet_visible(cpu, packet) || !map_hud_bounds(cpu, packet, &bounds)) continue;
        const game_menu_rect surface = menu_surface_bounds(bounds, source, dest);
        const game_menu_rect visible = game_menu_clip(surface, view->surface);
        if (visible.w <= 0 || visible.h <= 0) continue;
        unsigned slot = play->seed_count++;
        if (play->conveyor) {
            // The belt moves the packets independently of the bank's child order.
            const float center = surface.y + 0.5f * surface.h;
            while (slot && slots[slot - 1].surface.y + 0.5f * slots[slot - 1].surface.h > center) {
                slots[slot] = slots[slot - 1];
                --slot;
            }
        }
        slots[slot] = {packet, bounds, surface, gameplay_packet_ready(cpu, packet)};
    }
    for (unsigned i = 0; i < play->seed_count; ++i) {
        const auto &slot = slots[i];
        play->seeds[i] = slot.surface;
        play->seed_ids[i] = gameplay_native.seeds[i] = slot.packet;
        gameplay_native.bounds[i] = slot.bounds;
        if (slot.ready) play->seed_ready |= 1u << i;
        if (gameplay_packet_has_focus(cpu, slot.packet)) play->seed_native_focus |= 1u << i;
    }
    if (!play->seed_count && !gameplay_native.cannon_module)
        gameplay_native.cannon_module = gameplay_level_module(cpu, board, PLAY_CANNON_MODULE_CLASS,
                                                             PLAY_CANNON_MODULE_TYPE);
    play->cannon_minigame = !play->seed_count && gameplay_native.cannon_module;
    gameplay_native.seed_count = play->seed_count;
    gameplay_native.seed_ready = play->seed_ready;
    gameplay_update_plant_shadow(cpu, board);
    return true;
}

/* Keep the controller drag distinct from the Android pointer's token. The guest
 * keeps this token in the cursor and routes its drag and release by identity. */
static constexpr uint64_t gameplay_drag_token = 0x50565a3200000001ull;

typedef struct {
    uint64_t token, time;
    int32_t x, y, previous_x, previous_y;
    uint64_t extra[2];
    uint32_t action;
} gameplay_pointer;
static_assert(offsetof(gameplay_pointer, action) == 0x30, "Guest pointer event layout");

static bool gameplay_pointer_event(void *cpu, uint64_t entry, uint64_t object, unsigned action, int x, int y,
                                   uint64_t token = gameplay_drag_token)
{
    const gameplay_pointer pointer = {token, 0, x, y, x, y, {}, action};
    const unsigned long long args[] = {object, startup_guest_ptr(cpu, &pointer)};
    return !startup_guest_callback_parallel(cpu, entry, args, 2);
}

static uint64_t gameplay_find_controller_cursor(void *cpu, uint64_t board, bool finished,
                                                uint64_t token = gameplay_drag_token)
{
    uint64_t first = 0;
    const unsigned count = map_vector_size(cpu, board + PLAY_BOARD_ACTIVE_CURSORS, 8, 64, &first);
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t cursor = menu_read_pointer(cpu, first + i * 8);
        if (cursor && menu_read_pointer(cpu, cursor + PLAY_CURSOR_TOKEN) == token &&
            (menu_flag(cpu, cursor, PLAY_CURSOR_FINISHED) != 0) == finished) return cursor;
    }
    return 0;
}

static uint64_t gameplay_active_controller_cursor(void *cpu, uint64_t board, uint64_t token = gameplay_drag_token)
{
    return gameplay_find_controller_cursor(cpu, board, false, token);
}

static bool gameplay_seed_placement_allowed(void *cpu, uint64_t cursor)
{
    const unsigned long long args[] = {cursor};
    return (menu_query(cpu, PLAY_CURSOR_PLACEMENT_ALLOWED, args, 1) & 1) != 0;
}

static void gameplay_update_plant_shadow(void *cpu, uint64_t board)
{
    if (!gameplay_native.preview) return;
    const uint64_t cursor = gameplay_active_controller_cursor(cpu, board);
    if (!cursor || cursor != gameplay_native.cursor) {
        gameplay_native.preview = false;
        return;
    }
    auto *position = static_cast<int32_t *>(startup_host_ptr(cpu, cursor + PLAY_CURSOR_POSITION));
    memcpy(position, gameplay_native.preview_position, sizeof gameplay_native.preview_position);
    if (gameplay_seed_placement_allowed(cpu, cursor)) {
        memcpy(position, gameplay_native.preview_draw_position, sizeof gameplay_native.preview_draw_position);
        /* Cursor::Draw derives alpha from the distance to the pickup center.
         * A 56-pixel offset gives the controller preview about half opacity. */
        const int32_t draw_anchor[] = {position[0] + 56, position[1], 0, 0};
        memcpy(startup_host_ptr(cpu, cursor + PLAY_CURSOR_PICKUP), draw_anchor, sizeof draw_anchor);
    } else {
        const int32_t offscreen[] = {-4096, -4096};
        memcpy(position, offscreen, sizeof offscreen);
    }
}

static void gameplay_restore_preview(void *cpu, uint64_t cursor)
{
    /* Give input handlers the real hit rectangle and last logical position. */
    if (cursor && cursor == gameplay_native.cursor && gameplay_native.preview) {
        memcpy(startup_host_ptr(cpu, cursor + PLAY_CURSOR_PICKUP),
               gameplay_native.pickup_bounds, sizeof gameplay_native.pickup_bounds);
        memcpy(startup_host_ptr(cpu, cursor + PLAY_CURSOR_POSITION),
               gameplay_native.preview_position, sizeof gameplay_native.preview_position);
    }
    gameplay_native.preview = false;
}

static bool gameplay_cancel_native_cursor(void *cpu, uint64_t cursor)
{
    if (!cursor) return true;
    const uint64_t entry = map_call_entry(PLAY_CURSOR_CANCEL);
    const unsigned long long args[] = {cursor};
    return entry && !startup_guest_callback_parallel(cpu, entry, args, 1);
}

static bool gameplay_cancel_controller_cursor(void *cpu, uint64_t board)
{
    const uint64_t cursor = gameplay_active_controller_cursor(cpu, board);
    gameplay_restore_preview(cpu, cursor);
    gameplay_native.cursor = gameplay_native.packet = 0;
    return gameplay_cancel_native_cursor(cpu, cursor);
}

struct gameplay_cell_position {
    uint64_t reserved;
    int32_t x, y;
};
static_assert(offsetof(gameplay_cell_position, x) == PLAY_CURSOR_POSITION);

static gameplay_cell_position gameplay_center_of_cell(unsigned column, unsigned row)
{
    return {0, PLAY_GRID_LEFT + (int)column * PLAY_GRID_CELL_W + PLAY_GRID_CELL_W / 2,
               PLAY_GRID_TOP + (int)row * PLAY_GRID_CELL_H + PLAY_GRID_CELL_H / 2};
}

static uint64_t gameplay_plant_at_cell(void *cpu, unsigned column, unsigned row)
{
    // Use the same plant lookup as the native shovel, with a pointer to a grid coordinate.
    const int32_t cell[] = {(int32_t)column, (int32_t)row};
    const unsigned long long args[] = {menu_read_pointer(cpu, kGuestModules[2].base + PLAY_PLANT_MANAGER),
                                       startup_guest_ptr(cpu, cell)};
    return menu_query(cpu, PLAY_PLANT_AT_CELL, args, 2);
}

static bool gameplay_manual_plant_at_cell(void *cpu, int column, int row)
{
    const auto group = gameplay_plant_at_cell(cpu, column, row);
    if (!group) return false;
    uint64_t members;
    const unsigned count = map_vector_size(cpu, group + PLAY_PLANT_GROUP_MEMBERS, sizeof(uint64_t), 32, &members);
    const auto base = kGuestModules[2].base;
    for (unsigned i = 0; i < count; ++i) {
        const auto plant = menu_reflected_object(cpu, members + i * sizeof(uint64_t));
        if (!plant) continue;
        const auto framework = menu_read_pointer(cpu, plant + PLAY_PLANT_FRAMEWORK);
        switch (menu_read_pointer(cpu, framework) - base) {
        case 0x2437fb0: // PlantBanana
        case 0x243ae48: // PlantMagnifyingGrass
        case 0x243fd70: // PlantMissileToe
        case 0x245ce88: // PlantCoconutCannon
        case 0x24668a8: // PlantStrawburst
        case 0x2468708: // PlantJackOLantern
        case 0x246a268: // PlantEscapeRoot
        case 0x246fa58: // PlantHollyKnight
        case 0x2481fa8: // PlantBoomFlower
            return true;
        }
        // Check plant types as well as frameworks, which custom variants can replace or share.
        const auto type = menu_reflected_object(cpu, plant + PLAY_PLANT_TYPE_HANDLE);
        if (!type) continue;
        const auto name = type + PLAY_PLANT_TYPE_NAME;
        const auto tag = *static_cast<const uint8_t *>(startup_host_ptr(cpu, name));
        const bool heap = tag & 1;
        const auto length = heap ? menu_read_pointer(cpu, name + 8) : tag >> 1;
        const auto chars = heap ? menu_read_pointer(cpu, name + 16) : name + 1;
        if (!chars || length > 32 || (!heap && length > 22)) continue;
        const std::string_view alias(static_cast<const char *>(startup_host_ptr(cpu, chars)), (size_t)length);
        if (alias == "coconutcannon" || alias == "carnie_minigame_coconutcannon" ||
            alias == "gatling" || alias == "greatzucchini") return true;
    }
    return false;
}

static bool gameplay_can_feed_cell(void *cpu, uint64_t board, int column, int row)
{
    if (gameplay_native.board != board || column < 0 || row < 0 ||
        (unsigned)column >= gameplay_native.grid.columns || (unsigned)row >= gameplay_native.grid.rows ||
        !*(const uint8_t *)startup_host_ptr(cpu, board + PLAY_BOARD_FOOD_COUNT)) return false;
    return map_call_entry(PLAY_APPLY_FOOD_AT_POSITION) && gameplay_plant_at_cell(cpu, (unsigned)column, (unsigned)row);
}

static bool gameplay_feed_cell(void *cpu, unsigned column, unsigned row)
{
    // The native release handler validates the plant and spends the food using only the position.
    const uint64_t apply = map_call_entry(PLAY_APPLY_FOOD_AT_POSITION);
    const auto position = gameplay_center_of_cell(column, row);
    const unsigned long long args[] = {startup_guest_ptr(cpu, &position)};
    return !startup_guest_callback_parallel(cpu, apply, args, 1);
}

static bool gameplay_shovel_cell(void *cpu, uint64_t board, unsigned column, unsigned row,
                                 uint64_t token = gameplay_drag_token)
{
    const uint64_t app = gameplay_lawn_app(cpu);
    if (gameplay_native.board != board || !app || menu_read_pointer(cpu, app + MENU_APP_BOARD) != board ||
        column >= gameplay_native.grid.columns || row >= gameplay_native.grid.rows) return true;
    if (menu_read_int(cpu, board + PLAY_BOARD_PHASE) == PLAY_CAMPAIGN_INTRO &&
        gameplay_board_level(cpu, board) == "tutorial3") {
        // The lesson also waits for the shovel button's native selection event.
        // Perform its drag with the controller token, then release on the selected plant.
        const auto shovel = map_hud_widget(cpu, "UIShovel");
        game_menu_rect bounds;
        if (!shovel || !map_hud_bounds(cpu, shovel, &bounds, 0x5c1788)) return true;
        const auto press = menu_read_pointer(cpu, menu_read_pointer(cpu, shovel) + PLAY_PACKET_EVENT);
        const auto &grid = gameplay_native.grid;
        if (token != gameplay_drag_token && menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR))
            return true;
        if (!startup_has_code(press) || !gameplay_pointer_event(cpu, press, shovel, GAME_TOUCH_DOWN,
            (int)(bounds.x + bounds.w * 0.5f - grid.board_x),
            (int)(bounds.y + bounds.h * 0.5f - grid.board_y), token)) return false;
        auto cursor = gameplay_active_controller_cursor(cpu, board, token);
        const bool dragging = cursor != 0;
        if (!cursor) cursor = menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR);
        if (!menu_has_type(cpu, cursor, PLAY_CURSOR_SHOVEL)) return true;
        const auto position = gameplay_center_of_cell(column, row);
        const int x = (int)(position.x * grid.app_scale), y = (int)(position.y * grid.app_scale);
        const auto event = map_call_entry(PLAY_CURSOR_EVENT);
        return event && gameplay_pointer_event(cpu, event, cursor, dragging ? GAME_TOUCH_MOVE : GAME_TOUCH_DOWN, x, y, token) &&
               gameplay_pointer_event(cpu, event, cursor, GAME_TOUCH_UP, x, y, token);
    }
    const uint64_t plant = map_call_entry(PLAY_SHOVEL_PLANT_AT_POSITION);
    if (!plant) return true;

    // The native shovel reads the board position from the cursor's position fields.
    const auto position = gameplay_center_of_cell(column, row);
    const unsigned long long args[] = {startup_guest_ptr(cpu, &position)};
    return !startup_guest_callback_parallel(cpu, plant, args, 1);
}

static int gameplay_plant_y(void *cpu, uint64_t cursor, int row)
{
    int y = PLAY_GRID_TOP + row * PLAY_GRID_CELL_H + PLAY_GRID_CELL_H / 2;
    if (menu_has_type(cpu, cursor, PLAY_CURSOR_PLANT)) {
        const uint64_t image = menu_reflected_object(cpu, cursor + PLAY_CURSOR_PLANT_IMAGE);
        const uint64_t parent = image ? menu_reflected_object(cpu, image + PLAY_PLANT_IMAGE_PARENT) : 0;
        const float offset = parent ? menu_read_float(cpu, parent + PLAY_PLANT_ROW_OFFSET) : 0.0f;
        if (offset > -1000.0f && offset < 1000.0f) y -= (int)offset;
    }
    return y;
}

static bool gameplay_press_packet(void *cpu, unsigned seed, uint64_t token)
{
    const auto packet = gameplay_native.seeds[seed];
    const auto press = menu_read_pointer(cpu, menu_read_pointer(cpu, packet) + PLAY_PACKET_EVENT);
    const auto &grid = gameplay_native.grid;
    const auto &bounds = gameplay_native.bounds[seed];
    const int x = (int)(bounds.x + bounds.w * 0.5f - grid.board_x);
    const int y = (int)(bounds.y + bounds.h * 0.5f - grid.board_y);
    return !startup_has_code(press) || gameplay_pointer_event(cpu, press, packet, GAME_TOUCH_DOWN, x, y, token);
}

enum class gameplay_seed_commit_result { skipped, released, fault };

// Native creation rejects a second cursor of the same class before it examines
// pointer identity. Keep co-op targeting in the host and borrow a native cursor
// only for one complete commit on the guest thread. Never take an existing
// native drag or a pending tool from the board.
static inline gameplay_seed_commit_result gameplay_commit_seed(
    void *cpu, uint64_t board, uint64_t token, uint64_t expected_packet, unsigned seed, int column, int row)
{
    using result = gameplay_seed_commit_result;
    const auto &grid = gameplay_native.grid;
    const auto app = gameplay_lawn_app(cpu);
    if (!app || !board || gameplay_native.board != board || menu_read_pointer(cpu, app + MENU_APP_BOARD) != board ||
        !token || !expected_packet || seed >= gameplay_native.seed_count || gameplay_native.seeds[seed] != expected_packet ||
        column < 0 || (unsigned)column >= grid.columns || row < 0 || (unsigned)row >= grid.rows ||
        menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR)) return result::skipped;

    const int phase = menu_read_int(cpu, board + PLAY_BOARD_PHASE);
    if ((phase != PLAY_PLAYING_LEVEL && phase != PLAY_CAMPAIGN_INTRO) || gameplay_board_paused(cpu, board))
        return result::skipped;
    const unsigned long long bank_args[] = {board};
    const auto bank = menu_query(cpu, PLAY_GET_BANK, bank_args, 1);
    if (!bank || bank != gameplay_native.bank) return result::skipped;
    uint64_t children = 0;
    const unsigned slots = map_vector_size(cpu, bank + PLAY_BANK_CHILDREN, 8, 64, &children);
    bool packet_present = false;
    for (unsigned i = 0; i < slots && !packet_present; ++i) {
        const auto slot = children + i * 8;
        packet_present = menu_read_pointer(cpu, slot) && menu_reflected_object(cpu, slot) == expected_packet;
    }
    if (!packet_present) return result::skipped;

    const auto entry = map_call_entry(PLAY_CURSOR_EVENT);
    const bool plant = menu_has_type(cpu, expected_packet, PLAY_PACKET_SEED);
    if (!entry || !map_call_entry(PLAY_CURSOR_CANCEL)) return result::skipped;
    uint64_t first = 0;
    const unsigned count = map_vector_size(cpu, board + PLAY_BOARD_ACTIVE_CURSORS, 8, 64, &first);
    if (!count && first != menu_read_pointer(cpu, board + PLAY_BOARD_ACTIVE_CURSORS + 8)) return result::skipped;
    for (unsigned i = 0; i < count; ++i) {
        const auto cursor = menu_read_pointer(cpu, first + i * 8);
        if (!cursor || !menu_flag(cpu, cursor, PLAY_CURSOR_FINISHED)) return result::skipped;
    }
    if (count) {
        const auto cleanup = map_call_entry(PLAY_BOARD_CLEANUP);
        const unsigned long long args[] = {board};
        if (!cleanup) return result::skipped;
        if (startup_guest_callback_parallel(cpu, cleanup, args, 1)) return result::fault;
    }

    if (!gameplay_packet_visible(cpu, expected_packet) || !gameplay_packet_ready(cpu, expected_packet))
        return result::skipped;
    if (!gameplay_press_packet(cpu, seed, token)) return result::fault;
    const auto cursor = gameplay_active_controller_cursor(cpu, board, token);
    if (!cursor) return menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR) ? result::released : result::skipped;
    const int x = (int)(gameplay_center_of_cell(column, row).x * grid.app_scale);
    const int y = (int)(gameplay_plant_y(cpu, cursor, row) * grid.app_scale);
    if (plant && !gameplay_pointer_event(cpu, entry, cursor, GAME_TOUCH_MOVE, x, y, token)) return result::fault;
    if (gameplay_active_controller_cursor(cpu, board, token) != cursor) return result::skipped;
    const bool placeable = !plant || gameplay_seed_placement_allowed(cpu, cursor);
    if (placeable && !gameplay_pointer_event(cpu, entry, cursor, GAME_TOUCH_UP, x, y, token)) return result::fault;
    if (!gameplay_cancel_native_cursor(cpu, gameplay_active_controller_cursor(cpu, board, token))) return result::fault;
    return placeable ? result::released : result::skipped;
}

static bool gameplay_apply_plant(void *cpu, uint64_t board, unsigned seed, int column, int row, unsigned action,
                                 uint64_t token = gameplay_drag_token)
{
    if (!board || gameplay_native.board != board) return true;
    const uint64_t app = gameplay_lawn_app(cpu);
    if (!app || menu_read_pointer(cpu, app + MENU_APP_BOARD) != board) return true;
    if (action == GAME_PLAY_CANCEL) return gameplay_cancel_controller_cursor(cpu, board);

    const gameplay_grid &grid = gameplay_native.grid;
    if (column < 0 || (unsigned)column >= grid.columns || row < 0 || (unsigned)row >= grid.rows)
        return gameplay_cancel_controller_cursor(cpu, board);
    const uint64_t entry = map_call_entry(PLAY_CURSOR_EVENT);
    if (!entry) return true;
    const int cell_x = PLAY_GRID_LEFT + column * PLAY_GRID_CELL_W + PLAY_GRID_CELL_W / 2;
    const int x = (int)(cell_x * grid.app_scale);
    const uint64_t pending = menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR);
    if (action == GAME_PLAY_USE_TOOL) {
        if (!pending) return true;
        const auto native_token = menu_read_pointer(cpu, pending + PLAY_CURSOR_TOKEN);
        if (native_token) token = native_token;
        const int y = (int)(gameplay_plant_y(cpu, pending, row) * grid.app_scale);
        return gameplay_pointer_event(cpu, entry, pending, GAME_TOUCH_DOWN, x, y, token) &&
               gameplay_pointer_event(cpu, entry, pending, GAME_TOUCH_UP, x, y, token);
    }
    if (seed >= gameplay_native.seed_count || pending) return gameplay_cancel_controller_cursor(cpu, board);
    const uint64_t packet = gameplay_native.seeds[seed];
    const uint64_t type = menu_read_pointer(cpu, packet);
    const bool is_seed = type == kGuestModules[2].base + PLAY_PACKET_SEED;
    if (action == GAME_PLAY_PREVIEW && (!(gameplay_native.seed_ready & (1u << seed)) || !is_seed))
        return gameplay_cancel_controller_cursor(cpu, board);

    uint64_t cursor = gameplay_active_controller_cursor(cpu, board);
    if (!cursor || gameplay_native.packet != packet) {
        if (cursor && !gameplay_cancel_controller_cursor(cpu, board)) return false;
        if (gameplay_find_controller_cursor(cpu, board, true)) {
            // The tutorial can retain a finished drag even after the seed is ready again.
            // Use the board's normal deferred cleanup before asking it to create another drag.
            const uint64_t cleanup = map_call_entry(PLAY_BOARD_CLEANUP);
            const unsigned long long args[] = {board};
            if (cleanup && startup_guest_callback_parallel(cpu, cleanup, args, 1)) return false;
        }
        if (!gameplay_press_packet(cpu, seed, gameplay_drag_token)) return false;
        cursor = gameplay_active_controller_cursor(cpu, board);
        if (!cursor) return true; /* The guest refused the packet or handled it immediately. */
        gameplay_native.cursor = cursor;
        gameplay_native.packet = packet;
    }

    const int y = (int)(gameplay_plant_y(cpu, cursor, row) * grid.app_scale);
    gameplay_restore_preview(cpu, cursor);
    if (is_seed) {
        if (!gameplay_pointer_event(cpu, entry, cursor, GAME_TOUCH_MOVE, x, y)) return false;
        if (gameplay_active_controller_cursor(cpu, board) != cursor) return true;
        // Check the live cell after moving the native cursor. The board can change while focus stays put.
        if (action == GAME_PLAY_PREVIEW || !gameplay_seed_placement_allowed(cpu, cursor)) {
            memcpy(gameplay_native.pickup_bounds, startup_host_ptr(cpu, cursor + PLAY_CURSOR_PICKUP),
                   sizeof gameplay_native.pickup_bounds);
            memcpy(gameplay_native.preview_position, startup_host_ptr(cpu, cursor + PLAY_CURSOR_POSITION),
                   sizeof gameplay_native.preview_position);
            // Plant entities spawn at this anchor. Preserve the separate touch position for cell validation.
            gameplay_native.preview_draw_position[0] = cell_x;
            gameplay_native.preview_draw_position[1] = PLAY_PLANT_FIRST_ROW_Y + row * PLAY_GRID_CELL_H;
            gameplay_native.preview = true;
            gameplay_update_plant_shadow(cpu, board);
            return true;
        }
    }
    gameplay_native.cursor = gameplay_native.packet = 0;
    return gameplay_pointer_event(cpu, entry, cursor, GAME_TOUCH_UP, x, y);
}

static void gameplay_reset_board()
{
    gameplay_native = {};
}

#endif
