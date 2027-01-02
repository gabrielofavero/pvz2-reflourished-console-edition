/* Native main-menu widgets in Reflourished 1.5.0. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_MAIN_MENU_H
#define PVZ2_GUEST_MAIN_MENU_H

enum {
    MENU_APP_SLOT = 0x2511918, MENU_APP_WIDGET = 0xb00, MENU_APP_BOARD = 0x9a8,
    MENU_UI_SCALE_SLOT = 0x250f730, MENU_UI_PIXEL_SCALE = 0x988,
    MENU_WIDGET_MANAGER = 0x20, MENU_WIDGET_PARENT = 0x28, MENU_WIDGET_BOUNDS = 0x44,
    MENU_WIDGET_VISIBLE = 0x70, MENU_WIDGET_MOUSE_VISIBLE = 0x71, MENU_WIDGET_DISABLED = 0xb4,
    MENU_BUTTON_ID = 0xb8, MENU_BUTTON_LISTENER = 0x138, MENU_LISTENER_RELEASE = 0x20,
    MENU_MANAGER_MODAL = 0xe0,
    MENU_MANAGER_MODAL_STACK_TAIL = 0x108,
    MENU_MANAGER_MODAL_STACK_SIZE = 0x118, MENU_MODAL_STACK_WIDGET = 0x10,
    MENU_MODAL_STACK_PREVIOUS_WIDGET = 0x18, MENU_MODAL_STACK_PREVIOUS_FOCUS = 0x20,
    MENU_MANAGER_POP_BASE_MODAL = 0x1555bc4,
    MENU_MANAGER_UI_RECT = 0x120, MENU_MANAGER_SURFACE_RECT = 0x130,
    MENU_TITLE_TYPE = 0x2388368, MENU_BUTTON_TYPE = 0x24ba740, MENU_MANAGER_TYPE = 0x24de7f0,
    MENU_TITLE_NEWS_BADGE_TYPE = 0x241bc10,
    MENU_SETTINGS_TYPE = 0x23bfce0, MENU_SETTINGS_PANE_TYPE = 0x23c00f0,
    MENU_SETTINGS_LIST_TYPE = 0x23c03e0, MENU_SETTINGS_ROW_TYPE = 0x23c0718,
    MENU_CHECKBOX_TYPE = 0x24baab0,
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
    MENU_QUEST_SHORTCUT_TYPE = 0x24b5780, MENU_QUEST_SHORTCUT_DRAW = 0x126b708,
    MENU_UI_BOUNDS = 0x5bd458, MENU_UI_HIT_TEST = 0x5c16c4,
    MENU_PROFILE_MANAGER_SLOT = 0x2569fa8, MENU_PROFILE_MANAGER_TYPE = 0x23bdad0,
    MENU_PROFILE_CURRENT = 0x9eec48, MENU_REFLECTION_SLOT = 0x2599a18,
    MENU_RESOLVE_HANDLE = 0x14f39cc, MENU_RELEASE_HANDLE = 0x14d9154,
    MENU_REFLECTION_TYPE = 0x14f31a4, MENU_REFLECTION_OBJECT = 0x14ede00,
    MENU_TITLE_RELEASE = 0x6a7304, MENU_SETTINGS_RELEASE = 0xa145a4,
    MENU_PROFILES_RELEASE = 0x5f8960, MENU_PROFILE_PENCIL_RELEASE = 0x5f6cfc,
    MENU_PROFILE_LIST_LISTENER = 0xb8, MENU_PROFILE_LIST_ROWS = 0xc0, MENU_PROFILE_ROW_RELEASE = 0x5f80d4,
    MENU_EDITOR_RELEASE = 0x69b830, MENU_CONFIRM_RELEASE = 0x10de658,
    MENU_EDITOR_KEYBOARD_DONE = 0x69ad20, MENU_EDITOR_VALIDATE = 0x69b838,
    MENU_EDIT_WIDGET_DISMISS_RETURN = 0x165f6c0,
    // Desktop audits select old delegate offsets by the baked library hash.
#ifdef PVZ2_AUDIT_RFLIB_BASE
    MENU_RFLIB_SKIP_NO = 0x3bac04, MENU_RFLIB_SKIP_YES = 0x3b75c4,
    MENU_SPEED_SLIDER_SET_VALUE = 0x2977c4,
#elif defined(PVZ2_AUDIT_RFLIB_R02)
    MENU_RFLIB_SKIP_NO = 0x3bb980, MENU_RFLIB_SKIP_YES = 0x3b8340,
    MENU_SPEED_SLIDER_SET_VALUE = 0x297c44,
#else
    MENU_RFLIB_SKIP_NO = 0x3bc924, MENU_RFLIB_SKIP_YES = 0x3b92e4,
    MENU_SPEED_SLIDER_SET_VALUE = 0x2986c0,
#endif
    MENU_SCROLL_SET_OFFSET = 0x1692b44,
    MENU_SCROLL_CONTENT = 0xc8, MENU_SCROLL_OFFSET = 0x150, MENU_SCROLL_MINIMUM = 0x1c4,
    MENU_SCROLL_MAXIMUM = 0x1cc, MENU_SCROLL_AXES = 0x1d4,
    MENU_SLIDER_SET_VALUE = 0x163ba30,
    MENU_SETTINGS_LIST_DRAW = 0xa169a4, MENU_PROFILE_LIST_DRAW = 0x12bd424,
    MENU_PROFILE_HAS_CURRENT = 0x9ef4dc, MENU_PROFILE_BORDER_RETURN = 0x5f79f8,
    MENU_GRAPHICS_FILL_RECT = 0x154ee28, MENU_GRAPHICS_COLOR = 0x38,
    MENU_SETTINGS_LIST_SCROLL = 0xc0, MENU_GRAPHICS_OFFSET = 0x10, MENU_GRAPHICS_CLIP = 0x28,
    MENU_GRAPHICS_DRAW_MODE = 0x50, MENU_GRAPHICS_COLORIZE_IMAGES = 0x54,
    MENU_GRAPHICS_ADDITIVE = 1,
    MENU_WIDGET_RESIZE = 0x14cc354,
    MENU_TITLE_SETTINGS_ID = 4, MENU_TITLE_NEWS_ID = 6,
    MENU_SETTINGS_CLOSE_ID = 0, MENU_SETTINGS_BACK_ID = 1, MENU_SETTINGS_NEWS_ID = 3,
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
    alignas(uint64_t) unsigned char key[24] = {0};
    if (size < sizeof key - 1) {
        key[0] = (unsigned char)(size * 2);
        memcpy(key + 1, name, size);
    } else {
        const uint64_t long_key[] = {((size + 1u + 15u) & ~15ull) | 1, size, startup_guest_ptr(cpu, name)};
        memcpy(key, long_key, sizeof key);
    }
    const unsigned long long args[] = {instance, startup_guest_ptr(cpu, key)};
    return menu_query(cpu, MENU_HOT_FIND_WIDGET, args, 2);
}

static uint64_t menu_hot_root_widget(void *cpu, uint64_t instance)
{
    if (!menu_has_type(cpu, instance, MENU_HOT_FILE_TYPE)) return 0;
    const unsigned long long args[] = {instance};
    return menu_query(cpu, MENU_HOT_ROOT_WIDGET, args, 1);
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

static void menu_read_surface_rect(void *cpu, uint64_t manager, int32_t dest[4])
{
    memcpy(dest, startup_host_ptr(cpu, manager + MENU_MANAGER_SURFACE_RECT), 4 * sizeof *dest);
    game_surface_drawable_rect(startup.surface, dest);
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
                                          uint64_t listener, unsigned release_pc,
                                          const int32_t *source, const int32_t *dest)
{
    game_menu_target target = menu_control(cpu, view, widget, button, source, dest);
    if (!target.enabled) return target;
    const uint64_t vtable = menu_read_pointer(cpu, listener);
    const uint64_t release = vtable ? menu_read_pointer(cpu, vtable + MENU_LISTENER_RELEASE) : 0;
    target.enabled = menu_read_pointer(cpu, widget + MENU_BUTTON_LISTENER) == listener &&
                     release == kGuestModules[2].base + release_pc;
    return target;
}

static void menu_capture_button(void *cpu, game_menu_view *view, uint64_t widget, unsigned button,
                                uint64_t listener, unsigned listener_offset, unsigned release_pc,
                                game_menu_rect clip, const int32_t *source, const int32_t *dest,
                                unsigned anchor = GAME_MENU_OVERLAP)
{
    game_menu_target target = release_pc ?
        menu_native_button(cpu, view, widget, button, listener + listener_offset, release_pc, source, dest) :
        menu_control(cpu, view, widget, button, source, dest);
    target.anchor = anchor;
    menu_register_control(view, target, clip);
}

static game_menu_target menu_dialog_close(void *cpu, const game_menu_view *view, uint64_t widget,
                                         const int32_t *source, const int32_t *dest)
{
    auto target = menu_control(cpu, view, widget, GAME_MENU_B, source, dest);
    target.anchor = GAME_MENU_DIALOG_CLOSE;
    return target;
}

static void menu_register_dialog_tab(game_menu_view *view, game_menu_target target, bool right,
                                     game_menu_rect edge)
{
    target.button = right ? GAME_MENU_RB : GAME_MENU_LB;
    target.anchor = right ? GAME_MENU_DIALOG_TAB_RIGHT : GAME_MENU_DIALOG_TAB_LEFT;
    target.anchor_bounds = edge;
    menu_register_control(view, target, view->surface);
}

// Activities and Thymed Events use tabs whose right trim extends past their hit boxes.
static constexpr float menu_hot_tab_right_trim = 0.085f;

static void menu_extend_dialog_tabs(game_menu_rect (&edges)[2], game_menu_rect bounds, float right_trim = 0)
{
    if (!edges[0].w || bounds.x < edges[0].x) edges[0] = bounds;
    bounds.w *= 1 + right_trim;
    if (!edges[1].w || bounds.x + bounds.w > edges[1].x + edges[1].w) edges[1] = bounds;
}

static void menu_hide_info_art(game_menu_view *view, uint64_t widget)
{
    if (view->collect_info_art && widget && view->hidden_info_count < GAME_MENU_INFO_WIDGETS)
        view->hidden_info[view->hidden_info_count++] = widget;
}

static game_menu_target menu_dialog_info(void *cpu, const game_menu_view *view, uint64_t widget, unsigned button,
                                        const int32_t *source, const int32_t *dest)
{
    auto target = menu_control(cpu, view, widget, button, source, dest);
    target.anchor = GAME_MENU_REPLACE_INFO;
    return target;
}

static void menu_focus_node(game_menu_view *view, unsigned slot, game_menu_target target,
                            unsigned up, unsigned down, unsigned left, unsigned right,
                            bool corners = false, uint64_t slider = 0, const char *name = nullptr)
{
    target.button = GAME_MENU_A;
    target.hide_prompt = 1;
    target.selected_face = !corners && !slider;
    view->focus.nodes[slot] = {target, up, down, left, right, corners, slider, name};
}

static void menu_capture_focus(game_menu_view *view, game_menu_rect clip)
{
    auto &focus = view->focus;
    const auto &state = startup.menu_focus[focus.group];
    for (unsigned slot = 1; slot < GAME_MENU_FOCUS_SLOTS; ++slot) {
        auto &target = focus.nodes[slot].target;
        if (!target.enabled) continue;
        target.hit_bounds = game_menu_clip(target.bounds, clip);
        target.enabled = target.hit_bounds.w >= target.bounds.w * 0.5f &&
                         target.hit_bounds.h >= target.bounds.h * 0.5f;
    }
    focus.selected = state.owner == view->input_owner ? state.slot : focus.default_slot;
    if (!focus.nodes[focus.selected].target.enabled) focus.selected = focus.default_slot;
    if (!focus.nodes[focus.selected].target.enabled) {
        focus.selected = 0;
        for (unsigned slot = 1; slot < GAME_MENU_FOCUS_SLOTS; ++slot) {
            if (!focus.nodes[slot].target.enabled) continue;
            focus.selected = slot;
            break;
        }
    }
    const auto &mouse = startup.input.menu_mouse;
    if (mouse.active && !mouse.native && !view->coop_dropout.widget && !view->coop_red_focus) {
        focus.selected = 0;
        for (unsigned slot = 1; slot < GAME_MENU_FOCUS_SLOTS; ++slot) {
            const auto &target = focus.nodes[slot].target;
            if (target.enabled && game_menu_hit(target.hit_bounds, mouse.x, mouse.y)) {
                focus.selected = slot;
                startup.menu_focus[focus.group] = {view->input_owner, slot};
                break;
            }
        }
    }
    const auto &node = focus.nodes[focus.selected];
    if (node.corners) {
        const auto &anchor = node.target.anchor_bounds;
        focus.corners = anchor.w > 0 && anchor.h > 0 ? anchor : node.target.bounds;
    }
    if (!node.slider) menu_register_control(view, node.target, clip);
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
            view->scrollbar = menu_surface_bounds(strip, source, dest);
        }
    }
}

static bool menu_scroll_by(void *cpu, uint64_t scroll, unsigned axis, float delta)
{
    if (!delta || !(menu_read_int(cpu, scroll + MENU_SCROLL_AXES) & (1 << axis))) return true;
    float offset[2];
    memcpy(offset, startup_host_ptr(cpu, scroll + MENU_SCROLL_OFFSET), sizeof offset);
    const float minimum = menu_read_float(cpu, scroll + MENU_SCROLL_MINIMUM + axis * 4);
    const float maximum = menu_read_float(cpu, scroll + MENU_SCROLL_MAXIMUM + axis * 4);
    const uint64_t entry = kGuestModules[2].base + MENU_SCROLL_SET_OFFSET;
    if (!(minimum < maximum) || !isfinite(offset[axis]) || !startup_has_code(entry)) return true;
    const float position = offset[axis] - delta;
    const float next = position < minimum ? minimum : position > maximum ? maximum : position;
    if (next == offset[axis]) return true;
    offset[axis] = next;
    const unsigned long long args[] = {scroll, startup_guest_ptr(cpu, offset), 0};
    startup.menu_activity = 1;
    return !startup_guest_callback(cpu, entry, args, 3);
}

static uint64_t menu_slider_setter(void *cpu, uint64_t slider)
{
    const uint64_t vtable = menu_read_pointer(cpu, slider);
    if (!vtable) return 0;
    const uint64_t entry = menu_read_pointer(cpu, vtable + 0x2e0);
    if (entry != kGuestModules[2].base + MENU_SLIDER_SET_VALUE &&
        entry != kGuestModules[3].base + MENU_SPEED_SLIDER_SET_VALUE) return 0;
    return startup_has_code(entry) ? entry : 0;
}

static void menu_capture_settings_row(void *cpu, game_menu_view *view, uint64_t row, uint64_t settings,
                                      game_menu_rect bounds, const int32_t *source, const int32_t *dest)
{
    const uint64_t end = row + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 16 && node && node != end; ++i) {
        const uint64_t child = menu_read_pointer(cpu, node + 16);
        node = menu_read_pointer(cpu, node + 8);
        if (!child || menu_read_pointer(cpu, child + MENU_WIDGET_PARENT) != row) continue;
        const int button = menu_has_type(cpu, child, MENU_BUTTON_TYPE) || menu_has_type(cpu, child, MENU_CHECKBOX_TYPE);
        const int slider = !button && menu_read_pointer(cpu, child + 0xb8) == settings + 0xc8 &&
                           menu_slider_setter(cpu, child);
        if (!button && !slider) continue;
        game_menu_target target = menu_control(cpu, view, child, GAME_MENU_A, source, dest);
        if (!target.enabled) continue;
        const int id = menu_read_int(cpu, child + (slider ? 0xc8 : MENU_BUTTON_ID));
        if (id <= 0) continue;
        game_menu_row *item = &view->rows[view->row_count++];
        item->id = (unsigned)id;
        item->widget = row;
        item->bounds = menu_surface_bounds(bounds, source, dest);
        if (slider) item->slider = child;
        else {
            target.hit_bounds = game_menu_clip(target.bounds, view->viewport);
            item->action = target;
        }
        if (id == 3) view->preferred_row = item->id; /* News and Updates */
        return;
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
    const unsigned exit_id = article ? MENU_SETTINGS_BACK_ID : MENU_SETTINGS_CLOSE_ID;
    const uint64_t back = menu_find_child(cpu, pane, MENU_BUTTON_TYPE, (int)exit_id);
    menu_capture_button(cpu, view, back, GAME_MENU_B, settings, 0xc0, MENU_SETTINGS_RELEASE,
                        dialog, source, dest, article ? GAME_MENU_CIRCULAR_INSET : GAME_MENU_DIALOG_CLOSE);
    const uint64_t list = menu_find_child(cpu, pane, MENU_SETTINGS_LIST_TYPE, -1);
    if (!list) return;
    const uint64_t scroll = menu_read_pointer(cpu, list + MENU_SETTINGS_LIST_SCROLL);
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
        if (menu_has_type(cpu, row, MENU_SETTINGS_ROW_TYPE) && menu_widget_rect(cpu, row, view->manager, &bounds))
            menu_capture_settings_row(cpu, view, row, settings, bounds, source, dest);
        node = menu_read_pointer(cpu, node + 8);
    }
}

