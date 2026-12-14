/* Native main-menu widgets in Reflourished 1.5.0. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_MAIN_MENU_H
#define PVZ2_GUEST_MAIN_MENU_H

enum {
    MENU_APP_SLOT = 0x2511918, MENU_APP_WIDGET = 0xb00, MENU_APP_BOARD = 0x9a8,
    MENU_WIDGET_MANAGER = 0x20, MENU_WIDGET_PARENT = 0x28, MENU_WIDGET_BOUNDS = 0x44,
    MENU_WIDGET_VISIBLE = 0x70, MENU_WIDGET_MOUSE_VISIBLE = 0x71, MENU_WIDGET_DISABLED = 0xb4,
    MENU_BUTTON_ID = 0xb8, MENU_BUTTON_LISTENER = 0x138, MENU_LISTENER_RELEASE = 0x20,
    MENU_MANAGER_MODAL = 0xe0,
    MENU_MANAGER_UI_RECT = 0x120, MENU_MANAGER_SURFACE_RECT = 0x130,
    MENU_TITLE_TYPE = 0x2388368, MENU_BUTTON_TYPE = 0x24ba740, MENU_MANAGER_TYPE = 0x24de7f0,
    MENU_SETTINGS_TYPE = 0x23bfce0, MENU_SETTINGS_PANE_TYPE = 0x23c00f0,
    MENU_SETTINGS_LIST_TYPE = 0x23c03e0, MENU_SETTINGS_ROW_TYPE = 0x23c0718,
    MENU_CHECKBOX_TYPE = 0x24baab0, MENU_SLIDER_TYPE = 0x24e0020,
    MENU_SCROLL_TYPE = 0x24e5290, MENU_SCROLL_PVZ2_TYPE = 0x24bb0f8,
    MENU_PANE_TYPE = 0x24bb418, MENU_PROFILES_TYPE = 0x237b968,
    MENU_PROFILE_LIST_TYPE = 0x237b610, MENU_PROFILE_ROW_TYPE = 0x237b240,
    MENU_EDITOR_TYPE = 0x2386e60, MENU_EDIT_FIELD_TYPE = 0x24badd0,
    MENU_CONFIRM_TYPE = 0x24936e0, MENU_BUTTON_LIST_TYPE = 0x239cca8,
    MENU_QUEST_DIALOG_TYPE = 0x24bf270, MENU_QUEST_CATEGORY_TYPE = 0x2430340,
    MENU_QUEST_ENTRY_TYPE = 0x24253e0, MENU_HOT_BUTTON_TYPE = 0x23c42c0,
    MENU_HOT_BUTTON_LIST_TYPE = 0x24a7d30, MENU_HOT_PREFAB_TYPE = 0x24d3b50,
    MENU_HOT_SCROLL_TYPE = 0x249aa40, MENU_HOT_LIST_TYPE = 0x2393c40,
    MENU_HOT_FILE_TYPE = 0x2428228,
    MENU_HOT_FIND_WIDGET = 0x125bf1c, MENU_HOT_ROOT_WIDGET = 0x125c314,
    MENU_QUEST_SHORTCUT_TYPE = 0x24b5780, MENU_QUEST_SHORTCUT = 0x6a7cfc,
    MENU_UI_BOUNDS = 0x5bd458, MENU_UI_HIT_TEST = 0x5c16c4,
    MENU_PROFILE_MANAGER_SLOT = 0x2569fa8, MENU_PROFILE_MANAGER_TYPE = 0x23bdad0,
    MENU_PROFILE_CURRENT = 0x9eec48, MENU_REFLECTION_SLOT = 0x2599a18,
    MENU_RESOLVE_HANDLE = 0x14f39cc, MENU_RELEASE_HANDLE = 0x14d9154,
    MENU_REFLECTION_TYPE = 0x14f31a4, MENU_REFLECTION_OBJECT = 0x14ede00,
    MENU_TITLE_RELEASE = 0x6a7304, MENU_SETTINGS_RELEASE = 0xa145a4,
    MENU_PROFILES_RELEASE = 0x5f8960, MENU_PROFILE_PENCIL_RELEASE = 0x5f6cfc,
    MENU_EDITOR_RELEASE = 0x69b830, MENU_CONFIRM_RELEASE = 0x10de658,
    MENU_SCROLL_SET_OFFSET = 0x1692b44,
    MENU_SLIDER_SET_VALUE = 0x163ba30,
    MENU_TITLE_SETTINGS_ID = 4, MENU_SETTINGS_CLOSE_ID = 0,
};

static uint64_t menu_read_pointer(void *cpu, uint64_t address)
{
    uint64_t value = 0;
    if (address) memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static int32_t menu_read_int(void *cpu, uint64_t address)
{
    int32_t value;
    memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static float menu_read_float(void *cpu, uint64_t address)
{
    float value;
    memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static int startup_menu_layout_supported(void *cpu)
{
    /* GNU build ID in the mapped libPVZ2.so PT_NOTE. The hook baker leaves it intact. */
    static const uint8_t pin[] = {
        0x14, 0, 0, 0, 3, 0, 0, 0, 'G', 'N', 'U', 0,
        0x75, 0xcb, 0x58, 0x7d, 0x50, 0x2f, 0xdd, 0xab, 0x69, 0x3c,
        0xa5, 0x69, 0xa0, 0xb8, 0x21, 0x20, 0x61, 0xe8, 0xc0, 0xc0
    };
    return kGuestModules[2].span > 0x2511918 &&
           memcmp(startup_host_ptr(cpu, kGuestModules[2].base + 0x1cc), pin, sizeof pin) == 0;
}

static int menu_has_type(void *cpu, uint64_t widget, uint64_t type)
{
    return menu_read_pointer(cpu, widget) == kGuestModules[2].base + type;
}

static int menu_flag(void *cpu, uint64_t widget, unsigned offset)
{
    return *(const uint8_t *)startup_host_ptr(cpu, widget + offset) != 0;
}

static uint64_t menu_query(void *cpu, unsigned pc, const unsigned long long *args, unsigned count)
{
    const uint64_t entry = kGuestModules[2].base + pc;
    unsigned long long result;
    return startup_has_code(entry) && !startup_guest_callback_result(cpu, entry, args, count, &result) ?
           result : 0;
}

