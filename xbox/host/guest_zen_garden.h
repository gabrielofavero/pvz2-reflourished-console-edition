/* Controller adapter for the native Zen Garden and its Sprouts shop. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_ZEN_GARDEN_H
#define PVZ2_GUEST_ZEN_GARDEN_H

#include <algorithm>

enum {
    ZEN_SCENE_TYPE = 0x2391680, ZEN_SCENE_STATE = 0xd0, ZEN_SCENE_READY = 2, ZEN_SCENE_SLOTS = 0x1a0,
    ZEN_SLOT_TYPE = 0x2392b90, ZEN_SLOT_NUMBER = 0xf0,
    ZEN_SLOT_BUY = 0x100, ZEN_SLOT_SPEED_UP = 0x108, ZEN_SLOT_LOCK = 0x110,
    ZEN_HUD_TYPE = 0x23984d0, ZEN_HUD_PREFAB = 0xe8,
    ZEN_SHOVEL_TYPE = 0x23ad9d8, ZEN_INPUT_SLOT = 0x256cbb8, ZEN_TOOL_MODE = 0x8,
    ZEN_TOOL_CURSOR = 0x1d0, ZEN_TOOL_CURSOR_TYPE = 0x237c870, ZEN_TOOL_CURSOR_POSITION = 0x38,
    ZEN_TOOL_CURSOR_VISIBLE = 0x68, ZEN_TOOL_CURSOR_EQUIPPED = 0x69, ZEN_TOOL_CURSOR_SIZE = 0x74,
    ZEN_REMOVAL_TOOL = 2, ZEN_BANK_TYPE = 0x239c9f0,
    ZEN_BANK_RESOLVE_IMAGE = 0x5e7aa4, ZEN_BANK_IMAGE_NO_PLUS = 0x2570c80,
    ZEN_BANK_SCALED_IMAGE_DRAW = 0x15506a8, ZEN_BANK_IMAGE_DRAW_RETURN = 0x7d6850,
    ZEN_COLUMNS = 4, ZEN_ROWS = 3,
    ZEN_QUICK_SHOP_TYPE = 0x249eab0, ZEN_SHOP_PREFAB = 0xe8, ZEN_SHOP_NAME = 0x1f8,
    ZEN_SHOP_LIST_TYPE = 0x23944f8, ZEN_CARD_TYPE = 0x24d4bf0, ZEN_CARD_BODY_TYPE = 0x23aacf0,
    ZEN_PURCHASE_CONTENT_TYPE = 0x2425e50, ZEN_PURCHASE_BUTTONS_TYPE = 0x24a7d30,
};

static unsigned zen_index(const game_grid_cursor &cursor, const game_menu_view &view)
{
    const auto &zen = view.zen;
    const unsigned column = (unsigned)cursor.column, row = (unsigned)cursor.row;
    const unsigned index = column < zen.columns && row < zen.rows ? row * zen.columns + column : 0;
    return index < view.row_count ? index : view.row_count - 1;
}

static void zen_capture_cursor(game_menu_view *view, const game_grid_cursor &cursor, bool current)
{
    auto &zen = view->zen;
    if (!view->row_count || (current && cursor.pointer_active)) return;
    const auto &row = view->rows[current ? zen_index(cursor, *view) : 0];
    if (!row.id) return;
    zen.show_cursor = true;
    zen.cell = row.bounds;
    menu_register_control(view, row.action, view->surface);
}

static void zen_capture_sprout_bank(void *cpu, game_menu_view *view,
                                    const int32_t *source, const int32_t *dest)
{
    const uint64_t bank = map_hud_widget(cpu, "UISproutBank");
    game_menu_rect bounds;
    if (!menu_has_type(cpu, bank, ZEN_BANK_TYPE) || !map_hud_bounds(cpu, bank, &bounds)) return;
    // The native hit area covers the counter. Keep the tap and replacement on the plus.
    const float size = bounds.h * 0.52f;
    const game_menu_rect plus = {bounds.x + bounds.w - size - bounds.h * 0.04f,
                                 bounds.y + (bounds.h - size) * 0.5f, size, size};
    const unsigned long long args[] = {bank, (uint32_t)(plus.x + plus.w * 0.5f), (uint32_t)(plus.y + plus.h * 0.5f)};
    if (!(menu_query(cpu, MENU_UI_HIT_TEST, args, 3) & 1)) return;
    game_menu_target target{};
    target.widget = bank;
    target.bounds = menu_surface_bounds(plus, source, dest);
    target.button = GAME_MENU_Y;
    target.enabled = 1;
    if (startup.zen_sprout_bank_draw == bank && startup.zen_sprout_bank_replaced)
        target.anchor = GAME_MENU_REPLACE_ICON;
    const unsigned count = view->target_count;
    menu_register_control(view, target, view->surface);
    if (view->collect_info_art && view->target_count > count &&
        startup.video && (startup.video->inline_glyphs & (1u << GAME_MENU_Y)) && !startup.keyboard)
        startup.zen_sprout_bank_draw = bank;
}

static void zen_draw_sprout_bank_image(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    const auto base = kGuestModules[2].base;
    if (startup.zen_sprout_bank_draw && x[1] && x[30] == base + ZEN_BANK_IMAGE_DRAW_RETURN &&
        startup_current_thread(cpu) == &startup.main_thread) {
        const unsigned long long args[] = {base + ZEN_BANK_IMAGE_NO_PLUS};
        const auto replacement = menu_query(cpu, ZEN_BANK_RESOLVE_IMAGE, args, 1);
        if (replacement) {
            // Use the guest's plus-free art without changing the sprout or counter scale.
            const auto image = x[1];
            const int32_t w = menu_read_int(cpu, image + DIALOG_IMAGE_WIDTH);
            const int32_t h = menu_read_int(cpu, image + DIALOG_IMAGE_HEIGHT);
            const int32_t replacement_w = menu_read_int(cpu, replacement + DIALOG_IMAGE_WIDTH);
            const int32_t replacement_h = menu_read_int(cpu, replacement + DIALOG_IMAGE_HEIGHT);
            if (w > 0 && h > 0 && replacement_w > 0 && replacement_h > 0) {
                x[1] = replacement;
                x[4] = (uint32_t)((int64_t)(int32_t)x[4] * replacement_w / w);
                x[5] = (uint32_t)((int64_t)(int32_t)x[5] * replacement_h / h);
                startup.zen_sprout_bank_replaced = true;
            }
        }
    }
    ((void (*)(void *, unsigned long long))startup.zen_native_scaled_image)(cpu, pc);
}

static uint64_t zen_shovel(void *cpu, uint64_t hud)
{
    const uint64_t instance = menu_read_pointer(cpu, hud + ZEN_HUD_PREFAB);
    const uint64_t shovel = menu_hot_widget(cpu, instance, "ButtonGardeningGlove");
    return menu_has_type(cpu, shovel, ZEN_SHOVEL_TYPE) ? shovel : 0;
}

static void zen_capture_pots(void *cpu, game_menu_view *view, uint64_t scene,
                             const int32_t *source, const int32_t *dest)
{
    uint64_t slots;
    constexpr unsigned capacity = ZEN_COLUMNS * ZEN_ROWS;
    if (map_vector_size(cpu, scene + ZEN_SCENE_SLOTS, 8, capacity, &slots) != capacity) return;
    view->zen.columns = ZEN_COLUMNS;
    view->zen.rows = ZEN_ROWS;
    view->row_count = capacity;
    for (unsigned i = 0; i < capacity; ++i) {
        const uint64_t slot = menu_read_pointer(cpu, slots + 8 * i);
        if (!menu_has_type(cpu, slot, ZEN_SLOT_TYPE)) continue;
        const unsigned number = (unsigned)menu_read_int(cpu, slot + ZEN_SLOT_NUMBER);
        const unsigned column = number / 100, line = number % 100;
        if (column >= ZEN_COLUMNS || line >= ZEN_ROWS) continue;
        auto &row = view->rows[line * ZEN_COLUMNS + column];
        // The guest keeps the speed-up button anchored beside its pot while hidden.
        const uint64_t widget = menu_read_pointer(cpu, slot + ZEN_SLOT_SPEED_UP);
        if (!menu_has_type(cpu, widget, MENU_BUTTON_TYPE)) continue;
        const float sx = (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS);
        const float sy = (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 4);
        const float sw = (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 8);
        const float sh = (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 12);
        const float x = sx - sw * 0.12f, y = sy - sh * 0.72f;
        row.id = slot;
        row.bounds = menu_surface_bounds({x - sw * 0.65f, y - sh * 1.65f, sw * 1.3f, sh * 3}, source, dest);
        row.action.widget = widget;
        row.action.button = GAME_MENU_A;
        row.action.bounds = menu_surface_bounds({x - sw * 0.2f, y - sh * 0.3f, sw * 0.4f, sh * 0.6f}, source, dest);
        row.action.hide_prompt = 1;
        const uint64_t buy = menu_read_pointer(cpu, slot + ZEN_SLOT_BUY);
        const uint64_t lock = menu_read_pointer(cpu, slot + ZEN_SLOT_LOCK);
        const auto purchase = menu_control(cpu, view, buy, GAME_MENU_A, source, dest);
        row.action.enabled = !purchase.enabled && (!lock || !menu_flag(cpu, lock, MENU_WIDGET_VISIBLE));
        if (view->zen.tool) continue;
        if (purchase.enabled) {
            row.action = purchase;
            // The unlock artwork includes a tag to the left of the purple face.
            row.action.face_left_fraction = 0.29f;
            row.action.face_icon = {0.22f, 0.25f, 0.20f, 0.48f};
        } else if (row.action.enabled && menu_flag(cpu, widget, MENU_WIDGET_VISIBLE)) {
            row.action = menu_control(cpu, view, widget, GAME_MENU_A, source, dest);
            // The speed-up skin includes the gem in the 90 by 60 background image.
            row.action.face_icon = {0, 17.0f / 60, 29.0f / 90, 28.0f / 60};
        }
        if (row.action.enabled && !row.action.hide_prompt) {
            row.action.selected_face = 1;
            row.action.hide_prompt = 1;
        }
    }
}

static void zen_capture_shop(void *cpu, game_menu_view *view, uint64_t shop,
                             const int32_t *source, const int32_t *dest)
{
    view->zen.shop = true;
    view->modal = 1;
    view->screen = "zen-sprouts";
    view->owner = view->input_owner = shop;
    const uint64_t instance = menu_read_pointer(cpu, shop + ZEN_SHOP_PREFAB);
    const unsigned long long args[] = {instance};
    const uint64_t root = menu_has_type(cpu, instance, MENU_HOT_FILE_TYPE) ?
        menu_query(cpu, MENU_HOT_ROOT_WIDGET, args, 1) : 0;
    const uint64_t frame = menu_find_child(cpu, root, ZEN_CARD_BODY_TYPE, -1);
    const uint64_t close = menu_find_child(cpu, frame, MENU_HOT_BUTTON_TYPE, -1);
    menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);

    const uint64_t list = menu_hot_widget(cpu, instance, "StorePanelsHorizontalList");
    if (!menu_has_type(cpu, list, ZEN_SHOP_LIST_TYPE)) return;
    const uint64_t end = list + 8;
    uint64_t node = menu_read_pointer(cpu, list + 0x10);
    for (unsigned i = 0; i < GAME_MENU_ROWS && node && node != end; ++i, node = menu_read_pointer(cpu, node + 8)) {
        const uint64_t card = menu_read_pointer(cpu, node + 16);
        if (!menu_has_type(cpu, card, ZEN_CARD_TYPE) || menu_read_pointer(cpu, card + MENU_WIDGET_PARENT) != list)
            continue;
        game_menu_rect bounds;
        if (!menu_widget_rect(cpu, card, view->manager, &bounds) ||
            bounds.w > source[2] || bounds.h > source[3]) continue;
        const uint64_t body = menu_find_child(cpu, card, ZEN_CARD_BODY_TYPE, -1);
        const uint64_t buy = menu_find_child(cpu, body, MENU_HOT_BUTTON_TYPE, -1);
        auto &row = view->rows[view->row_count++];
        row.id = card;
        row.bounds = menu_surface_bounds(bounds, source, dest);
        row.action = menu_control(cpu, view, buy, GAME_MENU_A, source, dest);
        row.action.selected_face = row.action.hide_prompt = row.action.enabled;
    }
    if (!view->row_count) return;
    std::sort(view->rows, view->rows + view->row_count, [](const game_menu_row &a, const game_menu_row &b) {
        return a.bounds.y == b.bounds.y ? a.bounds.x < b.bounds.x : a.bounds.y < b.bounds.y;
    });
    // During the shop's entrance animation multiple cards can occupy the same position.
    for (unsigned i = 0; i < view->row_count; ++i) {
        const auto &card = view->rows[i].bounds;
        for (unsigned j = 0; j < i; ++j) {
            const auto overlap = game_menu_clip(card, view->rows[j].bounds);
            if (overlap.w > card.w * 0.5f && overlap.h > card.h * 0.5f) {
                view->row_count = 0;
                return;
            }
        }
    }
    while (view->zen.columns < view->row_count &&
           view->rows[view->zen.columns].bounds.y == view->rows[0].bounds.y) ++view->zen.columns;
    view->zen.rows = (view->row_count + view->zen.columns - 1) / view->zen.columns;
}

static void menu_capture_shop_dialog(void *cpu, game_menu_view *view, uint64_t modal,
                                     const int32_t *source, const int32_t *dest, bool shop_open)
{
    if (menu_has_type(cpu, modal, ZEN_CARD_BODY_TYPE) &&
        menu_find_child(cpu, modal, ZEN_PURCHASE_CONTENT_TYPE, -1)) {
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
        const uint64_t buttons = menu_find_child(cpu, modal, ZEN_PURCHASE_BUTTONS_TYPE, -1);
        const uint64_t buy = menu_find_child(cpu, buttons, MENU_HOT_BUTTON_TYPE, -1);
        auto purchase = menu_control(cpu, view, buy, GAME_MENU_A, source, dest);
        purchase.selected_face = purchase.hide_prompt = purchase.enabled;
        menu_register_control(view, purchase, view->surface);

        // The full-panel HotUIButton dismisses on an outside tap. Use the visible close icon.
        const uint64_t end = modal + 8;
        uint64_t node = menu_read_pointer(cpu, modal + 0x10);
        for (unsigned i = 0; i < 32 && node && node != end; ++i, node = menu_read_pointer(cpu, node + 8)) {
            const uint64_t widget = menu_read_pointer(cpu, node + 16);
            if (!menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE) ||
                menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT) != modal) continue;
            const auto close = menu_dialog_close(cpu, view, widget, source, dest);
            if (close.enabled && close.bounds.w < view->surface.w * 0.1f) {
                menu_register_control(view, close, view->surface);
                break;
            }
        }
        return;
    }
    const uint64_t list = menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) &&
                          !menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY) ?
        menu_read_pointer(cpu, modal + 0xe8) : 0;
    if (menu_has_type(cpu, list, MENU_BUTTON_LIST_TYPE) &&
        menu_read_pointer(cpu, list + MENU_WIDGET_PARENT) == modal) {
        const uint64_t cancel = menu_find_child(cpu, list, MENU_BUTTON_TYPE, 1000);
        const uint64_t accept = menu_find_child(cpu, list, MENU_BUTTON_TYPE, 1001);
        if (cancel && accept) {
            menu_capture_dialog_choice(view,
                menu_control(cpu, view, cancel, GAME_MENU_A, source, dest),
                menu_control(cpu, view, accept, GAME_MENU_A, source, dest), "confirm");
            return;
        }
        startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
        if (cancel || accept) {
            const uint64_t button = cancel ? cancel : accept;
            auto primary = menu_game_dialog_button(cpu, view, modal, source, dest);
            if (primary.widget != button) primary = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
            const uint64_t first = menu_read_pointer(cpu, list + 0xc0);
            const uint64_t last = menu_read_pointer(cpu, list + 0xc8);
            // Store and Sprouts use the sole native list action for the price and receipt.
            if (shop_open && first && last == first + 0x40 && menu_read_pointer(cpu, first) == button) {
                primary.selected_face = primary.hide_prompt = primary.enabled;
            }
            menu_register_control(view, primary, view->surface);
            return;
        }
    }
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    menu_register_control(view, menu_game_dialog_button(cpu, view, modal, source, dest), view->surface);
}

static bool menu_capture_zen(void *cpu, game_menu_view *view, uint64_t app, uint64_t modal,
                             const int32_t *source, const int32_t *dest)
{
    const uint64_t scene = menu_find_child(cpu, view->manager, ZEN_SCENE_TYPE, -1);
    if (!scene || menu_read_int(cpu, scene + ZEN_SCENE_STATE) != ZEN_SCENE_READY) return false;
    view->zen.scene = scene;
    if (modal) {
        view->screen = "zen-dialog";
        const bool sprouts = menu_find_child(cpu, view->manager, ZEN_QUICK_SHOP_TYPE, -1) != 0;
        menu_capture_shop_dialog(cpu, view, modal, source, dest, sprouts);
        for (unsigned i = 0; i < view->target_count; ++i) view->targets[i].compact_prompt = 1;
        return true;
    }
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    if (menu_find_child(cpu, view->manager, DIALOG_NPC_TYPE, -1)) {
        menu_capture_game_dialog(cpu, view, app, 0, source, dest);
        if (view->modal) return true;
    }

    const uint64_t shop = menu_find_child(cpu, view->manager, ZEN_QUICK_SHOP_TYPE, -1);
    if (shop) {
        static const char name[] = "SproutQuickStore";
        const auto *key = (const unsigned char *)startup_host_ptr(cpu, shop + ZEN_SHOP_NAME);
        if (key[0] != 2 * (sizeof name - 1) || memcmp(key + 1, name, sizeof name - 1)) return false;
        zen_capture_shop(cpu, view, shop, source, dest);
        zen_capture_cursor(view, startup.zen_shop_cursor, startup.zen_shop == shop);
        return true;
    }

    view->screen = "zen-garden";
    view->owner = view->input_owner = scene;
    constexpr unsigned shortcuts = (1u << GAME_MENU_B) | (1u << GAME_MENU_RB) |
                                   (1u << GAME_MENU_VIEW) | (1u << GAME_MENU_LT);
    map_capture_hud(cpu, view, source, dest, GAME_MENU_OVERLAP, shortcuts);
    zen_capture_sprout_bank(cpu, view, source, dest);
    const uint64_t hud = menu_find_child(cpu, view->manager, ZEN_HUD_TYPE, -1);
    const uint64_t shovel = hud ? zen_shovel(cpu, hud) : 0;
    menu_register_control(view, menu_control(cpu, view, shovel, GAME_MENU_X, source, dest), view->surface);
    const uint64_t input = menu_read_pointer(cpu, kGuestModules[2].base + ZEN_INPUT_SLOT);
    view->zen.tool = input && menu_read_int(cpu, input + ZEN_TOOL_MODE) == ZEN_REMOVAL_TOOL;
    zen_capture_pots(cpu, view, scene, source, dest);
    zen_capture_cursor(view, startup.zen_cursor, startup.zen_scene == scene);
    return true;
}

static void zen_position_shovel(void *cpu, const game_menu_view &view, const game_grid_cursor &cursor,
                                const game_menu_row &row)
{
    const uint64_t tool = view.zen.scene + ZEN_TOOL_CURSOR;
    if (!row.id || !menu_has_type(cpu, tool, ZEN_TOOL_CURSOR_TYPE) ||
        !menu_flag(cpu, tool, ZEN_TOOL_CURSOR_EQUIPPED)) return;
    int32_t source[4], dest[4];
    memcpy(source, startup_host_ptr(cpu, view.manager + MENU_MANAGER_UI_RECT), sizeof source);
    menu_read_surface_rect(cpu, view.manager, dest);
    const auto &tap = row.action.bounds;
    const float x = tap.x + tap.w * 0.5f + row.bounds.w * (cursor.aim_x - cursor.column - 0.5f) / 0.70f;
    const float y = tap.y + tap.h * 0.5f + row.bounds.h * (cursor.aim_y - cursor.row - 0.5f);
    // The guest positions this animation from its bottom-center hotspot.
    const float position[] = {
        source[0] + (x - dest[0]) * source[2] / dest[2] - menu_read_int(cpu, tool + ZEN_TOOL_CURSOR_SIZE) * 0.5f,
        source[1] + (y - dest[1]) * source[3] / dest[3] - menu_read_int(cpu, tool + ZEN_TOOL_CURSOR_SIZE + 4),
    };
    memcpy(startup_host_ptr(cpu, tool + ZEN_TOOL_CURSOR_POSITION), position, sizeof position);
    *(uint8_t *)startup_host_ptr(cpu, tool + ZEN_TOOL_CURSOR_VISIBLE) = 1;
}

static bool menu_update_zen(void *cpu, const game_menu_view &view, const game_menu_pad &pad, unsigned pressed)
{
    const auto &zen = view.zen;
    if (startup.zen_scene != zen.scene) {
        startup.zen_scene = zen.scene;
        startup.zen_cursor = {};
        startup.zen_cursor.aim_x = startup.zen_cursor.aim_y = 0.5f;
    }
    if (!zen.shop) startup.zen_shop = 0;
    else if (startup.zen_shop != view.owner) {
        startup.zen_shop = view.owner;
        startup.zen_shop_cursor = {};
        startup.zen_shop_cursor.aim_x = startup.zen_shop_cursor.aim_y = 0.5f;
    }
    auto &cursor = zen.shop ? startup.zen_shop_cursor : startup.zen_cursor;
    if (zen.shop) startup.zen_cursor.input_active = false;
    if (!pad.enabled || startup.input.count) {
        cursor.input_active = false;
        if (startup.input.count) cursor.pointer_active = true;
        return true;
    }
    if (!zen.columns || !zen.rows || !view.row_count) return false;
    const bool moved = game_grid_move(cursor, pad, 0, zen.columns, zen.rows);
    if (moved || pressed) {
        cursor.pointer_active = false;
        startup.menu_activity = 1;
    }
    const auto &row = view.rows[zen_index(cursor, view)];
    if (zen.tool && !cursor.pointer_active) zen_position_shovel(cpu, view, cursor, row);
    const auto &action = row.action;
    if (!(pressed & (1u << GAME_MENU_A))) return false;
    if (action.enabled) {
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = action.widget;
        startup.menu_tap_button = GAME_MENU_A;
    }
    return true;
}

#endif