static uint64_t menu_title_quest_widget(void *cpu)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t lookup = base + 0x5beb44; /* UIWidgetRegistry::GetWidget */
    if (!menu_read_pointer(cpu, base + 0x256a0d8) || !startup_has_code(lookup)) return 0;
    const unsigned char name[24] = {42, 'U', 'I', 'M', 'a', 'i', 'n', 'M', 'e', 'n', 'u',
                                     'Q', 'u', 'e', 's', 't', 'B', 'u', 't', 't', 'o', 'n'};
    const unsigned long long args[] = {startup_guest_ptr(cpu, name)};
    unsigned long long widget = 0;
    return startup_guest_callback_result(cpu, lookup, args, 1, &widget) ? 0 : widget;
}

static void menu_capture_title(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    enum { PLAY = 1, PROFILE, NEWS, SETTINGS };
    view->focus.group = GAME_MENU_FOCUS_TITLE;
    view->focus.default_slot = PLAY;
    const uint64_t play = menu_find_child(cpu, view->owner, MENU_BUTTON_TYPE, 0);
    const uint64_t profile = menu_find_child(cpu, view->owner, MENU_BUTTON_TYPE, 5);
    menu_focus_node(view, PLAY, menu_control(cpu, view, play, GAME_MENU_A, source, dest),
                    PROFILE, 0, NEWS, SETTINGS, false, 0, "play");
    menu_focus_node(view, PROFILE, menu_native_button(cpu, view, profile, GAME_MENU_A, view->owner + 0xb8,
                                                    MENU_TITLE_RELEASE, source, dest),
                    0, PLAY, NEWS, SETTINGS, true, 0, "profile");
    static constexpr struct { int id; unsigned button, slot; const char *name; } shortcuts[] = {
        {MENU_TITLE_NEWS_ID, GAME_MENU_VIEW, NEWS, "news"},
        {MENU_TITLE_SETTINGS_ID, GAME_MENU_MENU, SETTINGS, "settings"},
    };
    for (const auto &shortcut : shortcuts) {
        const uint64_t widget = menu_find_child(cpu, view->owner, MENU_BUTTON_TYPE, shortcut.id);
        const auto target = menu_native_button(cpu, view, widget, shortcut.button, view->owner + 0xb8,
                                               MENU_TITLE_RELEASE, source, dest);
        menu_register_control(view, target, view->surface);
        menu_focus_node(view, shortcut.slot, target, 0, 0, 0, 0, false, 0, shortcut.name);
    }
    menu_capture_focus(view, view->surface);
    auto &focus = view->focus;
    auto &center = startup.menu_title_center_slot;
    if (focus.selected == PLAY || focus.selected == PROFILE) center = focus.selected;
    const unsigned return_slot = center && focus.nodes[center].target.enabled ? center :
                                 focus.nodes[PLAY].target.enabled ? PLAY : PROFILE;
    focus.nodes[NEWS].right = return_slot;
    focus.nodes[SETTINGS].left = return_slot;
    const uint64_t base = kGuestModules[2].base;
    if (const uint64_t widget = menu_title_quest_widget(cpu)) {
        game_menu_target target = {0};
        if (menu_has_type(cpu, widget, MENU_QUEST_SHORTCUT_TYPE)) {
            /* The HUD's quest button uses UIWidget, which lives outside the Sexy::Widget tree.
             * Get its rendered rectangle and apply the HUD's own visibility and hit test. */
            const uint64_t bounds_pc = base + MENU_UI_BOUNDS;
            if (!startup_has_code(bounds_pc)) return;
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
            target.widget = widget;
            target.bounds = menu_surface_bounds(bounds, source, dest);
            target.button = GAME_MENU_X;
            target.enabled = 1;
        } else if (menu_has_type(cpu, widget, MENU_BUTTON_TYPE) || menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE)) {
            target = menu_control(cpu, view, widget, GAME_MENU_X, source, dest);
        }
        target.anchor = GAME_MENU_HEADER;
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
    view->corner_focus = 1;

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
        static const struct { const char *name; bool inline_glyph; } primary[] = {
            {"ClaimButton", false}, {"PlayButton", true},
        };
        for (const auto &control : primary) {
            const uint64_t button = menu_hot_widget(cpu, card_instance, control.name);
            if (!menu_has_type(cpu, button, MENU_HOT_BUTTON_TYPE)) continue;
            row->action = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
            if (row->action.enabled) {
                if (control.inline_glyph) row->action.inline_glyph = GAME_MENU_INLINE_BUTTON;
                break;
            }
        }
        if (!view->preferred_row && row->action.enabled) view->preferred_row = id;
        const uint64_t badge = menu_hot_widget(cpu, card_instance, "QuestBadge");
        if (badge && menu_widget_rect(cpu, badge, view->manager, &bounds))
            row->foreground[0] = {menu_surface_bounds(bounds, source, dest), 1};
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
        menu_register_control(view, menu_dialog_close(cpu, view, close, source, dest), view->surface);
    const uint64_t header = menu_hot_widget(cpu, instance, "TabButtonList");
    if (!menu_has_type(cpu, header, MENU_HOT_BUTTON_LIST_TYPE)) return;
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
    game_menu_rect edges[2] = {};
    unsigned tab_count = 0;
    for (uint64_t slot = first; slot < end && slot - first < 8 * 32; slot += 8) {
        const uint64_t widget = menu_read_pointer(cpu, slot);
        if (!menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE)) continue;
        if (tab_count == count) break;
        tabs[tab_count++] = menu_control(cpu, view, widget, GAME_MENU_LB, source, dest);
        game_menu_rect bounds;
        if (menu_widget_rect(cpu, widget, view->manager, &bounds))
            menu_extend_dialog_tabs(edges, menu_surface_bounds(bounds, source, dest), menu_hot_tab_right_trim);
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
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned step = 1; step < tab_count; ++step) {
            const unsigned i = (active + (side ? step : tab_count - step)) % tab_count;
            if (!tabs[i].enabled) continue;
            menu_register_dialog_tab(view, tabs[i], side != 0, edges[side]);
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
    menu_capture_button(cpu, view, close, GAME_MENU_B, profiles, 0xc0, MENU_PROFILES_RELEASE,
                        clip, source, dest, GAME_MENU_DIALOG_CLOSE);
    const uint64_t scroll = menu_find_child(cpu, profiles, MENU_SCROLL_PVZ2_TYPE, -1);
    menu_capture_scroll(cpu, view, scroll, source, dest);
    if (!view->scroll_widget || menu_read_pointer(cpu, scroll + MENU_WIDGET_PARENT) != profiles) return;
    const uint64_t list = menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT);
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
        if (!profile) {
            game_menu_target add = menu_control(cpu, view, row, GAME_MENU_Y, source, dest);
            add.inline_glyph = GAME_MENU_INLINE_ADD_PLAYER;
            add.hide_prompt = 1;
            menu_register_control(view, add, view->viewport);
            continue;
        }
        game_menu_rect bounds;
        if (!menu_widget_rect(cpu, row, view->manager, &bounds)) continue;
        game_menu_row *item = &view->rows[view->row_count++];
        item->id = profile;
        item->widget = row;
        item->bounds = menu_surface_bounds(bounds, source, dest);
        if (current && !view->preferred_row && menu_reflected_object(cpu, row + 0x2d0) == current)
            view->preferred_row = item->id;
        const uint64_t pencil = menu_find_child(cpu, row, MENU_BUTTON_TYPE, 0);
        item->action = menu_native_button(cpu, view, pencil, GAME_MENU_X, row + 0x2c8,
                                          MENU_PROFILE_PENCIL_RELEASE, source, dest);
        item->action.hide_prompt = 1;
    }
}