static uint64_t menu_hot_widget(void *cpu, uint64_t instance, const char *name)
{
    if (!menu_has_type(cpu, instance, MENU_HOT_FILE_TYPE)) return 0;
    const size_t size = strlen(name);
    unsigned char key[24] = {0};
    if (size >= sizeof key - 1) return 0;
    /* The guest uses libc++ short strings for these resource keys. */
    key[0] = (unsigned char)(size * 2);
    memcpy(key + 1, name, size);
    const unsigned long long args[] = {instance, startup_guest_ptr(cpu, key)};
    return menu_query(cpu, MENU_HOT_FIND_WIDGET, args, 2);
}

static uint64_t menu_reflected_object(void *cpu, uint64_t handle)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t registry = menu_read_pointer(cpu, base + MENU_REFLECTION_SLOT);
    if (!registry || !menu_read_pointer(cpu, handle) ||
        !startup_has_code(base + MENU_RESOLVE_HANDLE) || !startup_has_code(base + MENU_RELEASE_HANDLE)) return 0;
    unsigned long long resolved = 0;
    const uint64_t result = startup_guest_ptr(cpu, &resolved);
    const unsigned long long resolve_args[] = {registry, handle};
    if (startup_guest_callback_args(cpu, base + MENU_RESOLVE_HANDLE, resolve_args, 2, NULL, result, NULL)) return 0;
    uint64_t object = 0;
    if (resolved) {
        const unsigned long long type_args[] = {registry, (resolved >> 49) & 0x3fff};
        const uint64_t type = menu_query(cpu, MENU_REFLECTION_TYPE, type_args, 2);
        const unsigned long long object_args[] = {type, result};
        if (type) object = menu_query(cpu, MENU_REFLECTION_OBJECT, object_args, 2);
    }
    const unsigned long long release_args[] = {result};
    return startup_guest_callback(cpu, base + MENU_RELEASE_HANDLE, release_args, 1) ? 0 : object;
}

static uint64_t menu_find_child(void *cpu, uint64_t parent, uint64_t type, int button_id)
{
    if (!parent) return 0;
    const uint64_t end = parent + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 128 && node && node != end; ++i) {
        const uint64_t child = menu_read_pointer(cpu, node + 16);
        if (menu_has_type(cpu, child, type) && menu_read_pointer(cpu, child + MENU_WIDGET_PARENT) == parent &&
            menu_flag(cpu, child, MENU_WIDGET_VISIBLE) && !menu_flag(cpu, child, MENU_WIDGET_DISABLED) &&
            (button_id < 0 || menu_read_int(cpu, child + MENU_BUTTON_ID) == button_id)) return child;
        node = menu_read_pointer(cpu, node + 8);
    }
    return 0;
}

static game_menu_rect menu_surface_bounds(game_menu_rect native, const int32_t *source, const int32_t *dest)
{
    const float sx = (float)dest[2] / source[2], sy = (float)dest[3] / source[3];
    const game_menu_rect bounds = {dest[0] + (native.x - source[0]) * sx,
                                   dest[1] + (native.y - source[1]) * sy,
                                   native.w * sx, native.h * sy};
    return bounds;
}

static int menu_widget_rect(void *cpu, uint64_t widget, uint64_t manager, game_menu_rect *bounds,
                            int interactive = 0)
{
    int32_t local[4];
    memcpy(local, startup_host_ptr(cpu, widget + MENU_WIDGET_BOUNDS), sizeof local);
    const game_menu_rect empty = {0};
    *bounds = empty;
    bounds->w = (float)local[2];
    bounds->h = (float)local[3];
    if (bounds->w <= 0 || bounds->h <= 0) return 0;
    /* WidgetManager::RemapMouse already accounts for the manager's source origin. */
    for (unsigned depth = 0; widget && widget != manager && depth < 16; ++depth) {
        if (!menu_flag(cpu, widget, MENU_WIDGET_VISIBLE) ||
            (interactive && menu_flag(cpu, widget, MENU_WIDGET_DISABLED)) ||
            menu_read_pointer(cpu, widget + MENU_WIDGET_MANAGER) != manager) return 0;
        bounds->x += (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS);
        bounds->y += (float)menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 4);
        widget = menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT);
    }
    return widget == manager;
}

static game_menu_target menu_control(void *cpu, const game_menu_view *view, uint64_t widget, unsigned button,
                                    const int32_t *source, const int32_t *dest)
{
    game_menu_target target = {0};
    if (!widget || !menu_flag(cpu, widget, MENU_WIDGET_MOUSE_VISIBLE)) return target;
    game_menu_rect bounds;
    if (!menu_widget_rect(cpu, widget, view->manager, &bounds, 1)) return target;
    target.widget = widget;
    target.bounds = menu_surface_bounds(bounds, source, dest);
    target.button = button;
    target.enabled = 1;
    return target;
}

static void menu_register_control(game_menu_view *view, game_menu_target target, game_menu_rect clip)
{
    if (!target.enabled || view->target_count >= GAME_MENU_TARGETS) return;
    target.hit_bounds = game_menu_clip(target.bounds, clip);
    if (target.hit_bounds.w >= target.bounds.w * 0.5f && target.hit_bounds.h >= target.bounds.h * 0.5f)
        view->targets[view->target_count++] = target;
}

static game_menu_target menu_native_button(void *cpu, const game_menu_view *view, uint64_t widget, unsigned button,
                                          uint64_t listener, unsigned action_pc, unsigned action_id,
                                          const int32_t *source, const int32_t *dest)
{
    game_menu_target target = menu_control(cpu, view, widget, button, source, dest);
    if (!target.enabled) return target;
    const uint64_t vtable = menu_read_pointer(cpu, listener);
    const uint64_t release = vtable ? menu_read_pointer(cpu, vtable + MENU_LISTENER_RELEASE) : 0;
    if (menu_read_pointer(cpu, widget + MENU_BUTTON_LISTENER) != listener ||
        release != kGuestModules[2].base + action_pc) {
        target.enabled = 0;
        return target;
    }
    target.listener = listener;
    target.action_pc = release;
    target.action_id = action_id;
    return target;
}

