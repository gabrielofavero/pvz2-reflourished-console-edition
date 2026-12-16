/* Controller mapping for the Reflourished 1.5.0 seed chooser. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_SEED_CHOOSER_H
#define PVZ2_GUEST_SEED_CHOOSER_H

#include <algorithm>

enum {
    CHOOSER_BASE_TABLE = 0x23b7f60, CHOOSER_VISIBLE_FLAGS = 0x90, CHOOSER_STATE = 0x1a4,
    CHOOSER_ROSTER = 0x208, CHOOSER_BANK = 0x220, CHOOSER_CARD_SIZE = 0x40,
    CHOOSER_CARD_PACKET = 0x28, CHOOSER_CARD_STATE = 0x30,
    CHOOSER_SLOT_ARRIVING = 2, CHOOSER_SLOT_PLANT = 3, CHOOSER_SLOT_LOCK = 5, CHOOSER_PACKET_FLAGS = 0x1c0,
    CHOOSER_PACKET_FIXED = 0x100000,
    CHOOSER_SCROLL = 0x240, CHOOSER_SCROLL_MAX = 0x244,
    CHOOSER_GRID = 0x318, CHOOSER_PANEL = 0x328,
    CHOOSER_BUTTON_ROCK = 0x248, CHOOSER_BUTTON_ZOMBIES = 0x250, CHOOSER_BUTTON_BUY = 0x258,
    CHOOSER_BUTTON_RENT_SLOT = 0x260, CHOOSER_BUTTON_RELOAD = 0x270,
    CHOOSER_BUTTON_FAVORITE = 0x278,
    CHOOSER_EMPTY_HEART_IMAGE = 0x2574e30,
    CHOOSER_BUTTON_BUY_PLANT = 0x288, CHOOSER_BUTTON_RENT_PLANT = 0x290, CHOOSER_BUTTON_BOOST = 0x2a0,
    CHOOSER_DETAILS_WIDGET = 0x2f8, CHOOSER_DETAILS_MODE = 0x300, CHOOSER_DETAILS_PACKET = 0x338,
    CHOOSER_DETAILS_SLOT = 1, CHOOSER_DETAILS_PLANT = 2,
    CHOOSER_GET_ORIGIN = 0xce6d84, CHOOSER_BANK_POSITION = 0x975598, CHOOSER_SHOW_PLANT = 0x97c844,
    CHOOSER_CHOOSE_PLANT = 0x977468,
    CHOOSER_SHOW_BONUS_SLOT = 0x97e80c, CHOOSER_REFRESH_AFTER_REMOVE = 0x97ee8c,
};

enum {
    CHOOSER_FOCUS_BUY = 1, CHOOSER_FOCUS_RENT, CHOOSER_FOCUS_BUY_PLANT, CHOOSER_FOCUS_RENT_PLANT,
    CHOOSER_FOCUS_BOOST, CHOOSER_FOCUS_HEART,
};
static_assert(CHOOSER_FOCUS_HEART < GAME_MENU_FOCUS_SLOTS);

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

static game_menu_target chooser_button(void *cpu, const game_menu_view *view, uint64_t widget,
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
    return chooser_tap(view, button, widget, native_bounds, source, dest);
}

static void chooser_capture_buttons(void *cpu, game_menu_view *view, uint64_t chooser,
                                    game_menu_rect origin, const int32_t *source, const int32_t *dest)
{
    const struct { int offset; unsigned button; } controls[] = {
        {CHOOSER_BUTTON_ROCK, GAME_MENU_X},
        {CHOOSER_BUTTON_ZOMBIES, GAME_MENU_VIEW},
        {CHOOSER_BUTTON_RELOAD, GAME_MENU_LT},
    };
    for (const auto &control : controls) {
        const uint64_t widget = menu_read_pointer(cpu, chooser + control.offset);
        auto action = chooser_button(cpu, view, widget, control.button, origin, source, dest);
        if (control.offset == CHOOSER_BUTTON_ROCK) action.inline_glyph = GAME_MENU_INLINE_ROCK;
        menu_register_control(view, action, view->surface);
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

static game_menu_target chooser_details_button(void *cpu, const game_menu_view *view, uint64_t chooser,
                                               unsigned offset, game_menu_rect origin, const int32_t *source,
                                               const int32_t *dest)
{
    const uint64_t widget = menu_read_pointer(cpu, chooser + offset);
    if (!widget || !menu_flag(cpu, widget, MENU_WIDGET_MOUSE_VISIBLE)) return {};
    const auto target = chooser_button(cpu, view, widget, GAME_MENU_A, origin, source, dest);
    if (target.hit_bounds.w < target.bounds.w * 0.5f || target.hit_bounds.h < target.bounds.h * 0.5f)
        return {};
    return target;
}

static void chooser_capture_slot_focus(void *cpu, game_menu_view *view, uint64_t chooser, game_menu_rect origin,
                                       const int32_t *source, const int32_t *dest)
{
    view->focus.group = GAME_MENU_FOCUS_CHOOSER_SLOT;
    view->focus.default_slot = CHOOSER_FOCUS_RENT;
    const auto buy = chooser_details_button(cpu, view, chooser, CHOOSER_BUTTON_BUY, origin, source, dest);
    const auto rent = chooser_details_button(cpu, view, chooser, CHOOSER_BUTTON_RENT_SLOT, origin, source, dest);
    menu_focus_node(view, CHOOSER_FOCUS_BUY, buy, 0, 0, 0, CHOOSER_FOCUS_RENT);
    menu_focus_node(view, CHOOSER_FOCUS_RENT, rent, 0, 0, CHOOSER_FOCUS_BUY, 0);
    menu_capture_focus(view, view->surface);
}

static void chooser_capture_header_hint(void *cpu, game_menu_view *view, uint64_t panel, game_menu_rect origin,
                                         const int32_t *source, const int32_t *dest)
{
    const uint64_t bounds = panel + MENU_WIDGET_BOUNDS;
    const float x = origin.x + menu_read_int(cpu, bounds), y = origin.y + menu_read_int(cpu, bounds + 4);
    const float w = (float)menu_read_int(cpu, bounds + 8), h = (float)menu_read_int(cpu, bounds + 12);
    const auto pane = menu_surface_bounds({x, y, w, h}, source, dest);
    if (pane.w <= 0 || pane.h <= 0) return;

    // Live details pane proportions mirror the mockup's right-hand header glyph.
    const float height = pane.h * 0.16f, width = height * (139.0f / 147.0f);
    auto &hint = view->chooser_header_hint;
    hint.bounds = {pane.x + pane.w * 0.945f - width * 0.5f, pane.y + pane.h * 0.13f - height * 0.5f,
                   width, height};
    hint.hit_bounds = game_menu_clip(pane, view->surface);
    hint.button = view->chooser_plant_details ? GAME_MENU_B : GAME_MENU_Y;
    hint.enabled = game_menu_contains(hint.hit_bounds, hint.bounds);
}

static void chooser_capture_plant_focus(void *cpu, game_menu_view *view, uint64_t chooser, int mode,
                                        game_menu_rect origin, const int32_t *source, const int32_t *dest)
{
    const auto &details = startup.chooser_details;
    view->chooser_plant_details = details.owner == chooser;
    if (view->chooser_plant_details) {
        view->input_owner = chooser + 1; // Give the details view its own controller edges.
        view->corner_focus = 0;
        if (view->row_count) view->rows[0].action.enabled = 0;
    }
    const uint64_t panel = menu_read_pointer(cpu, chooser + CHOOSER_DETAILS_WIDGET);
    const uint64_t plant = menu_read_pointer(cpu, chooser + CHOOSER_DETAILS_PACKET);
    if (mode != CHOOSER_DETAILS_PLANT || !panel || !plant ||
        (view->chooser_plant_details && details.plant != plant)) return;

    auto &focus = view->focus;
    constexpr unsigned offsets[] = {0, CHOOSER_BUTTON_BUY, CHOOSER_BUTTON_RENT_SLOT, CHOOSER_BUTTON_BUY_PLANT,
                                    CHOOSER_BUTTON_RENT_PLANT, CHOOSER_BUTTON_BOOST, CHOOSER_BUTTON_FAVORITE};
    unsigned order[CHOOSER_FOCUS_BOOST], count = 0;
    game_menu_target controls[_countof(offsets)] = {};
    for (unsigned slot = CHOOSER_FOCUS_BUY; slot <= CHOOSER_FOCUS_HEART; ++slot) {
        controls[slot] = chooser_details_button(cpu, view, chooser, offsets[slot], origin, source, dest);
        if (slot < CHOOSER_FOCUS_HEART && controls[slot].enabled) order[count++] = slot;
    }
    std::sort(order, order + count, [&](unsigned a, unsigned b) {
        const auto &left = controls[a].bounds, &right = controls[b].bounds;
        const float x = left.x + left.w * 0.5f, next_x = right.x + right.w * 0.5f;
        return x != next_x ? x < next_x : left.y < right.y;
    });
    const unsigned heart = controls[CHOOSER_FOCUS_HEART].enabled ? CHOOSER_FOCUS_HEART : 0;
    focus.default_slot = controls[CHOOSER_FOCUS_BUY_PLANT].enabled ? CHOOSER_FOCUS_BUY_PLANT :
                         controls[CHOOSER_FOCUS_BUY].enabled ? CHOOSER_FOCUS_BUY : count ? order[0] : heart;
    if (!focus.default_slot) return;
    for (unsigned i = 0; i < count; ++i)
        menu_focus_node(view, order[i], controls[order[i]], heart, 0, i ? order[i - 1] : 0,
                        i + 1 < count ? order[i + 1] : 0);
    if (heart) {
        menu_focus_node(view, heart, controls[heart], 0, count ? focus.default_slot : 0, 0, 0);
        focus.nodes[heart].target.selected_face = 0;
    }
    if (view->chooser_plant_details) {
        focus.group = GAME_MENU_FOCUS_CHOOSER_PLANT;
        menu_capture_focus(view, view->surface);
    }
    chooser_capture_header_hint(cpu, view, panel, origin, source, dest);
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
            view->corner_focus = !gameplay_packet_has_focus(cpu, packet);
        }
    }

    const int details_mode = menu_read_int(cpu, chooser + CHOOSER_DETAILS_MODE);
    view->chooser_slot_offer = details_mode == CHOOSER_DETAILS_SLOT &&
        menu_read_pointer(cpu, chooser + CHOOSER_DETAILS_WIDGET) != 0;
    const bool plant_details = !view->chooser_slot_offer && startup.chooser_details.owner == chooser;
    bool found_last = false;
    uint64_t bank;
    const unsigned slots = map_vector_size(cpu, chooser + CHOOSER_BANK, CHOOSER_CARD_SIZE, 32, &bank);
    for (unsigned i = slots; i > 0; --i) {
        const uint64_t slot = bank + (i - 1) * CHOOSER_CARD_SIZE;
        const int state = menu_read_int(cpu, slot + CHOOSER_CARD_STATE);
        const bool remove = !found_last && (state == CHOOSER_SLOT_ARRIVING || state == CHOOSER_SLOT_PLANT);
        if (remove && plant_details) continue;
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
    }
    if (view->chooser_slot_offer) {
        view->corner_focus = 0;
        if (view->row_count) view->rows[0].action.enabled = 0;
        chooser_capture_slot_focus(cpu, view, chooser, origin, source, dest);
    } else {
        chooser_capture_plant_focus(cpu, view, chooser, details_mode, origin, source, dest);
    }
    chooser_capture_buttons(cpu, view, chooser, origin, source, dest);
    return true;
}

static int chooser_preview_card(void *cpu, uint64_t chooser, uint64_t card)
{
    const uint64_t preview = map_call_entry(CHOOSER_SHOW_PLANT);
    const unsigned long long args[] = {chooser, card, 0};
    return !preview || !card || !startup_guest_callback_parallel(cpu, preview, args, 3);
}

static void chooser_clear_plant_focus()
{
    startup.chooser_details = {};
    startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_PLANT] = {};
}

static void chooser_update_focus_state(const game_menu_view &view)
{
    if (view.selection_group != GAME_MENU_LIST_CHOOSER) {
        if (!view.modal && !startup.keyboard) {
            chooser_clear_plant_focus();
            startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_SLOT] = {};
        }
        return;
    }
    if (view.chooser_slot_offer || startup.chooser_details.owner != view.owner)
        chooser_clear_plant_focus();
    if (!view.chooser_slot_offer || !view.focus.selected)
        startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_SLOT] = {};
    if (view.focus.selected)
        startup.menu_focus[view.focus.group] = {view.input_owner, view.focus.selected};
}

static void chooser_enter_plant_details(void *cpu, const game_menu_view &view)
{
    const uint64_t plant = menu_read_pointer(cpu, view.owner + CHOOSER_DETAILS_PACKET);
    const uint64_t card = chooser_roster_card(cpu, view.owner, plant);
    const bool in_roster = card && menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET) == plant;
    startup.chooser_details = {view.owner, plant, in_roster ? plant : view.preferred_row, (int)view.scroll};
    startup.chooser_pending_remove = 0;
    startup.menu_activity = 1;
}

static void chooser_move_focus(const game_menu_view &view, game_menu_intent intent)
{
    const auto &focus = view.focus;
    const auto &node = focus.nodes[focus.selected];
    const unsigned next = intent.step < 0 ? node.up : intent.step > 0 ? node.down :
                          intent.adjust < 0 ? node.left : intent.adjust > 0 ? node.right : 0;
    if (next && focus.nodes[next].target.enabled) {
        startup.menu_focus[focus.group] = {view.input_owner, next};
        startup.menu_activity = 1;
    }
}

static int chooser_update_plant_details(void *cpu, const game_menu_view &view, game_menu_intent intent,
                                        game_menu_selection &selection)
{
    const bool back = (intent.pressed & (1u << GAME_MENU_B)) != 0;
    if (back || !view.focus.selected) {
        const auto details = startup.chooser_details;
        chooser_clear_plant_focus();
        startup.menu_activity = 1;
        const uint64_t presented = menu_read_pointer(cpu, view.owner + CHOOSER_DETAILS_PACKET);
        // A native pointer selection may already have replaced the focused plant.
        if (!back && presented && presented != details.plant) {
            const uint64_t card = chooser_roster_card(cpu, view.owner, presented);
            if (card && menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET) == presented)
                selection = {view.owner, presented, view.scroll};
            return 1;
        }
        const uint64_t card = chooser_roster_card(cpu, view.owner, details.selection);
        const int scroll = std::clamp(details.scroll, 0, (std::max)(0, (int)view.scroll_max));
        selection = {view.owner, card ? menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET) : 0, (float)scroll};
        memcpy(startup_host_ptr(cpu, view.owner + CHOOSER_SCROLL), &scroll, sizeof scroll);
        if (card && presented == selection.selected &&
            menu_read_int(cpu, view.owner + CHOOSER_DETAILS_MODE) == CHOOSER_DETAILS_PLANT) return 1;
        return chooser_preview_card(cpu, view.owner, card);
    }
    if (intent.pressed & (1u << GAME_MENU_A)) {
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = view.focus.nodes[view.focus.selected].target.widget;
        startup.menu_tap_button = GAME_MENU_A;
        startup.menu_activity = 1;
    } else {
        chooser_move_focus(view, intent);
    }
    return 1;
}

static int chooser_run_action(void *cpu, const game_menu_target &action, uint64_t selected)
{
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
    if (view->chooser_plant_details) return 1;
    if (view->chooser_slot_offer && view->focus.selected && intent.adjust) {
        intent.step = 0;
        chooser_move_focus(*view, intent);
        return 1;
    }
    if (!view->row_count) return 1;
    const uint64_t chooser = view->owner;
    const auto &row = view->rows[0];
    const uint64_t next = chooser_step(cpu, chooser, row.widget, intent.adjust, intent.step);
    const bool initial = selection->widget != chooser;
    selection->widget = chooser;
    selection->selected = menu_read_pointer(cpu, next + CHOOSER_CARD_PACKET);
    if (!initial && next == row.widget && !(view->chooser_slot_offer && (intent.adjust || intent.step))) return 1;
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