static unsigned map_vector_size(void *cpu, uint64_t vector, unsigned stride, unsigned limit, uint64_t *first);

static int menu_select_profile(void *cpu, const game_menu_view &view, uint64_t selected)
{
    const unsigned row = game_menu_row_index(&view, selected);
    if (row == view.row_count) return 1;
    const uint64_t widget = view.rows[row].widget;
    const uint64_t list = menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT);
    if (!menu_has_type(cpu, list, MENU_PROFILE_LIST_TYPE) ||
        menu_read_pointer(cpu, view.scroll_widget + MENU_SCROLL_CONTENT) != list) return 1;
    const uint64_t listener = list + MENU_PROFILE_LIST_LISTENER;
    const uint64_t vtable = menu_read_pointer(cpu, listener);
    const uint64_t entry = kGuestModules[2].base + MENU_PROFILE_ROW_RELEASE;
    if (!vtable || menu_read_pointer(cpu, vtable + MENU_LISTENER_RELEASE) != entry ||
        !startup_has_code(entry)) return 1;

    uint64_t first;
    const unsigned count = map_vector_size(cpu, list + MENU_PROFILE_LIST_ROWS, 8, GAME_MENU_ROWS, &first);
    for (unsigned i = 0; i < count; ++i) {
        if (menu_read_pointer(cpu, first + i * 8) != widget) continue;
        // The native list callback switches to this profile and dismisses the pane.
        const unsigned long long args[] = {listener, i};
        startup.menu_activity = 1;
        return !startup_guest_callback_parallel(cpu, entry, args, 2);
    }
    return 1;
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

static uint64_t menu_visible_title(void *cpu)
{
    const uint64_t app = menu_read_pointer(cpu, menu_read_pointer(cpu, kGuestModules[2].base + MENU_APP_SLOT));
    if (!app || menu_read_pointer(cpu, app + MENU_APP_BOARD)) return 0;
    const uint64_t title = menu_read_pointer(cpu, app + MENU_APP_WIDGET);
    return menu_has_type(cpu, title, MENU_TITLE_TYPE) && menu_flag(cpu, title, MENU_WIDGET_VISIBLE) ? title : 0;
}

static uint64_t menu_active_modal(void *cpu, uint64_t manager, uint64_t title)
{
    const uint64_t modal = menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL);
    if (modal || !title) return modal;

    // Skip Base Game removes its widget without popping its modal record.
    const uint64_t pane = menu_read_pointer(cpu, title + 0xd0);
    const uint64_t profiles = menu_pane_content(cpu, pane);
    game_menu_rect bounds;
    if (!menu_has_type(cpu, profiles, MENU_PROFILES_TYPE) ||
        !menu_widget_rect(cpu, profiles, manager, &bounds)) return 0;

    const uint64_t entry = kGuestModules[2].base + MENU_MANAGER_POP_BASE_MODAL;
    if (menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL_STACK_SIZE) < 2 || !startup_has_code(entry)) return 0;
    const uint64_t tail = menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL_STACK_TAIL);
    const uint64_t previous = menu_read_pointer(cpu, tail);
    if (!previous || menu_read_pointer(cpu, previous + MENU_MODAL_STACK_WIDGET) != pane ||
        menu_read_pointer(cpu, tail + MENU_MODAL_STACK_PREVIOUS_WIDGET) != pane) return 0;
    const uint64_t dismissed = menu_read_pointer(cpu, tail + MENU_MODAL_STACK_WIDGET);
    if (!dismissed || dismissed == pane) return 0;

    // The saved keyboard focus can still refer to the editor that the player list replaced.
    auto *saved_focus = startup_host_ptr(cpu, tail + MENU_MODAL_STACK_PREVIOUS_FOCUS);
    const uint64_t old_focus = menu_read_pointer(cpu, tail + MENU_MODAL_STACK_PREVIOUS_FOCUS), no_focus = 0;
    memcpy(saved_focus, &no_focus, sizeof no_focus);
    const unsigned long long args[] = {manager, dismissed};
    startup_guest_callback(cpu, entry, args, 2);
    if (menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL_STACK_TAIL) == tail)
        memcpy(saved_focus, &old_focus, sizeof old_focus);
    return menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL);
}

struct menu_draw_flags {
    struct { uint8_t *flags; uint8_t mask; } hidden[GAME_MENU_INFO_WIDGETS + 16];
    unsigned count;

    void hide(uint8_t *flags, uint8_t mask) {
        if (count == _countof(hidden) || !(*flags & mask)) return;
        hidden[count++] = {flags, mask};
        *flags &= ~mask;
    }

    void restore() const {
        for (unsigned i = 0; i < count; ++i) *hidden[i].flags |= hidden[i].mask;
    }
};

static void menu_hide_title_buttons(void *cpu, menu_draw_flags *draw)
{
    if (!startup.menu_layout_supported) return;
    __try {
        const uint64_t title = menu_visible_title(cpu);
        if (!title) return;
        const uint64_t manager = menu_read_pointer(cpu, title + MENU_WIDGET_MANAGER);
        if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE) ||
            (!menu_active_modal(cpu, manager, title) && !startup.menu_announcements &&
             !menu_find_child(cpu, manager, MENU_QUEST_DIALOG_TYPE, -1))) return;

        const uint64_t end = title + 8;
        uint64_t node = menu_read_pointer(cpu, title + 0x10);
        // The News alert is a sibling of its button, so hiding the button leaves it behind.
        for (unsigned i = 0; i < 64 && node && node != end; ++i, node = menu_read_pointer(cpu, node + 8)) {
            const uint64_t widget = menu_read_pointer(cpu, node + 16);
            if (widget && menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT) == title &&
                (menu_has_type(cpu, widget, MENU_BUTTON_TYPE) || menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE) ||
                 menu_has_type(cpu, widget, MENU_TITLE_NEWS_BADGE_TYPE)))
                draw->hide((uint8_t *)startup_host_ptr(cpu, widget + MENU_WIDGET_VISIBLE), 1);
        }
        const uint64_t quest = menu_title_quest_widget(cpu);
        if (menu_has_type(cpu, quest, MENU_QUEST_SHORTCUT_TYPE)) startup.menu_hidden_title_quest = quest;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

enum {
    MENU_EDITOR_NAME = 1, MENU_EDITOR_PRIMARY, MENU_EDITOR_DELETE,
    MENU_EDITOR_PRIVACY = MENU_EDITOR_DELETE, MENU_EDITOR_AGREEMENT,
};

static void startup_capture_editor_keyboard_focus(void *cpu)
{
    auto &field = startup.input.edit_field;
    if (!startup.menu_layout_supported || startup.keyboard == GAME_KEYBOARD_HIDDEN || !field.widget) return;
    __try {
        const uint64_t title = menu_visible_title(cpu);
        if (!title) return;
        const uint64_t manager = menu_read_pointer(cpu, title + MENU_WIDGET_MANAGER);
        const uint64_t pane = menu_read_pointer(cpu, title + 0xd0);
        if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE) ||
            menu_read_pointer(cpu, manager + MENU_MANAGER_MODAL) != pane) return;
        const uint64_t editor = menu_pane_content(cpu, pane);
        if (menu_has_type(cpu, editor, MENU_EDITOR_TYPE) && menu_read_pointer(cpu, editor + 0xd0) == field.widget) {
            field.profile_name = true;
            startup.menu_focus[GAME_MENU_FOCUS_EDITOR] = {editor, MENU_EDITOR_NAME};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static bool menu_legal_button(void *cpu, uint64_t widget)
{
    if (!widget || !menu_has_type(cpu, widget, MENU_BUTTON_TYPE)) return false;
    const uint64_t parent = menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT);
    const int id = menu_read_int(cpu, widget + MENU_BUTTON_ID);
    return menu_has_type(cpu, parent, MENU_EDITOR_TYPE) && (id == 2 || id == 3);
}

