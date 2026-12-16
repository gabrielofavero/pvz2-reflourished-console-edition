/* Controller mapping for the Reflourished 1.5.0 seed chooser. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_SEED_CHOOSER_H
#define PVZ2_GUEST_SEED_CHOOSER_H

enum {
    CHOOSER_BASE_TABLE = 0x23b7f60, CHOOSER_VISIBLE_FLAGS = 0x90, CHOOSER_STATE = 0x1a4,
    CHOOSER_ROSTER = 0x208, CHOOSER_BANK = 0x220, CHOOSER_CARD_SIZE = 0x40,
    CHOOSER_CARD_PACKET = 0x28, CHOOSER_CARD_STATE = 0x30,
    CHOOSER_SLOT_ARRIVING = 2, CHOOSER_SLOT_PLANT = 3, CHOOSER_SLOT_LOCK = 5, CHOOSER_PACKET_FLAGS = 0x1c0,
    CHOOSER_PACKET_HIGHLIGHT = 0x80, CHOOSER_PACKET_FIXED = 0x100000,
    CHOOSER_SCROLL = 0x240, CHOOSER_SCROLL_MAX = 0x244,
    CHOOSER_GRID = 0x318, CHOOSER_PANEL = 0x328,
    CHOOSER_BUTTON_ROCK = 0x248, CHOOSER_BUTTON_ZOMBIES = 0x250, CHOOSER_BUTTON_BUY = 0x258,
    CHOOSER_BUTTON_RENT_SLOT = 0x260, CHOOSER_BUTTON_RELOAD = 0x270,
    CHOOSER_BUTTON_FAVORITE = 0x278, CHOOSER_BUTTON_FAVORITES_FILTER = 0x280,
    CHOOSER_BUTTON_BUY_PLANT = 0x288, CHOOSER_BUTTON_RENT_PLANT = 0x290, CHOOSER_BUTTON_BOOST = 0x2a0,
    CHOOSER_GET_ORIGIN = 0xce6d84, CHOOSER_BANK_POSITION = 0x975598, CHOOSER_SHOW_PLANT = 0x97c844,
    CHOOSER_CHOOSE_PLANT = 0x977468, CHOOSER_TOUCH_DOWN = 0x978570, CHOOSER_TOUCH_UP = 0x9796f0,
    CHOOSER_TOGGLE_FAVORITE = 0x97b238, CHOOSER_FILTER_FAVORITES = 0x97b5c0,
    CHOOSER_SHOW_BONUS_SLOT = 0x97e80c, CHOOSER_REFRESH_AFTER_REMOVE = 0x97ee8c,
};

static uint64_t chooser_roster_card(void *cpu, uint64_t chooser, uint64_t packet)
{
    uint64_t first;
    const unsigned count = map_vector_size(cpu, chooser + CHOOSER_ROSTER, CHOOSER_CARD_SIZE, 1024, &first);
    uint64_t fallback = 0;
    float first_x = INFINITY, first_y = INFINITY;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t card = first + i * CHOOSER_CARD_SIZE;
        // The packet handle follows the plant when favorites reorder the roster.
        const uint64_t key = menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET);
        if (!key) continue;
        if (key == packet) return card;
        const float x = menu_read_float(cpu, card), y = menu_read_float(cpu, card + 4);
        if (y < first_y || (y == first_y && x < first_x)) {
            first_x = x;
            first_y = y;
            fallback = card;
        }
    }
    return fallback;
}

static game_menu_target chooser_tap(const game_menu_view *view, unsigned button, uint64_t id,
                                    game_menu_rect rect, const int32_t *source, const int32_t *dest)
{
    game_menu_target action = {};
    action.widget = id;
    action.button = button;
    action.bounds = menu_surface_bounds(rect, source, dest);
    action.hit_bounds = game_menu_clip(action.bounds, view->surface);
    action.enabled = action.hit_bounds.w > 0 && action.hit_bounds.h > 0;
    return action;
}

static game_menu_target chooser_button(void *cpu, const game_menu_view *view, uint64_t chooser, uint64_t widget,
                                       unsigned button, game_menu_rect origin, const int32_t *source,
                                       const int32_t *dest)
{
    if (!widget || !menu_flag(cpu, widget, MENU_WIDGET_VISIBLE) || menu_flag(cpu, widget, MENU_WIDGET_DISABLED))
        return {};
    const uint64_t rect = widget + MENU_WIDGET_BOUNDS;
    const game_menu_rect native_bounds = {
        origin.x + menu_read_int(cpu, rect), origin.y + menu_read_int(cpu, rect + 4),
        (float)menu_read_int(cpu, rect + 8), (float)menu_read_int(cpu, rect + 12),
    };
    auto action = chooser_tap(view, button, widget, native_bounds, source, dest);
    const auto x = (uint32_t)(int32_t)(native_bounds.x + native_bounds.w * 0.5f);
    const auto y = (uint32_t)(int32_t)(native_bounds.y + native_bounds.h * 0.5f);
    action.listener = chooser;
    action.action_pc = map_call_entry(CHOOSER_TOUCH_DOWN);
    action.action_argument = (uint64_t)y << 32 | x;
    return action;
}

static void chooser_capture_buttons(void *cpu, game_menu_view *view, uint64_t chooser,
                                    game_menu_rect origin, bool slot_offer, const int32_t *source, const int32_t *dest)
{
    const struct { int offset; unsigned button; } controls[] = {
        {CHOOSER_BUTTON_ROCK, GAME_MENU_X},
        {CHOOSER_BUTTON_ZOMBIES, GAME_MENU_VIEW},
        {CHOOSER_BUTTON_RELOAD, GAME_MENU_LT},
        {CHOOSER_BUTTON_FAVORITE, GAME_MENU_Y}, {CHOOSER_BUTTON_FAVORITES_FILTER, GAME_MENU_Y},
        {CHOOSER_BUTTON_BOOST, GAME_MENU_RS},
        {slot_offer ? CHOOSER_BUTTON_BUY : CHOOSER_BUTTON_BUY_PLANT, GAME_MENU_LS},
        {slot_offer ? CHOOSER_BUTTON_RENT_SLOT : CHOOSER_BUTTON_RENT_PLANT, GAME_MENU_RS},
    };
    unsigned registered = 0;
    for (const auto &control : controls) {
        const unsigned bit = 1u << control.button;
        if (registered & bit) continue;
        const uint64_t widget = menu_read_pointer(cpu, chooser + control.offset);
        auto action = chooser_button(cpu, view, chooser, widget, control.button, origin, source, dest);
        if (action.enabled) {
            if (control.button == GAME_MENU_Y)
                action.action_pc = map_call_entry(control.offset == CHOOSER_BUTTON_FAVORITE ?
                    CHOOSER_TOGGLE_FAVORITE : CHOOSER_FILTER_FAVORITES);
            menu_register_control(view, action, view->surface);
            registered |= bit;
        }
    }
    static const struct { const char *name; unsigned button; } hud[] = {
        {"UIZenGarden", GAME_MENU_LB}, {"UIAlmanac", GAME_MENU_RB}, {"UIPauseButton", GAME_MENU_MENU},
    };
    for (const auto &control : hud) {
        const uint64_t widget = map_hud_widget(cpu, control.name);
        game_menu_rect bounds;
        if (!widget || !map_hud_bounds(cpu, widget, &bounds)) continue;
        const unsigned long long args[] = {widget, (uint32_t)(bounds.x + bounds.w / 2),
                                                  (uint32_t)(bounds.y + bounds.h / 2)};
        if (menu_query(cpu, MENU_UI_HIT_TEST, args, 3) & 1)
            menu_register_control(view, chooser_tap(view, control.button, widget, bounds, source, dest), view->surface);
    }
}

static bool menu_capture_seed_chooser(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t chooser = map_hud_widget(cpu, "UISeedChooser");
    if (!chooser || menu_read_pointer(cpu, chooser + 0x10) != base + CHOOSER_BASE_TABLE ||
        !(menu_read_int(cpu, chooser + CHOOSER_VISIBLE_FLAGS) & 1) ||
        (menu_read_int(cpu, chooser + CHOOSER_STATE) | 1) == 3) return false;

    view->screen = "plant-select";
    view->owner = view->input_owner = chooser;
    view->modal = 1;
    view->selection_group = GAME_MENU_LIST_CHOOSER;

    int32_t viewport_origin[12] = {};
    const uint64_t get_origin = map_call_entry(CHOOSER_GET_ORIGIN);
    if (!get_origin || startup_guest_callback_args(cpu, get_origin, NULL, 0, NULL,
                                                    startup_guest_ptr(cpu, viewport_origin), NULL)) return true;
    const game_menu_rect origin = {(float)viewport_origin[0], (float)viewport_origin[2], 0, 0};
    const uint64_t grid = chooser + CHOOSER_GRID;
    const uint64_t panel = chooser + CHOOSER_PANEL;
    const game_menu_rect native_grid = {
        origin.x + menu_read_int(cpu, grid) + menu_read_int(cpu, panel),
        origin.y + menu_read_int(cpu, grid + 4) + menu_read_int(cpu, panel + 4),
        (float)menu_read_int(cpu, grid + 8), (float)menu_read_int(cpu, grid + 12),
    };
    view->viewport = game_menu_clip(menu_surface_bounds(native_grid, source, dest), view->surface);
    view->scroll = (float)menu_read_int(cpu, chooser + CHOOSER_SCROLL);
    view->scroll_max = (float)menu_read_int(cpu, chooser + CHOOSER_SCROLL_MAX);
    const auto &selection = startup.menu_selections[GAME_MENU_LIST_CHOOSER];
    const uint64_t card = chooser_roster_card(cpu, chooser, selection.widget == chooser ? selection.selected : 0);
    if (card) {
        const uint64_t packet = menu_reflected_object(cpu, card + CHOOSER_CARD_PACKET);
        if (packet) {
            const game_menu_rect rect = {
                native_grid.x + menu_read_float(cpu, card),
                native_grid.y + menu_read_float(cpu, card + 4) - view->scroll,
                (float)menu_read_int(cpu, packet + 0x60), (float)menu_read_int(cpu, packet + 0x64),
            };
            auto &row = view->rows[view->row_count++];
            row.id = view->preferred_row = menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET);
            row.widget = card;
            row.action = chooser_tap(view, GAME_MENU_A, card, rect, source, dest);
            row.action.enabled &= menu_read_int(cpu, card + CHOOSER_CARD_STATE) == 0;
            row.action.action_pc = map_call_entry(CHOOSER_CHOOSE_PLANT);
            row.action.listener = chooser;
            row.action.action_argument = card;
            row.action.hide_prompt = 1;
            row.bounds = row.action.bounds;
            row.action.hit_bounds = game_menu_clip(row.bounds, view->viewport);
            view->corner_focus = 1;
        }
    }

    bool slot_offer = false;
    bool found_last = false;
    uint64_t bank;
    const unsigned slots = map_vector_size(cpu, chooser + CHOOSER_BANK, CHOOSER_CARD_SIZE, 32, &bank);
    for (unsigned i = slots; i > 0; --i) {
        const uint64_t slot = bank + (i - 1) * CHOOSER_CARD_SIZE;
        const int state = menu_read_int(cpu, slot + CHOOSER_CARD_STATE);
        const bool remove = !found_last && (state == CHOOSER_SLOT_ARRIVING || state == CHOOSER_SLOT_PLANT);
        if (!remove && state != CHOOSER_SLOT_LOCK) continue;
        const uint64_t packet = menu_reflected_object(cpu, slot + CHOOSER_CARD_PACKET);
        if (!packet) continue;
        const int flags = menu_read_int(cpu, packet + CHOOSER_PACKET_FLAGS);
        game_menu_rect bounds;
        if (remove) {
            if (flags & CHOOSER_PACKET_FIXED) continue;
            found_last = true;
            if (!map_hud_bounds(cpu, packet, &bounds)) continue;
        } else {
            // The lock packet takes its position from the HUD slot, even before its first tap.
            const uint64_t position = map_call_entry(CHOOSER_BANK_POSITION);
            const unsigned long long args[] = {chooser, i - 1};
            float point[2];
            if (!position || startup_guest_callback_args(cpu, position, args, 2, NULL, 0, NULL, &point)) continue;
            bounds = {origin.x + point[0], origin.y + point[1],
                      (float)menu_read_int(cpu, packet + 0x60), (float)menu_read_int(cpu, packet + 0x64)};
        }
        auto action = chooser_tap(view, remove ? GAME_MENU_B : GAME_MENU_RT, packet, bounds, source, dest);
        action.hide_prompt = remove;
        action.action_pc = map_call_entry(remove ? CHOOSER_CHOOSE_PLANT : CHOOSER_SHOW_BONUS_SLOT);
        action.listener = chooser;
        action.action_argument = slot;
        menu_register_control(view, action, view->surface);
        if (state == CHOOSER_SLOT_LOCK && (flags & CHOOSER_PACKET_HIGHLIGHT)) {
            slot_offer = true;
            view->extra_focus = action.bounds;
            view->corner_focus = 0;
        }
    }
    if (slot_offer && view->row_count) view->rows[0].action.enabled = 0;
    chooser_capture_buttons(cpu, view, chooser, origin, slot_offer, source, dest);
    return true;
}

static int chooser_preview_card(void *cpu, uint64_t chooser, uint64_t card)
{
    const uint64_t preview = map_call_entry(CHOOSER_SHOW_PLANT);
    const unsigned long long args[] = {chooser, card, 0};
    return !preview || !card || !startup_guest_callback_parallel(cpu, preview, args, 3);
}

static int chooser_run_action(void *cpu, const game_menu_target &action, uint64_t selected)
{
    if (action.button == GAME_MENU_Y) {
        const unsigned long long args[] = {action.listener};
        return !startup_guest_callback_parallel(cpu, action.action_pc, args, 1);
    }
    if (action.action_pc == map_call_entry(CHOOSER_TOUCH_DOWN)) {
        const uint64_t release = map_call_entry(CHOOSER_TOUCH_UP);
        const unsigned long long args[] = {action.listener, (uint32_t)action.action_argument, action.action_argument >> 32};
        return release && !startup_guest_callback_parallel(cpu, action.action_pc, args, 3) &&
                          !startup_guest_callback_parallel(cpu, release, args, 3);
    }
    if (action.button == GAME_MENU_B) {
        if (menu_read_int(cpu, action.action_argument + CHOOSER_CARD_STATE) == CHOOSER_SLOT_ARRIVING) {
            startup.chooser_pending_remove = action.widget;
            return 1;
        }
        startup.chooser_pending_remove = 0;
    }
    const unsigned long long args[] = {action.listener, action.action_argument};
    if (startup_guest_callback_parallel(cpu, action.action_pc, args, 2)) return 0;
    if (action.button != GAME_MENU_B) return 1;
    const uint64_t refresh = map_call_entry(CHOOSER_REFRESH_AFTER_REMOVE);
    return (!refresh || !startup_guest_callback_parallel(cpu, refresh, args, 1)) &&
           chooser_preview_card(cpu, action.listener, chooser_roster_card(cpu, action.listener, selected));
}

static uint64_t chooser_step(void *cpu, uint64_t chooser, uint64_t from, int horizontal, int vertical)
{
    if (!horizontal && !vertical) return from;
    uint64_t first;
    const unsigned count = map_vector_size(cpu, chooser + CHOOSER_ROSTER, CHOOSER_CARD_SIZE, 1024, &first);
    const float x = menu_read_float(cpu, from), y = menu_read_float(cpu, from + 4);
    float distance = INFINITY, cross_distance = INFINITY;
    uint64_t nearest = from;
    // One repeated step moves in one direction. Prefer the vertical step on diagonals.
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t candidate = first + i * CHOOSER_CARD_SIZE;
        if (!menu_read_pointer(cpu, candidate + CHOOSER_CARD_PACKET)) continue;
        const float dx = menu_read_float(cpu, candidate) - x;
        const float dy = menu_read_float(cpu, candidate + 4) - y;
        if (!vertical && fabsf(dy) >= 1) continue;
        const float along = vertical ? dy * vertical : dx * horizontal;
        const float across = vertical ? fabsf(dx) : fabsf(dy);
        if (along < 1 || along > distance + 1 || (along >= distance - 1 && across >= cross_distance)) continue;
        nearest = candidate;
        distance = along;
        cross_distance = across;
    }
    return nearest;
}

static int menu_update_seed_chooser(void *cpu, const game_menu_view *view, game_menu_intent intent,
                                    game_menu_selection *selection)
{
    if (!view->row_count) return 1;
    const uint64_t chooser = view->owner;
    const auto &row = view->rows[0];
    const uint64_t next = chooser_step(cpu, chooser, row.widget, intent.adjust, intent.step);
    const bool initial = selection->widget != chooser;
    selection->widget = chooser;
    selection->selected = menu_read_pointer(cpu, next + CHOOSER_CARD_PACKET);
    if (!initial && next == row.widget && !(view->extra_focus.w > 0 && (intent.adjust || intent.step))) return 1;
    if (next != row.widget) startup.menu_activity = 1;
    game_menu_rect bounds = row.bounds;
    bounds.y += (menu_read_float(cpu, next + 4) - menu_read_float(cpu, row.widget + 4)) * view->scale;
    const float reveal = game_menu_reveal(view, bounds) / view->scale;
    const int scroll = (int)view->scroll + (int)(reveal < 0 ? floorf(reveal) : ceilf(reveal));
    const int limited_scroll = scroll < 0 ? 0 : scroll > view->scroll_max ? (int)view->scroll_max : scroll;
    memcpy(startup_host_ptr(cpu, chooser + CHOOSER_SCROLL), &limited_scroll, sizeof limited_scroll);
    return chooser_preview_card(cpu, chooser, next);
}

#endif
