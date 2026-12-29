/* Exercise controller pickup assistance and Plant Food HUD placement without audio/video.
 * cl /nologo /O2 /std:c++17 /EHsc /Fe:out/test-plant-food.exe /Fo:out/ tools/test-plant-food.cpp
 * SPDX-License-Identifier: GPL-2.0-only */
#define main aotprobe_main
#include "aotprobe.c"
#undef main
#include <vector>

static bool native_hit;
static unsigned visited, pickup_count = 1;
static uint64_t delivered_pickup;
static unsigned collected, fed, bought;
static bool planted = true;
static gameplay_pointer delivered;

static void food_callback(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    const uint64_t base = kGuestModules[2].base;
    switch (pc - base) {
    case GAME_COLLECT_ITERATOR: visited = 0; break;
    case GAME_COLLECT_HAS_NEXT: x[0] = visited < pickup_count; break;
    case GAME_COLLECT_REFERENCE: x[0] = base + 0x3000 + visited * 8; break;
    case GAME_COLLECT_NEXT: ++visited; break;
    case MENU_RESOLVE_HANDLE:
        *(uint64_t *)startup_host_ptr(cpu, x[8]) = menu_read_pointer(cpu, x[1]);
        break;
    case MENU_REFLECTION_TYPE: x[0] = 1; break;
    case MENU_REFLECTION_OBJECT: x[0] = menu_read_pointer(cpu, x[1]); break;
    case GAME_COLLECT_HIT: x[0] = native_hit; break;
    case 0x1004: // Native reward bounds
        memcpy(startup_host_ptr(cpu, x[8]), startup_host_ptr(cpu, x[0] + GAME_COLLECT_CACHED_BOUNDS), 16);
        break;
    case GAME_COLLECT_POINTER:
        delivered_pickup = x[0];
        delivered = *(const gameplay_pointer *)startup_host_ptr(cpu, x[1]);
        ++collected;
        break;
    case 0x5beb44: {
        const auto *name = static_cast<const char *>(startup_host_ptr(cpu, x[0])) + 1;
        if (!strcmp(name, "UIPlantfood")) x[0] = base + 0x4000;
        else if (!strcmp(name, "UIPauseButton")) x[0] = base + 0x5000;
        else if (!strcmp(name, "UIFastForwardButton")) x[0] = base + 0x6000;
        else x[0] = 0;
        break;
    }
    case GAME_HUD_UI_ANCHORED_BOUNDS: {
        const int32_t bounds[] = {50, 600, 220, 100};
        memcpy(startup_host_ptr(cpu, x[8]), bounds, sizeof bounds);
        break;
    }
    case MENU_UI_HIT_TEST: x[0] = 1; break;
    case GAME_HUD_FOOD_HIT_TEST: x[0] = 1; break;
    case GAME_HUD_FOOD_BUY_BOUNDS: {
        const int32_t bounds[] = {270, 610, 80, 80};
        memcpy(startup_host_ptr(cpu, x[8]), bounds, sizeof bounds);
        break;
    }
    case 0x1000: x[0] = 1; break; // visible vfunc
    case PLAY_PLANT_AT_CELL: x[0] = planted ? base + 0x9000 : 0; break;
    case PLAY_APPLY_FOOD_AT_POSITION: ++fed; break;
    case GAME_HUD_FOOD_BUY: ++bought; break;
    }
}