static void menu_capture_editor(void *cpu, game_menu_view *view, uint64_t editor,
                                const int32_t *source, const int32_t *dest)
{
    game_menu_rect bounds;
    if (!menu_widget_rect(cpu, view->owner, view->manager, &bounds)) return;
    const game_menu_rect clip = game_menu_clip(menu_surface_bounds(bounds, source, dest), view->surface);
    view->input_owner = editor;
    view->focus.group = GAME_MENU_FOCUS_EDITOR;
    view->focus.default_slot = MENU_EDITOR_NAME;
    const uint64_t field = menu_read_pointer(cpu, editor + 0xd0);
    auto name = menu_has_type(cpu, field, MENU_EDIT_FIELD_TYPE) &&
                menu_read_pointer(cpu, field + MENU_WIDGET_PARENT) == editor ?
        menu_control(cpu, view, field, GAME_MENU_A, source, dest) : game_menu_target{};
    if (name.enabled) {
        const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu,
            kGuestModules[2].base + MENU_UI_SCALE_SLOT));
        const float scale = scale_source ? menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE) : 0;
        if (scale > 0 && scale <= 16) {
            // The editor draws the box at the field's height but insets the text widget horizontally.
            // Match the native rounding of the left inset and the total width reduction separately.
            const float sx = (float)dest[2] / source[2];
            name.anchor_bounds = name.bounds;
            name.anchor_bounds.x -= truncf(10 * scale) * sx;
            name.anchor_bounds.w += truncf(20 * scale) * sx;
        }
    }
    const auto button = [&](int id, unsigned binding = GAME_MENU_A) {
        const uint64_t widget = menu_find_child(cpu, editor, MENU_BUTTON_TYPE, id);
        return menu_native_button(cpu, view, widget, binding, editor + 0xb8, MENU_EDITOR_RELEASE, source, dest);
    };
    const auto privacy = button(2);
    const auto agreement = button(3);
    const auto primary = button(4);
    if (privacy.enabled && agreement.enabled) {
        view->screen = "welcome";
        menu_focus_node(view, MENU_EDITOR_NAME, name, 0, MENU_EDITOR_PRIVACY, 0, 0, true, 0, "name");
        menu_focus_node(view, MENU_EDITOR_PRIVACY, privacy, MENU_EDITOR_NAME, MENU_EDITOR_AGREEMENT, 0, 0,
                        false, 0, "privacy");
        menu_focus_node(view, MENU_EDITOR_AGREEMENT, agreement, MENU_EDITOR_PRIVACY, MENU_EDITOR_PRIMARY, 0, 0,
                        false, 0, "agreement");
        menu_focus_node(view, MENU_EDITOR_PRIMARY, primary, MENU_EDITOR_AGREEMENT, 0, 0, 0, false, 0, "accept");
    } else {
        const auto remove = button(6);
        auto back = button(5, GAME_MENU_B);
        if (remove.enabled) back.anchor = GAME_MENU_CIRCULAR_INSET;
        view->screen = remove.enabled ? "profile-editor" : "new-profile";
        menu_register_control(view, back, clip);
        menu_focus_node(view, MENU_EDITOR_NAME, name, 0, MENU_EDITOR_PRIMARY, 0, 0, true, 0, "name");
        menu_focus_node(view, MENU_EDITOR_PRIMARY, primary, MENU_EDITOR_NAME, 0, MENU_EDITOR_DELETE, 0,
                        false, 0, "save");
        menu_focus_node(view, MENU_EDITOR_DELETE, remove, 0, 0, 0, MENU_EDITOR_PRIMARY, false, 0, "delete");
    }
    menu_capture_focus(view, clip);
}

static uint64_t menu_confirm_callback(void *cpu, uint64_t buttons, uint64_t button, unsigned button_count)
{
    const uint64_t first = menu_read_pointer(cpu, buttons + 0xc0);
    const uint64_t end = menu_read_pointer(cpu, buttons + 0xc8);
    if (!first || end < first || end - first != button_count * 0x40) return 0;
    for (uint64_t row = first; row < end; row += 0x40) {
        if (menu_read_pointer(cpu, row) == button) return menu_read_pointer(cpu, row + 0x30);
    }
    return 0;
}

static uint64_t menu_confirm_handler(void *cpu, uint64_t buttons, uint64_t button, unsigned button_count = 2)
{
    const uint64_t callback = menu_confirm_callback(cpu, buttons, button, button_count);
    return menu_has_type(cpu, callback, 0x239cfb8) ? menu_read_pointer(cpu, callback + 0x10) : 0;
}

static void menu_capture_confirmation(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t buttons = menu_read_pointer(cpu, view->owner + 0xe8);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != view->owner) return;
    const uint64_t left = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1000);
    const uint64_t right = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1001);
    if (!left || !right) return;
    /* The live delegates identify the action on each button in the active modal. */
    const uint64_t negative_pc = menu_confirm_handler(cpu, buttons, left);
    const uint64_t positive_pc = menu_confirm_handler(cpu, buttons, right);
    const uint64_t pvz2 = kGuestModules[2].base, rfl = kGuestModules[3].base;
    bool skip_base_game = negative_pc == rfl + MENU_RFLIB_SKIP_NO && positive_pc == rfl + MENU_RFLIB_SKIP_YES;
#ifdef PVZ2_AUDIT_RFLIB_BASE
    if (skip_base_game) {
        static const uint8_t no_code[] = {0x68, 0x15, 0x00, 0xb0, 0x08, 0x01, 0x47, 0xf9,
            0x09, 0xec, 0x86, 0x52, 0x29, 0x4b, 0xa0, 0x72};
        static const uint8_t yes_code[] = {0xff, 0xc3, 0x01, 0xd1, 0xfe, 0x13, 0x00, 0xf9,
            0xfa, 0x67, 0x03, 0xa9, 0xf8, 0x5f, 0x04, 0xa9};
        skip_base_game = startup_has_code(negative_pc) && startup_has_code(positive_pc) &&
            !memcmp(startup_host_ptr(cpu, negative_pc), no_code, sizeof no_code) &&
            !memcmp(startup_host_ptr(cpu, positive_pc), yes_code, sizeof yes_code);
    }
#endif
    const bool delete_profile = negative_pc == pvz2 + 0x69b6d0 && positive_pc == pvz2 + 0x69b820;
    if (!skip_base_game && !delete_profile) return;
    view->screen = skip_base_game ? "skip-base-game" : "delete-confirmation";
    const uint64_t listener = view->owner + 0xb8;
    const game_menu_target negative = menu_native_button(cpu, view, left, GAME_MENU_A,
                                                         listener, MENU_CONFIRM_RELEASE, source, dest);
    const game_menu_target positive = menu_native_button(cpu, view, right, GAME_MENU_A, listener,
                                                         MENU_CONFIRM_RELEASE, source, dest);
    if (!negative.enabled || !positive.enabled) return;
    if (delete_profile) {
        const uint64_t title = menu_visible_title(cpu);
        const uint64_t editor = title ? menu_pane_content(cpu, menu_read_pointer(cpu, title + 0xd0)) : 0;
        if (menu_has_type(cpu, editor, MENU_EDITOR_TYPE))
            startup.menu_focus[GAME_MENU_FOCUS_EDITOR] = {editor, MENU_EDITOR_DELETE};
    }
    enum { NEGATIVE = 1, POSITIVE };
    view->focus.group = GAME_MENU_FOCUS_CONFIRMATION;
    view->focus.default_slot = POSITIVE;
    menu_focus_node(view, NEGATIVE, negative, 0, 0, 0, POSITIVE, false, 0, skip_base_game ? "no" : "delete");
    menu_focus_node(view, POSITIVE, positive, 0, 0, NEGATIVE, 0, false, 0, skip_base_game ? "yes" : "keep");
    menu_capture_focus(view, view->surface);
}

#include "guest_map_menu.h"
#include "guest_event_details.h"
#include "guest_game_dialog.h"
#include "guest_arcade.h"
#include "guest_gameplay.h"
#include "guest_seed_chooser.h"
#include "guest_zen_garden.h"
#include "guest_almanac.h"
#include "guest_store.h"
#include "guest_danger_room.h"

static bool menu_transition_active(void *cpu, uint64_t manager)
{
    const uint64_t end = manager + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 128 && node && node != end; ++i) {
        const uint64_t widget = menu_read_pointer(cpu, node + 16);
        if (menu_has_type(cpu, widget, TRANSITION_OVERLAY_TYPE))
            return menu_flag(cpu, widget, TRANSITION_OVERLAY_ACTIVE);
        node = menu_read_pointer(cpu, node + 8);
    }
    return false;
}

enum class menu_capture_pass { input, before_draw, after_draw };

static void startup_capture_main_menu(void *cpu, game_menu_view *view, menu_capture_pass pass = menu_capture_pass::input)
{
    memset(view, 0, sizeof *view);
    if (!startup.menu_layout_supported) return;
    if (startup.keyboard != GAME_KEYBOARD_HIDDEN) {
        view->screen = "keyboard";
        return;
    }
    view->collect_info_art = pass == menu_capture_pass::before_draw && !startup.input.keyboard_prompts;
    __try {
        const uint64_t title = menu_visible_title(cpu);
        const uint64_t app = menu_read_pointer(cpu,
            menu_read_pointer(cpu, kGuestModules[2].base + MENU_APP_SLOT));
        if (!app) return;
        const uint64_t manager = menu_read_pointer(cpu, app + MAP_APP_MANAGER);
        if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE)) return;
        // The outgoing widgets can remain actionable while the native fade covers them.
        // Suppress their focus and glyphs on both sides of the guest draw.
        if (pass != menu_capture_pass::input && menu_transition_active(cpu, manager)) return;
        int32_t source[4], dest[4];
        memcpy(source, startup_host_ptr(cpu, manager + MENU_MANAGER_UI_RECT), sizeof source);
        menu_read_surface_rect(cpu, manager, dest);
        if (source[2] <= 0 || source[3] <= 0 || dest[2] <= 0 || dest[3] <= 0) return;
        const game_menu_rect surface = {(float)dest[0], (float)dest[1], (float)dest[2], (float)dest[3]};
        const game_menu_rect drawable = {0, 0, (float)startup.surface.width, (float)startup.surface.height};
        view->surface = game_menu_clip(surface, drawable);
        if (view->surface.w <= 0 || view->surface.h <= 0) return;
        view->scale = (float)dest[3] / source[3];
        view->manager = manager;
        const uint64_t modal = menu_active_modal(cpu, manager, title);
        view->modal = modal != 0;
        view->owner = modal ? modal : title;
        view->input_owner = view->owner;
        if (!title || modal || startup.menu_announcements) {
            startup.menu_focus[GAME_MENU_FOCUS_TITLE] = {};
            startup.menu_title_center_slot = 0;
        }
        if (!title || !modal) {
            startup.menu_focus[GAME_MENU_FOCUS_EDITOR] = {};
            startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {};
        }
        const uint64_t board = menu_read_pointer(cpu, app + MENU_APP_BOARD);
        if (!board && pass == menu_capture_pass::before_draw) gameplay_native.camel_mouse_hint_shown = false;
        if (menu_capture_foreground_narration(cpu, view, app, modal, source, dest)) return;
        if (menu_capture_feature_unlock(cpu, view, modal, source, dest)) return;
        // Activities can open over an award while the award remains the native modal.
        uint64_t quests = 0;
        if (menu_has_type(cpu, modal, MENU_QUEST_DIALOG_TYPE)) quests = modal;
        else if (!modal || menu_has_type(cpu, modal, DIALOG_AWARD_TYPE))
            quests = menu_find_child(cpu, manager, MENU_QUEST_DIALOG_TYPE, -1);
        if (quests && menu_flag(cpu, quests, MENU_WIDGET_VISIBLE) &&
            !menu_flag(cpu, quests, MENU_WIDGET_DISABLED)) {
            view->screen = "quests";
            menu_capture_quests(cpu, view, quests, source, dest);
            return;
        }
        if (!title && !board && menu_capture_arcade(cpu, view, modal, source, dest)) return;
        if (!title && menu_capture_store(cpu, view, modal, source, dest)) return;
        if (!title && menu_capture_almanac(cpu, view, modal, source, dest)) return;
        if (!title && menu_capture_zen(cpu, view, app, modal, source, dest)) return;
        if (!title) {
            const uint64_t room = menu_has_type(cpu, modal, DANGER_ROOM_TYPE) ? modal :
                menu_find_child(cpu, manager, DANGER_ROOM_TYPE, -1);
            if (room) {
                // Pause, narration and purchase dialogs can cover the card screen between waves.
                const uint64_t results = menu_read_pointer(cpu, room + DANGER_ROOM_RESULTS);
                const uint64_t overlay = modal == room || modal == results ? 0 : modal;
                view->owner = view->input_owner = overlay;
                view->modal = overlay != 0;
                menu_capture_game_dialog(cpu, view, app, overlay, source, dest);
                if (view->owner || menu_capture_danger_room(cpu, view, room, source, dest)) return;
            }
        }
        startup.menu_focus[GAME_MENU_FOCUS_DANGER_ROOM] = {};
        if (!title && !board && menu_capture_event_details(cpu, view, modal, source, dest)) return;
        if (!title && board) {
            menu_capture_game_dialog(cpu, view, app, modal, source, dest);
            if (!view->owner) menu_capture_seed_chooser(cpu, view, source, dest, pass == menu_capture_pass::after_draw);
            if (!view->owner) gameplay_capture_level_reward(cpu, view, app, board, source, dest);
            if (!view->owner) menu_capture_gameplay(cpu, view, board, source, dest, pass == menu_capture_pass::after_draw);
            if (pass == menu_capture_pass::before_draw && view->gameplay.camel_matching)
                gameplay_camel_mouse_hint(cpu, board);
            // The lawn can still draw its advice behind the native Pause dialog.
            if (view->gameplay.board || view->focus.group == GAME_MENU_FOCUS_PAUSE)
                gameplay_capture_tutorial_advice(cpu, view, board);
            return;
        }
        if (!title && menu_capture_world_preview(cpu, view, app, modal, source, dest)) return;
        if (modal) {
            view->screen = "unknown-modal";
            if (menu_has_type(cpu, modal, MENU_SETTINGS_TYPE)) {
                menu_capture_settings(cpu, view, source, dest);
                view->screen = view->settings_subpage ? "news" : "settings";
            } else if (menu_has_type(cpu, modal, MENU_CONFIRM_TYPE)) {
                menu_capture_confirmation(cpu, view, source, dest);
                if (!view->target_count && view->screen == std::string_view("unknown-modal"))
                    menu_capture_game_confirmation(cpu, view, modal, source, dest);
            } else if (title && modal == menu_read_pointer(cpu, title + 0xd0)) {
                const uint64_t active = menu_pane_content(cpu, modal);
                if (menu_has_type(cpu, active, MENU_EDITOR_TYPE)) {
                    startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {};
                    menu_capture_editor(cpu, view, active, source, dest);
                } else if (menu_has_type(cpu, active, MENU_PROFILES_TYPE)) {
                    startup.menu_focus[GAME_MENU_FOCUS_EDITOR] = {};
                    startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {};
                    view->screen = "profiles";
                    menu_capture_profiles(cpu, view, active, source, dest);
                }
            }
            if (view->target_count == 0 && view->screen == std::string_view("unknown-modal"))
                menu_register_control(view, menu_game_dialog_button(cpu, view, modal, source, dest), view->surface);
        } else {
            startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
            if (!title) {
                if (!menu_capture_narration(cpu, view, app, source, dest))
                    menu_capture_map(cpu, view, source, dest);
            } else if (startup.menu_announcements) {
                view->screen = "announcements";
                view->input_owner = title + 1; /* Give the overlay its own controller edges. */
                view->modal = view->announcements = 1;
                view->announcement_step = startup.menu_announcement_step;
                view->announcement_select = startup.menu_announcement_select;
            }
            else {
                view->screen = "title";
                menu_capture_title(cpu, view, source, dest);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(view, 0, sizeof *view);
    }
}

