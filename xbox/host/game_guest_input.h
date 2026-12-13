/* Read-only control state for the pinned Reflourished 1.5.0 guest. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_GUEST_INPUT_H
#define PVZ2_GAME_GUEST_INPUT_H

static uint64_t startup_input_read64(void *cpu, uint64_t address)
{
    uint64_t value = 0;
    if (address) memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static uint64_t startup_input_call(void *cpu, startup_call call, uint64_t entry, uint64_t arg)
{
    if (!startup_has_code(entry)) return 0;
    const unsigned long long args[] = {arg};
    int fault = 0;
    call(startup.dispatch, startup.code_lo, cpu, entry, args, 1, &fault);
    if (fault) return 0;
    uint64_t value;
    memcpy(&value, (char *)cpu + SNX_CPU_X, sizeof value);
    return value;
}

static uint64_t startup_input_widget(void *cpu, startup_call call, const char *name)
{
    const uint64_t pvz2 = kGuestModules[2].base;
    /* UIWidgetRegistry is initialized by the guest before any name lookup. */
    if (!startup_input_read64(cpu, pvz2 + 0x256a0d8)) return 0;
    unsigned char string[24] = {0};
    const size_t len = strlen(name);
    if (len > 22) {
        const uint64_t long_string[3] = {(len + 2) | 1, len, startup_guest_ptr(cpu, name)};
        memcpy(string, long_string, sizeof string);
    } else {
        string[0] = (unsigned char)(len << 1);
        memcpy(string + 1, name, len + 1);
    }
    return startup_input_call(cpu, call, pvz2 + 0x5beb44, startup_guest_ptr(cpu, string));
}

static int startup_input_widget_visible(void *cpu, uint64_t widget)
{
    if (!widget) return 0;
    const uint64_t vtable = startup_input_read64(cpu, widget);
    const uint64_t base = kGuestModules[2].base;
    return vtable >= base + 0x2300000 && vtable < base + 0x2600000 &&
           (*(const uint8_t *)startup_host_ptr(cpu, widget + 0x90) & 1) != 0;
}

static void startup_input_spot(void *cpu, game_input_spot *spot, uint64_t widget, float design_height)
{
    if (!startup_input_widget_visible(cpu, widget)) return;
    spot->present = 1;
    spot->x = -1;
    spot->y = -1;
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, widget + 0x44), sizeof rect);
    if (design_height < 100 || design_height > 5000 || rect[2] <= 0 || rect[3] <= 0 ||
        rect[2] > design_height || rect[3] > design_height) return;
    const float x = (rect[0] + rect[2] * 0.5f) * startup.height / (design_height * startup.width);
    const float y = (rect[1] + rect[3] * 0.5f) / design_height;
    if (x > 0.01f && x < 0.99f && y > 0.01f && y < 0.99f) {
        spot->x = x;
        spot->y = y;
    }
}

