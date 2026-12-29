/* Controller actions on the live board HUD. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAMEPLAY_HUD_H
#define PVZ2_GUEST_GAMEPLAY_HUD_H

#include <algorithm>

enum {
    GAME_HUD_UI_ANCHORED_BOUNDS = 0x5c1788, GAME_HUD_VISIBLE_VFUNC = 0xa8,
    GAME_HUD_CHILDREN = 0x78,
    GAME_HUD_POSITION = 0x58, GAME_HUD_BOTTOM_INSET = 12,
    GAME_HUD_SHOVEL_TYPE = 0x24ccf70, GAME_HUD_POWER_HOLDER_TYPE = 0x2421250,
    GAME_HUD_TURBO_TYPE = 0x24b2dc0,
    GAME_HUD_START_TYPE = 0x2395470, GAME_HUD_START_FACE = 0x1a8,
    GAME_HUD_FOOD_TYPE = 0x24c21b0, GAME_HUD_FOOD_BUY_ENABLED = 0x1a5,
    GAME_HUD_FOOD_OFFER_OPEN = 0x1b1, GAME_HUD_FOOD_OFFER_IMAGE = 0x2590ee0,
    GAME_HUD_FOOD_BUY_BOUNDS = 0x1311ba4, GAME_HUD_FOOD_HIT_TEST = 0x13126ec,
    GAME_HUD_FOOD_BUY = 0x13123cc,
    GAME_HUD_ATLAS_IMAGE = 0x5d7904, GAME_HUD_IMAGE_WIDTH = 0x48, GAME_HUD_IMAGE_HEIGHT = 0x4c,
    GAME_HUD_POWER_TYPE = 0x249dfa0, GAME_HUD_POWER_DISABLED = 0x1c8,
    GAME_HUD_BOARD_POWER_MODULE = 0xaa1348, GAME_HUD_POWER_CANCEL = 0x8e35f8, GAME_HUD_BOARD_CURSOR = 0x408,
    GAME_HUD_SELECTED_POWER = 0x28, GAME_HUD_POWER_TOSS_TYPE = 0x24cf5b0,
    GAME_HUD_POWER_SNOWBALL_TYPE = 0x239ef58,
    GAME_HUD_SHOVEL_CURSOR = PLAY_CURSOR_SHOVEL, GAME_HUD_FOOD_CURSOR = 0x241d3a0,
    GAME_HUD_BANANA_CURSOR = 0x23aa320, GAME_HUD_MISSILETOE_CURSOR = 0x2437470,
    GAME_HUD_LAUNCHER_CURSOR = 0x24c6430, GAME_HUD_ESCAPE_ROOT_CURSOR = 0x243f9a0,
};

static constexpr unsigned gameplay_power_cancel_buttons = (1u << GAME_MENU_X) | (1u << GAME_MENU_B);

static uint64_t gameplay_power_manager(void *cpu, uint64_t board)
{
    const unsigned long long args[] = {board};
    return board ? menu_query(cpu, GAME_HUD_BOARD_POWER_MODULE, args, 1) : 0;
}

static bool gameplay_cancel_power(void *cpu, uint64_t board)
{
    const unsigned long long args[] = {gameplay_power_manager(cpu, board)};
    const auto cancel = map_call_entry(GAME_HUD_POWER_CANCEL);
    return !args[0] || !cancel || !startup_guest_callback_parallel(cpu, cancel, args, 1);
}

static void gameplay_store_hud_position(void *cpu)
{
    // Replace the final native anchor store. Art, hit testing and child
    // positions then use the same origin, including during HUD animations.
    const uint64_t widget = cpu_x(cpu)[19];
    int32_t position[2];
    memcpy(position, (const char *)cpu + SNX_CPU_V, sizeof position);
    if (startup.menu_layout_supported) {
        const uint64_t base = kGuestModules[2].base;
        const uint64_t type = menu_read_pointer(cpu, widget) - base;
        if (type == GAME_HUD_POWER_HOLDER_TYPE || type == GAME_HUD_FOOD_TYPE || type == GAME_HUD_SHOVEL_TYPE) {
            const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
            const float scale = scale_source ? menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE) : 0;
            if (scale > 0 && scale < 16) position[1] -= (int)(scale * GAME_HUD_BOTTOM_INSET);
        }
    }
    memcpy(startup_host_ptr(cpu, widget + GAME_HUD_POSITION), position, sizeof position);
}

static bool gameplay_hud_bounds(void *cpu, uint64_t widget, unsigned offset, game_menu_rect *bounds)
{
    const uint64_t entry = map_call_entry(offset);
    if (!widget || !entry) return false;
    int32_t rect[4] = {};
    const unsigned long long args[] = {widget};
    if (startup_guest_callback_args(cpu, entry, args, 1, nullptr, startup_guest_ptr(cpu, rect), nullptr) ||
        rect[2] <= 0 || rect[3] <= 0) return false;
    *bounds = {(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3]};
    return true;
}

static bool gameplay_hud_visible(void *cpu, uint64_t widget)
{
    const uint64_t vtable = menu_read_pointer(cpu, widget);
    const uint64_t entry = menu_read_pointer(cpu, vtable ? vtable + GAME_HUD_VISIBLE_VFUNC : 0);
    const unsigned long long args[] = {widget};
    unsigned long long result = 0;
    return entry && startup_has_code(entry) &&
           !startup_guest_callback_result(cpu, entry, args, 1, &result) && (result & 1);
}

static bool gameplay_hud_hit(void *cpu, uint64_t widget, game_menu_rect bounds, unsigned hit = MENU_UI_HIT_TEST)
{
    const unsigned long long args[] = {widget, (uint32_t)(int32_t)(bounds.x + bounds.w / 2),
                                       (uint32_t)(int32_t)(bounds.y + bounds.h / 2)};
    return (menu_query(cpu, hit, args, 3) & 1) != 0;
}

static game_menu_target gameplay_hud_target(uint64_t widget, unsigned button, game_menu_rect bounds)
{
    game_menu_target target = {};
    target.widget = widget;
    target.button = button;
    target.bounds = bounds;
    target.enabled = 1;
    return target;
}

static const game_menu_target *gameplay_hud_shortcut(const game_menu_view &view, unsigned pressed)
{
    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &action = view.targets[i];
        if (action.enabled && (pressed & (1u << action.button)) &&
            action.anchor != GAME_MENU_SHOVEL_PROMPT &&
            action.button != GAME_MENU_LT && action.button != GAME_MENU_RT && action.button != GAME_MENU_Y)
            return &action;
    }
    return nullptr;
}

static void gameplay_schedule_hud_tap(const game_menu_view &view, const game_menu_target &action)
{
    startup.menu_tap_owner = view.input_owner;
    startup.menu_tap_widget = action.widget;
    startup.menu_tap_button = action.button;
}

static void gameplay_capture_food(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t food = map_hud_widget(cpu, "UIPlantfood");
    game_menu_rect whole;
    if (!menu_has_type(cpu, food, GAME_HUD_FOOD_TYPE) ||
        !gameplay_hud_bounds(cpu, food, GAME_HUD_UI_ANCHORED_BOUNDS, &whole)) return;

    game_menu_rect leaf = whole;
    leaf.w = (std::min)(leaf.w, leaf.h);
    if (gameplay_hud_hit(cpu, food, leaf)) {
        auto target = gameplay_hud_target(food, GAME_MENU_Y, menu_surface_bounds(leaf, source, dest));
        target.anchor = GAME_MENU_SHOVEL_PROMPT;
        menu_register_control(view, target, view->surface);
        view->gameplay.keyboard_hud[GAME_KEY_PLANT_FOOD - GAME_KEY_SHOVEL] =
            game_menu_clip(view->surface, target.bounds);
    }

    game_menu_rect buy;
    if (!menu_flag(cpu, food, GAME_HUD_FOOD_BUY_ENABLED) ||
        !gameplay_hud_visible(cpu, food) ||
        !gameplay_hud_bounds(cpu, food, GAME_HUD_FOOD_BUY_BOUNDS, &buy)) return;
    if (!gameplay_hud_hit(cpu, food, buy, GAME_HUD_FOOD_HIT_TEST)) return;
    view->gameplay.food_widget = food;
    view->gameplay.food_buy = menu_surface_bounds(buy, source, dest);
}

static void gameplay_food_offer(void *cpu, uint64_t widget, bool open)
{
    // Own only the native offer's visibility, never stock, price or purchase eligibility.
    // Re-resolve the HUD before touching a widget saved across a screen transition.
    if (widget && map_hud_widget(cpu, "UIPlantfood") == widget &&
        menu_has_type(cpu, widget, GAME_HUD_FOOD_TYPE))
        *(uint8_t *)startup_host_ptr(cpu, widget + GAME_HUD_FOOD_OFFER_OPEN) = open ? 1 : 0;
}

static void gameplay_capture_powers(void *cpu, game_menu_view *view, const int32_t *source,
                                    const int32_t *dest, unsigned selected)
{
    const uint64_t holder = map_hud_widget(cpu, "UIPowerupHolder");
    if (!gameplay_hud_visible(cpu, holder)) return;
    uint64_t children;
    const unsigned count = map_vector_size(cpu, holder + GAME_HUD_CHILDREN, 8, 32, &children);
    game_menu_target actions[GAME_PLAY_POWERS] = {};
    unsigned size = 0;
    for (unsigned i = 0; i < count && size < GAME_PLAY_POWERS; ++i) {
        const uint64_t widget = menu_reflected_object(cpu, children + i * 8);
        game_menu_rect bounds;
        if (menu_has_type(cpu, widget, GAME_HUD_POWER_TYPE) &&
            gameplay_hud_bounds(cpu, widget, GAME_HUD_UI_ANCHORED_BOUNDS, &bounds) &&
            gameplay_hud_hit(cpu, widget, bounds)) {
            actions[size++] = gameplay_hud_target(widget, GAME_MENU_X, menu_surface_bounds(bounds, source, dest));
        }
    }
    if (!size) return;
    std::sort(actions, actions + size, [](const game_menu_target &a, const game_menu_target &b) {
        return a.bounds.x < b.bounds.x;
    });
    auto &board = view->gameplay;
    board.power_mask = (1u << size) - 1;
    board.power_index = selected < size ? selected : 0;
    for (unsigned i = 0; i < size; ++i)
        if (!menu_flag(cpu, actions[i].widget, GAME_HUD_POWER_DISABLED)) {
            board.power_widgets[i] = actions[i].widget;
            board.keyboard_hud[GAME_KEY_POWER_Z - GAME_KEY_SHOVEL + i] =
                game_menu_clip(view->surface, actions[i].bounds);
        }
    const auto &action = actions[board.power_index];
    // During Last Stand preparation the visible start button owns X.
    if (!gameplay_hud_shortcut(*view, 1u << GAME_MENU_X) &&
        !menu_flag(cpu, action.widget, GAME_HUD_POWER_DISABLED))
        menu_register_control(view, action, view->surface);
    if (size < 2) return;
    auto previous = actions[0];
    previous.button = GAME_MENU_LT;
    previous.anchor = GAME_MENU_TAB_LEFT;
    menu_register_control(view, previous, view->surface);
    auto next = actions[size - 1];
    next.button = GAME_MENU_RT;
    next.anchor = GAME_MENU_TAB_RIGHT;
    menu_register_control(view, next, view->surface);
}

static void gameplay_capture_hud(void *cpu, game_menu_view *view, const int32_t *source,
                                 const int32_t *dest, unsigned power_index)
{
    static const struct { const char *name; unsigned button; } controls[] = {
        {"UIPauseButton", GAME_MENU_MENU}, {"UIFastForwardButton", GAME_MENU_VIEW},
        {"UIShovel", GAME_MENU_B}, {"UIStartGameButton", GAME_MENU_X},
    };
    for (const auto &control : controls) {
        if (view->gameplay.camel_matching && control.button != GAME_MENU_MENU && control.button != GAME_MENU_VIEW)
            continue;
        const uint64_t widget = map_hud_widget(cpu, control.name);
        game_menu_rect bounds;
        if (!gameplay_hud_bounds(cpu, widget, GAME_HUD_UI_ANCHORED_BOUNDS, &bounds) ||
            !gameplay_hud_hit(cpu, widget, bounds)) continue;
        if (control.button == GAME_MENU_VIEW &&
            (!menu_has_type(cpu, widget, GAME_HUD_TURBO_TYPE) || !gameplay_hud_visible(cpu, widget))) continue;
        auto target = gameplay_hud_target(widget, control.button, menu_surface_bounds(bounds, source, dest));
        if (control.button == GAME_MENU_X) {
            if (!menu_has_type(cpu, widget, GAME_HUD_START_TYPE)) continue;
            // The HUD wrapper receives the tap, and its button draws the label.
            const uint64_t face = menu_read_pointer(cpu, widget + GAME_HUD_START_FACE);
            if (!face || menu_flag(cpu, face, MENU_WIDGET_DISABLED)) continue;
            target.inline_widget = face;
            target.inline_glyph = GAME_MENU_INLINE_ROCK;
            target.hide_prompt = 1;
        }
        if (control.button == GAME_MENU_B) target.anchor = GAME_MENU_SHOVEL_PROMPT;
        if (control.button == GAME_MENU_MENU || control.button == GAME_MENU_VIEW)
            target.anchor = GAME_MENU_BOARD_CORNER;
        menu_register_control(view, target, view->surface);
        if (control.button == GAME_MENU_B) {
            view->gameplay.shovel_enabled = target.enabled;
            view->gameplay.keyboard_hud[GAME_KEY_SHOVEL - GAME_KEY_SHOVEL] =
                game_menu_clip(view->surface, target.bounds);
        }
        if (control.button == GAME_MENU_VIEW)
            view->gameplay.keyboard_hud[GAME_KEY_FAST_FORWARD - GAME_KEY_SHOVEL] =
                game_menu_clip(view->surface, target.bounds);
    }
    if (view->gameplay.camel_matching) return;
    gameplay_capture_food(cpu, view, source, dest);
    gameplay_capture_powers(cpu, view, source, dest, power_index);
    const uint64_t board = view->gameplay.board;
    const uint64_t cursor = menu_read_pointer(cpu, board ? board + GAME_HUD_BOARD_CURSOR : 0);
    view->gameplay.aiming_plant = menu_has_type(cpu, cursor, GAME_HUD_BANANA_CURSOR) ||
        menu_has_type(cpu, cursor, GAME_HUD_MISSILETOE_CURSOR) ||
        menu_has_type(cpu, cursor, GAME_HUD_LAUNCHER_CURSOR) ||
        menu_has_type(cpu, cursor, GAME_HUD_ESCAPE_ROOT_CURSOR);
    view->gameplay.tool_active = view->gameplay.aiming_plant || menu_has_type(cpu, cursor, GAME_HUD_SHOVEL_CURSOR) ||
                                 menu_has_type(cpu, cursor, GAME_HUD_FOOD_CURSOR) ||
                                 menu_has_type(cpu, cursor, PLAY_CURSOR_PLANT);
    if (const auto module = gameplay_power_manager(cpu, board)) {
        // The module copies the selected power to its in-use slot only
        // after the first hit. Resolve the selection before that hit.
        const uint64_t power = menu_reflected_object(cpu, module + GAME_HUD_SELECTED_POWER);
        view->gameplay.power_active = power != 0;
        if (menu_has_type(cpu, power, GAME_HUD_POWER_TOSS_TYPE))
            view->gameplay.power_toss = power;
        if (menu_has_type(cpu, power, GAME_HUD_POWER_SNOWBALL_TYPE))
            view->gameplay.power_snowball = power;
    }
}

#endif