static bool startup_drain_mouse_wheel(void *cpu)
{
    auto &queue = startup.input;
    if (!queue.count || queue.events[0].type != GAME_INPUT_MOUSE_WHEEL) return true;
    const auto event = queue.events[0];
    --queue.count;
    memmove(queue.events, queue.events + 1, queue.count * sizeof *queue.events);
    game_menu_view view;
    startup_capture_main_menu(cpu, &view);
    if (startup.keyboard || !view.scroll_widget || view.scale <= 0 ||
        !game_menu_hit(view.viewport, event.previous_x, event.previous_y)) return true;
    // Use the same native offset setter as controller scrolling. Prefer the vertical axis.
    const unsigned axes = menu_read_int(cpu, view.scroll_widget + MENU_SCROLL_AXES);
    const unsigned axis = axes & 2 ? 1 : 0;
    return menu_scroll_by(cpu, view.scroll_widget, axis, (event.previous_y - event.y) / view.scale);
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
        if (!action->enabled || !(mask & (1u << action->button))) return NULL;
        const int visible = view->selection_group == GAME_MENU_LIST_SETTINGS ||
                            view->selection_group == GAME_MENU_LIST_CHOOSER ?
            action->hit_bounds.w >= action->bounds.w * 0.5f && action->hit_bounds.h >= action->bounds.h * 0.5f :
            game_menu_contains(view->viewport, action->bounds);
        if (visible)
            return action;
    }
    return NULL;
}

static bool menu_draw_list_selection(void *cpu, unsigned long long pc, bool profiles)
{
    const uint64_t row = startup.menu_highlight_widget;
    const unsigned group = profiles ? GAME_MENU_LIST_PROFILES : GAME_MENU_LIST_SETTINGS;
    if (!row || startup.menu_selection_group != group ||
        startup_current_thread(cpu) != &startup.main_thread) return false;
    const auto *x = cpu_x(cpu);
    const uint64_t backing = x[0], graphics = x[1];
    const uint64_t scroll = profiles ? backing : menu_read_pointer(cpu, backing + MENU_SETTINGS_LIST_SCROLL);
    const uint64_t content = scroll ? menu_read_pointer(cpu, scroll + MENU_SCROLL_CONTENT) : 0;
    if (!graphics || !content ||
        menu_read_pointer(cpu, content + MENU_WIDGET_PARENT) != scroll ||
        menu_read_pointer(cpu, row + MENU_WIDGET_PARENT) != content ||
        !menu_flag(cpu, row, MENU_WIDGET_VISIBLE) ||
        menu_read_int(cpu, graphics + MENU_GRAPHICS_DRAW_MODE) ||
        menu_flag(cpu, graphics, MENU_GRAPHICS_COLORIZE_IMAGES)) return false;
    const uint64_t scroll_parent = menu_read_pointer(cpu, scroll + MENU_WIDGET_PARENT);
    if (profiles ? !menu_has_type(cpu, scroll_parent, MENU_PROFILES_TYPE) : scroll_parent != backing) return false;

    const auto bounds = [&](uint64_t widget) {
        int32_t rect[4];
        memcpy(rect, startup_host_ptr(cpu, widget + MENU_WIDGET_BOUNDS), sizeof rect);
        return game_menu_rect{(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3]};
    };
    const auto panel = bounds(backing);
    const auto viewport = profiles ? game_menu_rect{0, 0, panel.w, panel.h} : bounds(scroll);
    const auto parent = bounds(content), selected = bounds(row);
    const float tx = truncf(menu_read_float(cpu, graphics + MENU_GRAPHICS_OFFSET));
    const float ty = truncf(menu_read_float(cpu, graphics + MENU_GRAPHICS_OFFSET + 4));
    const float row_y = ty + viewport.y + parent.y + selected.y;
    auto *clip = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_CLIP);
    int32_t saved_clip[4];
    memcpy(saved_clip, clip, sizeof saved_clip);
    // Keep the tint inside the recessed trim. Scale the inset with the live panel.
    const float frame_inset = ceilf(panel.h * 0.01f);
    const auto visible = game_menu_clip({tx + frame_inset, ty + frame_inset,
                                         panel.w - 2 * frame_inset, panel.h - 2 * frame_inset},
        {tx + viewport.x, ty + viewport.y, viewport.w, viewport.h});
    const auto strip = game_menu_clip(game_menu_clip(visible, {tx, row_y, panel.w, selected.h}),
        {(float)saved_clip[0], (float)saved_clip[1], (float)saved_clip[2], (float)saved_clip[3]});
    if (!(strip.w > 0 && strip.h > 0)) return false;

    // The list's nine-slice supplies the rounded mask and shading. Apply the
    // selection to that backing at its own draw point, before descendants and
    // the rail are painted. The tint raises the cream interior to warm white.
    const unsigned long long args[] = {backing, graphics};
    ((void (*)(void *, unsigned long long))startup.menu_native_list_draw[profiles])(cpu, pc);

    const int32_t strip_clip[] = {(int32_t)strip.x, (int32_t)strip.y, (int32_t)strip.w, (int32_t)strip.h};
    const int32_t tint[] = {16, 25, 65, 255};
    const int32_t normal = 0, additive = MENU_GRAPHICS_ADDITIVE;
    auto *color = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLOR);
    auto *mode = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_DRAW_MODE);
    auto *colorize = (uint8_t *)startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLORIZE_IMAGES);
    int32_t saved_color[4];
    memcpy(saved_color, color, sizeof saved_color);
    memcpy(clip, strip_clip, sizeof strip_clip);
    memcpy(color, tint, sizeof tint);
    memcpy(mode, &additive, sizeof additive);
    *colorize = 1;
    // The additive mode takes the native path when the callback re-enters this hook.
    startup_guest_callback(cpu, pc, args, 2);
    *colorize = 0;
    memcpy(mode, &normal, sizeof normal);
    memcpy(color, saved_color, sizeof saved_color);
    memcpy(clip, saved_clip, sizeof saved_clip);
    return true;
}

static void menu_draw_list_backing(void *cpu, unsigned long long pc)
{
    const bool profiles = pc == kGuestModules[2].base + MENU_PROFILE_LIST_DRAW;
    if (!menu_draw_list_selection(cpu, pc, profiles))
        ((void (*)(void *, unsigned long long))startup.menu_native_list_draw[profiles])(cpu, pc);
}

static void menu_draw_profile_border(void *cpu, unsigned long long pc)
{
    unsigned long long *x = cpu_x(cpu);
    /* The profile list draws the current profile's cyan border after the rows.
     * Suppress that draw check for both pointer and controller navigation. */
    if (startup_current_thread(cpu) == &startup.main_thread &&
        x[30] == kGuestModules[2].base + MENU_PROFILE_BORDER_RETURN) {
        x[0] = 0;
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_profile_border)(cpu, pc);
}

static void menu_set_guest_hook(uint64_t entry, void *hook, void **native, bool install)
{
    if (!startup_has_code(entry)) return;
    void **slot = &startup.dispatch[(entry - startup.code_lo) >> 2];
    if (install) {
        *native = *slot;
        *slot = hook;
    } else if (*native) {
        *slot = *native;
    }
}

static void menu_draw_quest_shortcut(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    // Skip only the covered title artwork. The guest still owns visibility and quest state.
    if (startup_current_thread(cpu) == &startup.main_thread && startup.menu_hidden_title_quest &&
        startup.menu_hidden_title_quest == x[0]) {
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_quest_shortcut_draw)(cpu, pc);
}