static void menu_capture_button(void *cpu, game_menu_view *view, uint64_t widget, unsigned button,
                                uint64_t listener, unsigned listener_offset, uint64_t action_pc, unsigned action_id,
                                game_menu_rect clip, const int32_t *source, const int32_t *dest)
{
    const game_menu_target target = action_pc ?
        menu_native_button(cpu, view, widget, button, listener + listener_offset,
                           (unsigned)action_pc, action_id, source, dest) :
        menu_control(cpu, view, widget, button, source, dest);
    menu_register_control(view, target, clip);
}

static void menu_capture_scroll(void *cpu, game_menu_view *view, uint64_t scroll,
                                const int32_t *source, const int32_t *dest)
{
    if (!menu_has_type(cpu, scroll, MENU_SCROLL_PVZ2_TYPE) && !menu_has_type(cpu, scroll, MENU_SCROLL_TYPE)) return;
    game_menu_rect bounds;
    if (!menu_widget_rect(cpu, scroll, view->manager, &bounds)) return;
    const uint64_t content = menu_read_pointer(cpu, scroll + 0xc8);
    if (!content || menu_read_pointer(cpu, content + MENU_WIDGET_PARENT) != scroll) return;
    view->scroll_widget = scroll;
    if (menu_read_int(cpu, scroll + 0x1d4) & 2) {
        view->scroll = -menu_read_float(cpu, scroll + 0x154);
        view->scroll_min = -menu_read_float(cpu, scroll + 0x1d0);
        view->scroll_max = -menu_read_float(cpu, scroll + 0x1c8);
        if (!isfinite(view->scroll) || !isfinite(view->scroll_min) || !isfinite(view->scroll_max) ||
            view->scroll_min > view->scroll_max) {
            view->scroll_widget = 0;
            return;
        }
    }
    view->viewport = game_menu_clip(menu_surface_bounds(bounds, source, dest), view->surface);

    /* ScrollWidget::DrawOverlay draws both vertical rail textures in this strip. */
    const uint64_t rail = menu_read_pointer(cpu, scroll + 0xe0);
    if (rail && (menu_read_int(cpu, scroll + 0x1d4) & 2) && menu_read_float(cpu, scroll + 0x1a0) >= 1.0f / 255) {
        const float width = (float)menu_read_int(cpu, rail + 0x48);
        const int32_t top = menu_read_int(cpu, scroll + 0x18c);
        const int32_t right = menu_read_int(cpu, scroll + 0x190);
        const float inset = menu_read_float(cpu, scroll + 0x198);
        if (width > 0 && width <= bounds.w && isfinite(inset)) {
            const game_menu_rect strip = {bounds.x + bounds.w - width - right - inset,
                                          bounds.y + top, width, bounds.h - top};
            view->foreground[0] = menu_surface_bounds(strip, source, dest);
        }
    }
}

static void menu_capture_settings(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t settings = view->owner;
    const int article = menu_read_int(cpu, settings + 0x120) != 0;
    view->settings = 1;
    view->settings_subpage = article;
    const uint64_t panes = menu_read_pointer(cpu, settings + 0xd8);
    const uint64_t end_panes = menu_read_pointer(cpu, settings + 0xe0);
    if (!panes || end_panes < panes || end_panes - panes < (article ? 16u : 8u)) return;
    const uint64_t pane = menu_read_pointer(cpu, panes + (article ? 8 : 0));
    if (!menu_has_type(cpu, pane, MENU_SETTINGS_PANE_TYPE) ||
        menu_read_pointer(cpu, pane + MENU_WIDGET_PARENT) != settings) return;
    view->input_owner = pane;
    game_menu_rect dialog;
    if (!menu_widget_rect(cpu, settings, view->manager, &dialog)) return;
    dialog = game_menu_clip(menu_surface_bounds(dialog, source, dest), view->surface);
    const unsigned exit_id = article ? 1 : MENU_SETTINGS_CLOSE_ID;
    const uint64_t back = menu_find_child(cpu, pane, MENU_BUTTON_TYPE, (int)exit_id);
    menu_capture_button(cpu, view, back, GAME_MENU_B, settings, 0xc0, MENU_SETTINGS_RELEASE, exit_id,
                        dialog, source, dest);
    const uint64_t list = menu_find_child(cpu, pane, MENU_SETTINGS_LIST_TYPE, -1);
    if (!list) return;
    const uint64_t scroll = menu_read_pointer(cpu, list + 0xc0);
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget) return;
    view->viewport = game_menu_clip(view->viewport, dialog);
    if (article) {
        view->free_scroll = 1;
        return;
    }
    view->selection_group = GAME_MENU_LIST_SETTINGS;
    const uint64_t content = menu_read_pointer(cpu, scroll + 0xc8);
    const uint64_t end = content + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < GAME_MENU_ROWS && node && node != end; ++i) {
        const uint64_t row = menu_read_pointer(cpu, node + 16);
        game_menu_rect bounds;
        if (menu_has_type(cpu, row, MENU_SETTINGS_ROW_TYPE) && menu_read_pointer(cpu, row + 0x10) != row + 8 &&
            menu_widget_rect(cpu, row, view->manager, &bounds)) {
            game_menu_row *item = &view->rows[view->row_count++];
            item->id = row;
            item->bounds = menu_surface_bounds(bounds, source, dest);
            const unsigned action_ids[] = {3, 6, 7}; /* News, Build Version, Help */
            for (unsigned j = 0; j < sizeof action_ids / sizeof *action_ids; ++j) {
                const uint64_t button = menu_find_child(cpu, row, MENU_BUTTON_TYPE, action_ids[j]);
                if (!button) continue;
                item->id = action_ids[j];
                item->action = menu_native_button(cpu, view, button, GAME_MENU_A, settings + 0xc0,
                                                  MENU_SETTINGS_RELEASE, action_ids[j], source, dest);
                if (action_ids[j] == 3) view->preferred_row = item->id;
                break;
            }
            const uint64_t notifications = menu_find_child(cpu, row, MENU_CHECKBOX_TYPE, 29);
            if (notifications) {
                item->id = 29;
                item->action = menu_control(cpu, view, notifications, GAME_MENU_A, source, dest);
            }
            const uint64_t slider = menu_find_child(cpu, row, MENU_SLIDER_TYPE, -1);
            if (slider && menu_read_pointer(cpu, slider + 0xb8) == settings + 0xc8) {
                const int id = menu_read_int(cpu, slider + 0xc8);
                if (id == 4 || id == 5) {
                    item->id = (uint64_t)id;
                    item->slider = slider;
                }
            }
        }
        node = menu_read_pointer(cpu, node + 8);
    }
}