static void require_food(bool condition, const char *message)
{
    if (!condition) { fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}

int main()
{
    const uint64_t base = kGuestModules[2].base, pickup = base + 0x2000;
    std::vector<unsigned char> memory(0x2600000);
    std::vector<void *> dispatch(0x1700000 / 4);
    alignas(16) unsigned char cpu[SNX_CPU_SIZE] = {};
    cpu_ptr(cpu, SNX_CPU_MEM, (void *)((uintptr_t)memory.data() - base));
    const auto pointer = [&](uint64_t address, uint64_t value) {
        memcpy(startup_host_ptr(cpu, address), &value, sizeof value);
    };
    const auto integer = [&](uint64_t address, int value) {
        memcpy(startup_host_ptr(cpu, address), &value, sizeof value);
    };
    const uint64_t hud = base + 0x4000, scale_slot = base + 0x7000, scale_source = base + 0x8000;
    pointer(base + MENU_UI_SCALE_SLOT, scale_slot);
    pointer(scale_slot, scale_source);
    const float hud_scale = 2.5f;
    memcpy(startup_host_ptr(cpu, scale_source + MENU_UI_PIXEL_SCALE), &hud_scale, sizeof hud_scale);
    cpu_x(cpu)[19] = hud;
    const int32_t native_position[] = {50, 600};
    memcpy(cpu + SNX_CPU_V, native_position, sizeof native_position);
    startup.menu_layout_supported = true;
    for (const unsigned type : {GAME_HUD_POWER_HOLDER_TYPE, GAME_HUD_FOOD_TYPE, GAME_HUD_SHOVEL_TYPE,
                                GAME_HUD_TURBO_TYPE}) {
        pointer(hud, base + type);
        for (unsigned repeat = 0; repeat < 2; ++repeat) {
            startup_svc_locked(cpu, STARTUP_BOTTOM_HUD_POSITION);
            const int expected_y = 600 - (type == GAME_HUD_TURBO_TYPE ? 0 : 30);
            require_food(menu_read_int(cpu, hud + GAME_HUD_POSITION) == 50 &&
                         menu_read_int(cpu, hud + GAME_HUD_POSITION + 4) == expected_y,
                         "only bottom HUD origins move by the scaled inset, with no accumulated offset");
        }
    }
    startup.menu_layout_supported = false;
    startup.code_lo = base;
    startup.code_hi = base + dispatch.size() * 4;
    startup.dispatch = dispatch.data();
    const unsigned entries[] = {GAME_COLLECT_ITERATOR, GAME_COLLECT_HAS_NEXT, GAME_COLLECT_REFERENCE,
        GAME_COLLECT_NEXT, GAME_COLLECT_DESTROY, MENU_RESOLVE_HANDLE, MENU_RELEASE_HANDLE,
        MENU_REFLECTION_TYPE, MENU_REFLECTION_OBJECT, GAME_COLLECT_HIT, GAME_COLLECT_POINTER,
        0x5beb44, GAME_HUD_UI_ANCHORED_BOUNDS, MENU_UI_HIT_TEST,
        GAME_HUD_FOOD_HIT_TEST, GAME_HUD_FOOD_BUY_BOUNDS, 0x1000, 0x1004,
        PLAY_PLANT_AT_CELL, PLAY_APPLY_FOOD_AT_POSITION, GAME_HUD_FOOD_BUY};
    for (unsigned pc : entries) dispatch[pc / 4] = (void *)food_callback;
    pointer(base + MENU_REFLECTION_SLOT, base + 0x1000);
    pointer(base + 0x3000, pickup);
    const int32_t bounds[] = {500, 300, 20, 20};
    memcpy(startup_host_ptr(cpu, pickup + GAME_COLLECT_CACHED_BOUNDS), bounds, sizeof bounds);
    InitializeCriticalSection(&startup.execution);
    EnterCriticalSection(&startup.execution);
    const auto collect_at = [&](float x, float y, unsigned expected) {
        collected = 0;
        require_food(gameplay_hover_collect(cpu, (x - PLAY_GRID_LEFT) / PLAY_GRID_CELL_W,
                                           (y - PLAY_GRID_TOP) / PLAY_GRID_CELL_H), "native pickup callback succeeds");
        require_food(collected == expected, "expected pickup inside or outside assisted bounds");
    };
    for (unsigned type : {GAME_COLLECT_SUN_TYPE, GAME_COLLECT_COIN_TYPE, GAME_COLLECT_FOOD_TYPE,
                          GAME_COLLECT_GEM_TYPE, GAME_COLLECT_TICKET_TYPE, GAME_COLLECT_MINT_TYPE,
                          GAME_COLLECT_CROWN_TYPE, GAME_COLLECT_SPROUT_TYPE, GAME_COLLECT_PRESENT_TYPE}) {
        pointer(pickup, base + type);
        for (float scale : {1.0f, 2.5f}) {
            gameplay_native.grid.app_scale = scale;
            integer(pickup + GAME_COLLECT_BOUNDS_FLAGS, GAME_COLLECT_BOUNDS_VALID);
            collect_at(421, 310, 1);
            require_food(delivered.x == int(510 * scale) && delivered.y == int(310 * scale) &&
                         delivered.action == GAME_TOUCH_MOVE, "assisted pickup sends its native center at the app scale");
            collect_at(419, 310, 0);
            collect_at(510, 221, 1);
            collect_at(510, 219, 0);
            integer(pickup + GAME_COLLECT_FLAGS, GAME_COLLECT_LEVEL_REWARD);
            collect_at(421, 310, 0);
            native_hit = true;
            collect_at(510, 310, 0);
            native_hit = false;
            integer(pickup + GAME_COLLECT_FLAGS, GAME_COLLECT_UNAVAILABLE);
            collect_at(421, 310, 0);
            integer(pickup + GAME_COLLECT_FLAGS, 0);
            integer(pickup + GAME_COLLECT_STATE, GAME_COLLECT_IN_FLIGHT);
            collect_at(421, 310, 0);
            integer(pickup + GAME_COLLECT_STATE, 0);
            integer(pickup + GAME_COLLECT_BOUNDS_FLAGS, 0);
            collect_at(421, 310, 0);
            native_hit = true;
            collect_at(510, 310, 1);
            native_hit = false;
        }
    }
    pointer(pickup, base + GAME_COLLECT_SUN_BOMB_TYPE);
    for (float scale : {1.0f, 2.5f}) {
        gameplay_native.grid.app_scale = scale;
        integer(pickup + GAME_COLLECT_BOUNDS_FLAGS, GAME_COLLECT_BOUNDS_VALID);
        integer(pickup + GAME_COLLECT_SUN_BOMB_FALLING, 1);
        native_hit = true;
        collect_at(510, 310, 0);
        integer(pickup + GAME_COLLECT_SUN_BOMB_FALLING, 0);
        collect_at(510, 310, 1);
        collect_at(506, 314, 1);
        collect_at(504, 310, 0);
        collect_at(510, 316, 0);
        integer(pickup + GAME_COLLECT_BOUNDS_FLAGS, 0);
        collect_at(510, 310, 0);
        integer(pickup + GAME_COLLECT_BOUNDS_FLAGS, GAME_COLLECT_BOUNDS_VALID);
        native_hit = false;
        collect_at(421, 310, 0);
        collect_at(510, 310, 0);
    }
    const uint64_t sun = base + 0x2200;
    pointer(base + 0x3008, sun);
    pointer(sun, base + GAME_COLLECT_SUN_TYPE);
    memcpy(startup_host_ptr(cpu, sun + GAME_COLLECT_CACHED_BOUNDS), bounds, sizeof bounds);
    integer(sun + GAME_COLLECT_BOUNDS_FLAGS, GAME_COLLECT_BOUNDS_VALID);
    pickup_count = 2;
    native_hit = true;
    collect_at(510, 310, 1);
    require_food(delivered_pickup == sun, "ordinary sun wins when both pickups are directly under the cursor");

    pointer(pickup, base + GAME_COLLECT_COIN_TYPE);
    pointer(base + GAME_COLLECT_COIN_TYPE + GAME_COLLECT_BOUNDS, base + 0x1004);
    pointer(base + GAME_COLLECT_SUN_TYPE + GAME_COLLECT_BOUNDS, base + 0x1004);
    integer(sun + GAME_COLLECT_FLAGS, GAME_COLLECT_LEVEL_REWARD);
    game_gameplay_controller camel{};
    collected = 0;
    require_food(gameplay_collect_camel_drops(cpu, camel, 0), "Camel drop timer starts");
    integer(sun + GAME_COLLECT_FLAGS, 0);
    require_food(gameplay_collect_camel_drops(cpu, camel, 0.2), "Later drop gets its own timer");
    require_food(gameplay_collect_camel_drops(cpu, camel, 0.44) && !collected,
                 "Camel drops remain visible for half a second");
    require_food(gameplay_collect_camel_drops(cpu, camel, 0.51) && collected == 1 &&
                 delivered_pickup == pickup && delivered.action == GAME_TOUCH_MOVE &&
                 delivered.x == 1275 && delivered.y == 775, "Camel coin uses the native scaled hover pickup");
    integer(pickup + GAME_COLLECT_FLAGS, GAME_COLLECT_UNAVAILABLE);
    require_food(gameplay_collect_camel_drops(cpu, camel, 0.64) && collected == 1,
                 "The coin's timer does not collect the later drop early");
    require_food(gameplay_collect_camel_drops(cpu, camel, 0.72) && collected == 2 && delivered_pickup == sun,
                 "The later drop becomes eligible independently");
    integer(sun + GAME_COLLECT_FLAGS, GAME_COLLECT_LEVEL_REWARD);
    require_food(gameplay_collect_camel_drops(cpu, camel, 1.4) && collected == 2 && !camel.camel_pickup_count,
                 "The level reward is reserved for the player");
    integer(pickup + GAME_COLLECT_FLAGS, 0);
    integer(sun + GAME_COLLECT_FLAGS, 0);
    pickup_count = 1;
    native_hit = false;
    pointer(pickup, base + 0x23c7f10); // CollectableSeedPacket
    collect_at(421, 310, 0);
    pointer(base + 0x256a0d8, base + 0x1000);
    pointer(base + 0x4000, base + GAME_HUD_FOOD_TYPE);
    pointer(base + GAME_HUD_FOOD_TYPE + GAME_HUD_VISIBLE_VFUNC, base + 0x1000);
    pointer(base + 0x6000, base + GAME_HUD_TURBO_TYPE);
    pointer(base + GAME_HUD_TURBO_TYPE + GAME_HUD_VISIBLE_VFUNC, base + 0x1000);
    const int32_t source[] = {0, 0, 1280, 720};
    const uint64_t tutorial_board = base + 0x8000, advice = base + 0x16000;
    pointer(tutorial_board + PLAY_BOARD_ADVICE, advice);
    const char32_t lesson[] = U"Drag the Plant Food onto the plant";
    memcpy(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT), lesson, sizeof lesson);
    startup.input.retain_controller_prompts = true;
    for (int height : {720, 1080, 2160}) {
        const int32_t dest[] = {0, 0, height * 16 / 9, height};
        game_menu_view view = {};
        view.surface = {0, 0, (float)dest[2], (float)dest[3]};
        gameplay_capture_hud(cpu, &view, source, dest, 0);
        gameplay_capture_tutorial_advice(cpu, &view, tutorial_board);
        require_food(view.inline_notice.inline_glyph == GAME_MENU_INLINE_TUTORIAL_ADVICE &&
                     view.inline_notice.button == GAME_MENU_Y, "Guide retains controller advice");
        require_food(view.target_count == 3 &&
                     view.targets[0].button == GAME_MENU_MENU && view.targets[0].anchor == GAME_MENU_BOARD_CORNER &&
                     view.targets[1].button == GAME_MENU_VIEW && view.targets[1].anchor == GAME_MENU_BOARD_CORNER &&
                     view.targets[2].button == GAME_MENU_Y && view.targets[2].anchor == GAME_MENU_SHOVEL_PROMPT,
                     "Pause and Fast Forward use the upper-left anchor beside the Plant Food rim prompt");
        require_food(!view.targets[0].compact_prompt && !view.targets[2].compact_prompt,
                     "Plant Food advice keeps the normal Pause and Y badge sizes");
        view = {};
        view.surface = {0, 0, (float)dest[2], (float)dest[3]};
        gameplay_capture_food(cpu, &view, source, dest);
        require_food(view.target_count == 1 && view.targets[0].button == GAME_MENU_Y &&
                     view.targets[0].anchor == GAME_MENU_SHOVEL_PROMPT, "Y uses the shovel's rim anchor");
        require_food(view.targets[0].bounds.w == view.targets[0].bounds.h,
                     "Y is attached to the leaf rather than the full stock meter");
        *(uint8_t *)startup_host_ptr(cpu, base + 0x4000 + GAME_HUD_FOOD_BUY_ENABLED) = 1;
        view = {};
        view.surface = {0, 0, (float)dest[2], (float)dest[3]};
        gameplay_capture_food(cpu, &view, source, dest);
        require_food(view.target_count == 1 && view.targets[0].button == GAME_MENU_Y,
                     "purchase never registers an LS action or icon");
        require_food(view.gameplay.food_widget == base + 0x4000 &&
                     view.gameplay.food_buy.x == 270.0f * height / 720 &&
                     view.gameplay.food_buy.y == 610.0f * height / 720,
                     "hold wheel retains plus bounds at HD/4K");
    }
    startup.input.retain_controller_prompts = false;
    game_menu_view view = {};
    view.gameplay.board = gameplay_native.board = tutorial_board;
    view.gameplay.columns = gameplay_native.grid.columns = 9;
    view.gameplay.rows = gameplay_native.grid.rows = 5;
    view.gameplay.food_widget = base + 0x4000;
    gameplay_native.grid.app_scale = gameplay_native.grid.camera_scale = 1;
    integer(view.gameplay.board + PLAY_BOARD_FOOD_COUNT, 3);
    auto &state = startup.gameplay_controller;
    game_menu_pad pad = {};
    pad.enabled = true;
    pad.device = 1;
    const auto update = [&](double time, unsigned buttons, unsigned pressed) {
        pad.time = time;
        pad.buttons = buttons;
        state.collect_at = time + 100;
        game_menu_intent intent = {};
        intent.pressed = pressed;
        require_food(menu_update_gameplay(cpu, view, pad, intent) != 0, "gameplay dispatch succeeds");
    };
    const unsigned y = 1u << GAME_MENU_Y;
    // Include the rim target that previously caused the gameplay loop to skip Y entirely.
    view.targets[0] = gameplay_hud_target(base + 0x4000, GAME_MENU_Y, {50, 600, 100, 100});
    view.targets[0].anchor = GAME_MENU_SHOVEL_PROMPT;
    view.target_count = 1;
    update(1, y, y);
    update(1.1, 0, 0);
    require_food(fed == 1 && bought == 0, "single Y tap reaches native feed despite rim anchor");
    planted = false;
    update(2, y, y);
    update(2.1, 0, 0);
    require_food(fed == 1, "empty tile does not consume food");
    planted = true;
    update(3, y, y);
    update(3.6, y, 0);
    require_food(state.food_progress > 0 && menu_flag(cpu, state.food_widget, GAME_HUD_FOOD_OFFER_OPEN),
                 "partial hold shows progress and native offer");
    update(3.7, 0, 0);
    require_food(!state.food_progress && !menu_flag(cpu, state.food_widget, GAME_HUD_FOOD_OFFER_OPEN) &&
                 bought == 0 && fed == 1, "early release closes wheel/offer and neither buys nor feeds");
    update(4, y, y);
    update(4.5, y, 0);
    update(5.1, y, 0);
    update(6.5, y, 0);
    update(6.6, 0, 0);
    require_food(bought == 1 && fed == 1 && !state.food_progress &&
                 !menu_flag(cpu, state.food_widget, GAME_HUD_FOOD_OFFER_OPEN),
                 "completed hold buys exactly once and never feeds on release");
    update(7, y, y);
    update(7.5, y, 0);
    pad.enabled = false;
    update(7.6, y, 0);
    require_food(!state.holding_food && !menu_flag(cpu, state.food_widget, GAME_HUD_FOOD_OFFER_OPEN),
                 "disconnect cancels hold and native offer");
    pad.enabled = true;
    update(8, y, y);
    pad.device = 2;
    update(8.7, y, 0);
    require_food(!state.holding_food && bought == 1, "device switch cannot complete a purchase");
    update(9, 1u << GAME_MENU_LS, 1u << GAME_MENU_LS);
    require_food(bought == 1 && !menu_flag(cpu, base + 0x4000, GAME_HUD_FOOD_OFFER_OPEN),
                 "LS cannot open or buy Plant Food");
    view.gameplay.food_widget = 0;
    update(10, y, y);
    update(11.2, y, 0);
    update(11.3, 0, 0);
    require_food(bought == 1 && !state.food_progress, "disabled purchase never spins or buys");
    integer(view.gameplay.board + PLAY_BOARD_FOOD_COUNT, 0);
    update(12, y, y);
    update(12.1, 0, 0);
    require_food(fed == 1, "empty stock cannot feed a plant");
    view.gameplay.food_widget = base + 0x4000;
    update(13, y, y);
    update(13.5, y, 0);
    update(13.6, y | (1u << GAME_MENU_MENU), 1u << GAME_MENU_MENU);
    require_food(!state.holding_food && !state.food_progress && bought == 1 &&
                 !menu_flag(cpu, base + 0x4000, GAME_HUD_FOOD_OFFER_OPEN),
                 "Pause interrupts a purchase before completion");
    // Exercise the separate level-win capture and cursor through the normal gameplay entry point.
    const uint64_t app = base + 0x12000, board = view.gameplay.board;
    integer(board + PLAY_BOARD_PHASE, PLAY_LEVEL_WON);
    integer(board + PLAY_BOARD_DIMENSIONS, 9);
    integer(board + PLAY_BOARD_DIMENSIONS + 4, 5);
    const float app_scale = 2, camera_scale = 1;
    memcpy(startup_host_ptr(cpu, app + PLAY_APP_SCALE), &app_scale, sizeof app_scale);
    memcpy(startup_host_ptr(cpu, board + PLAY_BOARD_CAMERA), &camera_scale, sizeof camera_scale);
    pointer(pickup, base + GAME_COLLECT_GEM_TYPE);
    pointer(base + GAME_COLLECT_GEM_TYPE + GAME_COLLECT_BOUNDS, base + 0x1004);
    integer(pickup + GAME_COLLECT_FLAGS, GAME_COLLECT_LEVEL_REWARD);
    view = {};
    view.surface = {0, 0, 1280, 720};
    gameplay_capture_level_reward(cpu, &view, app, board, source, source);
    require_food(view.gameplay.reward == pickup, "level reward uses the dedicated cursor");
    const unsigned a = 1u << GAME_MENU_A;
    state = {};
    state.board = board;
    state.aim_x = (440 - PLAY_GRID_LEFT) / (float)PLAY_GRID_CELL_W;
    state.aim_y = (310 - PLAY_GRID_TOP) / (float)PLAY_GRID_CELL_H + 0.5f;
    collected = 0;
    update(14, 0, 0);
    require_food(!collected, "a new reward inside assist range cannot collect under a parked cursor");
    update(14.05, a, a);
    require_food(!collected, "A outside the actual reward bounds cannot collect");
    update(14.1, GAME_MENU_LEFT, GAME_MENU_LEFT);
    require_food(!collected, "steering away from a nearby reward cannot collect");
    state.aim_x = (419 - PLAY_GRID_LEFT) / (float)PLAY_GRID_CELL_W;
    update(14.15, GAME_MENU_RIGHT, GAME_MENU_RIGHT);
    require_food(collected == 1 && delivered.action == GAME_TOUCH_DOWN && delivered.x == 1020 && delivered.y == 620,
                 "steering into assist range presses the reward at its scaled center");
    integer(pickup + GAME_COLLECT_STATE, GAME_COLLECT_IN_FLIGHT);
    update(14.2, a, a);
    require_food(collected == 1, "stale reward view cannot collect an in-flight item twice");

    integer(pickup + GAME_COLLECT_STATE, 0);
    state = {};
    state.board = board;
    state.camel_panel = 1;
    state.camel_had_panel = true;
    state.camel_x = PLAY_GRID_LEFT + 0.5f * PLAY_GRID_CELL_W;
    state.camel_row = 4;
    collected = 0;
    update(15, 0, 0);
    require_food(!state.camel_panel && state.reward == pickup && state.column == 0 && state.row == 4 &&
                 state.aim_x == 0.5f && state.aim_y == 4.0f && !collected,
                 "Camel Matching hands off to the normal reward cursor on its last tile");
    update(15.1, a, a);
    require_food(!collected, "A cannot claim the reward from the last Camel Matching tile");
    state.aim_x = (510 - PLAY_GRID_LEFT) / (float)PLAY_GRID_CELL_W;
    state.aim_y = (310 - PLAY_GRID_TOP) / (float)PLAY_GRID_CELL_H;
    update(15.2, a, a);
    require_food(collected == 1 && delivered.action == GAME_TOUCH_DOWN,
                 "A collects immediately when aimed at the reward after Camel Matching ends");
    integer(pickup + GAME_COLLECT_STATE, GAME_COLLECT_IN_FLIGHT);

    const uint64_t manager = base + 0x18000, modal = base + 0x1a000;
    pointer(base + MENU_APP_SLOT, base + 0x1000);
    pointer(base + 0x1000, app);
    pointer(app + MAP_APP_MANAGER, manager);
    pointer(app + MENU_APP_BOARD, board);
    pointer(manager, base + MENU_MANAGER_TYPE);
    memcpy(startup_host_ptr(cpu, manager + MENU_MANAGER_UI_RECT), source, sizeof source);
    memcpy(startup_host_ptr(cpu, manager + MENU_MANAGER_SURFACE_RECT), source, sizeof source);
    startup.menu_layout_supported = 1;
    startup.surface = game_surface_dimensions(1280, 720);
    startup.input.menu_pad = {};
    startup.input.pause_requested = true;
    require_food(startup_update_main_menu(cpu) && !startup.menu_tap_widget,
                 "Guide ignores the level reward");
    integer(board + PLAY_BOARD_PHASE, PLAY_PLAYING_LEVEL);
    pointer(base + 0x256a0d8, 0);
    startup.input.pause_requested = true;
    require_food(startup_update_main_menu(cpu) && !startup.menu_tap_widget, "Guide respects an unavailable Pause control");
    pointer(base + 0x256a0d8, base + 0x1000);
    startup.input.pause_requested = true;
    unsigned char events[64] = {};
    const auto tap = [&](unsigned action) {
        require_food(startup_update_main_menu(cpu) && startup_drain_menu_tap(cpu, events, sizeof events) &&
                     events[16 + 9 * 4] == action, "Guide sends the native Pause gesture");
    };
    tap(GAME_TOUCH_DOWN);
    require_food(startup.menu_touch.widget == base + 0x5000, "Guide targets the live Pause button");
    tap(GAME_TOUCH_UP);
    require_food(startup_update_main_menu(cpu) && !startup.menu_tap_widget && !startup.menu_touch.widget,
                 "Guide pauses only once");
    pointer(manager + MENU_MANAGER_MODAL, modal);
    pointer(modal, base + DIALOG_PAUSE_TYPE);
    startup.input.retain_controller_prompts = true;
    startup_capture_main_menu(cpu, &view);
    require_food(view.focus.group == GAME_MENU_FOCUS_PAUSE && view.inline_notice.widget == advice,
                 "Pause retains inline advice for the lawn behind it");
    startup.input.pause_requested = true;
    require_food(startup_update_main_menu(cpu) && !startup.menu_tap_widget, "Guide never resumes a paused game");
    LeaveCriticalSection(&startup.execution);
    DeleteCriticalSection(&startup.execution);
    puts("PASS: pickup guards/scale, HD/4K plus geometry, native Y tap, hold/cancel/buy-once, disabled stock/purchase and device interruption");
}
