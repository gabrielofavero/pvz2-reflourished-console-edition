/* Exercise the real menu adapter with guest widget fixtures, without video or audio.
 * From an MSVC developer shell at the repo root:
 * cl /nologo /O2 /std:c++17 /EHsc /Fe:out/test-dialog-choices.exe /Fo:out/ tools/test-dialog-choices.cpp
 * SPDX-License-Identifier: GPL-2.0-only */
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
    {
        dialog_fixture fixture;
        fixture.widget(fixture.modal, MENU_EDITOR_TYPE, fixture.manager);
        fixture.pointer(fixture.modal + 0x10, 0x1400);
        fixture.pointer(0x1420 + 8, fixture.modal + 8);
        fixture.pointer(fixture.modal + 0xb8, 0x1600);
        fixture.pointer(0x1600 + MENU_LISTENER_RELEASE, kGuestModules[2].base + MENU_EDITOR_RELEASE);
        fixture.integer(fixture.cancel + MENU_BUTTON_ID, 2);
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, 3);
        for (uint64_t button : {fixture.cancel, fixture.confirm}) {
            fixture.pointer(button + MENU_WIDGET_PARENT, fixture.modal);
            fixture.pointer(button + MENU_BUTTON_LISTENER, fixture.modal + 0xb8);
            require_choice(menu_legal_button(fixture.cpu, button), "identify both legal-link labels");
        }
        startup.menu_focus[GAME_MENU_FOCUS_EDITOR] = {};
        auto view = fixture.view();
        menu_capture_editor(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface);
        require_choice(view.screen && !strcmp(view.screen, "welcome"), "capture welcome legal links");
        for (unsigned slot : {MENU_EDITOR_PRIVACY, MENU_EDITOR_AGREEMENT})
            require_choice(view.focus.nodes[slot].target.selected_face && !view.focus.nodes[slot].corners,
                           "legal links use native label focus without green corners");
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, 4);
        require_choice(!menu_legal_button(fixture.cpu, fixture.confirm), "Accept retains normal button focus");
    }
    {
        dialog_fixture fixture;
        const uint64_t base = kGuestModules[3].base;
        fixture.pointer(0xe10, base + MENU_RFLIB_SKIP_NO);
        fixture.pointer(0x1010, base + MENU_RFLIB_SKIP_YES);
        fixture.pointer(fixture.modal + 0xb8, 0x1600);
        fixture.pointer(0x1600 + MENU_LISTENER_RELEASE, kGuestModules[2].base + MENU_CONFIRM_RELEASE);
        for (uint64_t button : {fixture.cancel, fixture.confirm})
            fixture.pointer(button + MENU_BUTTON_LISTENER, fixture.modal + 0xb8);
        startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {};
        auto view = fixture.view();
        menu_capture_confirmation(fixture.cpu, &view, fixture.surface, fixture.surface);
        require_choice(view.screen && !strcmp(view.screen, "skip-base-game"), "onboarding confirmation recognition");
        require_choice(view.focus.group == GAME_MENU_FOCUS_CONFIRMATION && view.focus.selected == 2 &&
                       view.target_count == 1 && view.targets[0].widget == fixture.confirm,
                       "Yes starts selected and accepts A");
        startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {view.input_owner, 1};
        view = fixture.view();
        menu_capture_confirmation(fixture.cpu, &view, fixture.surface, fixture.surface);
        require_choice(view.focus.selected == 1 && view.focus.nodes[1].right == 2 && view.focus.nodes[2].left == 1 &&
                       view.target_count == 1 && view.targets[0].widget == fixture.cancel,
                       "No retains focus with horizontal navigation");
        fixture.memory[fixture.confirm + MENU_WIDGET_DISABLED] = 1;
        view = fixture.view();
        menu_capture_confirmation(fixture.cpu, &view, fixture.surface, fixture.surface);
        require_choice(!view.target_count, "incomplete title confirmation cannot activate a stale choice");
    }
    {
        dialog_fixture fixture;
        fixture.widget(fixture.modal, DIALOG_PAUSE_TYPE, fixture.manager);
        fixture.pointer(fixture.modal + 0x10, 0x1440);
        fixture.pointer(0x1440 + 16, fixture.list);
        fixture.pointer(0x1440 + 8, fixture.modal + 8);
        fixture.integer(fixture.list + MENU_BUTTON_ID, DIALOG_PAUSE_BUTTONS_ID);
        fixture.integer(fixture.cancel + MENU_BUTTON_ID, DIALOG_PAUSE_DANGER_ROOM_EXIT_ID);
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, DIALOG_PAUSE_RESUME_ID);
        startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {};

        auto view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, fixture.modal, fixture.surface, fixture.surface);
        const unsigned resume_slot = view.focus.selected;
        const unsigned exit_slot = view.focus.nodes[resume_slot].left;
        require_choice(view.focus.group == GAME_MENU_FOCUS_PAUSE &&
                       view.focus.nodes[resume_slot].target.widget == fixture.confirm && exit_slot &&
                       view.focus.nodes[exit_slot].target.widget == fixture.cancel &&
                       view.focus.nodes[exit_slot].right == resume_slot,
                       "Endless Zone pause goes directly between Resume and Save and Exit");

        startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {view.input_owner, exit_slot};
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, fixture.modal, fixture.surface, fixture.surface);
        bool exit_action = false;
        for (unsigned i = 0; i < view.target_count; ++i) {
            const auto &target = view.targets[i];
            if (target.button == GAME_MENU_A && target.widget == fixture.cancel) exit_action = true;
        }
        require_choice(exit_action, "A activates the native Endless Zone pause exit action when focused");
    }
    static constexpr unsigned handlers[][2] = {
        {DIALOG_EXIT_CANCEL, DIALOG_EXIT_CONFIRM},
        {DIALOG_LEAVE_CANCEL, DIALOG_LEAVE_CONFIRM},
        {DIALOG_RESTART_CANCEL, DIALOG_RESTART_CONFIRM},
        {DIALOG_DANGER_ROOM_CANCEL, DIALOG_DANGER_ROOM_RETIRE},
        {DIALOG_JOUST_CANCEL, DIALOG_JOUST_FORFEIT},
        {DIALOG_RIFT_CANCEL, DIALOG_RIFT_FORFEIT},
        {DIALOG_RIFT_PERK_REPICK, DIALOG_RIFT_PERK_CONTINUE},
        {DIALOG_PERK_REPICK, DIALOG_PERK_CONTINUE},
        {DIALOG_STREAK_CANCEL, DIALOG_STREAK_RESTART},
        {DIALOG_TUTORIAL_SKIP, DIALOG_TUTORIAL_PLAY},
    };
    for (unsigned i = 0; i < _countof(handlers); ++i) {
        dialog_fixture fixture;
        fixture.pointer(0xe10, kGuestModules[2].base + handlers[i][0]);
        fixture.pointer(0x1010, kGuestModules[2].base + handlers[i][1]);
        auto view = fixture.view();
        require_choice(menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                       fixture.surface, fixture.surface), "recognized handler pair");
        check_choice(view, handlers[i][0] == DIALOG_TUTORIAL_SKIP ? 2 : 1);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {view.input_owner, 2};
        view = fixture.view();
        menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal, fixture.surface, fixture.surface);
        check_choice(view, 2);
        fixture.memory[fixture.modal + DIALOG_LAYOUT_DIRTY] = 1;
        view = fixture.view();
        require_choice(!menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                        fixture.surface, fixture.surface), "wait for native layout");
    }
    {
        dialog_fixture fixture;
        fixture.pointer(0xe10, kGuestModules[2].base + DIALOG_PERK_CONTINUE);
        fixture.pointer(0x1010, kGuestModules[2].base + DIALOG_PERK_REPICK);
        auto view = fixture.view();
        require_choice(menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                       fixture.surface, fixture.surface) &&
                       view.target_count == 1 && view.targets[0].widget == fixture.confirm &&
                       view.focus.nodes[1].left == 2 && view.focus.nodes[2].right == 1,
                       "Repick starts selected and navigation follows the on-screen order");
        fixture.pointer(0xe10, kGuestModules[2].base + DIALOG_STREAK_RESTART);
        view = fixture.view();
        require_choice(!menu_capture_game_confirmation(fixture.cpu, &view, fixture.modal,
                                                        fixture.surface, fixture.surface),
                       "unrelated native actions cannot form a confirmation");
    }
    {
        dialog_fixture fixture;
        constexpr uint64_t room = 0x1800;
        fixture.widget(room, DANGER_ROOM_TYPE, fixture.manager);
        fixture.pointer(fixture.modal + MENU_WIDGET_PARENT, room);
        fixture.pointer(room + DANGER_ROOM_RESULTS, fixture.modal);
        fixture.integer(fixture.cancel + MENU_BUTTON_ID, DANGER_ROOM_LEAVE_ID);
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, DANGER_ROOM_START_ID);
        auto view = fixture.view();
        require_choice(menu_capture_danger_room(fixture.cpu, &view, room, fixture.surface, fixture.surface),
                       "capture the visible Endless Zone panel even when the room is in card state");
        const unsigned start = view.focus.selected, leave = view.focus.nodes[start].left;
        require_choice(!strcmp(view.screen, "danger-room-results") && view.input_owner == fixture.modal &&
                       view.modal && view.target_count == 1 && view.targets[0].widget == fixture.confirm &&
                       leave && view.focus.nodes[leave].right == start && view.targets[0].selected_face,
                       "Start owns A and Left selects the native leave button");
        startup.menu_focus[GAME_MENU_FOCUS_DANGER_ROOM] = {fixture.modal, leave};
        view = fixture.view();
        menu_capture_danger_room(fixture.cpu, &view, room, fixture.surface, fixture.surface);
        require_choice(view.target_count == 1 && view.targets[0].widget == fixture.cancel,
                       "A follows the selected leave button");
        fixture.memory[fixture.modal + DIALOG_LAYOUT_DIRTY] = 1;
        view = fixture.view();
        menu_capture_danger_room(fixture.cpu, &view, room, fixture.surface, fixture.surface);
        require_choice(view.input_owner == fixture.modal && view.target_count == 0,
                       "the opening animation keeps input away from the underlying cards");
        fixture.memory[fixture.modal + MENU_WIDGET_VISIBLE] = 0;
        fixture.integer(room + DANGER_ROOM_STATE, 1);
        view = fixture.view();
        menu_capture_danger_room(fixture.cpu, &view, room, fixture.surface, fixture.surface);
        require_choice(view.input_owner == room && !startup.menu_focus[GAME_MENU_FOCUS_DANGER_ROOM].owner,
                       "closing the panel clears its remembered focus");
        fixture.memory[fixture.modal + MENU_WIDGET_VISIBLE] = 1;
        fixture.memory[fixture.modal + DIALOG_LAYOUT_DIRTY] = 0;
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, DANGER_ROOM_NEW_GAME_ID);
        view = fixture.view();
        menu_capture_danger_room(fixture.cpu, &view, room, fixture.surface, fixture.surface);
        require_choice(view.target_count == 1 && view.targets[0].widget == fixture.confirm,
                       "alternate native start ID receives default focus on re-entry");
    }
    {
        dialog_fixture fixture;
        constexpr uint64_t award = 0x1800;
        fixture.widget(award, DIALOG_AWARD_TYPE, fixture.manager);
        fixture.pointer(award + DIALOG_AWARD_PANEL, fixture.modal);
        fixture.integer(fixture.cancel + MENU_BUTTON_ID, DIALOG_AWARD_QUEST_LOG_ID);
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, DIALOG_AWARD_CONTINUE_ID);
        auto view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        check_choice(view, 2);
        require_choice(!strcmp(view.screen, "level-award") && view.targets[0].widget == fixture.confirm,
                       "Level Objectives starts on Continue");
        fixture.integer(fixture.confirm + MENU_BUTTON_ID, DIALOG_AWARD_ALTERNATE_CONTINUE_ID);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {award, 1};
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        check_choice(view, 1);
        require_choice(view.targets[0].widget == fixture.cancel, "Quest Log receives A when selected");
        fixture.memory[fixture.cancel + MENU_WIDGET_VISIBLE] = 0;
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        require_choice(view.focus.group != GAME_MENU_FOCUS_GAME_DIALOG, "hidden Quest Log is not a choice");

        constexpr uint64_t exit_to_map = 0x1a00, zen_garden = 0x1c00;
        fixture.memory[fixture.cancel + MENU_WIDGET_VISIBLE] = 1;
        fixture.widget(exit_to_map, MENU_BUTTON_TYPE, fixture.list, 20, 500, 90, 100);
        fixture.widget(zen_garden, MENU_BUTTON_TYPE, fixture.list, 120, 500, 60, 100);
        fixture.integer(exit_to_map + MENU_BUTTON_ID, DIALOG_AWARD_EXIT_TO_MAP_ID);
        fixture.integer(zen_garden + MENU_BUTTON_ID, DIALOG_AWARD_ZEN_GARDEN_ID);
        fixture.pointer(0x1420 + 8, 0x1440);
        fixture.pointer(0x1440 + 16, exit_to_map);
        fixture.pointer(0x1440 + 8, 0x1460);
        fixture.pointer(0x1460 + 16, zen_garden);
        fixture.pointer(0x1460 + 8, fixture.list + 8);
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        require_choice(view.targets[0].widget == fixture.confirm, "New Plant starts on Next Level");
        const auto &nodes = view.focus.nodes;
        const unsigned next_slot = view.focus.selected;
        const unsigned quest_slot = nodes[next_slot].left;
        const unsigned zen_slot = nodes[quest_slot].left;
        const unsigned map_slot = nodes[zen_slot].left;
        require_choice(nodes[quest_slot].target.widget == fixture.cancel &&
                       nodes[zen_slot].target.widget == zen_garden && nodes[map_slot].target.widget == exit_to_map &&
                       nodes[map_slot].right == zen_slot && nodes[zen_slot].right == quest_slot &&
                       nodes[quest_slot].right == next_slot, "all four award controls link in screen order");
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {award, zen_slot};
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        require_choice(view.target_count == 1 && view.targets[0].widget == zen_garden &&
                       view.targets[0].button == GAME_MENU_A, "Zen Garden receives A when selected");

        fixture.memory[zen_garden + MENU_WIDGET_DISABLED] = 1;
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {award, map_slot};
        view = fixture.view();
        menu_capture_game_dialog(fixture.cpu, &view, 0, award, fixture.surface, fixture.surface);
        require_choice(view.target_count == 1 && view.targets[0].widget == exit_to_map &&
                       view.targets[0].button == GAME_MENU_A &&
                       view.focus.nodes[map_slot].right == quest_slot && view.focus.nodes[quest_slot].left == map_slot,
                       "Exit to Map receives A and skips unavailable Zen Garden");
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
    puts("PASS: onboarding, pause confirmations, Endless Zone, tutorial, awards, Store and Zen dialog choices");
    return 0;
}