static void menu_capture_title(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    static const struct { int id; unsigned button; } shortcuts[] = {
        {0, GAME_MENU_A}, {5, GAME_MENU_Y}, {6, GAME_MENU_VIEW}, {MENU_TITLE_SETTINGS_ID, GAME_MENU_MENU},
    };
    for (unsigned i = 0; i < sizeof shortcuts / sizeof *shortcuts; ++i) {
        const int id = shortcuts[i].id;
        const uint64_t widget = menu_find_child(cpu, view->owner, MENU_BUTTON_TYPE, id);
        menu_capture_button(cpu, view, widget, shortcuts[i].button, view->owner, 0xb8, MENU_TITLE_RELEASE,
                            (unsigned)id, view->surface, source, dest);
    }
    const uint64_t base = kGuestModules[2].base;
    const uint64_t lookup = base + 0x5beb44; /* UIWidgetRegistry::GetWidget */
    if (menu_read_pointer(cpu, base + 0x256a0d8) && startup_has_code(lookup)) {
        /* The game itself uses this key in MainMenu's quest button handler. */
        const unsigned char name[24] = {42, 'U', 'I', 'M', 'a', 'i', 'n', 'M', 'e', 'n', 'u',
                                         'Q', 'u', 'e', 's', 't', 'B', 'u', 't', 't', 'o', 'n'};
        const unsigned long long args[] = {startup_guest_ptr(cpu, name)};
        unsigned long long widget = 0;
        if (startup_guest_callback_result(cpu, lookup, args, 1, &widget) || !widget) return;
        game_menu_target target = {0};
        if (menu_has_type(cpu, widget, MENU_QUEST_SHORTCUT_TYPE)) {
            /* The HUD's quest button uses UIWidget, which lives outside the Sexy::Widget tree.
             * Get its rendered rectangle and apply the HUD's own visibility and hit test. */
            const uint64_t bounds_pc = base + MENU_UI_BOUNDS;
            const uint64_t action_pc = base + MENU_QUEST_SHORTCUT;
            if (!startup_has_code(bounds_pc) || !startup_has_code(action_pc)) return;
            int32_t rect[4] = {0};
            const unsigned long long widget_args[] = {widget};
            if (startup_guest_callback_args(cpu, bounds_pc, widget_args, 1, NULL,
                                            startup_guest_ptr(cpu, rect), NULL) ||
                rect[2] <= 0 || rect[3] <= 0 || rect[2] > source[2] || rect[3] > source[3]) return;
            const unsigned long long hit_args[] = {
                widget, (uint32_t)rect[0] + (uint32_t)rect[2] / 2, (uint32_t)rect[1] + (uint32_t)rect[3] / 2,
            };
            if (!(menu_query(cpu, MENU_UI_HIT_TEST, hit_args, 3) & 1)) return;
            const game_menu_rect bounds = {(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3]};
            target.widget = target.listener = widget;
            target.action_pc = action_pc;
            target.bounds = menu_surface_bounds(bounds, source, dest);
            target.button = GAME_MENU_X;
            target.enabled = 1;
        } else if (menu_has_type(cpu, widget, MENU_BUTTON_TYPE) || menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE)) {
            target = menu_control(cpu, view, widget, GAME_MENU_X, source, dest);
        }
        target.anchor = GAME_MENU_TAB_LEFT;
        menu_register_control(view, target, view->surface);
    }
}

static void menu_capture_quest_cards(void *cpu, game_menu_view *view, uint64_t prefab,
                                     const int32_t *source, const int32_t *dest)
{
    const uint64_t category = menu_read_pointer(cpu, prefab + 0x210);
    if (!menu_has_type(cpu, category, MENU_QUEST_CATEGORY_TYPE)) return;
    const uint64_t instance = menu_read_pointer(cpu, category + 0xe8);
    const uint64_t list = menu_hot_widget(cpu, instance, "QuestList");
    if (!menu_has_type(cpu, list, MENU_HOT_LIST_TYPE)) return;
    const uint64_t scroll = menu_read_pointer(cpu, list + MENU_WIDGET_PARENT);
    if (!menu_has_type(cpu, scroll, MENU_SCROLL_TYPE) || menu_read_pointer(cpu, scroll + 0xc8) != list ||
        !menu_has_type(cpu, menu_read_pointer(cpu, scroll + MENU_WIDGET_PARENT), MENU_HOT_SCROLL_TYPE)) return;
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget) return;

    /* The category stores its live AdaptorQuestEntry objects in list order.
     * Each entry retains the native quest handle when it creates the rendered card. */
    const uint64_t first = menu_read_pointer(cpu, category + 0x110);
    const uint64_t end = menu_read_pointer(cpu, category + 0x118);
    if (!first || end < first || (end - first) % 8) return;
    for (uint64_t slot = first; slot < end && slot - first < 8 * GAME_MENU_ROWS; slot += 8) {
        const uint64_t entry = menu_read_pointer(cpu, slot);
        if (!menu_has_type(cpu, entry, MENU_QUEST_ENTRY_TYPE)) continue;
        const uint64_t id = menu_read_pointer(cpu, entry + 0x118);
        const uint64_t card_instance = menu_read_pointer(cpu, entry + 0xe8);
        if (!id || !menu_has_type(cpu, card_instance, MENU_HOT_FILE_TYPE) ||
            game_menu_row_index(view, id) < view->row_count) continue;
        const unsigned long long args[] = {card_instance};
        const uint64_t card = menu_query(cpu, MENU_HOT_ROOT_WIDGET, args, 1);
        game_menu_rect bounds;
        if (!card || menu_read_pointer(cpu, card + MENU_WIDGET_PARENT) != list ||
            !menu_widget_rect(cpu, card, view->manager, &bounds)) continue;
        game_menu_row *row = &view->rows[view->row_count++];
        row->id = id;
        row->bounds = menu_surface_bounds(bounds, source, dest);
        static const char *const primary[] = {"ClaimButton", "PlayButton"};
        for (const char *name : primary) {
            const uint64_t button = menu_hot_widget(cpu, card_instance, name);
            if (!menu_has_type(cpu, button, MENU_HOT_BUTTON_TYPE)) continue;
            row->action = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
            if (row->action.enabled) break;
        }
        if (!view->preferred_row && row->action.enabled) view->preferred_row = id;
        const uint64_t badge = menu_hot_widget(cpu, card_instance, "QuestBadge");
        if (badge && menu_widget_rect(cpu, badge, view->manager, &bounds))
            row->foreground = menu_surface_bounds(bounds, source, dest);
    }
}

