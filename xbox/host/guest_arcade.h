/* Controller navigation for the native Arcade Box. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_ARCADE_H
#define PVZ2_GUEST_ARCADE_H

enum {
    ARCADE_HUB_TYPE = 0x24324e0, ARCADE_HUB_ROW_TYPE = 0x23854e0,
    ARCADE_MODE_TYPE = 0x23c6530, ARCADE_CARD_TYPE = 0x24d4bf0, ARCADE_PERK_TYPE = 0x249caf0,
    ARCADE_POWER_BUTTON_TYPE = 0x23ba740, ARCADE_PREFAB = 0xe8, ARCADE_MODE_ITEMS = 0x1e8,
    ARCADE_SET_FOCUS = 0x6861f4, ARCADE_HUB_PLANT = 0x1f0,
    ARCADE_TOOLTIP_TYPE = 0x23872e0, ARCADE_HUB_UPDATE = 0xda489c, ARCADE_UPDATE_PARENT = 0x81c60c,
};

static void arcade_update_hub(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    // Retain the base widget update and leave the plant beside the controller's row.
    if (startup.arcade_focus_owner && x[0] == startup.arcade_focus_owner &&
        startup_current_thread(cpu) == &startup.main_thread) {
        const unsigned long long args[] = {x[0]};
        if (!startup_guest_callback(cpu, kGuestModules[2].base + ARCADE_UPDATE_PARENT, args, 1)) {
            cpu_u64(cpu, SNX_CPU_PC, x[30]);
            return;
        }
    }
    ((void (*)(void *, unsigned long long))startup.arcade_native_hub_update)(cpu, pc);
}

static void arcade_show_focus(void *cpu, const game_menu_view &view, unsigned selected)
{
    const uint64_t entry = kGuestModules[2].base + ARCADE_SET_FOCUS;
    if (!startup.arcade_native_hub_update || !startup_has_code(entry)) return;
    for (unsigned i = 0; i < view.row_count; ++i) {
        const uint64_t widget = view.rows[i].widget;
        const uint64_t marker = menu_read_pointer(cpu, widget + ARCADE_HUB_PLANT);
        if (!marker || menu_flag(cpu, marker, MENU_WIDGET_VISIBLE) == (i == selected)) continue;
        const unsigned long long args[] = {widget, i == selected};
        if (startup_guest_callback(cpu, entry, args, 2)) return;
    }
    startup.arcade_focus_owner = view.owner;
}

static void arcade_capture_hub(void *cpu, game_menu_view *view, uint64_t prefab,
                               const int32_t *source, const int32_t *dest)
{
    const uint64_t list = menu_hot_widget(cpu, prefab, "MiniGameListInnerScrollArea");
    if (!menu_has_type(cpu, list, MENU_HOT_LIST_TYPE)) return;
    const uint64_t scroll = menu_read_pointer(cpu, list + MENU_WIDGET_PARENT);
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget) return;
    const bool plant_focus = startup.arcade_native_hub_update &&
        startup_has_code(kGuestModules[2].base + ARCADE_SET_FOCUS);
    const uint64_t end = list + 8;
    uint64_t link = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < GAME_MENU_ROWS && link && link != end; ++i, link = menu_read_pointer(cpu, link + 8)) {
        const uint64_t row_widget = menu_read_pointer(cpu, link + 16);
        if (!menu_has_type(cpu, row_widget, ARCADE_HUB_ROW_TYPE)) continue;
        const uint64_t button = menu_find_child(cpu, row_widget, MENU_BUTTON_TYPE, -1);
        auto action = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
        if (!action.enabled) continue;
        action.hide_prompt = plant_focus;
        auto &row = view->rows[view->row_count++];
        row.id = row.widget = row_widget;
        row.bounds = action.bounds;
        row.action = action;
    }
    view->selection_group = GAME_MENU_LIST_ARCADE_HUB;
    view->corner_focus = !plant_focus;
}

static uint64_t arcade_power_button(void *cpu, uint64_t parent, unsigned depth)
{
    if (!parent) return 0;
    if (menu_has_type(cpu, parent, ARCADE_POWER_BUTTON_TYPE)) return parent;
    if (!depth) return 0;
    const uint64_t end = parent + 8;
    uint64_t link = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 16 && link && link != end; ++i, link = menu_read_pointer(cpu, link + 8)) {
        const uint64_t child = menu_read_pointer(cpu, link + 16);
        if (!child || menu_read_pointer(cpu, child + MENU_WIDGET_PARENT) != parent) continue;
        if (const uint64_t button = arcade_power_button(cpu, child, depth - 1)) return button;
    }
    return 0;
}

static void arcade_capture_card(void *cpu, game_menu_view *view, uint64_t card, const uint64_t *buttons,
                                unsigned count, const int32_t *source, const int32_t *dest)
{
    game_menu_rect bounds;
    if (!card || !menu_widget_rect(cpu, card, view->manager, &bounds)) return;
    const unsigned first = view->row_count;
    for (unsigned i = 0; i < count && view->row_count < GAME_MENU_ROWS; ++i) {
        auto action = menu_control(cpu, view, buttons[i], GAME_MENU_A, source, dest);
        if (!action.enabled) continue;
        action.hide_prompt = 1;
        auto &row = view->rows[view->row_count++];
        row.id = action.widget;
        row.widget = card;
        row.action = action;
        row.level = true;
        row.bounds = action.bounds;
        if (count > 1) {
            row.bounds.y += row.bounds.h * 0.35f;
            row.bounds.h *= 0.65f;
        }
        row.action.anchor_bounds = row.bounds;
    }
    if (view->row_count == first && first < GAME_MENU_ROWS) {
        auto &row = view->rows[view->row_count++];
        row.id = row.widget = card;
        row.bounds = menu_surface_bounds(bounds, source, dest);
    }
}

static void arcade_capture_levels(void *cpu, game_menu_view *view, uint64_t mode, uint64_t prefab,
                                  const int32_t *source, const int32_t *dest)
{
    const uint64_t list = menu_hot_widget(cpu, prefab, "MiniGameListInnerScrollArea");
    const uint64_t scroll = list ? menu_read_pointer(cpu, list + MENU_WIDGET_PARENT) : 0;
    if (!menu_has_type(cpu, scroll, MENU_SCROLL_TYPE) ||
        menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT) != list) return;
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget) return;

    const uint64_t endless = menu_hot_widget(cpu, prefab, "EndlessModeButton");
    const uint64_t endless_card = endless ? menu_read_pointer(cpu, endless + MENU_WIDGET_PARENT) : 0;
    const uint64_t end = list + 8;
    uint64_t link = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < GAME_MENU_ROWS && link && link != end; ++i, link = menu_read_pointer(cpu, link + 8)) {
        const uint64_t card = menu_read_pointer(cpu, link + 16);
        if (!menu_has_type(cpu, card, ARCADE_CARD_TYPE)) continue;
        if (card == endless_card) {
            arcade_capture_card(cpu, view, card, &endless, 1, source, dest);
            continue;
        }
        const uint64_t body = menu_find_child(cpu, card, ARCADE_CARD_TYPE, -1);
        if (!body) continue;
        uint64_t buttons[8];
        unsigned count = 0;
        const uint64_t body_end = body + 8;
        uint64_t child = menu_read_pointer(cpu, body_end + 8);
        for (unsigned j = 0; j < 32 && child && child != body_end; ++j, child = menu_read_pointer(cpu, child + 8)) {
            const uint64_t button = menu_read_pointer(cpu, child + 16);
            if (!menu_has_type(cpu, button, MENU_HOT_BUTTON_TYPE)) continue;
            buttons[count++] = button;
            if (count == sizeof buttons / sizeof *buttons) break;
        }
        if (count) arcade_capture_card(cpu, view, card, buttons, count, source, dest);
    }

    uint64_t items;
    const unsigned count = map_vector_size(cpu, mode + ARCADE_MODE_ITEMS, 8, GAME_MENU_ROWS, &items);
    const unsigned perk_buttons[] = {GAME_MENU_Y, GAME_MENU_X, GAME_MENU_LT};
    unsigned perk = 0;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t item = menu_read_pointer(cpu, items + i * 8);
        if (perk < sizeof perk_buttons / sizeof *perk_buttons && menu_has_type(cpu, item, ARCADE_PERK_TYPE)) {
            const uint64_t root = menu_hot_root_widget(cpu, menu_read_pointer(cpu, item + ARCADE_PREFAB));
            const uint64_t button = arcade_power_button(cpu, root, 3);
            menu_register_control(view, menu_control(cpu, view, button, perk_buttons[perk++], source, dest), view->surface);
        }
    }
    if (!view->row_count) return;

    const auto &selection = startup.menu_selections[GAME_MENU_LIST_ARCADE_LEVELS];
    unsigned selected = game_menu_row_index(view, selection.widget == mode ? selection.selected : 0);
    if (selected == view->row_count || !game_menu_contains(view->viewport, view->rows[selected].bounds)) {
        selected = 0;
        float best = INFINITY;
        uint64_t last_card = 0;
        for (unsigned i = 0; i < view->row_count; ++i) {
            const uint64_t card = view->rows[i].widget;
            if (card == last_card) continue;
            last_card = card;
            game_menu_rect bounds;
            if (!menu_widget_rect(cpu, card, view->manager, &bounds)) continue;
            bounds = menu_surface_bounds(bounds, source, dest);
            const float distance = fabsf(bounds.x + bounds.w / 2 - view->viewport.x - view->viewport.w / 2);
            if (distance < best) {
                best = distance;
                selected = i;
            }
        }
    }
    view->selection_group = GAME_MENU_LIST_ARCADE_LEVELS;
    view->preferred_row = view->rows[selected].id;
    view->corner_focus = 1;

    const uint64_t reward = arcade_power_button(cpu, view->rows[selected].widget, 2);
    menu_register_control(view, menu_control(cpu, view, reward, GAME_MENU_VIEW, source, dest), view->viewport);
}

static bool menu_capture_arcade(void *cpu, game_menu_view *view, uint64_t modal,
                                const int32_t *source, const int32_t *dest)
{
    const uint64_t mode = menu_find_child(cpu, view->manager, ARCADE_MODE_TYPE, -1);
    const uint64_t hub = menu_find_child(cpu, view->manager, ARCADE_HUB_TYPE, -1);
    const uint64_t owner = mode ? mode : hub;
    if (!owner) return false;
    const uint64_t prefab = menu_read_pointer(cpu, owner + ARCADE_PREFAB);
    const uint64_t root = menu_hot_root_widget(cpu, prefab);
    if (!root || !menu_flag(cpu, root, MENU_WIDGET_VISIBLE)) return false;
    if (mode) {
        const uint64_t tooltip = menu_find_child(cpu, view->manager, ARCADE_TOOLTIP_TYPE, -1);
        const uint64_t contents = tooltip ? menu_read_pointer(cpu, tooltip + ARCADE_PREFAB) : 0;
        const uint64_t layer = menu_hot_widget(cpu, contents, "TouchLayer");
        auto back = menu_control(cpu, view, layer, GAME_MENU_B, source, dest);
        if (back.enabled) {
            back.hide_prompt = true;
            view->screen = "arcade-power-info";
            view->owner = view->input_owner = tooltip;
            view->modal = 1;
            menu_register_control(view, back, view->surface);
            return true;
        }
    }
    // The hub's modal root stays installed while the mode screen covers it.
    if (modal && modal != root && (!mode || menu_flag(cpu, modal, MENU_WIDGET_VISIBLE))) return false;
    view->screen = mode ? "arcade-levels" : "arcade";
    view->owner = view->input_owner = owner;
    view->modal = 1;
    const uint64_t close = menu_hot_widget(cpu, prefab, "CloseButton");
    menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
    if (mode) arcade_capture_levels(cpu, view, mode, prefab, source, dest);
    else arcade_capture_hub(cpu, view, prefab, source, dest);
    return true;
}

static bool menu_update_arcade(void *cpu, const game_menu_view &view, game_menu_intent intent,
                               game_menu_selection *selection)
{
    selection->widget = view.input_owner;
    selection->selected = view.preferred_row;
    if (!intent.adjust) return true;
    const unsigned current = game_menu_row_index(&view, view.preferred_row);
    const uint64_t next = game_menu_step(&view, view.preferred_row, intent.adjust);
    const unsigned selected = game_menu_row_index(&view, next);
    if (current == selected || selected == view.row_count) return true;
    selection->selected = next;
    startup.menu_activity = 1;
    if (current < view.row_count && view.rows[current].widget == view.rows[selected].widget) return true;
    game_menu_rect card, viewport;
    if (!menu_widget_rect(cpu, view.rows[selected].widget, view.manager, &card) ||
        !menu_widget_rect(cpu, view.scroll_widget, view.manager, &viewport)) return true;
    const float delta = card.x + card.w / 2 - viewport.x - viewport.w / 2;
    return menu_scroll_by(cpu, view.scroll_widget, 0, roundf(delta));
}

#endif