static void startup_set_menu_drawing(bool install)
{
    const uint64_t base = kGuestModules[2].base;
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(base + MENU_QUEST_SHORTCUT_DRAW, (void *)menu_draw_quest_shortcut,
                        &startup.menu_native_quest_shortcut_draw, install);
    menu_set_guest_hook(base + MENU_SETTINGS_LIST_DRAW, (void *)menu_draw_list_backing,
                        &startup.menu_native_list_draw[0], install);
    menu_set_guest_hook(base + MENU_PROFILE_LIST_DRAW, (void *)menu_draw_list_backing,
                        &startup.menu_native_list_draw[1], install);
    if (startup.menu_native_list_draw[1])
        menu_set_guest_hook(base + MENU_PROFILE_HAS_CURRENT, (void *)menu_draw_profile_border,
                           &startup.menu_native_profile_border, install);
}

static void startup_set_gameplay_hooks(bool install)
{
    const uint64_t base = kGuestModules[2].base;
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(base + PLAY_BOARD_DRAW_AIM_CROSS, (void *)gameplay_skip_aim_cross,
                        &startup.gameplay_native_aim_cross, install);
    if (startup_has_code(base + PLAY_SOUND_EVENT) && startup_has_code(base + PLAY_PLANT_EFFECTS) &&
        startup_has_code(base + PLAY_WWISE_POST_SOUND)) {
        menu_set_guest_hook(base + PLAY_PLANT_EFFECTS, (void *)gameplay_planting_effects,
                            &startup.gameplay_native_plant_effects, install);
        menu_set_guest_hook(base + PLAY_WWISE_POST_SOUND, (void *)gameplay_placement_post_sound,
                            &startup.gameplay_native_post_sound, install);
    }
}