static void menu_capture_quests(void *cpu, game_menu_view *view, uint64_t quests,
                               const int32_t *source, const int32_t *dest)
{
    view->owner = view->input_owner = quests;
    view->modal = 1;
    const uint64_t instance = menu_read_pointer(cpu, quests + 0xe8);
    const uint64_t close = menu_hot_widget(cpu, instance, "CloseButton");
    if (menu_has_type(cpu, close, MENU_HOT_BUTTON_TYPE))
        menu_register_control(view, menu_control(cpu, view, close, GAME_MENU_B, source, dest), view->surface);
    const uint64_t header = menu_hot_widget(cpu, instance, "TabButtonList");
    if (!menu_has_type(cpu, header, MENU_HOT_BUTTON_LIST_TYPE)) return;
    game_menu_rect strip;
    if (!menu_widget_rect(cpu, header, view->manager, &strip)) return;
    const uint64_t first = menu_read_pointer(cpu, header + 0x210);
    const uint64_t end = menu_read_pointer(cpu, header + 0x218);
    const uint64_t categories = menu_read_pointer(cpu, quests + 0x1a0);
    const uint64_t end_categories = menu_read_pointer(cpu, quests + 0x1a8);
    if (!first || end <= first || (end - first) % 8 || !categories || end_categories <= categories ||
        (end_categories - categories) % 24) return;
    const uint64_t count = (end_categories - categories) / 24;
    if (count > GAME_MENU_QUEST_TABS) return;

    /* The native tab handler pairs the button-list order with TabWidget1, TabWidget2, etc. */
    game_menu_target tabs[GAME_MENU_QUEST_TABS] = {0};
    unsigned tab_count = 0;
    for (uint64_t slot = first; slot < end && slot - first < 8 * 32; slot += 8) {
        const uint64_t widget = menu_read_pointer(cpu, slot);
        if (!menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE)) continue;
        if (tab_count == count) break;
        tabs[tab_count++] = menu_control(cpu, view, widget, GAME_MENU_LB, source, dest);
    }
    if (tab_count != count) return;

    unsigned active = tab_count;
    uint64_t prefab = 0;
    for (unsigned i = 0; i < tab_count; ++i) {
        char key[16];
        snprintf(key, sizeof key, "TabWidget%u", i + 1);
        const uint64_t pane = menu_hot_widget(cpu, instance, key);
        game_menu_rect bounds;
        if (!menu_has_type(cpu, pane, MENU_HOT_PREFAB_TYPE) ||
            !menu_widget_rect(cpu, pane, view->manager, &bounds)) continue;
        if (prefab) return; /* Wait for the transition to settle. */
        active = i;
        prefab = pane;
    }
    if (!prefab) return;
    view->input_owner = prefab;
    const game_menu_rect anchor = menu_surface_bounds(strip, source, dest);
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned step = 1; step < tab_count; ++step) {
            const unsigned i = (active + (side ? step : tab_count - step)) % tab_count;
            if (!tabs[i].enabled) continue;
            tabs[i].button = side ? GAME_MENU_RB : GAME_MENU_LB;
            tabs[i].anchor = side ? GAME_MENU_TAB_RIGHT : GAME_MENU_TAB_LEFT;
            tabs[i].anchor_bounds = anchor;
            menu_register_control(view, tabs[i], view->surface);
            break;
        }
    }
    view->selection_group = GAME_MENU_LIST_QUEST_FIRST + active;
    menu_capture_quest_cards(cpu, view, prefab, source, dest);
}

static void menu_capture_profiles(void *cpu, game_menu_view *view, uint64_t profiles,
                                  const int32_t *source, const int32_t *dest)
{
    game_menu_rect panel;
    if (!menu_widget_rect(cpu, profiles, view->manager, &panel)) return;
    const game_menu_rect clip = game_menu_clip(menu_surface_bounds(panel, source, dest), view->surface);
    if (clip.w <= 0 || clip.h <= 0) return;
    view->input_owner = profiles;
    const uint64_t close = menu_find_child(cpu, profiles, MENU_BUTTON_TYPE, 0);
    menu_capture_button(cpu, view, close, GAME_MENU_B, profiles, 0xc0, MENU_PROFILES_RELEASE, 0,
                        clip, source, dest);
    const uint64_t scroll = menu_read_pointer(cpu, profiles + 0x128);
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget || menu_read_pointer(cpu, scroll + MENU_WIDGET_PARENT) != profiles) return;
    const uint64_t list = menu_read_pointer(cpu, scroll + 0xc8);
    if (!menu_has_type(cpu, list, MENU_PROFILE_LIST_TYPE)) return;
    view->selection_group = GAME_MENU_LIST_PROFILES;
    view->viewport = game_menu_clip(view->viewport, clip);
    const uint64_t manager = menu_read_pointer(cpu, kGuestModules[2].base + MENU_PROFILE_MANAGER_SLOT);
    const unsigned long long current_args[] = {manager};
    const uint64_t current = menu_has_type(cpu, manager, MENU_PROFILE_MANAGER_TYPE) ?
                             menu_query(cpu, MENU_PROFILE_CURRENT, current_args, 1) : 0;
    const uint64_t end = list + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < GAME_MENU_ROWS && node && node != end; ++i) {
        const uint64_t row = menu_read_pointer(cpu, node + 16);
        node = menu_read_pointer(cpu, node + 8);
        if (!menu_has_type(cpu, row, MENU_PROFILE_ROW_TYPE)) continue;
        const uint64_t profile = menu_read_pointer(cpu, row + 0x2d0);
        if (!profile && node == end) {
            const game_menu_target add = menu_control(cpu, view, row, GAME_MENU_Y, source, dest);
            menu_register_control(view, add, view->viewport);
            continue;
        }
        if (!profile) continue;
        game_menu_rect bounds;
        if (!menu_widget_rect(cpu, row, view->manager, &bounds)) continue;
        game_menu_row *item = &view->rows[view->row_count++];
        item->id = profile;
        item->bounds = menu_surface_bounds(bounds, source, dest);
        if (current && !view->preferred_row && menu_reflected_object(cpu, row + 0x2d0) == current)
            view->preferred_row = item->id;
        const uint64_t pencil = menu_find_child(cpu, row, MENU_BUTTON_TYPE, 0);
        item->action = menu_native_button(cpu, view, pencil, GAME_MENU_A, row + 0x2c8,
                                          MENU_PROFILE_PENCIL_RELEASE, 0, source, dest);
    }
}

