/* Controller input for the native endless-mode card screen. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_DANGER_ROOM_H
#define PVZ2_GUEST_DANGER_ROOM_H

enum {
    DANGER_ROOM_TYPE = 0x248f7f0,
    DANGER_ROOM_STATE = 0xd4, DANGER_ROOM_PICK_CARD = 0,
    DANGER_ROOM_CARDS = 0x1c0, DANGER_ROOM_ACCEPT = 0x228, DANGER_ROOM_REVEAL = 0x230,
    DANGER_ROOM_RESULTS = 0x238,
    DANGER_ROOM_NEW_GAME_ID = 0, DANGER_ROOM_START_ID = 1,
    DANGER_ROOM_LEAVE_ID = 2, DANGER_ROOM_SAVE_QUIT_ID = 4,
    DANGER_CARD_TYPE = 0x248f7d0, DANGER_CARD_RECT = 0x20,
    DANGER_CARD_SELECTED = 0x34, DANGER_CARD_FACE_DOWN = 0x36,
};

static bool menu_capture_danger_room_results(void *cpu, game_menu_view *view, uint64_t panel,
                                             const int32_t *source, const int32_t *dest)
{
    game_menu_rect bounds;
    if (!menu_has_type(cpu, panel, MENU_CONFIRM_TYPE) ||
        !menu_widget_rect(cpu, panel, view->manager, &bounds, 1)) return false;

    view->owner = view->input_owner = panel;
    view->screen = "danger-room-results";
    view->modal = 1;
    if (menu_flag(cpu, panel, DIALOG_LAYOUT_DIRTY)) return true;

    const uint64_t list = menu_read_pointer(cpu, panel + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, list, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, list + MENU_WIDGET_PARENT) != panel) return true;

    // These are the native button-list IDs, including the shared leave action.
    constexpr struct { int id; const char *name; } actions[] = {
        {DANGER_ROOM_START_ID, "start"}, {DANGER_ROOM_NEW_GAME_ID, "new-game"},
        {DANGER_ROOM_LEAVE_ID, "leave"}, {DANGER_ROOM_SAVE_QUIT_ID, "save-quit"},
    };
    unsigned slots[_countof(actions)], count = 0;
    view->focus.group = GAME_MENU_FOCUS_DANGER_ROOM;
    for (unsigned i = 0; i < _countof(actions); ++i) {
        const int id = actions[i].id;
        auto widget = menu_find_child(cpu, list, MENU_BUTTON_TYPE, id);
        if (!widget) widget = menu_find_child(cpu, list, MENU_HOT_BUTTON_TYPE, id);
        const auto target = menu_control(cpu, view, widget, GAME_MENU_A, source, dest);
        if (!target.enabled || !game_menu_contains(view->surface, target.bounds)) continue;
        const unsigned slot = i + 1;
        menu_focus_node(view, slot, target, 0, 0, 0, 0, false, 0, actions[i].name);
        slots[count++] = slot;
    }
    if (!count) return true;
    view->focus.default_slot = slots[0];
    auto &nodes = view->focus.nodes;
    std::sort(slots, slots + count, [&](unsigned a, unsigned b) {
        return nodes[a].target.bounds.x < nodes[b].target.bounds.x;
    });
    for (unsigned i = 1; i < count; ++i) {
        nodes[slots[i - 1]].right = slots[i];
        nodes[slots[i]].left = slots[i - 1];
    }
    menu_capture_focus(view, view->surface);
    return true;
}

static bool menu_capture_danger_room(void *cpu, game_menu_view *view, uint64_t room,
                                     const int32_t *source, const int32_t *dest)
{
    const uint64_t panel = menu_read_pointer(cpu, room + DANGER_ROOM_RESULTS);
    if (menu_capture_danger_room_results(cpu, view, panel, source, dest)) return true;
    startup.menu_focus[GAME_MENU_FOCUS_DANGER_ROOM] = {};

    game_menu_rect room_bounds;
    if (!menu_widget_rect(cpu, room, view->manager, &room_bounds, 1)) return false;
    view->owner = view->input_owner = room;
    view->modal = 1;
    view->screen = "danger-room";
    view->selection_group = GAME_MENU_LIST_DANGER_ROOM;
    view->viewport = view->surface;
    if (menu_read_int(cpu, room + DANGER_ROOM_STATE) != DANGER_ROOM_PICK_CARD) return true;

    const uint64_t pause = map_hud_widget(cpu, "UIPauseButton");
    game_menu_rect pause_bounds;
    if (gameplay_hud_visible(cpu, pause) &&
        gameplay_hud_bounds(cpu, pause, GAME_HUD_UI_ANCHORED_BOUNDS, &pause_bounds) &&
        gameplay_hud_hit(cpu, pause, pause_bounds)) {
        auto target = gameplay_hud_target(pause, GAME_MENU_MENU, menu_surface_bounds(pause_bounds, source, dest));
        target.anchor = GAME_MENU_BOARD_CORNER;
        menu_register_control(view, target, view->surface);
    }

    view->corner_focus = 1;
    uint64_t cards;
    const unsigned count = map_vector_size(cpu, room + DANGER_ROOM_CARDS, 8, 16, &cards);
    const auto accept = menu_control(cpu, view, menu_read_pointer(cpu, room + DANGER_ROOM_ACCEPT),
                                     GAME_MENU_A, source, dest);
    const auto reveal = menu_control(cpu, view, menu_read_pointer(cpu, room + DANGER_ROOM_REVEAL),
                                     GAME_MENU_A, source, dest);
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t card = menu_read_pointer(cpu, cards + 8 * i);
        if (!menu_has_type(cpu, card, DANGER_CARD_TYPE)) continue;
        int32_t rect[4];
        memcpy(rect, startup_host_ptr(cpu, card + DANGER_CARD_RECT), sizeof rect);
        const auto bounds = menu_surface_bounds({room_bounds.x + rect[0], room_bounds.y + rect[1],
                                                 (float)rect[2], (float)rect[3]}, source, dest);
        if (bounds.w <= 0 || bounds.h <= 0 || !game_menu_contains(view->viewport, bounds)) continue;
        auto &row = view->rows[view->row_count++];
        row.id = row.widget = card;
        row.bounds = bounds;
        if (menu_flag(cpu, card, DANGER_CARD_FACE_DOWN)) {
            // The guest positions its purchase button inside the offered card during the draw.
            if (reveal.enabled && game_menu_contains(bounds, reveal.bounds)) row.action = reveal;
        } else if (accept.enabled && menu_flag(cpu, card, DANGER_CARD_SELECTED)) {
            row.action = accept;
        } else {
            // These cards are drawn and hit-tested by the room itself.
            row.action = gameplay_hud_target(card, GAME_MENU_A, bounds);
        }
        row.action.selected_face = row.action.enabled && row.action.widget != card;
        row.action.hide_prompt = 1;
    }
    return true;
}

#endif