static void startup_input_read_hud(void *cpu, startup_call call, game_input_view *view, float design_height)
{
    static const char *const names[GAME_SPOT_COUNT] = {
        "UIPauseButton", "UIFastForwardButton", "UIShovel", "UIPlantfood",
        "UIWorldMapBackButton", "UIWorldMapAlmanacButton", "UIWorldMapZenGardenButton",
        "UIWorldMapQuestButton", "UIWorldMapStoreButton", "UIWorldMapMiniGameButton",
        "UIWorldMapEventBar", "UISeedChooserRockButton", "UISeedChooserReselectButton",
        "UISeedChooserUpgradeDisplayer", "UISeedChooserPreviewDisplay", "UILastStandStartButton"
    };
    memset(view->spots, 0, sizeof view->spots);
    view->hud_read = 0;
    view->conveyor = 0;
    view->last_stand = 0;
    const uint64_t pvz2 = kGuestModules[2].base;
    if (!startup_has_code(pvz2 + 0x5beb44)) return;
    if (view->board) {
        const uint64_t chooser = startup_input_widget(cpu, call, "UISeedChooser");
        if (view->phase < 5 && startup_input_widget_visible(cpu, chooser)) view->screen = GAME_SCREEN_CHOOSER;
        else if (view->phase == 5) view->screen = GAME_SCREEN_LAWN;
        else return;
        view->conveyor = startup_input_widget_visible(cpu, startup_input_widget(cpu, call, "UIConveyorSeedBank"));
        for (unsigned i = GAME_SPOT_PAUSE; i <= GAME_SPOT_FOOD; ++i)
            startup_input_spot(cpu, &view->spots[i], startup_input_widget(cpu, call, names[i]), design_height);
        const unsigned first = view->screen == GAME_SCREEN_CHOOSER ? GAME_SPOT_ROCK : GAME_SPOT_LAST_STAND;
        for (unsigned i = first; i <= GAME_SPOT_LAST_STAND; ++i)
            startup_input_spot(cpu, &view->spots[i], startup_input_widget(cpu, call, names[i]), design_height);
        view->last_stand = view->spots[GAME_SPOT_LAST_STAND].present;
    } else {
        const uint64_t back = startup_input_widget(cpu, call, names[GAME_SPOT_BACK]);
        if (!startup_input_widget_visible(cpu, back)) return;
        view->screen = GAME_SCREEN_MAP;
        for (unsigned i = GAME_SPOT_BACK; i <= GAME_SPOT_EVENT; ++i) {
            const uint64_t widget = i == GAME_SPOT_BACK ? back : startup_input_widget(cpu, call, names[i]);
            startup_input_spot(cpu, &view->spots[i], widget, design_height);
        }
    }
    view->hud_read = 1;
}

static void startup_capture_game_input(void *cpu, startup_call call)
{
    game_input_view previous = startup.input.view;
    game_input_view view = previous;
    const uint64_t pvz2 = kGuestModules[2].base;
    __try {
        const uint64_t app_slot = startup_input_read64(cpu, pvz2 + 0x2511918);
        const uint64_t app = startup_input_read64(cpu, app_slot);
        if (!app) return;
        const uint64_t board = startup_input_read64(cpu, app + 0x9a8);
        const uint64_t menu = startup_input_read64(cpu, app + 0xb00);
        if (board != previous.board) {
            memset(&view, 0, sizeof view);
            startup.input_bank = 0;
            startup.input_bank_for = board;
        }
        view.board = board;
        const int title = !board && menu && startup_input_read64(cpu, menu) == pvz2 + 0x2388368;
        const uint64_t parent = board ? board : title ? menu : 0;
        const uint64_t manager = parent ? startup_input_read64(cpu, parent + 0x20) : 0;
        view.modal = manager && startup_input_read64(cpu, manager + 0xe0) != 0;
        if (board) {
            int32_t grid[3];
            memcpy(grid, startup_host_ptr(cpu, board + 0xd8), sizeof grid);
            view.columns = grid[0] > 0 && grid[0] <= 10 ? grid[0] : 9;
            view.rows = grid[1] > 0 && grid[1] <= 6 ? grid[1] : 5;
            view.phase = grid[2];
            view.targeting = startup_input_read64(cpu, board + 0x408) != 0;
            if (view.phase == 5) view.screen = GAME_SCREEN_LAWN;
            else if (view.phase != previous.phase) view.screen = GAME_SCREEN_UNKNOWN;
            if (startup.input_bank_for == board && startup.input_bank) {
                const int count = *(const int8_t *)startup_host_ptr(cpu, startup.input_bank + 0x1f8);
                view.seed_count = count >= 0 && count <= 10 ? count : 0;
            }
        } else if (title && view.screen != GAME_SCREEN_MAP) {
            view.screen = GAME_SCREEN_TITLE;
        }
        if (++startup.input_frame % 16 == 0 || board != previous.board || view.phase != previous.phase) {
            if (board && !startup.input_bank && (view.phase == 5 || view.screen == GAME_SCREEN_CHOOSER))
                startup.input_bank = startup_input_call(cpu, call, pvz2 + 0xaa1be8, board);
            if (!board) view.screen = title ? GAME_SCREEN_TITLE : GAME_SCREEN_UNKNOWN;
            const float design_height = *(const float *)startup_host_ptr(cpu, app + 0x9c4);
            startup_input_read_hud(cpu, call, &view, design_height);
        }
        startup.input.view = view;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(&startup.input.view, 0, sizeof startup.input.view);
        startup.input_bank = 0;
    }
}

#endif