static uint64_t menu_pane_content(void *cpu, uint64_t pane)
{
    if (!menu_has_type(cpu, pane, MENU_PANE_TYPE)) return 0;
    const uint64_t first = menu_read_pointer(cpu, pane + 0xb8);
    const uint64_t end = menu_read_pointer(cpu, pane + 0xc0);
    if (!first || end <= first || end - first > 8 * 16 || (end - first) % 8) return 0;
    const uint64_t active = menu_read_pointer(cpu, end - 8);
    return active && menu_read_pointer(cpu, active + MENU_WIDGET_PARENT) == pane ? active : 0;
}

static int menu_legal_anchor(void *cpu, const game_menu_view *view, uint64_t widget,
                             const int32_t *source, const int32_t *dest, game_menu_rect *anchor)
{
    /* EditProfileWidget adds the globe as a type-2 image in PVZ2UIButton's decoration list. */
    const uint64_t first = menu_read_pointer(cpu, widget + 0x268);
    const uint64_t end = menu_read_pointer(cpu, widget + 0x270);
    if (!first || end <= first || (end - first) % 0xa8 || end - first > 8 * 0xa8) return 0;
    game_menu_rect bounds;
    if (!menu_widget_rect(cpu, widget, view->manager, &bounds)) return 0;
    for (uint64_t decoration = first; decoration < end; decoration += 0xa8) {
        if (menu_read_int(cpu, decoration) != 2 || menu_read_int(cpu, decoration + 0x38) != 1) continue;
        const uint64_t image = menu_read_pointer(cpu, decoration + 0x40);
        if (!image) continue;
        const int x = menu_read_int(cpu, decoration + 4), y = menu_read_int(cpu, decoration + 8);
        const int width = menu_read_int(cpu, image + 0x48), height = menu_read_int(cpu, image + 0x4c);
        if (x < 0 || y < 0 || width <= 0 || height <= 0 ||
            (float)x + width > bounds.w || (float)y + height > bounds.h) continue;
        const game_menu_rect globe = {bounds.x + x, bounds.y + y, (float)width, (float)height};
        *anchor = menu_surface_bounds(globe, source, dest);
        return 1;
    }
    return 0;
}

static void menu_capture_editor(void *cpu, game_menu_view *view, uint64_t editor,
                                const int32_t *source, const int32_t *dest)
{
    game_menu_rect bounds;
    if (!menu_widget_rect(cpu, view->owner, view->manager, &bounds)) return;
    const game_menu_rect clip = game_menu_clip(menu_surface_bounds(bounds, source, dest), view->surface);
    view->input_owner = editor;
    const uint64_t field = menu_read_pointer(cpu, editor + 0xd0);
    if (menu_has_type(cpu, field, MENU_EDIT_FIELD_TYPE) && menu_read_pointer(cpu, field + MENU_WIDGET_PARENT) == editor)
        menu_register_control(view, menu_control(cpu, view, field, GAME_MENU_Y, source, dest), clip);

    static const struct { int id; unsigned button; } shortcuts[] = {
        {4, GAME_MENU_A}, {5, GAME_MENU_B}, {6, GAME_MENU_X},
    };
    for (unsigned i = 0; i < sizeof shortcuts / sizeof *shortcuts; ++i) {
        const int id = shortcuts[i].id;
        const uint64_t widget = menu_find_child(cpu, editor, MENU_BUTTON_TYPE, id);
        menu_capture_button(cpu, view, widget, shortcuts[i].button, editor, 0xb8, MENU_EDITOR_RELEASE,
                            (unsigned)id, clip, source, dest);
    }
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned id = 2 + i;
        const uint64_t widget = menu_find_child(cpu, editor, MENU_BUTTON_TYPE, (int)id);
        game_menu_target legal = menu_native_button(cpu, view, widget, i ? GAME_MENU_VIEW : GAME_MENU_MENU,
                                                    editor + 0xb8, MENU_EDITOR_RELEASE, id, source, dest);
        if (legal.enabled && menu_legal_anchor(cpu, view, widget, source, dest, &legal.anchor_bounds)) {
            legal.anchor = GAME_MENU_CENTER;
            menu_register_control(view, legal, clip);
        }
    }
}

static uint64_t menu_confirm_handler(void *cpu, uint64_t buttons, uint64_t button)
{
    const uint64_t first = menu_read_pointer(cpu, buttons + 0xc0);
    const uint64_t end = menu_read_pointer(cpu, buttons + 0xc8);
    if (!first || end < first || end - first != 2 * 0x40) return 0;
    for (uint64_t row = first; row < end; row += 0x40) {
        if (menu_read_pointer(cpu, row) != button) continue;
        const uint64_t callback = menu_read_pointer(cpu, row + 0x30);
        if (menu_has_type(cpu, callback, 0x239cfb8)) return menu_read_pointer(cpu, callback + 0x10);
    }
    return 0;
}

