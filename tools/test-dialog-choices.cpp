/* Exercise the real menu adapter with guest widget fixtures, without video or audio.
 * From an MSVC developer shell at the repo root:
 * cl /nologo /O2 /std:c++17 /EHsc /Fe:out/test-dialog-choices.exe /Fo:out/ tools/test-dialog-choices.cpp
 * SPDX-License-Identifier: MIT */
#define main aotprobe_main
#include "aotprobe.c"
#undef main

static void require_choice(bool condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

struct dialog_fixture {
    alignas(16) unsigned char cpu[SNX_CPU_SIZE] = {};
    unsigned char memory[0x2000] = {};
    static constexpr uint64_t manager = 0x100, modal = 0x400, list = 0x800;
    static constexpr uint64_t cancel = 0xa00, confirm = 0xc00, records = 0x1200;
    int32_t surface[4] = {0, 0, 1280, 720};

    void pointer(uint64_t address, uint64_t value) { memcpy(memory + address, &value, sizeof value); }
    void integer(uint64_t address, int value) { memcpy(memory + address, &value, sizeof value); }
    void widget(uint64_t address, uint64_t type, uint64_t parent, int x = 0, int y = 0,
                int w = 1280, int h = 720)
    {
        pointer(address, kGuestModules[2].base + type);
        pointer(address + MENU_WIDGET_MANAGER, manager);
        pointer(address + MENU_WIDGET_PARENT, parent);
        const int32_t bounds[] = {x, y, w, h};
        memcpy(memory + address + MENU_WIDGET_BOUNDS, bounds, sizeof bounds);
        memory[address + MENU_WIDGET_VISIBLE] = memory[address + MENU_WIDGET_MOUSE_VISIBLE] = 1;
    }
    dialog_fixture()
    {
        cpu_ptr(cpu, SNX_CPU_MEM, memory);
        widget(modal, MENU_CONFIRM_TYPE, manager);
        widget(list, MENU_BUTTON_LIST_TYPE, modal);
        widget(cancel, MENU_BUTTON_TYPE, list, 200, 500, 300, 100);
        widget(confirm, MENU_BUTTON_TYPE, list, 700, 500, 300, 100);
        integer(cancel + MENU_BUTTON_ID, 1000);
        integer(confirm + MENU_BUTTON_ID, 1001);
        pointer(modal + DIALOG_BUTTON_LIST, list);
        pointer(list + 0x10, 0x1400);
        pointer(0x1400 + 16, cancel);
        pointer(0x1400 + 8, 0x1420);
        pointer(0x1420 + 16, confirm);
        pointer(0x1420 + 8, list + 8);
        pointer(list + 0xc0, records);
        pointer(list + 0xc8, records + 0x80);
        pointer(records, cancel);
        pointer(records + 0x40, confirm);
        pointer(records + 0x30, 0xe00);
        pointer(records + 0x70, 0x1000);
        pointer(0xe00, kGuestModules[2].base + 0x239cfb8);
        pointer(0x1000, kGuestModules[2].base + 0x239cfb8);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    }
    game_menu_view view() const
    {
        game_menu_view result = {};
        result.manager = manager;
        result.owner = result.input_owner = modal;
        result.surface = {0, 0, 1280, 720};
        return result;
    }
};

static void check_choice(const game_menu_view &view, unsigned selected)
{
    require_choice(view.focus.group == GAME_MENU_FOCUS_GAME_DIALOG && view.focus.selected == selected,
                   "expected initial or restored focus");
    require_choice(view.focus.nodes[1].right == 2 && view.focus.nodes[2].left == 1, "horizontal navigation");
    for (unsigned slot = 1; slot <= 2; ++slot) {
        const auto &target = view.focus.nodes[slot].target;
        require_choice(target.enabled && target.hide_prompt && target.selected_face && target.button == GAME_MENU_A,
                       "both choices use the selected native face without legacy badges");
    }
    require_choice(view.target_count == 1 && view.targets[0].button == GAME_MENU_A &&
                   view.targets[0].widget == view.focus.nodes[selected].target.widget,
                   "only A on the focused choice is actionable");
}

int main()
{
    static constexpr unsigned handlers[][2] = {
        {DIALOG_EXIT_CANCEL, DIALOG_EXIT_CONFIRM},
        {DIALOG_LEAVE_CANCEL, DIALOG_LEAVE_CONFIRM},
        {DIALOG_RESTART_CANCEL, DIALOG_RESTART_CONFIRM},
        {DIALOG_TUTORIAL_SKIP, DIALOG_TUTORIAL_PLAY},
    };
    for (unsigned i = 0; i < _countof(handlers); ++i) {
        dialog_fixture fixture;
        fixture.pointer(0xe10, kGuestModules[2].base + handlers[i][0]);
        fixture.pointer(0x1010, kGuestModules[2].base + handlers[i][1]);
        auto view = fixture.view();
        require_choice(menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                       fixture.surface, fixture.surface), "recognized handler pair");
        check_choice(view, i == 3 ? 2 : 1);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {view.input_owner, 2};
        view = fixture.view();
        menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface);
        check_choice(view, 2);
        fixture.memory[fixture.modal + DIALOG_LAYOUT_DIRTY] = 1;
        view = fixture.view();
        require_choice(!menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                        fixture.surface, fixture.surface), "wait for native layout");
    }
    for (bool shop : {false, true}) {
        dialog_fixture fixture;
        auto view = fixture.view();
        menu_capture_shop_dialog(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface, shop);
        check_choice(view, 1);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {view.input_owner, 2};
        fixture.memory[fixture.confirm + MENU_WIDGET_DISABLED] = 1;
        view = fixture.view();
        menu_capture_shop_dialog(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface, shop);
        require_choice(!startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG].owner,
                       "leaving a choice clears its remembered action");
        fixture.memory[fixture.confirm + MENU_WIDGET_DISABLED] = 0;
        view = fixture.view();
        menu_capture_shop_dialog(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface, shop);
        check_choice(view, 1);
    }
    puts("PASS: Exit, Leave, Restart, tutorial, Store and Zen choices; focus, glyphs, activation and layout gate");
    return 0;
}