static void menu_title_release(void *cpu, unsigned long long pc)
{
    const unsigned long long *x = cpu_x(cpu);
    if (x[1] == MENU_TITLE_NEWS_ID && !startup.menu_opening_news) {
        startup.menu_announcements = 1;
        startup.menu_announcement_pointer_down = 0;
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    if (x[1] == MENU_TITLE_SETTINGS_ID) startup.menu_news_from_title = 0;
    ((void (*)(void *, unsigned long long))startup.menu_native_title_release)(cpu, pc);
}

static void menu_settings_release(void *cpu, unsigned long long pc)
{
    unsigned long long *x = cpu_x(cpu);
    if (x[1] == MENU_SETTINGS_BACK_ID && startup.menu_news_from_title)
        x[1] = MENU_SETTINGS_CLOSE_ID;
    if (x[1] == MENU_SETTINGS_CLOSE_ID || x[1] == MENU_SETTINGS_NEWS_ID)
        startup.menu_news_from_title = 0;
    ((void (*)(void *, unsigned long long))startup.menu_native_settings_release)(cpu, pc);
}

static void menu_editor_keyboard_done(void *cpu, unsigned long long pc)
{
    const unsigned long long *x = cpu_x(cpu);
    const auto &focus = startup.menu_focus[GAME_MENU_FOCUS_EDITOR];
    const uint64_t base = kGuestModules[2].base;
    // Recheck the primary button's validity without submitting the name. EditWidget
    // still clears its keyboard state when this listener returns.
    if (startup_current_thread(cpu) == &startup.main_thread && startup.keyboard == GAME_KEYBOARD_HIDDEN &&
        x[30] == base + MENU_EDIT_WIDGET_DISMISS_RETURN && focus.owner &&
        x[0] == focus.owner + 0xc0 && menu_has_type(cpu, focus.owner, MENU_EDITOR_TYPE)) {
        const unsigned long long args[] = {focus.owner};
        startup_guest_callback(cpu, base + MENU_EDITOR_VALIDATE, args, 1);
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_editor_keyboard_done)(cpu, pc);
}

static void startup_set_menu_navigation(bool install)
{
    const uint64_t base = kGuestModules[2].base;
    if (startup.menu_layout_supported && startup_has_code(base + MENU_EDITOR_VALIDATE))
        menu_set_guest_hook(base + MENU_EDITOR_KEYBOARD_DONE, (void *)menu_editor_keyboard_done,
                            &startup.menu_native_editor_keyboard_done, install);
    if (startup.menu_layout_supported && startup_has_code(base + ARCADE_UPDATE_PARENT))
        menu_set_guest_hook(base + ARCADE_HUB_UPDATE, (void *)arcade_update_hub,
                            &startup.arcade_native_hub_update, install);
    if (!startup.menu_layout_supported || !startup_has_code(base + MENU_TITLE_RELEASE) ||
        !startup_has_code(base + MENU_SETTINGS_RELEASE)) return;
    menu_set_guest_hook(base + MENU_TITLE_RELEASE, (void *)menu_title_release,
                        &startup.menu_native_title_release, install);
    menu_set_guest_hook(base + MENU_SETTINGS_RELEASE, (void *)menu_settings_release,
                        &startup.menu_native_settings_release, install);
}

static int startup_update_announcements(void *cpu, const game_menu_view *view, game_menu_intent intent)
{
    unsigned pressed = intent.pressed;
    /* The overlay owns pointer input as well as controller input. Match the
     * visible footer and allow a swipe or a click on either neighboring card. */
    for (unsigned i = 0; i < startup.input.count; ++i) {
        const game_input_event *event = &startup.input.events[i];
        if (event->type == GAME_INPUT_KEY) {
            if (event->action == GAME_KEY_BACK) pressed |= 1u << GAME_MENU_B;
            if (event->action == GAME_KEY_ENTER) pressed |= 1u << GAME_MENU_A;
        } else if (event->type == GAME_INPUT_TOUCH && event->action == GAME_TOUCH_DOWN) {
            startup.menu_announcement_pointer_x = event->x;
            startup.menu_announcement_pointer_down = 1;
        } else if (event->type == GAME_INPUT_TOUCH && event->action == GAME_TOUCH_CANCEL) {
            startup.menu_announcement_pointer_down = 0;
        } else if (event->type == GAME_INPUT_TOUCH && event->action == GAME_TOUCH_UP &&
                   startup.menu_announcement_pointer_down) {
            startup.menu_announcement_pointer_down = 0;
            const float x = (event->x - view->surface.x) / view->surface.w;
            const float y = (event->y - view->surface.y) / view->surface.h;
            const float travel = (event->x - startup.menu_announcement_pointer_x) / view->surface.w;
            if (travel > 0.07f || travel < -0.07f) intent.adjust = travel > 0 ? -1 : 1;
            else if (const unsigned footer = game_announcement_footer_press(x, y)) pressed |= footer;
            else if (y > 0.325f && y < 0.675f) {
                if (x < 0.20f || x > 0.80f) intent.adjust = x < 0.20f ? -1 : 1;
                else pressed |= 1u << GAME_MENU_A;
            }
        }
    }
    startup.input.count = 0;
    startup.menu_activity = intent.pressed || intent.adjust;
    if (pressed & (1u << GAME_MENU_B)) {
        startup.menu_announcements = 0;
    } else if (pressed & (1u << GAME_MENU_Y)) {
        startup.menu_announcements = 0;
        startup.menu_news_from_title = 1;
        startup.menu_opening_news = 1;
        const unsigned long long args[] = {view->owner + 0xb8, MENU_TITLE_NEWS_ID};
        const uint64_t entry = kGuestModules[2].base + MENU_TITLE_RELEASE;
        const int fault = startup_guest_callback(cpu, entry, args, 2);
        startup.menu_opening_news = 0;
        return !fault;
    } else {
        startup.menu_announcement_step = intent.adjust;
        startup.menu_announcement_select = (pressed & (1u << GAME_MENU_A)) != 0;
    }
    return 1;
}

static void startup_capture_menu_highlight(void *cpu, const game_menu_view &view)
{
    startup.menu_highlight_widget = 0;
    startup.arcade_focus_owner = 0;
    if ((!startup.input.menu_pad.device && !startup.input.menu_mouse.active) ||
        (startup.menu_selection_group != GAME_MENU_LIST_SETTINGS &&
         startup.menu_selection_group != GAME_MENU_LIST_PROFILES &&
         startup.menu_selection_group != GAME_MENU_LIST_ARCADE_HUB)) return;
    if (view.selection_group != startup.menu_selection_group) return;
    const auto &mouse = startup.input.menu_mouse;
    const bool hover_focus = mouse.active && !mouse.native;
    const unsigned row = hover_focus ? game_menu_hover_row(view, mouse.x, mouse.y) :
        game_menu_row_index(&view, startup.menu_selections[view.selection_group].selected);
    if (view.selection_group == GAME_MENU_LIST_ARCADE_HUB && hover_focus) {
        arcade_show_focus(cpu, view, row);
        return;
    }
    if (row == view.row_count) return;
    const game_menu_row *item = &view.rows[row];
    if (view.selection_group == GAME_MENU_LIST_ARCADE_HUB) {
        if (startup.input.menu_pad.enabled) arcade_show_focus(cpu, view, row);
        return;
    }
    startup.menu_highlight_widget = item->widget;
}

static int menu_adjust_slider(void *cpu, uint64_t slider, int direction)
{
    const uint64_t entry = menu_slider_setter(cpu, slider);
    if (!entry) return 1;
    double current;
    memcpy(&current, startup_host_ptr(cpu, slider + 0xc0), sizeof current);
    if (!isfinite(current)) return 1;
    double step = 0.05;
    if (entry == kGuestModules[3].base + MENU_SPEED_SLIDER_SET_VALUE) {
        const int32_t divisions = menu_read_int(cpu, slider + 0x110);
        if (divisions <= 0) return 1;
        step = 1.0 / divisions;
    }
    double value = current + direction * step;
    value = value < 0 ? 0 : value > 1 ? 1 : value;
    if (current == value) return 1;
    const unsigned long long args[] = {slider};
    startup.menu_activity = 1;
    return !startup_guest_callback_args(cpu, entry, args, 1, &value, 0, NULL);
}

#include "guest_coop_menu.h"

static int menu_run_shortcut(void *cpu, const game_menu_view &view, const game_menu_target &action,
                             game_menu_selection &selection)
{
    startup.menu_activity = 1;
    if (view.coop_dropout.enabled && action.widget == view.coop_dropout.widget)
        return coop_dropout(cpu, startup.routed_menu_pad.time);
    if (action.action_pc && startup_has_code(action.action_pc)) {
        if (view.selection_group == GAME_MENU_LIST_CHOOSER) return chooser_run_action(cpu, view, action, selection);
        const unsigned long long args[] = {action.listener, action.action_argument};
        if (action.action_pc == map_call_entry(DIALOG_NPC_CLICK)) {
            // The last narration line may start a board/chooser transition
            // and wait for a guest asset worker. Let those workers run, just
            // as the native frame and chooser callbacks do.
            if (startup.video && startup.video->progress)
                startup.video->progress(startup.video->context, "narration advance begin", startup.result->obb_bytes_read);
            const int fault = startup_guest_callback_parallel(cpu, action.action_pc, args, 2);
            if (startup.video && startup.video->progress)
                startup.video->progress(startup.video->context, "narration advance end", startup.result->obb_bytes_read);
            return !fault;
        }
        return !startup_guest_callback(cpu, action.action_pc, args, 2);
    }
    startup.menu_tap_owner = view.input_owner;
    startup.menu_tap_widget = action.widget;
    startup.menu_tap_button = action.button;
    return 1;
}

static int startup_update_main_menu(void *cpu)
{
    startup.menu_tap_widget = 0;
    startup.menu_tap_automatic = false;
    const bool pause_requested = startup.input.pause_requested;
    startup.input.pause_requested = false;
    const unsigned controller_losses = startup.input.controller_losses;
    const unsigned controller_recoveries = startup.input.controller_recoveries;
    startup.input.controller_losses = startup.input.controller_recoveries = 0;
    if (controller_losses || controller_recoveries)
        startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {};
    startup.menu_activity = 0;
    startup.menu_announcement_step = startup.menu_announcement_select = 0;
    game_menu_pad frame_pad = startup.input.menu_pad;
    const game_menu_pad *pad = &frame_pad;
    startup.routed_menu_pad = frame_pad;
    if (!pause_requested && !pad->device && !startup.input.menu_mouse.active && !startup.menu_touch.widget &&
        !startup.menu_announcements && !startup.map_events_owner &&
        !startup.coop.secondary && !startup.input.coop.secondary && !startup.coop.pause_board &&
        !startup.coop_touch[0].down && !startup.coop_touch[1].down &&
        !startup.gameplay_controller.input_active &&
        !startup.gameplay_controller.preview_seed && !startup.gameplay_power_touch) {
        startup.menu_edges.device = 0;
        startup.menu_deferred = {};
        startup.level_map_owner = 0;
        startup.chooser_pending_remove = 0;
        chooser_clear_plant_focus();
        chooser_clear_bank_focus();
        startup.menu_focus[GAME_MENU_FOCUS_CHOOSER_SLOT] = {};
        return 1;
    }
    const auto &mouse = startup.input.menu_mouse;
    game_menu_view view;
    startup_capture_main_menu(cpu, &view);
    coop_update_scene(cpu, view, frame_pad.time);
    if (controller_losses & game_coop_primary_lost)
        gameplay_coop_trace("disconnect", 0, startup.input.coop.primary, frame_pad.time);
    if (controller_losses & game_coop_secondary_lost)
        gameplay_coop_trace("disconnect", 1, startup.coop.secondary, frame_pad.time);
    if (controller_losses) {
        startup.menu_deferred = {};
        startup.menu_edges = {};
        if (startup.menu_touch.widget) startup.menu_touch.action = GAME_TOUCH_CANCEL;
        startup.coop.resume_wait[0] = startup.coop.resume_wait[1] = true;
    }
    if (startup.coop.secondary && startup.coop.secondary != startup.input.coop.secondary) {
        auto &coop = startup.coop;
        const auto old_device = coop.secondary;
        coop.secondary = startup.input.coop.secondary;
        if (coop.pause_owner == old_device) coop.pause_owner = coop.secondary;
        if (coop.modal_owner == old_device) coop.modal_owner = coop.secondary;
        if (coop.pending_picker == old_device) coop.pending_picker = coop.secondary;
        if (coop.tool_owner == old_device) coop.tool_owner = coop.secondary;
        if (coop.power_owner == old_device) coop.power_owner = coop.secondary;
        gameplay_coop_trace("reconnect", 1, coop.secondary, frame_pad.time);
        startup_capture_main_menu(cpu, &view);
    }
    const bool join_screen = (view.screen && std::string_view(view.screen) == "plant-select" &&
        !view.chooser_slot_offer && !view.chooser_plant_details) ||
        (view.gameplay.board && !view.gameplay.level_won && !view.modal);
    const auto joined = game_coop_join(startup.input.coop, startup.input.controllers,
                                      join_screen && pad->enabled && !pause_requested);
    if (joined) {
        startup.coop.secondary = joined;
        startup.coop.chooser_focus[1] = startup.menu_selections[GAME_MENU_LIST_CHOOSER];
        gameplay_coop_trace("join", 1, joined, frame_pad.time);
    }
    if (coop_chooser_screen(view) && chooser_coop_acknowledge(cpu, view.owner))
        startup_capture_main_menu(cpu, &view);
    if (coop_filter_menu_pointer(view) && !coop_dropout(cpu, frame_pad.time)) return 0;
    if (startup.coop.dropout_resume && coop_pause_screen(view)) {
        if (!startup.menu_touch.widget && !startup.input.count) {
            const auto *resume = menu_target(&view, 0, game_coop_menu_button);
            if (resume) {
                gameplay_schedule_hud_tap(view, *resume);
                startup.menu_tap_automatic = true;
                startup.coop.dropout_resume = false;
            }
        }
        return 1;
    }
    const int pause_barrier = coop_pause_barrier(cpu, view, frame_pad, pause_requested);
    if (pause_barrier) return pause_barrier > 0;
    if (game_coop_missing(startup.input.coop) && view.gameplay.board && !view.gameplay.level_won) {
        gameplay_coop_suspend(frame_pad.time);
        return 1;
    }
    frame_pad = coop_route_menu(view, frame_pad);
    startup.routed_menu_pad = frame_pad;
    if (startup.input.primary_activated && startup.menu_edges.device &&
        startup.menu_edges.device != UINT64_MAX)
        startup.menu_edges.device = pad->device;
    const bool hover_focus = mouse.active && !mouse.native && !view.coop_dropout.widget &&
        !(startup.input.coop.secondary && coop_chooser_screen(view));
    if (hover_focus && startup.chooser_bank_owner) {
        chooser_clear_bank_focus();
        startup.chooser_pending_remove = 0;
    }
    if (hover_focus) {
        const unsigned row = game_menu_hover_row(view, mouse.x, mouse.y);
        startup.menu_selection_group = view.selection_group;
        if (row < view.row_count)
            startup.menu_selections[view.selection_group] = {view.scroll_widget, view.rows[row].id, view.scroll};
    }
    game_menu_intent intent = game_menu_read_pad(&startup.menu_edges, pad, view.input_owner);
    // Only the live lawn's Pause control can handle a focus loss. Menu also resumes
    // from the pause dialog, so never inject it into the controller button mask.
    const auto *pause = pause_requested && view.gameplay.board && !view.gameplay.level_won && !view.modal
        ? menu_target(&view, 0, 1u << GAME_MENU_MENU) : nullptr;
    auto &deferred = startup.menu_deferred;
    if (!pad->enabled || deferred.owner != view.input_owner || deferred.device != pad->device)
        deferred = {};
    if (pad->enabled && view.input_owner && !view.map_events.open && !view.announcements) {
        // The guest has one touch stream. Let a physical gesture finish before
        // dispatching new shortcuts, and discard them if its release changes screens.
        if (startup.input.pointer_busy || startup.input.count) {
            deferred.owner = view.input_owner;
            deferred.device = pad->device;
            deferred.pressed |= intent.pressed;
            deferred.key_pressed |= pad->key_pressed & ((1u << GAME_MENU_BUTTONS) - 1);
            deferred.keyboard_shortcuts |= startup.input.keyboard_shortcuts;
            if (intent.step) deferred.step = intent.step;
            if (intent.adjust) deferred.adjust = intent.adjust;
        } else {
            intent.pressed |= deferred.pressed;
            frame_pad.buttons |= deferred.key_pressed;
            frame_pad.key_pressed |= deferred.key_pressed;
            startup.input.keyboard_shortcuts |= deferred.keyboard_shortcuts;
            unsigned directions = 0;
            if (!intent.step && deferred.step) {
                intent.step = deferred.step;
                directions |= deferred.step < 0 ? GAME_MENU_UP : GAME_MENU_DOWN;
            }
            if (!intent.adjust && deferred.adjust) {
                intent.adjust = deferred.adjust;
                directions |= deferred.adjust < 0 ? GAME_MENU_LEFT : GAME_MENU_RIGHT;
            }
            frame_pad.buttons |= directions;
            frame_pad.key_pressed |= directions;
            deferred = {};
        }
    }
    auto &touch = startup.menu_touch;
    if (touch.widget) {
        if (pause && touch.widget == pause->widget && touch.owner == view.input_owner)
            touch.automatic = true;
        else if (pause)
            startup.input.pause_requested = true;
        const bool leave_plant_details = view.chooser_plant_details && touch.owner == view.input_owner &&
                                         (intent.pressed & CHOOSER_DETAILS_BACK_BUTTONS);
        if (leave_plant_details || touch.owner != view.input_owner || startup.input.count ||
            (!touch.automatic && touch.button != GAME_MENU_BUTTONS &&
             (!pad->enabled || touch.device != pad->device || touch.mouse_mode != pad->mouse_mode)))
            touch.action = GAME_TOUCH_CANCEL;
        else if (touch.action == GAME_TOUCH_DOWN &&
                 (touch.automatic || touch.button == GAME_MENU_BUTTONS || !(pad->buttons & (1u << touch.button))))
            touch.action = GAME_TOUCH_UP;
        if (!leave_plant_details) return 1;
    }
    chooser_update_focus_state(view);
    if (view.chooser_plant_details && chooser_profile_owns_plant(cpu, startup.chooser_details.unlock_type))
        return chooser_leave_plant_details(cpu, view, startup.menu_selections[GAME_MENU_LIST_CHOOSER], true);
    if (view.announcements) return startup_update_announcements(cpu, &view, intent);
    startup.menu_announcements = 0;
    if (view.map_events.open) return menu_update_map_events(view, intent);
    if (startup.map_events_owner) {
        startup.map_events_owner = 0;
        startup.map_events_down = false;
        if (view.map) {
            startup.input.count = 0;
            return 1;
        }
    }
    if (!startup.input.count && view.map_events.count && (intent.pressed & (1u << GAME_MENU_LS))) {
        startup.map_events_owner = view.owner;
        startup.map_event_selected = view.map_events.entries[0].widget;
        startup.map_events_down = false;
        startup.level_map_centering = startup.level_map_confirm = 0;
        startup.menu_activity = 1;
        return 1;
    }
    if (!pad->enabled || pad->mouse_mode || view.map != GAME_MENU_MAP_LEVELS) {
        startup.level_map_centering = startup.level_map_confirm = 0;
        if (!pad->enabled || pad->mouse_mode || !view.modal) startup.level_map_owner = 0;
    }
    if (!pad->enabled || pad->mouse_mode || view.selection_group != GAME_MENU_LIST_CHOOSER) startup.chooser_pending_remove = 0;
    if (startup.input.count) startup.store_tab_requested = 0;
    if (!view.almanac.tab && !view.modal)
        startup.almanac_power_page = startup.almanac_power_card = 0;
    if (view.gameplay.board) {
        if (startup.input.coop.secondary && !view.gameplay.level_won) {
            if (startup.coop.modal_owner && !startup.coop.modal_seen) {
                gameplay_coop_suspend(pad->time);
                return 1;
            }
            return gameplay_coop_update(cpu, view, coop_unblock_gameplay_pad(*pad, 0), intent);
        }
        if (startup.coop_touch[0].down || startup.coop_touch[1].down)
            gameplay_coop_suspend(pad->time);
        frame_pad = coop_unblock_gameplay_pad(frame_pad, 0);
        if (!frame_pad.enabled) intent = {};
        if (!menu_update_gameplay(cpu, view, *pad, intent)) return 0;
        if (pause) {
            // Drain any cancelled lawn gesture before starting the native tap.
            if (startup.input.pointer_busy || startup.input.count) {
                startup.input.pause_requested = true;
            } else {
                startup.menu_tap_owner = view.input_owner;
                startup.menu_tap_widget = pause->widget;
                startup.menu_tap_button = GAME_MENU_MENU;
                startup.menu_tap_automatic = true;
            }
        }
        return 1;
    }
    gameplay_cancel_touch(pad->time);
    if (startup.input.coop.secondary || startup.coop_touch[0].down || startup.coop_touch[1].down) {
        gameplay_coop_suspend(pad->time);
        if (view.modal && !coop_chooser_screen(view)) {
            startup.coop.resume_wait[0] = true;
            startup.coop.resume_wait[1] = true;
        }
    }
    gameplay_food_offer(cpu, startup.gameplay_controller.food_widget, false);
    gameplay_suspend(startup.gameplay_controller);
    if (!gameplay_cancel_preview(cpu, startup.gameplay_controller)) return 0;
    if (!view.modal || view.selection_group == GAME_MENU_LIST_CHOOSER) startup.gameplay_controller = {};
    if (!pad->mouse_mode && !startup.input.pointer_busy && view.zen.scene && (!view.modal || view.zen.shop)) {
        const unsigned shortcuts = intent.pressed & ~(1u << GAME_MENU_A);
        if (menu_update_zen(cpu, view, *pad, shortcuts ? shortcuts : intent.pressed)) return 1;
    } else {
        startup.zen_cursor.input_active = startup.zen_shop_cursor.input_active = false;
        if (!view.zen.scene && !view.modal) startup.zen_scene = startup.zen_shop = 0;
    }
    if (startup.input.pointer_busy || startup.input.count || !pad->enabled) return 1;
    if (!view.owner || (!view.target_count && !view.row_count && !view.focus.selected && !view.map)) {
        const unsigned keys = frame_pad.key_pressed;
        if (keys & ((1u << GAME_MENU_A) | (1u << GAME_MENU_B))) {
            const unsigned key = keys & (1u << GAME_MENU_B) ? GAME_KEY_BACK : GAME_KEY_ENTER;
            if (auto *event = game_input_push(&startup.input, GAME_INPUT_KEY, key)) event->time = pad->time;
        }
        return 1;
    }
    if (view.map_popup && (intent.pressed & (1u << GAME_MENU_B))) {
        map_dismiss_popup(cpu, view.map_popup);
        return 1;
    }
    if (view.chooser_costume)
        return chooser_update_plant_details(cpu, view, intent, startup.menu_selections[GAME_MENU_LIST_CHOOSER]);
    // Mouse mode only dispatches fixed shortcuts. Rows and focus nodes are selected by pointer clicks.
    if (pad->mouse_mode) {
        const auto *action = menu_target(&view, 0, intent.pressed);
        return !action || menu_run_shortcut(cpu, view, *action, startup.menu_selections[view.selection_group]);
    }
    if (!view.modal) memset(startup.menu_selections, 0, sizeof startup.menu_selections);
    const unsigned previous_group = startup.menu_selection_group;
    startup.menu_selection_group = view.selection_group;
    game_menu_selection *selection = &startup.menu_selections[view.selection_group];
    const uint64_t previous = selection->selected;
    uint64_t selected = previous;
    if (view.selection_group == GAME_MENU_LIST_STORE || view.selection_group == GAME_MENU_LIST_ARCADE_LEVELS ||
        game_menu_event_track(view.selection_group))
        selected = view.preferred_row;
    else if (view.selection_group && game_menu_row_index(&view, selected) == view.row_count)
        selected = game_menu_step(&view, view.preferred_row, 0);
    selection->selected = selected;
    if (view.selection_group == GAME_MENU_LIST_CHOOSER) {
        if (startup.chooser_bank_owner == view.owner && !view.chooser_bank_slot) {
            chooser_clear_plant_focus();
            return chooser_return_to_grid(cpu, view, *selection);
        }
        constexpr unsigned detail_buttons = (1u << GAME_MENU_A) | CHOOSER_DETAILS_BACK_BUTTONS;
        if (view.chooser_plant_details &&
            (!view.focus.selected || intent.step || intent.adjust || (intent.pressed & detail_buttons)))
            return chooser_update_plant_details(cpu, view, intent, *selection);
        if (!view.chooser_plant_details && view.chooser_header_hint.enabled && (intent.pressed & (1u << GAME_MENU_Y))) {
            chooser_enter_plant_details(cpu, view);
            return 1;
        }
    }
    const game_menu_target *action = menu_target(&view, selected, intent.pressed);
    if (view.chooser_bank_slot && (intent.step || intent.adjust > 0)) startup.chooser_pending_remove = 0;
    if (!action && startup.chooser_pending_remove) {
        const auto *remove = menu_target(&view, selected, 1u << GAME_MENU_B);
        if (view.chooser_bank_slot) {
            const auto *bank_remove = menu_target(&view, selected, 1u << GAME_MENU_A);
            if (bank_remove && bank_remove->widget == startup.chooser_pending_remove) remove = bank_remove;
        }
        if (!remove || remove->widget != startup.chooser_pending_remove) startup.chooser_pending_remove = 0;
        else if (menu_read_int(cpu, remove->action_argument + CHOOSER_CARD_STATE) == CHOOSER_SLOT_PLANT) action = remove;
    }
    if (action) return menu_run_shortcut(cpu, view, *action, *selection);
    if (view.selection_group == GAME_MENU_LIST_PROFILES && (intent.pressed & (1u << GAME_MENU_A)))
        return menu_select_profile(cpu, view, selected);
    if (view.map == GAME_MENU_MAP_WORLDS) return menu_update_worlds(cpu, &view, intent);
    if (view.map == GAME_MENU_MAP_LEVELS) return menu_update_levels(cpu, &view, intent, pad->time);
    if (view.almanac.tab) return menu_update_almanac(cpu, view, intent);
    if (view.selection_group == GAME_MENU_LIST_STORE) return menu_update_store(cpu, view, intent, selection);
    if (view.selection_group == GAME_MENU_LIST_ARCADE_LEVELS) return menu_update_arcade(cpu, view, intent, selection);
    if (view.selection_group == GAME_MENU_LIST_DANGER_ROOM) {
        selection->selected = game_menu_step(&view, selected, intent.adjust);
        startup.menu_activity = selection->selected != selected;
        return 1;
    }
    if (game_menu_event_track(view.selection_group))
        return menu_update_event_track(cpu, view, intent, selection);
    if (view.selection_group == GAME_MENU_LIST_CHOOSER)
        return menu_update_seed_chooser(cpu, &view, intent, selection);
    const auto &focus = view.focus;
    if (focus.selected) {
        const auto &node = focus.nodes[focus.selected];
        if (node.slider && intent.adjust && !intent.step)
            return menu_adjust_slider(cpu, node.slider, intent.adjust);
        const unsigned next = intent.step < 0 ? node.up : intent.step > 0 ? node.down :
                              intent.adjust < 0 ? node.left : intent.adjust > 0 ? node.right : 0;
        if (next && focus.nodes[next].target.enabled) {
            startup.menu_focus[focus.group] = {view.input_owner, next};
            startup.menu_activity = 1;
            return 1;
        }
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
        if ((view.scroll_with_dpad || startup.input.keyboard_prompts) && !delta) delta = intent.step * 60.0f;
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

static bool menu_tap_point(void *cpu, uint64_t owner, uint64_t widget, unsigned button, bool release, int &x, int &y)
{
    game_menu_view view;
    startup_capture_main_menu(cpu, &view);
    if (view.input_owner != owner) return false;
    if (view.coop_dropout.widget && widget == view.coop_dropout.widget) return false;
    if (button == GAME_MENU_BUTTONS) {
        const auto &events = view.map_events;
        unsigned i = 0;
        while (i < events.count && events.entries[i].widget != widget) ++i;
        if (i == events.count) return false;
        if (release) return x == events.entries[i].hit_x && y == events.entries[i].hit_y;
        x = events.entries[i].hit_x;
        y = events.entries[i].hit_y;
        return true;
    }

    const uint64_t selected = view.map == GAME_MENU_MAP_LEVELS ?
        startup.level_map_selected : view.selection_group == GAME_MENU_LIST_CHOOSER ||
        view.selection_group == GAME_MENU_LIST_ARCADE_LEVELS ?
        view.preferred_row : startup.menu_selections[view.selection_group].selected;
    const unsigned row = game_menu_row_index(&view, selected);
    // The room selects a face-up card on touch down and then exposes its Accept button.
    if (release && button == GAME_MENU_A && view.selection_group == GAME_MENU_LIST_DANGER_ROOM &&
        row < view.row_count && view.rows[row].id == widget)
        return game_menu_hit(view.rows[row].bounds, x, y);
    const game_menu_target *action = menu_target(&view, selected, 1u << button);
    if (!action || action->widget != widget) return false;
    const bool item_action = row < view.row_count && action == &view.rows[row].action;
    const game_menu_rect bounds = item_action && view.selection_group != GAME_MENU_LIST_SETTINGS &&
                                 view.selection_group != GAME_MENU_LIST_CHOOSER ?
        action->bounds : action->hit_bounds;
    if (bounds.w <= 0 || bounds.h <= 0) return false;
    if (!release) {
        x = (int)(bounds.x + bounds.w * 0.5f);
        y = (int)(bounds.y + bounds.h * 0.5f);
        return true;
    }
    if (!game_menu_contains(bounds, {(float)x, (float)y, 1, 1})) return false;
    if (view.selection_group == GAME_MENU_LIST_STORE) {
        if (button == GAME_MENU_LB || button == GAME_MENU_RB) {
            startup.store_tab_owner = view.owner;
            startup.store_tab_requested = widget;
        } else if (button == GAME_MENU_A &&
                   row < view.row_count && menu_has_type(cpu, view.rows[row].widget, STORE_NAVIGATION_TYPE)) {
            startup.store_tab_requested = 0;
        }
    }
    return true;
}

static int startup_drain_menu_tap(void *cpu, unsigned char *buffer, size_t capacity)
{
    if (capacity < 16 + 48) return 0;
    auto &touch = startup.menu_touch;
    unsigned action = GAME_TOUCH_DOWN;
    int x, y;
    if (touch.widget) {
        if (touch.action == GAME_TOUCH_DOWN) return 0;
        action = touch.action;
        x = touch.x;
        y = touch.y;
        if (action == GAME_TOUCH_UP && !menu_tap_point(cpu, touch.owner, touch.widget, touch.button, true, x, y))
            action = GAME_TOUCH_CANCEL;
        touch = {};
    } else {
        const uint64_t widget = startup.menu_tap_widget;
        if (!widget || startup.input.count) return 0;
        startup.menu_tap_widget = 0;
        const uint64_t owner = startup.menu_tap_owner;
        const unsigned button = startup.menu_tap_button;
        if (!menu_tap_point(cpu, owner, widget, button, false, x, y)) return 0;
        // Finish the gesture on a later frame so the native pressed state can be drawn.
        touch = {owner, widget, startup.routed_menu_pad.device, button, GAME_TOUCH_DOWN, x, y,
                 startup.menu_tap_automatic, startup.routed_menu_pad.mouse_mode};
    }
    const uint32_t records = 1;
    memset(buffer, 0, 16);
    memcpy(buffer, &records, sizeof records);
    const int native_x = game_surface_input_x(startup.surface, x);
    const int native_y = game_surface_input_y(startup.surface, y);
    game_input_write_touch(buffer + 16, action, native_x, native_y, native_x, native_y, startup.input.menu_pad.time);
    startup.input.delivered += records;
    return 1;
}

#endif