static void menu_capture_confirmation(void *cpu, game_menu_view *view, uint64_t title,
                                      const int32_t *source, const int32_t *dest)
{
    const uint64_t record = menu_read_pointer(cpu, view->manager + 0x108);
    if (!menu_read_pointer(cpu, view->manager + 0x118) ||
        menu_read_pointer(cpu, record + 0x10) != view->owner) return;
    const uint64_t pane = menu_read_pointer(cpu, record + 0x18);
    if (pane != menu_read_pointer(cpu, title + 0xd0)) return;
    const uint64_t editor = menu_pane_content(cpu, pane);
    if (!menu_has_type(cpu, editor, MENU_EDITOR_TYPE)) return;
    const uint64_t buttons = menu_read_pointer(cpu, view->owner + 0xe8);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != view->owner) return;
    const uint64_t left = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1000);
    const uint64_t right = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1001);
    if (!left || !right) return;
    const int existing = menu_read_pointer(cpu, editor + 0xe0) != 0;
    const uint64_t module = kGuestModules[existing ? 2 : 3].base;
    /* The original editor owns Delete/Keep. Reflourished installs the onboarding delegates. */
    const uint64_t negative_pc = module + (existing ? 0x69b6d0 : 0x3bac04);
    const uint64_t positive_pc = module + (existing ? 0x69b820 : 0x3b75c4);
    if (menu_confirm_handler(cpu, buttons, left) != negative_pc ||
        menu_confirm_handler(cpu, buttons, right) != positive_pc) return;
    const uint64_t listener = view->owner + 0xb8;
    const game_menu_target negative = menu_native_button(cpu, view, left, existing ? GAME_MENU_X : GAME_MENU_B,
                                                         listener, MENU_CONFIRM_RELEASE, 1000, source, dest);
    const game_menu_target positive = menu_native_button(cpu, view, right, GAME_MENU_A, listener,
                                                         MENU_CONFIRM_RELEASE, 1001, source, dest);
    if (!negative.enabled || !positive.enabled) return;
    menu_register_control(view, negative, view->surface);
    menu_register_control(view, positive, view->surface);
}

static void startup_capture_main_menu(void *cpu, game_menu_view *view)
{
    memset(view, 0, sizeof *view);
    if (!startup.menu_layout_supported || startup.keyboard != GAME_KEYBOARD_HIDDEN) return;
    __try {
        const uint64_t base = kGuestModules[2].base;
        const uint64_t app = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_APP_SLOT));
        if (!app || menu_read_pointer(cpu, app + MENU_APP_BOARD)) return;
        const uint64_t title = menu_read_pointer(cpu, app + MENU_APP_WIDGET);
        if (!menu_has_type(cpu, title, MENU_TITLE_TYPE) || !menu_flag(cpu, title, MENU_WIDGET_VISIBLE)) return;
        const uint64_t manager = menu_read_pointer(cpu, title + MENU_WIDGET_MANAGER);
        if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE)) return;
        int32_t source[4], dest[4];
        memcpy(source, startup_host_ptr(cpu, manager + MENU_MANAGER_UI_RECT), sizeof source);
        memcpy(dest, startup_host_ptr(cpu, manager + MENU_MANAGER_SURFACE_RECT), sizeof dest);
        if (source[2] <= 0 || source[3] <= 0 || dest[2] <= 0 || dest[3] <= 0) return;
        const game_menu_rect surface = {(float)dest[0], (float)dest[1], (float)dest[2], (float)dest[3]};
        const game_menu_rect drawable = {0, 0, (float)startup.width, (float)startup.height};
        view->surface = game_menu_clip(surface, drawable);
        if (view->surface.w <= 0 || view->surface.h <= 0) return;
        view->scale = (float)dest[3] / source[3];
        view->manager = manager;
        const uint64_t modal = menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL);
        view->modal = modal != 0;
        view->owner = modal ? modal : title;
        view->input_owner = view->owner;
        if (modal) {
            if (menu_has_type(cpu, modal, MENU_SETTINGS_TYPE))
                menu_capture_settings(cpu, view, source, dest);
            else if (menu_has_type(cpu, modal, MENU_CONFIRM_TYPE))
                menu_capture_confirmation(cpu, view, title, source, dest);
            else if (modal == menu_read_pointer(cpu, title + 0xd0)) {
                const uint64_t active = menu_pane_content(cpu, modal);
                if (menu_has_type(cpu, active, MENU_EDITOR_TYPE))
                    menu_capture_editor(cpu, view, active, source, dest);
                else if (menu_has_type(cpu, active, MENU_PROFILES_TYPE))
                    menu_capture_profiles(cpu, view, active, source, dest);
            }
        } else {
            const uint64_t quests = menu_find_child(cpu, manager, MENU_QUEST_DIALOG_TYPE, -1);
            if (quests) menu_capture_quests(cpu, view, quests, source, dest);
            else menu_capture_title(cpu, view, source, dest);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(view, 0, sizeof *view);
    }
}

static const game_menu_target *menu_target(const game_menu_view *view, uint64_t selected, unsigned mask)
{
    for (unsigned i = 0; i < view->target_count; ++i) {
        const game_menu_target *target = &view->targets[i];
        if (target->enabled && (mask & (1u << target->button))) return target;
    }
    const unsigned row = game_menu_row_index(view, selected);
    if (row < view->row_count) {
        const game_menu_target *action = &view->rows[row].action;
        if (action->enabled && (mask & (1u << action->button)) &&
            game_menu_contains(view->viewport, action->bounds))
            return action;
    }
    return NULL;
}

static int menu_adjust_slider(void *cpu, uint64_t slider, int direction)
{
    const uint64_t vtable = menu_read_pointer(cpu, slider);
    const uint64_t entry = vtable ? menu_read_pointer(cpu, vtable + 0x2e0) : 0;
    if (entry != kGuestModules[2].base + MENU_SLIDER_SET_VALUE || !startup_has_code(entry)) return 1;
    double current;
    memcpy(&current, startup_host_ptr(cpu, slider + 0xc0), sizeof current);
    if (!isfinite(current)) return 1;
    double value = current + direction * 0.05;
    value = value < 0 ? 0 : value > 1 ? 1 : value;
    if (current == value) return 1;
    const unsigned long long args[] = {slider};
    startup.menu_activity = 1;
    return !startup_guest_callback_args(cpu, entry, args, 1, &value, 0, NULL);
}

