/* Controller actions over the guest's live Thymed Event details. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_EVENT_DETAILS_H
#define PVZ2_GUEST_EVENT_DETAILS_H

enum {
    EVENT_DIALOG_TYPE = 0x24bf650, EVENT_PANE_TYPE = 0x23c1020, EVENT_PREFAB = 0xe8,
    EVENT_DIALOG_ENTRIES = 0x1a0, EVENT_DIALOG_ACTIVE_TRACK = 0x1d0, EVENT_ENTRY_TRACK = 0x48,
    EVENT_TAB_BUTTONS = 0x210, EVENT_PANE_ENTRY = 0x110,
    EVENT_PANE_SPINE = 0x1b0, EVENT_SPINE_TYPE = 0x24bd330, EVENT_SPINE_NODES = 0x110,
    EVENT_NODE_TYPE = 0x239d030, EVENT_NODE_STATE = 0x110, EVENT_NODE_READY = 1,
    EVENT_BASIC_DIALOG_TYPE = 0x24d3390,
};

static void event_capture_tabs(void *cpu, game_menu_view *view, uint64_t dialog, uint64_t instance,
                               const int32_t *source, const int32_t *dest)
{
    uint64_t entries;
    const unsigned count = map_vector_size(cpu, dialog + EVENT_DIALOG_ENTRIES, 8, GAME_MAP_EVENT_LIMIT, &entries);
    if (count < 2) return;
    const uint64_t list = menu_hot_widget(cpu, instance, "TabButtonList");
    if (!menu_has_type(cpu, list, MENU_HOT_BUTTON_LIST_TYPE)) return;
    uint64_t buttons;
    if (map_vector_size(cpu, list + EVENT_TAB_BUTTONS, 8, GAME_MAP_EVENT_LIMIT, &buttons) < count) return;

    const int track = menu_read_int(cpu, dialog + EVENT_DIALOG_ACTIVE_TRACK);
    unsigned selected = count;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t entry = menu_read_pointer(cpu, entries + i * 8);
        if (entry && menu_read_int(cpu, entry + EVENT_ENTRY_TRACK) == track) {
            selected = i;
            break;
        }
    }
    if (selected == count) return;

    game_menu_target tabs[GAME_MAP_EVENT_LIMIT] = {};
    game_menu_rect edges[2] = {};
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t widget = menu_read_pointer(cpu, buttons + i * 8);
        if (!menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE)) continue;
        tabs[i] = menu_control(cpu, view, widget, GAME_MENU_LB, source, dest);
        game_menu_rect bounds;
        if (!menu_widget_rect(cpu, widget, view->manager, &bounds)) continue;
        menu_extend_dialog_tabs(edges, menu_surface_bounds(bounds, source, dest), menu_hot_tab_right_trim);
    }
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned step = 1; step < count; ++step) {
            const unsigned i = (selected + (side ? step : count - step)) % count;
            const auto &target = tabs[i];
            if (!target.enabled) continue;
            menu_register_dialog_tab(view, target, side != 0, edges[side]);
            break;
        }
    }
}

static void event_capture_track(void *cpu, game_menu_view *view, uint64_t pane, unsigned track,
                                const int32_t *source, const int32_t *dest, bool popup_open)
{
    if (track >= GAME_MAP_EVENT_LIMIT) return;
    const uint64_t spine = menu_read_pointer(cpu, pane + EVENT_PANE_SPINE);
    if (!menu_has_type(cpu, spine, EVENT_SPINE_TYPE)) return;
    const uint64_t instance = menu_read_pointer(cpu, spine + EVENT_PREFAB);
    const uint64_t inner = menu_hot_widget(cpu, instance, "InnerScroll");
    if (!inner) return;
    const uint64_t scroll = menu_read_pointer(cpu, inner + MENU_WIDGET_PARENT);
    if (!scroll || menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT) != inner) return;
    if (!popup_open) {
        menu_capture_scroll(cpu, view, scroll, source, dest);
        if (!view->scroll_widget) return;
    }

    // The spine's node vector is populated from the live track, in level order.
    uint64_t nodes;
    const unsigned count = map_vector_size(cpu, spine + EVENT_SPINE_NODES, 8, GAME_MENU_ROWS, &nodes);
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t node = menu_read_pointer(cpu, nodes + i * 8);
        if (!menu_has_type(cpu, node, EVENT_NODE_TYPE)) continue;
        const uint64_t prefab = menu_read_pointer(cpu, node + EVENT_PREFAB);
        if (view->collect_info_art) menu_hide_info_art(view, menu_hot_widget(cpu, prefab, "InfoButton"));
        if (popup_open) continue;
        const uint64_t island = menu_hot_widget(cpu, prefab, "Island");
        game_menu_rect bounds;
        if (island && menu_widget_rect(cpu, island, view->manager, &bounds)) {
            // Frame the stage marker and grass at the top of the island artwork.
            bounds.x -= bounds.w * 0.05f;
            bounds.w *= 1.10f;
            bounds.y -= bounds.h * 0.16f;
            bounds.h *= 0.68f;
        } else {
            const uint64_t root = menu_hot_root_widget(cpu, prefab);
            if (!root || !menu_widget_rect(cpu, root, view->manager, &bounds)) continue;
        }
        auto &row = view->rows[view->row_count++];
        row.id = node;
        row.bounds = menu_surface_bounds(bounds, source, dest);
        row.level = true;
    }
    if (!view->row_count) return;

    view->selection_group = GAME_MENU_LIST_EVENT_FIRST + track;
    const auto &selection = startup.menu_selections[view->selection_group];
    unsigned index = game_menu_row_index(view, selection.widget == spine ? selection.selected : 0);
    if (index == view->row_count ||
        !game_menu_contains(view->viewport, view->rows[index].bounds)) {
        index = view->row_count;
        for (unsigned i = 0; i < view->row_count; ++i) {
            if (!game_menu_contains(view->viewport, view->rows[i].bounds)) continue;
            if (index == view->row_count) index = i;
            if (menu_read_int(cpu, view->rows[i].id + EVENT_NODE_STATE) == EVENT_NODE_READY) {
                index = i;
                break;
            }
        }
        if (index == view->row_count) index = 0;
    }
    const auto &row = view->rows[index];
    view->input_owner = spine;
    view->preferred_row = row.id;
    view->corner_focus = 1;

    const uint64_t prefab = menu_read_pointer(cpu, row.id + EVENT_PREFAB);
    const uint64_t info = menu_hot_widget(cpu, prefab, "InfoButton");
    menu_register_control(view, menu_dialog_info(cpu, view, info, GAME_MENU_VIEW, source, dest), view->viewport);
}

static bool menu_update_event_track(void *cpu, const game_menu_view &view, game_menu_intent intent,
                                    game_menu_selection *selection)
{
    selection->widget = view.input_owner;
    selection->selected = view.preferred_row;
    if (!intent.adjust) return true;
    const uint64_t next = game_menu_step(&view, view.preferred_row, intent.adjust);
    const unsigned index = game_menu_row_index(&view, next);
    if (next == view.preferred_row || index == view.row_count) return true;
    selection->selected = next;
    startup.menu_activity = 1;
    const auto &bounds = view.rows[index].bounds;
    const float gutter = 12 * view.scale;
    const float left = bounds.x - view.viewport.x - gutter;
    const float right = bounds.x + bounds.w - view.viewport.x - view.viewport.w + gutter;
    const float delta = left < 0 ? floorf(left / view.scale) : right > 0 ? ceilf(right / view.scale) : 0;
    return menu_scroll_by(cpu, view.scroll_widget, 0, delta);
}

static bool menu_capture_event_details(void *cpu, game_menu_view *view, uint64_t modal,
                                       const int32_t *source, const int32_t *dest)
{
    const uint64_t dialog = menu_find_child(cpu, view->manager, EVENT_DIALOG_TYPE, -1);
    if (!dialog) return false;
    const uint64_t instance = menu_read_pointer(cpu, dialog + EVENT_PREFAB);
    const bool popup_open = modal && modal != dialog && modal != menu_hot_root_widget(cpu, instance);
    if (popup_open) {
        const uint64_t popup = menu_find_child(cpu, view->manager, EVENT_BASIC_DIALOG_TYPE, -1);
        const uint64_t contents = popup ? menu_read_pointer(cpu, popup + EVENT_PREFAB) : 0;
        if (modal != menu_hot_root_widget(cpu, contents))
            return false;
        view->screen = "event-reward-info";
        view->owner = view->input_owner = modal;
        view->modal = 1;
        const uint64_t close = menu_hot_widget(cpu, contents, "DialogXButton");
        menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
        if (!view->collect_info_art) return true;
    } else {
        view->screen = "event-details";
        view->owner = view->input_owner = dialog;
        view->modal = 1;
        const uint64_t close = menu_hot_widget(cpu, instance, "CloseButton");
        menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
        event_capture_tabs(cpu, view, dialog, instance, source, dest);
    }

    const int track = menu_read_int(cpu, dialog + EVENT_DIALOG_ACTIVE_TRACK);
    const uint64_t end = view->manager + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 128 && node && node != end; ++i, node = menu_read_pointer(cpu, node + 8)) {
        const uint64_t pane = menu_read_pointer(cpu, node + 16);
        if (!menu_has_type(cpu, pane, EVENT_PANE_TYPE)) continue;
        const uint64_t entry = menu_read_pointer(cpu, pane + EVENT_PANE_ENTRY);
        if (!entry || menu_read_int(cpu, entry + EVENT_ENTRY_TRACK) != track) continue;
        const uint64_t contents = menu_read_pointer(cpu, pane + EVENT_PREFAB);
        const uint64_t info = menu_hot_widget(cpu, contents, "InfoButton");
        menu_hide_info_art(view, info);
        if (!popup_open) {
            const uint64_t play = menu_hot_widget(cpu, contents, "PlayButton");
            auto play_action = menu_control(cpu, view, play, GAME_MENU_A, source, dest);
            play_action.inline_glyph = GAME_MENU_INLINE_BUTTON;
            menu_register_control(view, play_action, view->surface);
            menu_register_control(view, menu_dialog_info(cpu, view, info, GAME_MENU_MENU, source, dest), view->surface);
        }
        event_capture_track(cpu, view, pane, (unsigned)track, source, dest, popup_open);
        break;
    }
    return true;
}

#endif
