/* Controller input for the native Store. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_STORE_H
#define PVZ2_GUEST_STORE_H

enum {
    STORE_TYPE = 0x23be790, STORE_GRID_TYPE = 0x23944f8,
    STORE_ITEM_TYPE = 0x24b8a30, STORE_BUNDLE_TYPE = 0x24b8e20,
    STORE_NAVIGATION_TYPE = 0x24b9628, STORE_PURCHASE_TYPE = 0x248efb0,
    STORE_SIMPLE_PURCHASE_TYPE = 0x249aec0,
    STORE_PREFAB = 0xe8, STORE_OFFER_GROUPS = 0x118, STORE_CATEGORY_LINKS = 0x130,
    STORE_MARKET_NAME = 0x1f8, STORE_CATEGORY_NAME = 0x210, STORE_TAB_ITEMS = 0x210,
    STORE_FIND_MARKET = 0xdd2e94, STORE_FIND_CLUSTER = 0xdd2f60, STORE_FIND_CATEGORY = 0xdd302c,
    STORE_MARKET_CLUSTERS = 0x38, STORE_CLUSTER_CATEGORIES = 0x18,
};

static unsigned store_active_tab(void *cpu, uint64_t store, unsigned count)
{
    const unsigned long long market_name[] = {store + STORE_MARKET_NAME};
    const unsigned long long category_name[] = {store + STORE_CATEGORY_NAME};
    const uint64_t market = menu_query(cpu, STORE_FIND_MARKET, market_name, 1);
    const uint64_t active = menu_query(cpu, STORE_FIND_CATEGORY, category_name, 1);
    if (!market || !active) return count;
    // Follow the same cluster and category order used to populate the header.
    uint64_t clusters;
    const unsigned cluster_count = map_vector_size(cpu, market + STORE_MARKET_CLUSTERS, 24, 128, &clusters);
    unsigned index = 0;
    for (unsigned i = 0; i < cluster_count && index < count; ++i) {
        const unsigned long long cluster_name[] = {clusters + i * 24};
        const uint64_t cluster = menu_query(cpu, STORE_FIND_CLUSTER, cluster_name, 1);
        if (!cluster) continue;
        uint64_t names;
        const unsigned size = map_vector_size(cpu, cluster + STORE_CLUSTER_CATEGORIES, 24, 128, &names);
        for (unsigned j = 0; j < size && index < count; ++j) {
            const unsigned long long name[] = {names + j * 24};
            const uint64_t category = menu_query(cpu, STORE_FIND_CATEGORY, name, 1);
            if (category == active) return index;
            if (category) ++index;
        }
    }
    return count;
}

static void store_capture_tabs(void *cpu, game_menu_view *view, uint64_t store, uint64_t instance,
                               const int32_t *source, const int32_t *dest)
{
    const uint64_t list = menu_hot_widget(cpu, instance, "CategoryButtonList");
    if (!menu_has_type(cpu, list, MENU_HOT_BUTTON_LIST_TYPE)) return;
    constexpr unsigned capacity = 16;
    uint64_t slots;
    const unsigned count = map_vector_size(cpu, list + STORE_TAB_ITEMS, 8, capacity, &slots);
    const unsigned active_index = store_active_tab(cpu, store, count);
    game_menu_target tabs[capacity] = {};
    unsigned visible = 0, active = capacity;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t tab = menu_read_pointer(cpu, slots + i * 8);
        if (!menu_has_type(cpu, tab, MENU_HOT_BUTTON_TYPE) ||
            menu_read_pointer(cpu, tab + MENU_WIDGET_PARENT) != list) continue;
        auto target = menu_control(cpu, view, tab, GAME_MENU_LB, source, dest);
        if (!target.enabled) continue;
        if (i == active_index) active = visible;
        tabs[visible++] = target;
    }
    if (visible < 2 || active >= visible) return;
    view->input_owner = tabs[active].widget;
    // Adjacent tabs can share a shelf. Its native scroll limits can return the
    // highlight to the previous tab after a successful tab press.
    unsigned page = active;
    if (startup.store_tab_owner == store) {
        for (unsigned i = 0; i < visible; ++i) {
            if (tabs[i].widget == startup.store_tab_requested) page = i;
        }
    }
    menu_register_dialog_tab(view, tabs[(page + visible - 1) % visible], false, tabs[0].bounds);
    menu_register_dialog_tab(view, tabs[(page + 1) % visible], true, tabs[visible - 1].bounds);
}

static void store_capture_rows(void *cpu, game_menu_view *view, uint64_t vector, uint64_t grid,
                               const int32_t *source, const int32_t *dest)
{
    uint64_t slots;
    const unsigned count = map_vector_size(cpu, vector, 8, 4096, &slots);
    for (unsigned i = 0; i < count && view->row_count < GAME_MENU_ROWS; ++i) {
        const uint64_t item = menu_read_pointer(cpu, slots + i * 8);
        const uint64_t base = kGuestModules[2].base;
        const uint64_t type = menu_read_pointer(cpu, item);
        if (type != base + STORE_ITEM_TYPE && type != base + STORE_BUNDLE_TYPE &&
            type != base + STORE_NAVIGATION_TYPE) continue;
        const uint64_t instance = menu_read_pointer(cpu, item + STORE_PREFAB);
        if (!menu_has_type(cpu, instance, MENU_HOT_FILE_TYPE)) continue;
        const unsigned long long args[] = {instance};
        const uint64_t card = menu_query(cpu, MENU_HOT_ROOT_WIDGET, args, 1);
        game_menu_rect bounds;
        if (!card || menu_read_pointer(cpu, card + MENU_WIDGET_PARENT) != grid ||
            !menu_widget_rect(cpu, card, view->manager, &bounds) || bounds.w > source[2] ||
            bounds.h > source[3] || game_menu_row_index(view, card) < view->row_count) continue;
        auto &row = view->rows[view->row_count++];
        row.id = card;
        row.widget = item;
        row.bounds = menu_surface_bounds(bounds, source, dest);
        if (view->collect_info_art && game_menu_clip(row.bounds, view->viewport).w > 0)
            menu_hide_info_art(view, menu_hot_widget(cpu, instance, "InfoButton"));
    }
}

static void store_capture_offer(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    if (!view->row_count) return;
    const auto &selection = startup.menu_selections[GAME_MENU_LIST_STORE];
    unsigned index = game_menu_row_index(view, selection.widget == view->input_owner ? selection.selected : 0);
    if (index == view->row_count || !game_menu_contains(view->viewport, view->rows[index].bounds)) {
        index = view->row_count;
        bool fully_visible = false;
        for (unsigned i = 0; i < view->row_count; ++i) {
            const auto &candidate = view->rows[i].bounds;
            const auto clip = game_menu_clip(candidate, view->viewport);
            if (clip.w * 2 < candidate.w || clip.h <= 0) continue;
            const bool whole = game_menu_contains(view->viewport, candidate);
            if (index == view->row_count || whole > fully_visible ||
                (whole == fully_visible && (candidate.x < view->rows[index].bounds.x ||
                 (candidate.x == view->rows[index].bounds.x && candidate.y < view->rows[index].bounds.y)))) {
                index = i;
                fully_visible = whole;
            }
        }
    }
    if (index == view->row_count) return;
    auto &row = view->rows[index];
    view->preferred_row = row.id;
    view->corner_focus = 1;
    const uint64_t instance = menu_read_pointer(cpu, row.widget + STORE_PREFAB);
    const uint64_t purchase = menu_hot_widget(cpu, instance, "PurchaseButton");
    const uint64_t navigation = menu_has_type(cpu, row.widget, STORE_NAVIGATION_TYPE) ?
        menu_find_child(cpu, row.id, MENU_HOT_BUTTON_TYPE, -1) : 0;
    const uint64_t primary = menu_has_type(cpu, purchase, STORE_PURCHASE_TYPE) ||
                             menu_has_type(cpu, purchase, STORE_SIMPLE_PURCHASE_TYPE) ||
                             menu_has_type(cpu, purchase, MENU_HOT_BUTTON_TYPE) ? purchase : navigation;
    auto buy = menu_control(cpu, view, primary, GAME_MENU_A, source, dest);
    if (buy.enabled && primary == purchase) {
        buy.selected_face = 1;
        buy.hide_prompt = 1;
    }
    if (game_menu_contains(view->viewport, buy.bounds)) menu_register_control(view, buy, view->viewport);
    const uint64_t info = menu_hot_widget(cpu, instance, "InfoButton");
    if (!menu_has_type(cpu, info, MENU_HOT_BUTTON_TYPE)) return;
    const auto details = menu_dialog_info(cpu, view, info, GAME_MENU_VIEW, source, dest);
    if (details.enabled) row.foreground[0] = {details.bounds, 1};
    menu_register_control(view, details, view->viewport);
}

static bool menu_capture_store(void *cpu, game_menu_view *view, uint64_t modal,
                               const int32_t *source, const int32_t *dest)
{
    const uint64_t store = menu_find_child(cpu, view->manager, STORE_TYPE, -1);
    if (!store) {
        startup.store_tab_owner = startup.store_tab_requested = 0;
        return false;
    }
    view->modal = 1;
    // A nested dialog owns the buttons until it closes. The shelf keeps its focus.
    if (modal && modal != store) {
        view->screen = "store-dialog";
        if (menu_has_type(cpu, modal, ZEN_PURCHASE_CONTENT_TYPE)) {
            startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
            const uint64_t close = menu_find_child(cpu, modal, MENU_HOT_BUTTON_TYPE, -1);
            const uint64_t buy = menu_find_child(cpu, modal, STORE_PURCHASE_TYPE, -1);
            menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
            auto price = menu_control(cpu, view, buy, GAME_MENU_A, source, dest);
            price.selected_face = price.hide_prompt = price.enabled;
            menu_register_control(view, price, view->surface);

            const uint64_t panel = menu_find_child(cpu, modal, ZEN_CARD_TYPE, -1);
            const uint64_t container = menu_find_child(cpu, panel, MENU_HOT_SCROLL_TYPE, -1);
            const uint64_t scroll = menu_find_child(cpu, container, MENU_SCROLL_TYPE, -1);
            menu_capture_scroll(cpu, view, scroll, source, dest);
            view->free_scroll = view->scroll_widget != 0;
            view->scroll_with_dpad = view->free_scroll;
        } else {
            menu_capture_shop_dialog(cpu, view, modal, source, dest, true);
            if (view->focus.group == GAME_MENU_FOCUS_NONE &&
                menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) && !menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY) &&
                std::none_of(view->targets, view->targets + view->target_count,
                             [](const game_menu_target &target) { return target.button == GAME_MENU_B; })) {
                // A Store price confirmation puts its X beside the price button list.
                const uint64_t close = menu_find_child(cpu, modal, MENU_BUTTON_TYPE, -1);
                menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest),
                                      view->surface);
            }
        }
        for (unsigned i = 0; i < view->target_count; ++i) view->targets[i].compact_prompt = 1;
        return true;
    }
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    view->screen = "store";
    view->owner = view->input_owner = store;
    view->selection_group = GAME_MENU_LIST_STORE;
    const uint64_t instance = menu_read_pointer(cpu, store + STORE_PREFAB);
    const uint64_t close = menu_hot_widget(cpu, instance, "BackButton");
    if (menu_has_type(cpu, close, MENU_HOT_BUTTON_TYPE))
        menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
    store_capture_tabs(cpu, view, store, instance, source, dest);

    const uint64_t grid = menu_hot_widget(cpu, instance, "StorePanelsHorizontalList");
    if (!menu_has_type(cpu, grid, STORE_GRID_TYPE)) return true;
    const uint64_t scroll = menu_read_pointer(cpu, grid + MENU_WIDGET_PARENT);
    if (!menu_has_type(cpu, scroll, MENU_SCROLL_TYPE) || menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT) != grid)
        return true;
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget) return true;

    // Each section owns a vector of offer adaptors. Only displayed cards belong to the live grid.
    uint64_t groups;
    const unsigned count = map_vector_size(cpu, store + STORE_OFFER_GROUPS, 24, 128, &groups);
    for (unsigned i = 0; i < count; ++i) store_capture_rows(cpu, view, groups + i * 24, grid, source, dest);
    store_capture_rows(cpu, view, store + STORE_CATEGORY_LINKS, grid, source, dest);
    store_capture_offer(cpu, view, source, dest);
    return true;
}

static bool menu_update_store(void *cpu, const game_menu_view &view, game_menu_intent intent,
                              game_menu_selection *selection)
{
    const unsigned current = game_menu_row_index(&view, view.preferred_row);
    selection->widget = view.input_owner;
    selection->selected = view.preferred_row;
    const bool horizontal = intent.adjust != 0;
    const int direction = horizontal ? intent.adjust : intent.step;
    if (!direction || current == view.row_count) return true;
    startup.store_tab_requested = 0;

    const auto &bounds = view.rows[current].bounds;
    const float tolerance = 3 * view.scale;
    unsigned next = current;
    float best = INFINITY, perpendicular = INFINITY;
    for (unsigned i = 0; i < view.row_count; ++i) {
        const auto &candidate = view.rows[i].bounds;
        const auto overlap = game_menu_clip(bounds, candidate);
        if (horizontal ? overlap.h <= 0 : overlap.w <= 0) continue;
        const float distance = direction * (horizontal ? candidate.x - bounds.x : candidate.y - bounds.y);
        if (distance <= tolerance || distance > best + tolerance) continue;
        const float cross = horizontal ? fabsf(candidate.y + candidate.h / 2 - bounds.y - bounds.h / 2) :
                                        fabsf(candidate.x + candidate.w / 2 - bounds.x - bounds.w / 2);
        if (distance < best - tolerance || cross < perpendicular - tolerance ||
            (fabsf(cross - perpendicular) <= tolerance && candidate.y < view.rows[next].bounds.y)) {
            best = distance;
            perpendicular = cross;
            next = i;
        }
    }
    if (next == current) return true;
    selection->selected = view.rows[next].id;
    startup.menu_activity = 1;
    const auto &card = view.rows[next].bounds;
    const float gutter = 16 * view.scale;
    const float left = card.x - view.viewport.x - gutter;
    const float right = card.x + card.w - view.viewport.x - view.viewport.w + gutter;
    const float delta = left < 0 ? floorf(left / view.scale) : right > 0 ? ceilf(right / view.scale) : 0;
    return menu_scroll_by(cpu, view.scroll_widget, 0, delta);
}

#endif