static int startup_update_main_menu(void *cpu)
{
    startup.menu_tap_widget = 0;
    startup.menu_activity = 0;
    const game_menu_pad *pad = &startup.input.menu_pad;
    if (!pad->device) {
        startup.menu_edges.device = 0;
        return 1;
    }
    game_menu_view view;
    startup_capture_main_menu(cpu, &view);
    const game_menu_intent intent = game_menu_read_pad(&startup.menu_edges, pad, view.input_owner);
    if (view.owner && !view.modal) {
        startup.menu_settings_owner = 0;
        startup.menu_news_from_title = 0;
    } else if (view.owner != startup.menu_settings_owner && view.settings) {
        startup.menu_settings_owner = view.owner;
        startup.menu_news_from_title = view.settings_subpage;
    }
    if (startup.input.count || !view.owner || !pad->enabled) return 1;
    if (!view.modal) memset(startup.menu_selections, 0, sizeof startup.menu_selections);
    const unsigned previous_group = startup.menu_selection_group;
    startup.menu_selection_group = view.selection_group;
    game_menu_selection *selection = &startup.menu_selections[view.selection_group];
    const uint64_t previous = selection->selected;
    uint64_t selected = previous;
    if (view.selection_group && game_menu_row_index(&view, selected) == view.row_count)
        selected = game_menu_step(&view, view.preferred_row, 0);
    selection->selected = selected;
    const game_menu_target *action = menu_target(&view, selected, intent.pressed);
    if (action) {
        startup.menu_activity = 1;
        if (action->action_pc && startup_has_code(action->action_pc)) {
            unsigned id = action->action_id;
            /* The title shortcut opens Settings directly on the article pane.
             * Closing that native dialog returns to the title instead of the Settings list. */
            if (view.settings_subpage && action->button == GAME_MENU_B && startup.menu_news_from_title &&
                startup.menu_settings_owner == view.owner) id = MENU_SETTINGS_CLOSE_ID;
            const unsigned long long args[] = {action->listener, id};
            return !startup_guest_callback(cpu, action->action_pc, args, 2);
        }
        startup.menu_tap_owner = view.input_owner;
        startup.menu_tap_widget = action->widget;
        startup.menu_tap_button = action->button;
        return 1;
    }
    const unsigned selected_row = game_menu_row_index(&view, selected);
    if (intent.adjust && !intent.step && selected_row < view.row_count && view.rows[selected_row].slider) {
        const game_menu_rect bounds = game_menu_clip(view.rows[selected_row].bounds, view.viewport);
        if (bounds.w > 0 && bounds.h > 0)
            return menu_adjust_slider(cpu, view.rows[selected_row].slider, intent.adjust);
    }
    float delta = 0;
    if (view.free_scroll) {
        delta = intent.scroll * 650;
    } else if (view.selection_group) {
        const uint64_t next = game_menu_step(&view, selected, intent.step);
        const unsigned row = game_menu_row_index(&view, next);
        if (row < view.row_count && (next != previous || intent.step || previous_group != view.selection_group)) {
            const float reveal = game_menu_reveal(&view, view.rows[row].bounds) / view.scale;
            delta = reveal < 0 ? floorf(reveal) : ceilf(reveal);
            selection->selected = next;
            startup.menu_activity = intent.step != 0;
        }
    }
    if (!view.scroll_widget || view.viewport.w <= 0 || view.viewport.h <= 0) return 1;
    if (view.selection_group == GAME_MENU_LIST_SETTINGS && selection->widget && selected == previous &&
        (previous_group != view.selection_group || selection->widget != view.scroll_widget)) {
        const unsigned row = game_menu_row_index(&view, selected);
        if (row < view.row_count) {
            game_menu_rect restored = view.rows[row].bounds;
            const float offset = selection->scroll - view.scroll;
            restored.y -= offset * view.scale;
            delta = offset + game_menu_reveal(&view, restored) / view.scale;
        }
    }
    selection->widget = view.scroll_widget;
    selection->scroll = view.scroll;
    if (view.free_scroll && delta) startup.menu_activity = 1;
    if (!delta) return 1;
    float position = view.scroll + delta;
    position = position < view.scroll_min ? view.scroll_min : position > view.scroll_max ? view.scroll_max : position;
    const uint64_t entry = kGuestModules[2].base + MENU_SCROLL_SET_OFFSET;
    if (position == view.scroll || !startup_has_code(entry)) return 1;
    selection->scroll = position;
    float offset[2] = {0, -position};
    memcpy(offset, startup_host_ptr(cpu, view.scroll_widget + 0x150), sizeof offset[0]);
    const unsigned long long args[] = {view.scroll_widget, startup_guest_ptr(cpu, offset), 0};
    return !startup_guest_callback(cpu, entry, args, 3);
}

static int startup_drain_menu_tap(void *cpu, unsigned char *buffer, size_t capacity)
{
    if (!startup.menu_tap_widget || startup.input.count || capacity < 16 + 2 * 48) return 0;
    const uint64_t widget = startup.menu_tap_widget;
    startup.menu_tap_widget = 0;
    game_menu_view view;
    startup_capture_main_menu(cpu, &view);
    if (view.input_owner != startup.menu_tap_owner) return 0;
    const uint64_t selected = startup.menu_selections[view.selection_group].selected;
    const game_menu_target *action = menu_target(&view, selected, 1u << startup.menu_tap_button);
    if (!action || action->widget != widget) return 0;
    const unsigned row = game_menu_row_index(&view, selected);
    const int item_action = row < view.row_count && action == &view.rows[row].action;
    const game_menu_rect bounds = item_action ? action->bounds : action->hit_bounds;
    if (bounds.w <= 0 || bounds.h <= 0) return 0;
    const int x = (int)(bounds.x + bounds.w * 0.5f);
    const int y = (int)(bounds.y + bounds.h * 0.5f);
    const double time = startup.input.menu_pad.time;
    const uint32_t records = 2;
    memset(buffer, 0, 16);
    memcpy(buffer, &records, sizeof records);
    game_input_write_touch(buffer + 16, GAME_TOUCH_DOWN, x, y, x, y, time);
    game_input_write_touch(buffer + 64, GAME_TOUCH_UP, x, y, x, y, time);
    startup.input.delivered += records;
    return 1;
}

#endif
