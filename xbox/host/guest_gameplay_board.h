/* Board and seed-bank input for the pinned guest. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_GAMEPLAY_BOARD_H
#define PVZ2_GUEST_GAMEPLAY_BOARD_H

enum {
    PLAY_BOARD_DIMENSIONS = 0xd8, PLAY_BOARD_PHASE = 0xe0, PLAY_BOARD_LEVEL = 0xe8,
    PLAY_BOARD_ACTIVE_CURSORS = 0x3f0, PLAY_BOARD_PENDING_CURSOR = 0x408,
    PLAY_BOARD_CAMERA = 0x460, PLAY_BOARD_PAUSE_REGISTRY = 0x6c8,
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
    PLAY_CURSOR_FINISHED = 0x20, PLAY_CURSOR_TOKEN = 0x30, PLAY_CURSOR_PLANT_IMAGE = 0x40,
    PLAY_CURSOR_PLACEMENT_ALLOWED = 0x10c6600,
    PLAY_PLANT_IMAGE_PARENT = 0x68, PLAY_PLANT_ROW_OFFSET = 0xd4,
    PLAY_BOARD_DRAW_AIM_CROSS = 0xaba7f4,
    PLAY_PLANT_EFFECTS = 0x9bb5d8, PLAY_SOUND_EVENT = 0xa38d18, PLAY_SOUND_MANAGER = 0x256a180,
    PLAY_WWISE_POST_SOUND = 0x167855c, PLAY_PLANT_SOUND_RETURN = 0x9bb6a0,
    PLAY_PLANT_SOUND_NAME = 0x1bc14fa,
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
    uint64_t board, cursor, packet, bank;
    gameplay_grid grid;
    uint64_t seeds[GAME_PLAY_SEEDS];
    uint64_t slot_handles[GAME_PLAY_SEEDS], slot_packets[GAME_PLAY_SEEDS];
    game_menu_rect bounds[GAME_PLAY_SEEDS];
    int32_t preview_position[2], preview_draw_position[2], pickup_bounds[4];
    bool preview;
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

static void gameplay_align_seed_focus(void *cpu, game_menu_rect &focus, unsigned seed,
                                      const int32_t *source, const int32_t *dest)
{
    if (focus.w <= 0) return;
    const auto packet = gameplay_native.seeds[seed];
    if (!menu_has_type(cpu, packet, PLAY_PACKET_SEED)) return;

    const auto base = kGuestModules[2].base;
    const auto scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
    const float scale = scale_source ? menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE) : 0;
    if (!(scale > 0 && scale <= 16)) return;

    // Match the seed packet renderer's local translation and its skin's focus frame.
    auto bounds = gameplay_native.bounds[seed];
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

static bool gameplay_tutorial_board(void *cpu, uint64_t board)
{
    const auto *level = (const uint8_t *)startup_host_ptr(cpu, board + PLAY_BOARD_LEVEL);
    if (level[0] & 1) return false;
    const unsigned length = level[0] >> 1;
    constexpr char prefix[] = "tutorial";
    constexpr char plant_food_lesson[] = "egypt2";
    return (length >= sizeof prefix && !memcmp(level + 1, prefix, sizeof prefix - 1)) ||
           (length == sizeof plant_food_lesson - 1 && !memcmp(level + 1, plant_food_lesson, length));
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
    if (phase != PLAY_PLAYING_LEVEL) {
        if (phase != PLAY_CAMPAIGN_INTRO || !gameplay_tutorial_board(cpu, board)) return false;
        // The tutorial remains in its intro phase during the first planting lesson.
        // It exposes the sun counter when the countdown hands over to the player.
        const uint64_t sun_bank = map_hud_widget(cpu, "UISunBank");
        if (!sun_bank || !(menu_read_int(cpu, sun_bank + PLAY_UI_SHOWN) & 1)) return false;
    }
    const uint64_t pause = menu_read_pointer(cpu, board + PLAY_BOARD_PAUSE_REGISTRY);
    const unsigned long long pause_args[] = {pause};
    if (pause && menu_query(cpu, PLAY_BOARD_ANY_PAUSED, pause_args, 1)) return false;

    gameplay_grid *grid = &gameplay_native.grid;
    if (!gameplay_read_grid(cpu, board, app, grid)) return false;
    game_gameplay_view *play = &view->gameplay;
    play->board = board;
    play->columns = grid->columns;
    play->rows = grid->rows;
    const game_menu_rect lawn = {PLAY_GRID_LEFT, PLAY_GRID_TOP, (float)(PLAY_GRID_CELL_W * grid->columns),
                                 (float)(PLAY_GRID_CELL_H * grid->rows)};
    play->lawn = menu_surface_bounds(gameplay_board_bounds(*grid, lawn), source, dest);
    const unsigned long long args[] = {board};
    const uint64_t bank = menu_query(cpu, PLAY_GET_BANK, args, 1);
    play->conveyor = menu_has_type(cpu, bank, PLAY_CONVEYOR_BANK);
    if (bank != gameplay_native.bank) {
        gameplay_native.bank = bank;
        memset(gameplay_native.slot_handles, 0, sizeof gameplay_native.slot_handles);
        memset(gameplay_native.slot_packets, 0, sizeof gameplay_native.slot_packets);
    }
    unsigned count = bank ? *(const uint8_t *)startup_host_ptr(cpu, bank + PLAY_BANK_SIZE) : 0;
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

static bool gameplay_pointer_event(void *cpu, uint64_t entry, uint64_t object, unsigned action, int x, int y)
{
    const gameplay_pointer pointer = {gameplay_drag_token, 0, x, y, x, y, {}, action};
    const unsigned long long args[] = {object, startup_guest_ptr(cpu, &pointer)};
    return !startup_guest_callback_parallel(cpu, entry, args, 2);
}

static uint64_t gameplay_find_controller_cursor(void *cpu, uint64_t board, bool finished)
{
    uint64_t first = 0;
    const unsigned count = map_vector_size(cpu, board + PLAY_BOARD_ACTIVE_CURSORS, 8, 64, &first);
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t cursor = menu_read_pointer(cpu, first + i * 8);
        if (cursor && menu_read_pointer(cpu, cursor + PLAY_CURSOR_TOKEN) == gameplay_drag_token &&
            (menu_flag(cpu, cursor, PLAY_CURSOR_FINISHED) != 0) == finished) return cursor;
    }
    return 0;
}

static uint64_t gameplay_active_controller_cursor(void *cpu, uint64_t board)
{
    return gameplay_find_controller_cursor(cpu, board, false);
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

static bool gameplay_cancel_controller_cursor(void *cpu, uint64_t board)
{
    const uint64_t cursor = gameplay_active_controller_cursor(cpu, board);
    gameplay_restore_preview(cpu, cursor);
    gameplay_native.cursor = gameplay_native.packet = 0;
    const uint64_t entry = map_call_entry(PLAY_CURSOR_CANCEL);
    const unsigned long long args[] = {cursor};
    return !cursor || !entry || !startup_guest_callback_parallel(cpu, entry, args, 1);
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

static bool gameplay_apply_plant(void *cpu, uint64_t board, unsigned seed, int column, int row, unsigned action)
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
        const int y = (int)(gameplay_plant_y(cpu, pending, row) * grid.app_scale);
        return gameplay_pointer_event(cpu, entry, pending, GAME_TOUCH_DOWN, x, y) &&
               gameplay_pointer_event(cpu, entry, pending, GAME_TOUCH_UP, x, y);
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
        const uint64_t press = menu_read_pointer(cpu, type + PLAY_PACKET_EVENT);
        if (!startup_has_code(press)) return true;
        const game_menu_rect &bounds = gameplay_native.bounds[seed];
        const int bx = (int)(bounds.x + bounds.w * 0.5f - grid.board_x);
        const int by = (int)(bounds.y + bounds.h * 0.5f - grid.board_y);
        if (!gameplay_pointer_event(cpu, press, packet, GAME_TOUCH_DOWN, bx, by)) return false;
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
