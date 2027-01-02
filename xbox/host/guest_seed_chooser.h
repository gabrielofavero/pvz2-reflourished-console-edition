/* Controller mapping for the Reflourished 1.5.0 seed chooser. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_SEED_CHOOSER_H
#define PVZ2_GUEST_SEED_CHOOSER_H

#include <algorithm>

enum {
    CHOOSER_BASE_TABLE = 0x23b7f60, CHOOSER_VISIBLE_FLAGS = 0x90, CHOOSER_STATE = 0x1a4,
    CHOOSER_ROSTER = 0x208, CHOOSER_BANK = 0x220, CHOOSER_CARD_SIZE = 0x40,
    CHOOSER_CARD_PACKET = 0x28, CHOOSER_CARD_STATE = 0x30,
    CHOOSER_CARD_LOCKED = 8, CHOOSER_PACKET_PLANT_TYPE = 0x1a0,
    CHOOSER_SLOT_ARRIVING = 2, CHOOSER_SLOT_PLANT = 3, CHOOSER_SLOT_LOCK = 5, CHOOSER_PACKET_FLAGS = 0x1c0,
    CHOOSER_PACKET_FIXED = 0x100000,
    CHOOSER_BANK_FILLED = 0x238, CHOOSER_BANK_CAPACITY = 0x23c,
    CHOOSER_SCROLL = 0x240, CHOOSER_SCROLL_MAX = 0x244,
    CHOOSER_GRID = 0x318, CHOOSER_PANEL = 0x328,
    CHOOSER_BUTTON_ROCK = 0x248, CHOOSER_BUTTON_BUY = 0x258,
    CHOOSER_BUTTON_RENT_SLOT = 0x260, CHOOSER_BUTTON_RELOAD = 0x270,
    CHOOSER_BUTTON_FAVORITE = 0x278,
    CHOOSER_EMPTY_HEART_IMAGE = 0x2574e30,
    CHOOSER_BUTTON_UPGRADE = 0x288, CHOOSER_BUTTON_RENT_PLANT = 0x290, CHOOSER_BUTTON_BOOST = 0x2a0,
    CHOOSER_DETAILS_WIDGET = 0x2f8, CHOOSER_DETAILS_MODE = 0x300, CHOOSER_DETAILS_PACKET = 0x338,
    CHOOSER_DETAILS_SLOT = 1, CHOOSER_DETAILS_PLANT = 2,
    CHOOSER_DETAILS_PREVIEW = 0xf8, CHOOSER_PREVIEW_CAN_CHANGE_COSTUME = 0xd0,
    CHOOSER_PREVIEW_SHIRT = 0x1e0, CHOOSER_SHIRT_ART = 0xb8,
    CHOOSER_GET_ORIGIN = 0xce6d84, CHOOSER_BANK_POSITION = 0x975598, CHOOSER_SHOW_PLANT = 0x97c844,
    CHOOSER_CHOOSE_PLANT = 0x977468,
    CHOOSER_SHOW_BONUS_SLOT = 0x97e80c, CHOOSER_REFRESH_AFTER_REMOVE = 0x97ee8c,
    CHOOSER_PROFILE_OWNS_PLANT = 0x8c23c4,
};

enum {
    CHOOSER_FOCUS_BUY = 1, CHOOSER_FOCUS_RENT, CHOOSER_FOCUS_UPGRADE, CHOOSER_FOCUS_RENT_PLANT,
    CHOOSER_FOCUS_BOOST, CHOOSER_FOCUS_HEART, CHOOSER_FOCUS_SHIRT,
};
static_assert(CHOOSER_FOCUS_SHIRT < GAME_MENU_FOCUS_SLOTS);
static constexpr unsigned CHOOSER_DETAILS_BACK_BUTTONS = (1u << GAME_MENU_B) | (1u << GAME_MENU_Y);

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

static uint64_t chooser_bank_card(void *cpu, uint64_t chooser, uint64_t packet, int step = 0)
{
    uint64_t bank;
    const unsigned count = map_vector_size(cpu, chooser + CHOOSER_BANK, CHOOSER_CARD_SIZE, 32, &bank);
    uint64_t last = 0, current = 0;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t slot = bank + i * CHOOSER_CARD_SIZE;
        const int state = menu_read_int(cpu, slot + CHOOSER_CARD_STATE);
        if (state != CHOOSER_SLOT_ARRIVING && state != CHOOSER_SLOT_PLANT) continue;
        const uint64_t key = menu_read_pointer(cpu, slot + CHOOSER_CARD_PACKET);
        if (!key) continue;
        if (current) return slot; // The next occupied slot after the focused packet.
        if (key == packet) {
            if (step <= 0) return step < 0 && last ? last : slot;
            current = slot;
        }
        last = slot;
    }
    return last;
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
                                       const int32_t *dest, bool allow_disabled = false)
{
    if (!widget || !menu_flag(cpu, widget, MENU_WIDGET_VISIBLE) ||
        (!allow_disabled && menu_flag(cpu, widget, MENU_WIDGET_DISABLED)))
        return {};
    const uint64_t rect = widget + MENU_WIDGET_BOUNDS;
    const game_menu_rect native_bounds = {
        origin.x + menu_read_int(cpu, rect), origin.y + menu_read_int(cpu, rect + 4),
        (float)menu_read_int(cpu, rect + 8), (float)menu_read_int(cpu, rect + 12),
    };
    return chooser_tap(view, button, widget, native_bounds, source, dest);
}

static void chooser_capture_panel_buttons(void *cpu, game_menu_view *view, uint64_t chooser,
                                          game_menu_rect origin, const int32_t *source, const int32_t *dest,
                                          bool capture_join_prompt)
{
    const struct { int offset; unsigned button; } controls[] = {
        {CHOOSER_BUTTON_ROCK, GAME_MENU_X},
        {CHOOSER_BUTTON_RELOAD, GAME_MENU_LT},
    };
    for (const auto &control : controls) {
        const uint64_t widget = menu_read_pointer(cpu, chooser + control.offset);
        auto action = chooser_button(cpu, view, widget, control.button, origin, source, dest);
        if (control.offset == CHOOSER_BUTTON_ROCK) {
            action.inline_glyph = GAME_MENU_INLINE_ROCK;
            if (capture_join_prompt) {
                // The join prompt also needs the anchor when Let's Rock is disabled.
                view->chooser_join_anchor = action.enabled ? action.bounds :
                    chooser_button(cpu, view, widget, control.button, origin, source, dest, true).bounds;
            }
        }
        menu_register_control(view, action, view->surface);
    }
}

static void chooser_capture_hud(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    static const struct { const char *name; unsigned button; bool compact; } hud[] = {
        {"UIZenGarden", GAME_MENU_LB, true},
        {"UIAlmanac", GAME_MENU_RB, true},
        {"UIPauseButton", GAME_MENU_MENU, false},
    };
    for (const auto &control : hud) {
        const uint64_t widget = map_hud_widget(cpu, control.name);
        game_menu_rect bounds;
        if (!widget || !map_hud_bounds(cpu, widget, &bounds)) continue;
        const unsigned long long args[] = {widget, (uint32_t)(bounds.x + bounds.w / 2),
                                                  (uint32_t)(bounds.y + bounds.h / 2)};
        if (menu_query(cpu, MENU_UI_HIT_TEST, args, 3) & 1) {
            auto action = chooser_tap(view, control.button, widget, bounds, source, dest);
            action.compact_prompt = control.compact;
            menu_register_control(view, action, view->surface);
        }
    }
}

static game_menu_target chooser_view_toggle(void *cpu, const game_menu_view *view,
                                            const int32_t *source, const int32_t *dest)
{
    // The HUD toggle has its own anchored hit rectangle.
    const uint64_t toggle = map_hud_widget(cpu, "UIViewBoardOrZombies");
    game_menu_rect bounds;
    if (!toggle || !map_hud_bounds(cpu, toggle, &bounds, GAME_HUD_UI_ANCHORED_BOUNDS) ||
        !gameplay_hud_hit(cpu, toggle, bounds)) return {};
    return chooser_tap(view, GAME_MENU_VIEW, toggle, bounds, source, dest);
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

static game_menu_target chooser_costume_target(void *cpu, const game_menu_view *view, uint64_t panel,
                                               game_menu_rect origin, const int32_t *source, const int32_t *dest)
{
    if (!menu_flag(cpu, panel, MENU_WIDGET_VISIBLE)) return {};
    const uint64_t preview = menu_read_pointer(cpu, panel + CHOOSER_DETAILS_PREVIEW);
    if (!preview || menu_read_pointer(cpu, preview + MENU_WIDGET_PARENT) != panel ||
        !menu_flag(cpu, preview, MENU_WIDGET_VISIBLE) ||
        menu_flag(cpu, preview, MENU_WIDGET_DISABLED) ||
        !menu_flag(cpu, preview, CHOOSER_PREVIEW_CAN_CHANGE_COSTUME)) return {};
    const uint64_t shirt = menu_read_pointer(cpu, preview + CHOOSER_PREVIEW_SHIRT);
    if (!shirt || menu_read_pointer(cpu, shirt + MENU_WIDGET_PARENT) != preview ||
        !menu_flag(cpu, shirt, MENU_WIDGET_VISIBLE)) return {};

    // The preview handles the native tap. The decorative child has the preview's
    // dimensions, so use the actual shirt artwork for focus and hit bounds.
    const uint64_t art = shirt + CHOOSER_SHIRT_ART;
    if (menu_read_int(cpu, art) != 1) return {}; // Native unscaled image descriptor.
    const uint64_t image = menu_read_pointer(cpu, art + 8);
    if (!image) return {};
    for (const uint64_t widget : {panel, preview, shirt}) {
        origin.x += menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS);
        origin.y += menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 4);
    }
    origin.w = (float)menu_read_int(cpu, image + GAME_HUD_IMAGE_WIDTH);
    origin.h = (float)menu_read_int(cpu, image + GAME_HUD_IMAGE_HEIGHT);
    const auto target = chooser_tap(view, GAME_MENU_A, shirt, origin, source, dest);
    if (target.hit_bounds.w < target.bounds.w * 0.5f || target.hit_bounds.h < target.bounds.h * 0.5f)
        return {};
    return target;
}

static unsigned chooser_focus_neighbor(const game_menu_focus &focus, unsigned from, bool vertical, int direction)
{
    const auto &origin = focus.nodes[from].target.hit_bounds;
    bool best_aligned = false;
    float best_score = INFINITY;
    unsigned best = 0;
    for (unsigned slot = 1; slot < GAME_MENU_FOCUS_SLOTS; ++slot) {
        const auto &target = focus.nodes[slot].target;
        if (slot == from || !target.enabled) continue;
        const auto &bounds = target.hit_bounds;
        const float dx = (bounds.x - origin.x) + (bounds.w - origin.w) * 0.5f;
        const float dy = (bounds.y - origin.y) + (bounds.h - origin.h) * 0.5f;
        const float along = (vertical ? dy : dx) * direction;
        const float axis_size = vertical ? (std::min)(origin.h, bounds.h) : (std::min)(origin.w, bounds.w);
        if (along <= axis_size * 0.15f) continue;
        const float across = fabsf(vertical ? dx : dy);
        const float span = vertical ? origin.w + bounds.w : origin.h + bounds.h;
        // Prefer a control in the same row or column. Fall back to diagonals
        // when no aligned control exists in the requested direction.
        const bool aligned = across < span * 0.5f;
        const float score = along + 2.0f * across;
        if ((best_aligned && !aligned) || (aligned == best_aligned && score >= best_score)) continue;
        best_aligned = aligned;
        best_score = score;
        best = slot;
    }
    return best;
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
    constexpr unsigned offsets[] = {0, CHOOSER_BUTTON_BUY, CHOOSER_BUTTON_RENT_SLOT, CHOOSER_BUTTON_UPGRADE,
                                    CHOOSER_BUTTON_RENT_PLANT, CHOOSER_BUTTON_BOOST, CHOOSER_BUTTON_FAVORITE};
    unsigned first_offer = 0;
    for (unsigned slot = CHOOSER_FOCUS_BUY; slot <= CHOOSER_FOCUS_HEART; ++slot) {
        const auto target = chooser_details_button(cpu, view, chooser, offsets[slot], origin, source, dest);
        menu_focus_node(view, slot, target, 0, 0, 0, 0, slot == CHOOSER_FOCUS_HEART);
        if (slot == CHOOSER_FOCUS_HEART || !target.enabled) continue;
        const auto &first = focus.nodes[first_offer].target.bounds;
        const float center = target.bounds.x + target.bounds.w * 0.5f;
        const float first_center = first.x + first.w * 0.5f;
        if (!first_offer || center < first_center || (center == first_center && target.bounds.y < first.y))
            first_offer = slot;
    }
    const auto shirt = chooser_costume_target(cpu, view, panel, origin, source, dest);
    const auto &buy = focus.nodes[CHOOSER_FOCUS_BUY].target;
    const auto &upgrade = focus.nodes[CHOOSER_FOCUS_UPGRADE].target;
    const auto &heart = focus.nodes[CHOOSER_FOCUS_HEART].target;
    focus.default_slot = upgrade.enabled ? CHOOSER_FOCUS_UPGRADE : buy.enabled ? CHOOSER_FOCUS_BUY :
                         first_offer ? first_offer : heart.enabled ? CHOOSER_FOCUS_HEART :
                         shirt.enabled ? CHOOSER_FOCUS_SHIRT : 0;
    if (!focus.default_slot) return;
    if (!view->chooser_bank_slot || menu_read_pointer(cpu, view->chooser_bank_slot + CHOOSER_CARD_PACKET) == plant)
        chooser_capture_header_hint(cpu, view, panel, origin, source, dest);

    if (!view->chooser_plant_details) {
        // In plant mode, the native Buy offer unlocks the packet.
        if (!view->chooser_bank_slot && view->row_count && view->rows[0].id == plant &&
            menu_read_int(cpu, view->rows[0].widget + CHOOSER_CARD_STATE) == CHOOSER_CARD_LOCKED)
            menu_register_control(view, buy, view->surface);
        return;
    }

    view->chooser_costume = details.costume && shirt.enabled;
    if (view->chooser_costume) {
        view->input_owner = chooser + 3;
        view->target_count = 0;
        focus = {};
        focus.default_slot = CHOOSER_FOCUS_SHIRT;
    }
    menu_focus_node(view, CHOOSER_FOCUS_SHIRT, shirt, 0, 0, 0, 0, true, 0, "change clothes");
    if (view->chooser_costume) {
        auto &target = focus.nodes[CHOOSER_FOCUS_SHIRT].target;
        target.hide_prompt = 0;
        target.compact_prompt = 1;
    }
    for (unsigned slot = 1; slot < GAME_MENU_FOCUS_SLOTS; ++slot) {
        auto &node = focus.nodes[slot];
        if (!node.target.enabled) continue;
        node.up = chooser_focus_neighbor(focus, slot, true, -1);
        node.down = chooser_focus_neighbor(focus, slot, true, 1);
        node.left = chooser_focus_neighbor(focus, slot, false, -1);
        node.right = chooser_focus_neighbor(focus, slot, false, 1);
    }
    focus.group = GAME_MENU_FOCUS_CHOOSER_PLANT;
    menu_capture_focus(view, view->surface);
}

static game_menu_rect chooser_packet_corners(void *cpu, uint64_t packet, game_menu_rect bounds,
                                              const int32_t *source, const int32_t *dest)
{
    gameplay_packet_focus_bounds(cpu, packet, bounds);
    return menu_surface_bounds(bounds, source, dest);
}

static void chooser_capture_bank_focus(void *cpu, game_menu_view *view, bool details, bool capture_art,
                                       const int32_t *source, const int32_t *dest)
{
    const uint64_t slot = view->chooser_bank_slot;
    if (!slot) return;
    view->input_owner = view->owner + 2;
    view->corner_focus = 0;
    if (view->row_count) view->rows[0].action.enabled = 0;
    if (details) return;

    const uint64_t packet = menu_reflected_object(cpu, slot + CHOOSER_CARD_PACKET);
    game_menu_rect bounds;
    if (!packet || !map_hud_bounds(cpu, packet, &bounds)) return;
    auto action = chooser_tap(view, GAME_MENU_A, packet, bounds, source, dest);
    if (capture_art && action.enabled && !gameplay_packet_has_focus(cpu, packet))
        view->focus.corners = chooser_packet_corners(cpu, packet, bounds, source, dest);
    if (menu_read_int(cpu, packet + CHOOSER_PACKET_FLAGS) & CHOOSER_PACKET_FIXED) return;
    action.hide_prompt = 1;
    action.action_pc = map_call_entry(CHOOSER_CHOOSE_PLANT);
    action.listener = view->owner;
    action.action_argument = slot;
    menu_register_control(view, action, view->surface);
}

static bool menu_capture_seed_chooser(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest,
                                      bool capture_art)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t chooser = map_hud_widget(cpu, "UISeedChooser");
    if (!chooser || menu_read_pointer(cpu, chooser + 0x10) != base + CHOOSER_BASE_TABLE) return false;

    const bool picker_visible = (menu_read_int(cpu, chooser + CHOOSER_VISIBLE_FLAGS) & 1) &&
        (menu_read_int(cpu, chooser + CHOOSER_STATE) | 1) != 3;
    if (!picker_visible) {
        // The native toggle stays actionable while the chooser panel is hidden in View Lawn.
        auto toggle = chooser_view_toggle(cpu, view, source, dest);
        menu_register_control(view, toggle, view->surface);
        if (!view->target_count) return false;

        view->screen = "plant-select-lawn";
        view->owner = view->input_owner = chooser;
        view->modal = 1;
        toggle.button = GAME_MENU_B;
        toggle.hide_prompt = 1;
        menu_register_control(view, toggle, view->surface);
        chooser_capture_hud(cpu, view, source, dest);
        return true;
    }

    view->screen = "plant-select";
    view->owner = view->input_owner = chooser;
    view->modal = 1;
    view->selection_group = GAME_MENU_LIST_CHOOSER;
    view->coop_red_focus = startup.input.coop.secondary && startup.coop.turn == 1;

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
            view->corner_focus = startup.input.coop.secondary || !gameplay_packet_has_focus(cpu, packet);
            if (capture_art && view->corner_focus) {
                auto art_bounds = rect;
                art_bounds.x = truncf(art_bounds.x);
                art_bounds.y = truncf(art_bounds.y);
                view->chooser_grid_corners = chooser_packet_corners(cpu, packet, art_bounds, source, dest);
            }
        }
    }

    const int details_mode = menu_read_int(cpu, chooser + CHOOSER_DETAILS_MODE);
    view->chooser_slot_offer = details_mode == CHOOSER_DETAILS_SLOT &&
        menu_read_pointer(cpu, chooser + CHOOSER_DETAILS_WIDGET) != 0;
    const bool plant_details = !view->chooser_slot_offer && startup.chooser_details.owner == chooser;
    if (!view->chooser_slot_offer && startup.chooser_bank_owner == chooser)
        view->chooser_bank_slot = chooser_bank_card(cpu, chooser, startup.chooser_bank_packet);
    chooser_capture_bank_focus(cpu, view, plant_details, capture_art, source, dest);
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
    if (view->chooser_costume) return true;
    const bool capture_join_prompt = capture_art && !startup.input.coop.secondary &&
                                     !view->chooser_slot_offer && !view->chooser_plant_details;
    chooser_capture_panel_buttons(cpu, view, chooser, origin, source, dest, capture_join_prompt);
    chooser_capture_hud(cpu, view, source, dest);
    menu_register_control(view, chooser_view_toggle(cpu, view, source, dest), view->surface);
    return true;
}

static int chooser_preview_card(void *cpu, uint64_t chooser, uint64_t card)
{
    const uint64_t preview = map_call_entry(CHOOSER_SHOW_PLANT);
    const unsigned long long args[] = {chooser, card, 0};
    return !preview || !card || !startup_guest_callback_parallel(cpu, preview, args, 3);
}

static void chooser_clear_bank_focus()
{
    startup.chooser_bank_owner = startup.chooser_bank_packet = 0;
}

static int chooser_focus_bank_card(void *cpu, uint64_t chooser, uint64_t slot)
{
    startup.chooser_bank_owner = chooser;
    startup.chooser_bank_packet = menu_read_pointer(cpu, slot + CHOOSER_CARD_PACKET);
    startup.chooser_pending_remove = 0;
    startup.menu_activity = 1;
    return chooser_preview_card(cpu, chooser, slot);
}

static uint64_t chooser_grid_left_card(void *cpu, const game_menu_view &view)
{
    if (!view.row_count) return 0;
    const auto &row = view.rows[0];
    const float first_visible = menu_read_float(cpu, row.widget + 4) +
        (view.viewport.y - row.bounds.y - row.bounds.h * 0.5f) / view.scale;
    const float last_visible = first_visible + view.viewport.h / view.scale;

    uint64_t first;
    const unsigned count = map_vector_size(cpu, view.owner + CHOOSER_ROSTER, CHOOSER_CARD_SIZE, 1024, &first);
    uint64_t best = 0;
    float edge = INFINITY, best_distance = INFINITY;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t card = first + i * CHOOSER_CARD_SIZE;
        if (!menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET)) continue;
        const float x = menu_read_float(cpu, card);
        const float y = menu_read_float(cpu, card + 4);
        const float distance = y >= first_visible && y < last_visible ? y - first_visible :
            last_visible - first_visible + fabsf(y - first_visible);
        if (x > edge || (x == edge && distance >= best_distance)) continue;
        best = card;
        edge = x;
        best_distance = distance;
    }
    return best;
}

static int chooser_focus_grid_card(void *cpu, const game_menu_view &view, game_menu_selection &selection, uint64_t next)
{
    if (!next) return 1;
    const auto &row = view.rows[0];
    game_menu_rect bounds = row.bounds;
    bounds.y += (menu_read_float(cpu, next + 4) - menu_read_float(cpu, row.widget + 4)) * view.scale;
    const float reveal = game_menu_reveal(&view, bounds) / view.scale;
    const int scroll = std::clamp((int)view.scroll + (int)(reveal < 0 ? floorf(reveal) : ceilf(reveal)),
                                  0, (std::max)(0, (int)view.scroll_max));
    selection = {view.owner, menu_read_pointer(cpu, next + CHOOSER_CARD_PACKET), (float)scroll};
    memcpy(startup_host_ptr(cpu, view.owner + CHOOSER_SCROLL), &scroll, sizeof scroll);
    return chooser_preview_card(cpu, view.owner, next);
}

static int chooser_return_to_grid(void *cpu, const game_menu_view &view, game_menu_selection &selection)
{
    chooser_clear_bank_focus();
    startup.chooser_pending_remove = 0;
    startup.menu_activity = 1;
    return chooser_focus_grid_card(cpu, view, selection, chooser_grid_left_card(cpu, view));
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
            chooser_clear_bank_focus();
            startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_SLOT] = {};
        }
        return;
    }
    if (view.chooser_slot_offer || startup.chooser_bank_owner != view.owner)
        chooser_clear_bank_focus();
    if (view.chooser_slot_offer || startup.chooser_details.owner != view.owner)
        chooser_clear_plant_focus();
    else if (!view.chooser_costume)
        startup.chooser_details.costume = false;
    if (!view.chooser_slot_offer || !view.focus.selected)
        startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_SLOT] = {};
    if (view.focus.selected)
        startup.menu_focus[view.focus.group] = {view.input_owner, view.focus.selected};
}

static bool chooser_profile_owns_plant(void *cpu, uint64_t type)
{
    if (!type) return false;
    const uint64_t manager = menu_read_pointer(cpu, kGuestModules[2].base + MENU_PROFILE_MANAGER_SLOT);
    const unsigned long long profile_args[] = {manager};
    const uint64_t profile = menu_has_type(cpu, manager, MENU_PROFILE_MANAGER_TYPE) ?
        menu_query(cpu, MENU_PROFILE_CURRENT, profile_args, 1) : 0;
    if (!profile) return false;

    // The same ownership check the guest uses to classify unowned roster packets.
    const unsigned long long args[] = {startup_guest_ptr(cpu, &type), profile};
    return (menu_query(cpu, CHOOSER_PROFILE_OWNS_PLANT, args, 2) & 1) != 0;
}

static void chooser_enter_plant_details(void *cpu, const game_menu_view &view)
{
    const uint64_t plant_handle = view.owner + CHOOSER_DETAILS_PACKET;
    const uint64_t plant = menu_read_pointer(cpu, plant_handle);
    const uint64_t card = chooser_roster_card(cpu, view.owner, plant);
    const bool in_roster = card && menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET) == plant;
    uint64_t unlock_type = 0;
    if (view.focus.nodes[CHOOSER_FOCUS_BUY].target.enabled) {
        const uint64_t packet = menu_reflected_object(cpu, plant_handle);
        if (packet) unlock_type = menu_read_pointer(cpu, packet + CHOOSER_PACKET_PLANT_TYPE);
        if (chooser_profile_owns_plant(cpu, unlock_type)) unlock_type = 0;
    }
    const uint64_t selection = in_roster && !view.chooser_bank_slot ? plant : view.preferred_row;
    startup.chooser_details = {view.owner, plant, selection, unlock_type, (int)view.scroll, false};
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

static int chooser_leave_plant_details(void *cpu, const game_menu_view &view, game_menu_selection &selection,
                                       bool restore_selection)
{
    const auto details = startup.chooser_details;
    chooser_clear_plant_focus();
    startup.menu_activity = 1;
    const uint64_t presented = menu_read_pointer(cpu, view.owner + CHOOSER_DETAILS_PACKET);
    if (view.chooser_bank_slot) {
        const uint64_t packet = menu_read_pointer(cpu, view.chooser_bank_slot + CHOOSER_CARD_PACKET);
        return presented == packet || chooser_focus_bank_card(cpu, view.owner, view.chooser_bank_slot);
    }
    // A native pointer selection may already have replaced the focused plant.
    if (!restore_selection && presented && presented != details.plant) {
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

static int chooser_update_plant_details(void *cpu, const game_menu_view &view, game_menu_intent intent,
                                        game_menu_selection &selection)
{
    const bool back = (intent.pressed & CHOOSER_DETAILS_BACK_BUTTONS) != 0;
    if (view.chooser_costume && back) {
        startup.chooser_details.costume = false;
        startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_PLANT] = {view.owner + 1, CHOOSER_FOCUS_SHIRT};
        startup.menu_activity = 1;
        return 1;
    }
    if (back || (!view.focus.selected && !view.chooser_costume))
        return chooser_leave_plant_details(cpu, view, selection, back);
    if (!view.focus.selected) return 1;
    if (intent.pressed & (1u << GAME_MENU_A)) {
        if (view.focus.selected == CHOOSER_FOCUS_SHIRT && !view.chooser_costume) {
            startup.chooser_details.costume = true;
            startup.menu_activity = 1;
            return 1;
        }
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = view.focus.nodes[view.focus.selected].target.widget;
        startup.menu_tap_button = GAME_MENU_A;
        startup.menu_activity = 1;
    } else {
        chooser_move_focus(view, intent);
    }
    return 1;
}

static unsigned chooser_coop_slots(void *cpu, uint64_t chooser, uint64_t key, uint64_t plant)
{
    uint64_t bank;
    const auto count = map_vector_size(cpu, chooser + CHOOSER_BANK, CHOOSER_CARD_SIZE, 32, &bank);
    unsigned matches = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto slot = bank + i * CHOOSER_CARD_SIZE;
        const auto state = menu_read_int(cpu, slot + CHOOSER_CARD_STATE);
        if (state != CHOOSER_SLOT_ARRIVING && state != CHOOSER_SLOT_PLANT) continue;
        const auto packet = menu_reflected_object(cpu, slot + CHOOSER_CARD_PACKET);
        if (!packet || menu_read_int(cpu, packet + CHOOSER_PACKET_FLAGS) & CHOOSER_PACKET_FIXED) continue;
        if (menu_read_pointer(cpu, slot + CHOOSER_CARD_PACKET) == key ||
            (plant && menu_read_pointer(cpu, packet + CHOOSER_PACKET_PLANT_TYPE) == plant)) matches |= 1u << i;
    }
    return matches;
}

static bool chooser_coop_can_pick(void *cpu, uint64_t chooser)
{
    if (menu_read_int(cpu, chooser + CHOOSER_BANK_FILLED) >=
        menu_read_int(cpu, chooser + CHOOSER_BANK_CAPACITY)) return false;
    uint64_t roster;
    const auto count = map_vector_size(cpu, chooser + CHOOSER_ROSTER, CHOOSER_CARD_SIZE, 1024, &roster);
    for (unsigned i = 0; i < count; ++i) {
        const auto card = roster + i * CHOOSER_CARD_SIZE;
        if (menu_read_int(cpu, card + CHOOSER_CARD_STATE) == 0 &&
            menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET)) return true;
    }
    return false;
}

static void chooser_coop_set_turn(void *cpu, unsigned player)
{
    auto &coop = startup.coop;
    auto &selection = startup.menu_selections[GAME_MENU_LIST_CHOOSER];
    coop.chooser_focus[coop.turn] = selection;
    const auto previous = coop.turn;
    coop.turn = player;
    selection = coop.chooser_focus[player];
    if (selection.widget != coop.chooser) selection = coop.chooser_focus[previous];
    if (selection.widget == coop.chooser) {
        const int scroll = std::clamp((int)selection.scroll, 0,
                                     (std::max)(0, menu_read_int(cpu, coop.chooser + CHOOSER_SCROLL_MAX)));
        memcpy(startup_host_ptr(cpu, coop.chooser + CHOOSER_SCROLL), &scroll, sizeof scroll);
    }
    chooser_clear_plant_focus();
    chooser_clear_bank_focus();
    startup.chooser_pending_remove = 0;
    coop.routed_wait = true;
}

static bool chooser_coop_acknowledge(void *cpu, uint64_t chooser)
{
    auto &coop = startup.coop;
    if (!coop.pending_pick || coop.pending_chooser != chooser) return false;
    const auto expected_device = coop.turn ? startup.input.coop.secondary : startup.input.coop.primary;
    const bool accepted = (chooser_coop_slots(cpu, chooser, coop.pending_pick, coop.pending_plant) &
                           ~coop.pick_slots) != 0;
    if (!accepted && ++coop.pick_age < 24 && coop.pending_picker == expected_device) return false;
    coop.pending_pick = 0;
    if (accepted)
        gameplay_coop_trace("chooser-pick", coop.turn, coop.pending_picker, startup.input.menu_pad.time, coop.pending_plant);
    if (!accepted || !startup.input.coop.secondary || expected_device != coop.pending_picker ||
        !chooser_coop_can_pick(cpu, chooser)) return false;
    chooser_coop_set_turn(cpu, 1 - coop.turn);
    return true;
}

static int chooser_run_action(void *cpu, const game_menu_view &view, const game_menu_target &action,
                              game_menu_selection &selection)
{
    const bool bank_remove = view.chooser_bank_slot && action.button == GAME_MENU_A;
    const bool remove = bank_remove || action.button == GAME_MENU_B;
    auto &coop = startup.coop;
    if (!remove && startup.input.coop.secondary && !view.chooser_slot_offer && !view.chooser_plant_details &&
        action.button == GAME_MENU_A && action.action_pc == map_call_entry(CHOOSER_CHOOSE_PLANT)) {
        if (coop.pending_pick) return 1;
        const auto card = action.action_argument;
        const auto packet = menu_reflected_object(cpu, card + CHOOSER_CARD_PACKET);
        if (!packet || menu_read_int(cpu, card + CHOOSER_CARD_STATE) != 0) return 1;
        coop.pending_pick = menu_read_pointer(cpu, card + CHOOSER_CARD_PACKET);
        coop.pending_plant = menu_read_pointer(cpu, packet + CHOOSER_PACKET_PLANT_TYPE);
        coop.pick_slots = chooser_coop_slots(cpu, view.owner, coop.pending_pick, coop.pending_plant);
        coop.pending_chooser = view.owner;
        coop.pending_picker = coop.turn ? startup.input.coop.secondary : startup.input.coop.primary;
        coop.pick_age = 0;
    }
    uint64_t next_packet = startup.chooser_bank_packet;
    if (remove) {
        if (menu_read_int(cpu, action.action_argument + CHOOSER_CARD_STATE) == CHOOSER_SLOT_ARRIVING) {
            startup.chooser_pending_remove = action.widget;
            return 1;
        }
        startup.chooser_pending_remove = 0;
        if (bank_remove) {
            const uint64_t packet = menu_read_pointer(cpu, view.chooser_bank_slot + CHOOSER_CARD_PACKET);
            uint64_t next = chooser_bank_card(cpu, view.owner, packet, 1);
            if (next == view.chooser_bank_slot) next = chooser_bank_card(cpu, view.owner, packet, -1);
            next_packet = menu_read_pointer(cpu, next + CHOOSER_CARD_PACKET);
        }
    }
    const unsigned long long args[] = {action.listener, action.action_argument};
    if (startup_guest_callback_parallel(cpu, action.action_pc, args, 2)) return 0;
    if (!remove) return 1;
    const uint64_t refresh = map_call_entry(CHOOSER_REFRESH_AFTER_REMOVE);
    if (refresh && startup_guest_callback_parallel(cpu, refresh, args, 1)) return 0;
    if (view.chooser_bank_slot) {
        const uint64_t next = chooser_bank_card(cpu, view.owner, next_packet);
        if (next) return chooser_focus_bank_card(cpu, view.owner, next);
        return 1; // Re-enter the grid from a fresh capture after the guest mutates the roster.
    }
    return chooser_preview_card(cpu, view.owner, chooser_roster_card(cpu, view.owner, selection.selected));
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
    if (view->chooser_bank_slot) {
        if (!intent.step && intent.adjust > 0) return chooser_return_to_grid(cpu, *view, *selection);
        const uint64_t next = intent.step ? chooser_bank_card(cpu, view->owner, startup.chooser_bank_packet, intent.step)
                                          : view->chooser_bank_slot;
        if (next && menu_read_pointer(cpu, next + CHOOSER_CARD_PACKET) != startup.chooser_bank_packet)
            return chooser_focus_bank_card(cpu, view->owner, next);
        return 1;
    }
    if (!view->row_count) return 1;
    const uint64_t chooser = view->owner;
    const auto &row = view->rows[0];
    const uint64_t next = chooser_step(cpu, chooser, row.widget, intent.adjust, intent.step);
    if (!view->chooser_slot_offer && next == row.widget && !intent.step && intent.adjust < 0) {
        const uint64_t edge = chooser_grid_left_card(cpu, *view);
        if (edge && menu_read_float(cpu, edge) == menu_read_float(cpu, row.widget)) {
            const uint64_t slot = chooser_bank_card(cpu, chooser, 0);
            if (slot) return chooser_focus_bank_card(cpu, chooser, slot);
        }
    }
    const bool initial = selection->widget != chooser;
    if (!initial && next == row.widget && !(view->chooser_slot_offer && (intent.adjust || intent.step))) return 1;
    if (next != row.widget) startup.menu_activity = 1;
    return chooser_focus_grid_card(cpu, *view, *selection, next);
}

#endif
