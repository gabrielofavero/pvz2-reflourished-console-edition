/* Controller input for the native Reflourished Almanac. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_ALMANAC_H
#define PVZ2_GUEST_ALMANAC_H

enum {
    ALMANAC_WIDGET_TYPE = 0x23a3728, ALMANAC_CHOOSER_TYPE = 0x23a33d0,
    ALMANAC_PLANT_PAGE_TYPE = 0x2435070, ALMANAC_ZOMBIE_PAGE_TYPE = 0x2435838,
    ALMANAC_POWER_PAGE_TYPE = 0x2435410, ALMANAC_INFO_TYPE = 0x23b1830,
    ALMANAC_STATS_TYPE = 0x23b14f8, ALMANAC_DESCRIPTION_TYPE = 0x23b11c0,
    ALMANAC_PLANT_TYPE = 0x238e640, ALMANAC_ZOMBIE_TYPE = 0x238e970,
    ALMANAC_POWER_TYPE = 0x24d5760, ALMANAC_POWER_CARD_TYPE = 0x23b05d8,
    ALMANAC_PAGE = 0x190, ALMANAC_CATALOG_SCROLL = 0x1a0, ALMANAC_CLOSE = 0x1b0,
    ALMANAC_BUTTON_LISTENER = 0xb8, ALMANAC_BUTTON_RELEASE = 0x8356b4,
    ALMANAC_CHOOSER_PREVIEW = 0xc0, ALMANAC_CHOOSER_ENTRIES = 0xc8,
    ALMANAC_POWER_ENTRIES = 0xd8, ALMANAC_ENTRY_HANDLE = 0x190,
    ALMANAC_SELECT_ENTRY = 0x82e06c,
};

static uint64_t almanac_entry(void *cpu, const game_almanac_view &list, unsigned index)
{
    constexpr unsigned types[] = {0, ALMANAC_PLANT_TYPE, ALMANAC_ZOMBIE_TYPE, ALMANAC_POWER_TYPE};
    const uint64_t entry = menu_read_pointer(cpu, list.entries + index * 8);
    if (!menu_has_type(cpu, entry, types[list.tab]) ||
        menu_read_pointer(cpu, entry + MENU_WIDGET_PARENT) != list.content ||
        !menu_flag(cpu, entry, MENU_WIDGET_VISIBLE) || menu_flag(cpu, entry, MENU_WIDGET_DISABLED)) return 0;
    if (list.tab == GAME_MENU_ALMANAC_POWERS) return entry;
    return menu_read_int(cpu, entry + MENU_BUTTON_ID) == (int)index &&
           menu_read_pointer(cpu, entry + ALMANAC_ENTRY_HANDLE) ? entry : 0;
}

static void almanac_capture_controls(void *cpu, game_menu_view *view, unsigned tab,
                                     const int32_t *source, const int32_t *dest)
{
    const uint64_t root = view->owner;
    const uint64_t close = menu_read_pointer(cpu, root + ALMANAC_CLOSE);
    if (menu_has_type(cpu, close, MENU_BUTTON_TYPE) &&
        menu_read_pointer(cpu, close + MENU_WIDGET_PARENT) == root)
        menu_capture_button(cpu, view, close, GAME_MENU_B, root, ALMANAC_BUTTON_LISTENER,
                            ALMANAC_BUTTON_RELEASE, (uint32_t)-1, view->surface, source, dest);

    uint64_t tabs[3];
    for (unsigned i = 0; i < 3; ++i) tabs[i] = menu_find_child(cpu, root, MENU_BUTTON_TYPE, i);
    game_menu_rect strip = {};
    game_menu_rect first, last;
    if (tabs[0] && tabs[2] && menu_widget_rect(cpu, tabs[0], view->manager, &first) &&
        menu_widget_rect(cpu, tabs[2], view->manager, &last))
        strip = menu_surface_bounds({first.x, first.y, last.x + last.w - first.x, first.h}, source, dest);
    const unsigned active = tab - GAME_MENU_ALMANAC_PLANTS;
    for (unsigned side = 0; side < 2; ++side) {
        const unsigned next = (active + (side ? 1 : 2)) % 3;
        auto target = menu_native_button(cpu, view, tabs[next], side ? GAME_MENU_RB : GAME_MENU_LB,
                                         root + ALMANAC_BUTTON_LISTENER, ALMANAC_BUTTON_RELEASE, next,
                                         source, dest);
        if (strip.w > 0) {
            target.anchor_bounds = strip;
            target.anchor = side ? GAME_MENU_TAB_RIGHT : GAME_MENU_TAB_LEFT;
        }
        menu_register_control(view, target, view->surface);
    }
}

static bool menu_capture_almanac(void *cpu, game_menu_view *view, uint64_t modal,
                                 const int32_t *source, const int32_t *dest)
{
    const uint64_t root = menu_find_child(cpu, view->manager, ALMANAC_WIDGET_TYPE, -1);
    if (!root || (modal && modal != root)) return false;
    view->owner = view->input_owner = root;
    view->modal = 1;
    view->screen = "almanac";

    auto &list = view->almanac;
    const uint64_t page = menu_read_pointer(cpu, root + ALMANAC_PAGE);
    const uint64_t scroll = menu_read_pointer(cpu, root + ALMANAC_CATALOG_SCROLL);
    if (!menu_has_type(cpu, scroll, MENU_SCROLL_PVZ2_TYPE)) return true;
    list.content = menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT);
    if (!list.content || menu_read_pointer(cpu, list.content + MENU_WIDGET_PARENT) != scroll) return true;

    if (menu_has_type(cpu, page, ALMANAC_PLANT_PAGE_TYPE)) {
        list.tab = GAME_MENU_ALMANAC_PLANTS;
        view->screen = "almanac-plants";
    } else if (menu_has_type(cpu, page, ALMANAC_ZOMBIE_PAGE_TYPE)) {
        list.tab = GAME_MENU_ALMANAC_ZOMBIES;
        view->screen = "almanac-zombies";
    } else if (!page && menu_has_type(cpu, list.content, ALMANAC_POWER_PAGE_TYPE)) {
        list.tab = GAME_MENU_ALMANAC_POWERS;
        view->screen = "almanac-power-ups";
    } else return true;

    view->input_owner = list.content;
    almanac_capture_controls(cpu, view, list.tab, source, dest);
    game_menu_rect clip;
    if (!menu_widget_rect(cpu, scroll, view->manager, &clip)) return true;
    view->scroll_widget = scroll;
    view->viewport = game_menu_clip(menu_surface_bounds(clip, source, dest), view->surface);

    const bool powers = list.tab == GAME_MENU_ALMANAC_POWERS;
    uint64_t preview = 0;
    if (powers) {
        list.count = map_vector_size(cpu, list.content + ALMANAC_POWER_ENTRIES, 8, 4096, &list.entries);
        if (startup.almanac_power_page == list.content) preview = startup.almanac_power_card;
    } else {
        if (!menu_has_type(cpu, list.content, ALMANAC_CHOOSER_TYPE)) return true;
        list.count = map_vector_size(cpu, list.content + ALMANAC_CHOOSER_ENTRIES, 8, 4096, &list.entries);
        preview = menu_read_pointer(cpu, list.content + ALMANAC_CHOOSER_PREVIEW);
        const uint64_t info = menu_find_child(cpu, page, ALMANAC_INFO_TYPE, -1);
        const uint64_t holder = menu_find_child(cpu, info,
            list.tab == GAME_MENU_ALMANAC_PLANTS ? ALMANAC_STATS_TYPE : ALMANAC_DESCRIPTION_TYPE, -1);
        list.details_scroll = menu_find_child(cpu, holder, MENU_SCROLL_PVZ2_TYPE, -1);
        if (list.details_scroll)
            list.scroll_details = menu_read_float(cpu, list.details_scroll + MENU_SCROLL_MINIMUM + 4) <
                                  menu_read_float(cpu, list.details_scroll + MENU_SCROLL_MAXIMUM + 4);
    }

    // Match the preview handle so native touch selection and controller focus stay in sync.
    list.selected = list.count;
    for (unsigned i = 0; i < list.count; ++i) {
        const uint64_t entry = almanac_entry(cpu, list, i);
        if (!entry) continue;
        const uint64_t key = powers ? entry : menu_read_pointer(cpu, entry + ALMANAC_ENTRY_HANDLE);
        if (list.selected == list.count || key == preview) list.selected = i;
        if (key == preview) break;
    }
    if (list.selected == list.count) return true;
    const uint64_t entry = almanac_entry(cpu, list, list.selected);
    const uint64_t card = powers ? menu_find_child(cpu, entry, ALMANAC_POWER_CARD_TYPE, -1) : entry;
    game_menu_rect bounds;
    if (card && menu_widget_rect(cpu, card, view->manager, &bounds)) {
        view->rows[0].bounds = menu_surface_bounds(bounds, source, dest);
        view->rows[0].id = view->preferred_row = entry;
        view->row_count = 1;
        view->corner_focus = 1;
    }
    return true;
}

static bool menu_update_almanac(void *cpu, const game_menu_view &view, game_menu_intent intent)
{
    const auto &list = view.almanac;
    const bool powers = list.tab == GAME_MENU_ALMANAC_POWERS;
    const unsigned axis = list.tab == GAME_MENU_ALMANAC_ZOMBIES ? 1 : 0;
    const unsigned motion = powers || intent.adjust ? 0 : 1;
    const int direction = motion ? intent.step : intent.adjust;
    const uint64_t entry = view.preferred_row;
    if (entry && direction && view.scroll_widget) {
        const unsigned along = MENU_WIDGET_BOUNDS + motion * 4;
        const unsigned across = MENU_WIDGET_BOUNDS + (1 - motion) * 4;
        const int coordinate = menu_read_int(cpu, entry + along);
        const int line = menu_read_int(cpu, entry + across);
        int best = INT_MAX;
        unsigned index = list.selected;
        uint64_t next = 0;
        for (unsigned i = 0; i < list.count; ++i) {
            const uint64_t item = almanac_entry(cpu, list, i);
            if (!item || menu_read_int(cpu, item + across) != line) continue;
            const int distance = direction * (menu_read_int(cpu, item + along) - coordinate);
            if (distance <= 0 || distance >= best) continue;
            best = distance;
            index = i;
            next = item;
        }
        if (next) {
            if (powers) {
                startup.almanac_power_page = list.content;
                startup.almanac_power_card = next;
            } else {
                const uint64_t select = map_call_entry(ALMANAC_SELECT_ENTRY);
                if (!select) return true;
                const unsigned long long args[] = {list.content, index};
                if (startup_guest_callback_parallel(cpu, select, args, 2)) return false;
            }
            startup.menu_activity = 1;
            const unsigned origin = MENU_WIDGET_BOUNDS + axis * 4;
            const int start = menu_read_int(cpu, list.content + origin) + menu_read_int(cpu, next + origin);
            const int end = start + menu_read_int(cpu, next + origin + 8);
            const int extent = menu_read_int(cpu, view.scroll_widget + origin + 8);
            const int margin = 6;
            const int reveal = start < margin ? start - margin : end + margin > extent ? end + margin - extent : 0;
            return menu_scroll_by(cpu, view.scroll_widget, axis, (float)reveal);
        }
    }
    if (list.scroll_details && intent.right_scroll) {
        const float speed = 1.65f * menu_read_int(cpu, list.details_scroll + MENU_WIDGET_BOUNDS + 12);
        return menu_scroll_by(cpu, list.details_scroll, 1, intent.right_scroll * speed);
    }
    return true;
}

#endif
