/* Compose controller glyphs with the pinned guest's native text layouts. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_INLINE_TEXT_H
#define PVZ2_GUEST_INLINE_TEXT_H

#include <algorithm>
#include <initializer_list>

enum {
    INLINE_WORLD_DETAILS_SVC = 4101, INLINE_NARRATION_SVC = 4102, INLINE_ROCK_SVC = 4103,
    INLINE_ADD_PLAYER_SVC = 4104, INLINE_ADD_PLAYER_RETURN = 0x5f6ae8,
    INLINE_MAP_ALMANAC_SVC = 4105, INLINE_MAP_ALMANAC_WIDTH_SVC = 4106,
    INLINE_TEXT_MEASURE = 0x16b5150, INLINE_LAYOUT_POINT = 0x16b386c,
    INLINE_LAYOUT_LINE = 0x16b3b9c, INLINE_LAYOUT_RECT = 0x16b3f6c,
    INLINE_LAYOUT_DRAW = 0x16b6be0, INLINE_LAYOUT_DESTROY = 0x16b5c2c, INLINE_LAYOUT_FREE = 0x531570,
    INLINE_TEXT_ENSURE_LAYOUT = 0x16511dc, INLINE_TEXT_CACHE = 0xb8,
    INLINE_TEXT_DESCRIPTION = 0xc0, INLINE_TEXT_DESCRIPTION_FONT = 0x8,
    INLINE_TEXT_DRAW = 0x165129c, INLINE_TEXT_RECT_WIDTH = 0x30, INLINE_TEXT_COLOR = 0x40,
    INLINE_HOT_BUTTON_DRAW = 0x8bda60, INLINE_HOT_BUTTON_CHILD = 0x248,
    INLINE_BUTTON_LABEL = 0x248, INLINE_BUTTON_CONTENT = 0x258,
    INLINE_LAYOUT_VERTICES = 0x38, INLINE_LAYOUT_TRIANGLES = 0x44,
    INLINE_VERTEX_STRIDE = 0x20, INLINE_GRAPHICS_TRANSLATION = 0x10, INLINE_GRAPHICS_CLIP = 0x28,
    INLINE_GRAPHICS_RENDER_DEVICE = 0x60, INLINE_ANDROID_RENDER_DEVICE_TYPE = 0x24ea0f8,
    INLINE_FLUSH_UI_BATCH = 0x1760ecc,
    INLINE_PLANT_CARD_SVC = 4111, INLINE_ADVICE_LOOKUP_SVC = 4112,
    INLINE_PLANT_CARD_TEXT_RETURN = 0x90de00,
    INLINE_ART_WIDTH = 139, INLINE_ART_HEIGHT = 147,
};

static uint64_t startup_menu_frame_selection(const game_menu_view &view)
{
    const auto &mouse = startup.input.menu_mouse;
    if (mouse.active && !mouse.native && !view.coop_dropout.widget &&
        !(startup.input.coop.secondary && view.selection_group == GAME_MENU_LIST_CHOOSER)) {
        const unsigned row = game_menu_hover_row(view, mouse.x, mouse.y);
        return row < view.row_count ? view.rows[row].id : 0;
    }
    if (view.map == GAME_MENU_MAP_LEVELS)
        return view.owner == startup.level_map_owner ? startup.level_map_selected : 0;
    if (view.selection_group == GAME_MENU_LIST_CHOOSER || view.selection_group == GAME_MENU_LIST_STORE ||
        view.selection_group == GAME_MENU_LIST_ARCADE_LEVELS || game_menu_event_track(view.selection_group) ||
        view.almanac.tab) return view.preferred_row;
    return startup.menu_selections[view.selection_group].selected;
}

static const game_menu_target *menu_inline_target(const game_menu_view &view, uint64_t selected)
{
    if (view.inline_notice.enabled && view.inline_notice.inline_glyph != GAME_MENU_INLINE_MAP_ALMANAC)
        return &view.inline_notice;
    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &target = view.targets[i];
        if (target.enabled && target.inline_glyph) return &target;
    }
    const unsigned row = game_menu_row_index(&view, selected);
    if (row == view.row_count) return nullptr;
    const auto &action = view.rows[row].action;
    return action.enabled && action.inline_glyph && game_menu_contains(view.viewport, action.bounds) ? &action : nullptr;
}

static bool menu_inline_capture_transform(void *cpu, uint64_t manager)
{
    int32_t source[4], dest[4];
    memcpy(source, startup_host_ptr(cpu, manager + MENU_MANAGER_UI_RECT), sizeof source);
    menu_read_surface_rect(cpu, manager, dest);
    if (source[2] <= 0 || source[3] <= 0 || dest[2] <= 0 || dest[3] <= 0) return false;
    const float sx = (float)dest[2] / source[2], sy = (float)dest[3] / source[3];
    startup.menu_inline_transform = {dest[0] - source[0] * sx, dest[1] - source[1] * sy, sx, sy};
    return true;
}

static void startup_capture_inline_text(void *cpu, const game_menu_view &view, uint64_t selected)
{
    startup.menu_inline_drawn = {};
    memset(startup.menu_inline_extra, 0, sizeof startup.menu_inline_extra);
    startup.menu_inline_target = {};
    startup.menu_inline_button = 0;
    startup.menu_profile_pencil = {};
    startup.menu_profile_pencil_drawn = {};
    startup.map_popup_inline_target = {};
    startup.map_popup_inline_drawn = {};
    const auto &popup = view.inline_notice;
    const bool forced_advice = !startup.input.keyboard_prompts && popup.widget &&
                               popup.widget == startup.gameplay_forced_advice;
    if (!startup.menu_layout_supported || !startup.video || !startup.video->inline_glyphs ||
        startup.keyboard || !view.manager) return;
    const auto *target = menu_inline_target(view, selected);
    const bool show_inline_prompts = forced_advice || game_controller_prompts(startup.input);
    if (!show_inline_prompts &&
        !(target && target->inline_in_mouse_mode && menu_inline_mouse_mode())) return;
    const unsigned row = game_menu_row_index(&view, selected);
    const auto &mouse = startup.input.menu_mouse;
    const auto *profile = show_inline_prompts && view.selection_group == GAME_MENU_LIST_PROFILES && row < view.row_count &&
                          !(mouse.active && !mouse.native) &&
                          (startup.video->inline_glyphs & (1u << GAME_MENU_X))
        ? &view.rows[row] : nullptr;
    const bool map_popup = show_inline_prompts && popup.inline_glyph == GAME_MENU_INLINE_MAP_ALMANAC &&
                           (startup.video->inline_glyphs & (1u << GAME_MENU_A));
    if (!target && !map_popup && !profile) return;
    const uint64_t base = kGuestModules[2].base;
    if (!startup_has_code(base + INLINE_TEXT_MEASURE)) return;
    const bool can_draw_layout = startup_has_code(base + INLINE_LAYOUT_DRAW) &&
        startup_has_code(base + INLINE_LAYOUT_DESTROY) && startup_has_code(base + INLINE_LAYOUT_FREE);

    if (!menu_inline_capture_transform(cpu, view.manager)) return;
    if (profile && profile->action.enabled) {
        startup.menu_profile_pencil = profile->action;
        startup.menu_profile_pencil.hit_bounds = game_menu_clip(view.viewport, profile->bounds);
    }
    if (map_popup && can_draw_layout && startup_has_code(base + INLINE_LAYOUT_RECT)) {
        startup.map_popup_inline_target = popup;
        startup.map_popup_inline_target.bounds = game_menu_clip(view.surface, popup.bounds);
    }
    if (!target || !target->widget) return;
    const bool text_only = target->inline_glyph == GAME_MENU_INLINE_TUTORIAL_ADVICE &&
                           target->button == GAME_MENU_BUTTONS;
    if (!text_only && ((target->button >= GAME_MENU_BUTTONS && target->button != GAME_MENU_RS_TILT) ||
        !(startup.video->inline_glyphs & (1u << target->button)))) return;
    if (target->inline_glyph != GAME_MENU_INLINE_BUTTON && !can_draw_layout) return;
    startup.menu_inline_clip = game_menu_clip(view.surface, target->bounds);
    if (row < view.row_count && target == &view.rows[row].action)
        startup.menu_inline_clip = game_menu_clip(startup.menu_inline_clip, view.viewport);
    else if (target->hit_bounds.w > 0 && target->hit_bounds.h > 0)
        startup.menu_inline_clip = game_menu_clip(startup.menu_inline_clip, target->hit_bounds);
    if (startup.menu_inline_clip.w <= 0 || startup.menu_inline_clip.h <= 0) return;
    startup.menu_inline_target = *target;

    if (target->inline_glyph != GAME_MENU_INLINE_BUTTON) return;
    uint64_t widget = target->widget;
    const uint64_t vtable = menu_read_pointer(cpu, widget);
    if (vtable && menu_read_pointer(cpu, vtable + 0x128) == kGuestModules[2].base + INLINE_HOT_BUTTON_DRAW) {
        widget = menu_read_pointer(cpu, widget + INLINE_HOT_BUTTON_CHILD);
        if (!widget || menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT) != target->widget) return;
    }
    if (menu_has_type(cpu, widget, MENU_BUTTON_TYPE)) startup.menu_inline_button = widget;
}

static void startup_capture_narration_inline_text(void *cpu, uint64_t actor)
{
    if (!actor || startup.menu_inline_drawn.kind ||
        startup_current_thread(cpu) != &startup.main_thread) return;
    const uint64_t app = menu_read_pointer(cpu, menu_read_pointer(cpu, kGuestModules[2].base + MENU_APP_SLOT));
    const uint64_t manager = app ? menu_read_pointer(cpu, app + MAP_APP_MANAGER) : 0;
    if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE)) return;
    const uint64_t npc = menu_find_child(cpu, manager, DIALOG_NPC_TYPE, -1);
    if (!npc) return;
    game_menu_view view = {};
    view.manager = manager;
    int32_t dest[4];
    menu_read_surface_rect(cpu, manager, dest);
    view.surface = game_menu_clip({(float)dest[0], (float)dest[1], (float)dest[2], (float)dest[3]},
                                  {0, 0, (float)startup.surface.width, (float)startup.surface.height});
    view.inline_notice.widget = npc;
    view.inline_notice.button = GAME_MENU_A;
    view.inline_notice.enabled = 1;
    view.inline_notice.inline_glyph = GAME_MENU_INLINE_NARRATION;
    view.inline_notice.inline_widget = actor;
    // The instruction's graphics supplies its current translation and clip;
    // an outgoing bubble may have moved since the menu was captured.
    view.inline_notice.bounds = view.surface;
    startup_capture_inline_text(cpu, view, 0);
}

static void startup_present_inline_text(game_menu_view &view, uint64_t selected, bool pause_visible = false)
{
    if (view.selection_group == GAME_MENU_LIST_PROFILES) {
        const unsigned row = game_menu_row_index(&view, selected);
        const auto &pencil = startup.menu_profile_pencil;
        if (pencil.widget && row < view.row_count && view.rows[row].action.widget == pencil.widget) {
            view.profile_pencil_label = startup.menu_profile_pencil_drawn;
            if (!view.profile_pencil_label.kind) {
                // The native pencil remains clickable when its background cannot be extended.
                const auto &bounds = pencil.bounds;
                const float h = bounds.h * 0.44f, w = h * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
                const game_menu_rect glyph = {bounds.x - w - bounds.h * 0.08f,
                                              bounds.y + (bounds.h - h) * 0.5f, w, h};
                if (game_menu_contains(pencil.hit_bounds, glyph))
                    view.profile_pencil_label = {pencil.widget, GAME_MENU_X, GAME_MENU_INLINE_PROFILE_PENCIL,
                                                 glyph, pencil.hit_bounds};
            }
        }
    }
    const auto &popup = startup.map_popup_inline_drawn;
    if (popup.kind && view.inline_notice.inline_glyph == popup.kind && view.inline_notice.widget == popup.widget)
        view.map_popup_label = popup;
    view.narration_glyphs = startup.narration_glyphs;
    const auto &drawn = startup.menu_inline_drawn;
    if (pause_visible) {
        // Only the scene pass can put glyphs behind the native modal.
        for (auto &glyph : view.narration_glyphs.lines)
            if (!glyph.drawn_in_scene) glyph = {};
        for (unsigned i = 0; i < view.target_count; ++i)
            if (view.targets[i].inline_glyph == GAME_MENU_INLINE_NARRATION) view.targets[i].hide_prompt = 1;
        if (!drawn.drawn_in_scene && (drawn.kind == GAME_MENU_INLINE_NARRATION ||
                                      drawn.kind == GAME_MENU_INLINE_TUTORIAL_ADVICE)) return;
    }
    if (!drawn.kind) return;
    // Native_drawFrame can advance narration or change the bubble's bounds.
    // The draw hook already positioned and clipped this frame's glyph with
    // the text it replaced, even if the next menu snapshot has no prompt.
    if (drawn.kind == GAME_MENU_INLINE_NARRATION) {
        view.inline_label = drawn;
        return;
    }
    const auto *target = menu_inline_target(view, selected);
    if (target && target->widget == drawn.widget && target->button == drawn.button && target->inline_glyph == drawn.kind) {
        view.inline_label = drawn;
        memcpy(view.inline_label_extra, startup.menu_inline_extra, sizeof view.inline_label_extra);
    }
}

static bool menu_inline_matches(void *cpu, unsigned kind, uint64_t widget)
{
    const auto &target = startup.menu_inline_target;
    return widget && target.inline_glyph == kind && !startup.menu_inline_drawn.kind &&
           widget == (target.inline_widget ? target.inline_widget : target.widget) &&
           startup_current_thread(cpu) == &startup.main_thread;
}

static float menu_inline_scalar(const void *cpu, unsigned argument)
{
    float value;
    memcpy(&value, (const char *)cpu + SNX_CPU_V + 16 * argument, sizeof value);
    return value;
}

static bool menu_inline_call(void *cpu, unsigned entry, const unsigned long long *args, unsigned count,
                             unsigned long long *result = nullptr, const float *scalars = nullptr,
                             unsigned scalar_count = 0)
{
    const uint64_t pc = kGuestModules[2].base + entry;
    return startup_has_code(pc) && !startup_guest_callback_args(cpu, pc, args, count, nullptr, 0, result,
                                                               nullptr, scalars, scalar_count);
}

struct menu_inline_layout {
    uint64_t address;
    unsigned count;
    char *vertices;
    game_menu_rect ink;
};

static menu_inline_layout menu_inline_measure_layout(void *cpu, uint64_t layout)
{
    if (!layout) return {};
    const unsigned count = (unsigned)menu_read_int(cpu, layout + INLINE_LAYOUT_TRIANGLES);
    const uint64_t data = menu_read_pointer(cpu, layout + INLINE_LAYOUT_VERTICES);
    if (!data || !count || count > 2048) return {};
    auto *vertices = (char *)startup_host_ptr(cpu, data);
    float left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
    for (unsigned i = 0; i < count * 3; ++i) {
        float point[2];
        memcpy(point, vertices + i * INLINE_VERTEX_STRIDE, sizeof point);
        if (!isfinite(point[0]) || !isfinite(point[1])) return {};
        left = fminf(left, point[0]);
        right = fmaxf(right, point[0]);
        top = fminf(top, point[1]);
        bottom = fmaxf(bottom, point[1]);
    }
    return right > left && bottom > top ? menu_inline_layout{layout, count, vertices,
        {left, top, right - left, bottom - top}} : menu_inline_layout{};
}

static float menu_inline_space(void *cpu, uint64_t font)
{
    if (!font) return 0;
    const auto measure = [&](const uint32_t (&utf32)[6]) {
        const unsigned long long args[] = {font, startup_guest_ptr(cpu, utf32)};
        unsigned long long result = 0;
        return menu_inline_call(cpu, INLINE_TEXT_MEASURE, args, 2, &result) ? (int32_t)result : 0;
    };
    // Guest libc++ short UTF-32 strings begin with two times their length.
    const uint32_t alone[6] = {2, U' ', 0, 0, 0, 0};
    int space = measure(alone);
    if (!space) { // Some fonts' measurement trims trailing whitespace.
        const uint32_t with_space[6] = {6, U'M', U' ', U'M', 0, 0};
        const uint32_t letter[6] = {2, U'M', 0, 0, 0, 0};
        space = measure(with_space) - 2 * measure(letter);
    }
    return space > 0 && space <= 256 ? (float)space : 0.0f;
}

static int menu_inline_button_width(float text_width, float text_height, float space,
                                     int width, int height, const int32_t *content, float available_width)
{
    if (!(text_width > 0 && text_height > 0 && space > 0) || width <= 0 || height <= 0) return width;
    // Keep a visible rim around the entire glyph + space + label, even when the
    // native content rectangle covers the full button (as on plant unlocks).
    const float inset = content[2] > 0 && content[3] > 0 ?
        fmaxf((float)content[0], width - content[0] - (float)content[2]) : 0;
    const float padding = fmaxf(height * 0.16f, inset);
    const float needed = ceilf(text_width + text_height * INLINE_ART_WIDTH / INLINE_ART_HEIGHT + space + 2 * padding);
    return needed > width && needed <= available_width ? (int)needed : width;
}

static void menu_fit_inline_button(void *cpu, uint64_t button, float available_width,
                                   unsigned glyph, bool keep_right)
{
    if (!startup.menu_layout_supported || !startup.video ||
        !(startup.video->inline_glyphs & (1u << glyph)) ||
        startup.keyboard ||
        !startup_has_code(kGuestModules[2].base + MENU_WIDGET_RESIZE)) return;
    uint64_t face = button;
    if (menu_has_type(cpu, button, MENU_HOT_BUTTON_TYPE)) {
        face = menu_read_pointer(cpu, button + INLINE_HOT_BUTTON_CHILD);
        if (!face || menu_read_pointer(cpu, face + MENU_WIDGET_PARENT) != button) return;
    }
    if (!menu_has_type(cpu, face, MENU_BUTTON_TYPE)) return;
    const uint64_t label = menu_read_pointer(cpu, face + INLINE_BUTTON_LABEL);
    if (!label) return;
    const unsigned long long args[] = {label};
    if (!menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) return;
    const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
    const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
    if (!layout.address || !description) return;
    const float space = menu_inline_space(cpu, menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT));
    int32_t bounds[4], content[4];
    memcpy(bounds, startup_host_ptr(cpu, face + MENU_WIDGET_BOUNDS), sizeof bounds);
    memcpy(content, startup_host_ptr(cpu, face + INLINE_BUTTON_CONTENT), sizeof content);
    const int width = menu_inline_button_width(layout.ink.w, layout.ink.h, space,
                                               bounds[2], bounds[3], content, available_width);
    const int extra = width - bounds[2];
    if (extra <= 0) return;
    const auto resize = [&](uint64_t widget, int shift, int target_width) {
        int32_t rect[4];
        memcpy(rect, startup_host_ptr(cpu, widget + MENU_WIDGET_BOUNDS), sizeof rect);
        const unsigned long long resize_args[] = {widget, (unsigned)(rect[0] - shift),
            (unsigned)rect[1], (unsigned)target_width, (unsigned)rect[3]};
        return menu_inline_call(cpu, MENU_WIDGET_RESIZE, resize_args, 5);
    };
    // Resize through the guest so its artwork, dirty region and hit bounds agree.
    // HotUIButton owns a separate ButtonWidget face; only the outer control moves.
    const int outer_width = menu_read_int(cpu, button + MENU_WIDGET_BOUNDS + 8) + extra;
    if (!resize(button, keep_right ? extra : extra / 2, outer_width) ||
        (face != button && !resize(face, 0, width))) return;
    if (content[2] > 0 && content[3] > 0) {
        content[2] += extra;
        memcpy(startup_host_ptr(cpu, face + INLINE_BUTTON_CONTENT), content, sizeof content);
    }
}

static void menu_fit_dialog_button(void *cpu, uint64_t button, float available_width)
{
    if (game_controller_prompts(startup.input))
        menu_fit_inline_button(cpu, button, available_width, GAME_MENU_A, false);
}

static game_menu_rect menu_inline_to_surface(game_menu_rect rect)
{
    const auto &transform = startup.menu_inline_transform;
    return {transform.x + rect.x * transform.w, transform.y + rect.y * transform.h,
            rect.w * transform.w, rect.h * transform.h};
}

static game_menu_inline_glyph menu_inline_art(void *cpu, uint64_t graphics, game_menu_rect rect)
{
    rect.x += menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION);
    rect.y += menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION + 4);
    const auto placed = menu_inline_to_surface(rect);
    game_menu_rect clip = startup.menu_inline_clip;
    int32_t native_clip[4];
    memcpy(native_clip, startup_host_ptr(cpu, graphics + INLINE_GRAPHICS_CLIP), sizeof native_clip);
    if (native_clip[2] > 0 && native_clip[3] > 0)
        clip = game_menu_clip(clip, menu_inline_to_surface({(float)native_clip[0], (float)native_clip[1],
                                                         (float)native_clip[2], (float)native_clip[3]}));
    if (!game_menu_contains(clip, placed)) return {};
    const auto &target = startup.menu_inline_target;
    return {target.widget, target.button, target.inline_glyph, placed, clip};
}

static game_menu_inline_glyph menu_inline_prefix(void *cpu, uint64_t graphics, const menu_inline_layout &label,
                                                uint64_t font, float center, float &shift)
{
    const auto &ink = label.ink;
    const float space = menu_inline_space(cpu, font);
    if (space <= 0 || ink.h <= 0) return {};
    const float glyph_width = ink.h * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
    const float width = glyph_width + space + ink.w;
    const float x = center - width * 0.5f;
    const auto art = menu_inline_art(cpu, graphics, {x, ink.y, glyph_width, ink.h});
    const auto group = menu_inline_to_surface({x + menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION),
        ink.y + menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION + 4), width, ink.h});
    if (!art.kind || !game_menu_contains(art.clip, group)) return {};
    shift = x + glyph_width + space - ink.x;
    return art;
}

static game_menu_inline_glyph menu_inline_button_label(void *cpu, uint64_t button, uint64_t label,
                                                       uint64_t graphics, float &shift)
{
    if (!button || !menu_inline_matches(cpu, GAME_MENU_INLINE_BUTTON, startup.menu_inline_target.widget)) return {};
    const unsigned long long args[] = {label};
    if (!menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) return {};
    const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
    if (!layout.address) return {};
    // The text description owns the font. The cached layout has an allocator at +0x8.
    const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
    if (!description) return {};
    const uint64_t font = menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT);
    int32_t content[4];
    memcpy(content, startup_host_ptr(cpu, button + INLINE_BUTTON_CONTENT), sizeof content);
    const float center = content[2] > 0 && content[3] > 0 ? content[0] + content[2] * 0.5f :
                         menu_read_int(cpu, button + MENU_WIDGET_BOUNDS + 8) * 0.5f;
    return menu_inline_prefix(cpu, graphics, layout, font, center, shift);
}

static void menu_inline_move_layout(const menu_inline_layout &layout, float scale, float x, float baseline,
                                    float shift_y = 0)
{
    for (unsigned i = 0; i < layout.count * 3; ++i) {
        auto *vertex = layout.vertices + i * INLINE_VERTEX_STRIDE;
        float point[2];
        memcpy(point, vertex, sizeof point);
        point[0] = point[0] * scale + x;
        point[1] = baseline + (point[1] - baseline) * scale + shift_y;
        memcpy(vertex, point, sizeof point);
    }
}

static bool menu_inline_draw_layout(void *cpu, uint64_t layout, uint64_t graphics)
{
    const unsigned long long args[] = {layout, graphics, 0, UINT32_MAX};
    return menu_inline_call(cpu, INLINE_LAYOUT_DRAW, args, 4);
}

static void menu_inline_free_layout(void *cpu, uint64_t layout)
{
    if (!layout) return;
    const unsigned long long args[] = {layout};
    menu_inline_call(cpu, INLINE_LAYOUT_DESTROY, args, 1);
    menu_inline_call(cpu, INLINE_LAYOUT_FREE, args, 1);
}

static bool menu_inline_draw_prefix(void *cpu, uint64_t layout, uint64_t graphics, uint64_t font, float center)
{
    const auto measured = menu_inline_measure_layout(cpu, layout);
    float shift = 0;
    const auto art = measured.address ? menu_inline_prefix(cpu, graphics, measured, font, center, shift) :
                                       game_menu_inline_glyph{};
    bool drawn = false;
    if (art.kind) {
        menu_inline_move_layout(measured, 1, shift, 0);
        drawn = menu_inline_draw_layout(cpu, layout, graphics);
        if (drawn) startup.menu_inline_drawn = art;
    }
    menu_inline_free_layout(cpu, layout);
    return drawn;
}

static bool menu_inline_font_rect(void *cpu, uint64_t label)
{
    const auto *x = cpu_x(cpu);
    if (x[6]) return false;
    const float rect[] = {menu_inline_scalar(cpu, 0), menu_inline_scalar(cpu, 1),
                          menu_inline_scalar(cpu, 2), menu_inline_scalar(cpu, 3)};
    const unsigned long long args[] = {x[0], label, x[3], x[4], x[5]};
    unsigned long long layout = 0;
    return menu_inline_call(cpu, INLINE_LAYOUT_RECT, args, 5, &layout, rect, 4) &&
           menu_inline_draw_prefix(cpu, layout, x[1], x[0], rect[0] + rect[2] * 0.5f);
}

static bool menu_inline_rock(void *cpu)
{
    const auto *x = cpu_x(cpu);
    const uint64_t caller = x[30] - kGuestModules[2].base;
    if ((caller != 0x7ee338 && caller != 0x7ee3b0) || x[4] ||
        !menu_inline_matches(cpu, GAME_MENU_INLINE_ROCK, x[20])) return false;
    const float origin[] = {menu_inline_scalar(cpu, 0), menu_inline_scalar(cpu, 1)};
    const unsigned long long args[] = {x[0], x[2], x[3]};
    unsigned long long layout = 0;
    if (!menu_inline_call(cpu, INLINE_LAYOUT_POINT, args, 3, &layout, origin, 2)) return false;
    constexpr unsigned rock_origin_x = 0x188, rock_label_inset_x = 0x190, rock_pressed_x = 0x1a0;
    const uint64_t widget = x[20];
    const int pressed = caller == 0x7ee338 ? menu_read_int(cpu, widget + rock_pressed_x) : 0;
    const float center = (float)(menu_read_int(cpu, widget + rock_origin_x) +
                                 menu_read_int(cpu, widget + rock_label_inset_x) + pressed) +
                         menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 8) * 0.5f;
    return menu_inline_draw_prefix(cpu, layout, x[1], x[0], center);
}

static uint64_t menu_inline_make_run(void *cpu, uint64_t font, uint64_t color, std::u32string_view run,
                                     float baseline, const game_menu_rect *centered_rect)
{
    char32_t text[128] = {};
    if (run.empty() || run.size() >= _countof(text)) return 0;
    memcpy(text, run.data(), run.size() * sizeof text[0]);
    const uint64_t guest_string[] = {(_countof(text) | 1u), run.size(), startup_guest_ptr(cpu, text)};
    const uint64_t string = startup_guest_ptr(cpu, guest_string);
    unsigned long long layout = 0;
    if (centered_rect) {
        // Use the same horizontal and vertical alignment as the native profile label.
        const unsigned long long args[] = {font, string, 1, 1, color};
        const auto &rect = *centered_rect;
        const float positions[] = {rect.x, rect.y, rect.w, rect.h};
        return menu_inline_call(cpu, INLINE_LAYOUT_RECT, args, 5, &layout, positions, 4) ? layout : 0;
    }
    const unsigned long long args[] = {font, string, 0, color};
    const float positions[] = {0, baseline, 2048}; // shape the run before fitting the combined line
    return menu_inline_call(cpu, INLINE_LAYOUT_LINE, args, 4, &layout, positions, 3) ? layout : 0;
}

struct menu_inline_line {
    uint64_t runs[GAME_MENU_INLINE_GLYPHS + 1];
    game_menu_inline_glyph art[GAME_MENU_INLINE_GLYPHS];

    bool draw(void *cpu, uint64_t graphics) const
    {
        if (!art[0].kind) return false;
        for (const auto run : runs)
            if (run && !menu_inline_draw_layout(cpu, run, graphics)) return false;
        return true;
    }

    void release(void *cpu) const
    {
        for (const auto run : runs) menu_inline_free_layout(cpu, run);
    }
};

static float menu_inline_glyph_width(unsigned button, float height)
{
    if (button == GAME_MENU_RS || button == GAME_MENU_LS) return height * 145 / 157;
    if (button == GAME_MENU_RS_TILT) return height * 159 / 167;
    if (button == GAME_MENU_DPAD_LEFT_GLYPH || button == GAME_MENU_DPAD_RIGHT_GLYPH)
        return height * 165 / 170;
    if (button == GAME_MENU_LB || button == GAME_MENU_RB) return height * 146 / 98;
    if (button == GAME_MENU_VIEW || button == GAME_MENU_MENU) return height * 101 / 108;
    if (button == GAME_MENU_LT) return height * 147 / 156;
    if (button == GAME_MENU_RT) return height * 148 / 156;
    return height * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
}

enum class menu_inline_line_alignment { baseline, native_rect, fitted_row, native_ink };

static menu_inline_line menu_inline_prepare_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                                 game_menu_rect line, float baseline, std::u32string_view text,
                                                 menu_inline_line_alignment alignment,
                                                 const unsigned *buttons, size_t count)
{
    if (!(line.w > 0) || !count || count > GAME_MENU_INLINE_GLYPHS) return {};

    constexpr std::u32string_view token = U"{button}";
    std::u32string_view spans[GAME_MENU_INLINE_GLYPHS + 1];
    for (size_t i = 0; i < count; ++i) {
        const auto at = text.find(token);
        if (at == std::u32string_view::npos) return {};
        spans[i] = text.substr(0, at);
        text.remove_prefix(at + token.size());
    }
    if (text.find(token) != std::u32string_view::npos) return {};
    spans[count] = text;

    menu_inline_line prepared{};
    menu_inline_layout runs[GAME_MENU_INLINE_GLYPHS + 1] = {};
    float upper = INFINITY, lower = -INFINITY, width = 0;
    unsigned elements = (unsigned)count;
    const auto *rect = alignment == menu_inline_line_alignment::native_rect ? &line : nullptr;
    for (size_t i = 0; i <= count; ++i) {
        auto span = spans[i];
        if (i) while (!span.empty() && span.front() == U' ') span.remove_prefix(1);
        if (i < count) while (!span.empty() && span.back() == U' ') span.remove_suffix(1);
        if (span.empty()) continue;
        prepared.runs[i] = menu_inline_make_run(cpu, font, color, span, baseline, rect);
        runs[i] = menu_inline_measure_layout(cpu, prepared.runs[i]);
        const auto &run = runs[i];
        if (!run.address) return prepared;
        upper = fminf(upper, run.ink.y);
        lower = fmaxf(lower, run.ink.y + run.ink.h);
        width += run.ink.w;
        ++elements;
    }
    const float glyph_h = lower - upper;
    if (!(glyph_h > 0)) return prepared;
    const float measured_space = menu_inline_space(cpu, font);
    const float space = measured_space > 0 ? measured_space : glyph_h * 0.25f;
    width += space * (elements - 1);
    for (size_t i = 0; i < count; ++i) width += menu_inline_glyph_width(buttons[i], glyph_h);

    float scale = fminf(1, line.w / width);
    float shift_y = 0;
    if (alignment == menu_inline_line_alignment::fitted_row) {
        // Leave room above and below the visible ink, including the glyph artwork.
        scale = fminf(scale, line.h * 0.85f / glyph_h);
        shift_y = (baseline - (upper + lower) * 0.5f) * scale;
    } else if (alignment == menu_inline_line_alignment::native_ink) {
        // PrimeTextWidget may scale the native layout beyond the font's base size.
        scale = line.h / glyph_h;
        if (width * scale > line.w) return prepared;
        shift_y = (baseline - (upper + lower) * 0.5f) * scale;
    }
    if (alignment != menu_inline_line_alignment::native_ink && scale < 0.75f) return prepared;
    float x = line.x + (line.w - width * scale) * 0.5f;
    game_menu_inline_glyph art[GAME_MENU_INLINE_GLYPHS] = {};
    for (size_t i = 0; i <= count; ++i) {
        const auto &run = runs[i];
        if (run.address) {
            menu_inline_move_layout(run, scale, x - run.ink.x * scale, baseline, shift_y);
            x += (run.ink.w + space) * scale;
        }
        if (i == count) break;
        const unsigned button = buttons[i];
        const float glyph_w = menu_inline_glyph_width(button, glyph_h);
        art[i] = menu_inline_art(cpu, graphics,
            {x, baseline + (upper - baseline) * scale + shift_y, glyph_w * scale, glyph_h * scale});
        if (!art[i].kind) return prepared;
        art[i].button = button;
        x += (glyph_w + space) * scale;
    }
    memcpy(prepared.art, art, sizeof art);
    return prepared;
}

static void menu_inline_draw_in_scene(void *cpu, uint64_t graphics, game_menu_inline_glyph *art, unsigned count)
{
    if (!count || !startup.video || !startup.video->draw_inline) return;
    const uint64_t device = menu_read_pointer(cpu, graphics + INLINE_GRAPHICS_RENDER_DEVICE);
    if (!menu_has_type(cpu, device, INLINE_ANDROID_RENDER_DEVICE_TYPE)) return;
    // Submit the game's queued text and backdrop before drawing their glyphs. Subsequent
    // native widgets can then cover and dim them just as they do the surrounding text.
    const unsigned long long args[] = {device};
    if (!menu_inline_call(cpu, INLINE_FLUSH_UI_BATCH, args, 1) ||
        !startup.video->draw_inline(startup.video->context, art, count)) return;
    for (unsigned i = 0; i < count; ++i) art[i].drawn_in_scene = true;
}

static bool menu_inline_publish_lines(void *cpu, uint64_t graphics, const menu_inline_line *lines,
                                      unsigned count, bool scene_only = false)
{
    game_menu_inline_glyph art[GAME_MENU_INLINE_GLYPHS] = {};
    unsigned glyphs = 0;
    bool drawn = true;
    for (unsigned i = 0; i < count; ++i) {
        drawn = drawn && lines[i].art[0].kind;
        for (const auto &glyph : lines[i].art) {
            if (!glyph.kind) break;
            if (glyphs == _countof(art)) {
                drawn = false;
                break;
            }
            art[glyphs++] = glyph;
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        drawn = drawn && lines[i].draw(cpu, graphics);
        lines[i].release(cpu);
    }
    if (drawn) {
        if (art[0].kind == GAME_MENU_INLINE_NARRATION || art[0].kind == GAME_MENU_INLINE_TUTORIAL_ADVICE)
            menu_inline_draw_in_scene(cpu, graphics, art, glyphs);
        if (!scene_only) {
            startup.menu_inline_drawn = art[0];
            memcpy(startup.menu_inline_extra, art + 1, sizeof startup.menu_inline_extra);
        }
    }
    return drawn;
}

static bool menu_inline_draw_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                  game_menu_rect line, float baseline, const char32_t *text,
                                  bool center_in_rect, std::initializer_list<unsigned> buttons)
{
    const auto alignment = center_in_rect ? menu_inline_line_alignment::native_rect :
                                            menu_inline_line_alignment::baseline;
    const auto prepared = menu_inline_prepare_line(cpu, font, graphics, color, line, baseline, text,
                                                   alignment, buttons.begin(), buttons.size());
    return menu_inline_publish_lines(cpu, graphics, &prepared, 1);
}

static bool menu_inline_instruction_buttons(const gameplay_advice_instruction &instruction,
                                            unsigned (&buttons)[GAME_MENU_INLINE_GLYPHS], size_t count)
{
    if (!startup.video || !count || count > _countof(buttons)) return false;
    for (size_t i = 0; i < count; ++i) {
        buttons[i] = controller_tutorial_button(instruction, i);
        if (!(startup.video->inline_glyphs & (1u << buttons[i]))) return false;
    }
    return true;
}

static const gameplay_advice_instruction *menu_narration_body_instruction(std::u32string_view message)
{
    static constexpr gameplay_advice_instruction escape_root = {
        {}, U"Press {button} on Escape Root.\nPress {button} on another plant to swap.\nPress {button} to cancel.",
        GAME_MENU_A, {}, true, {GAME_MENU_A, GAME_MENU_B},
    };
    if (message == escape_root_lesson) return &escape_root;
    for (const auto &instruction : controller_tutorial_instructions) {
        if (instruction.key.substr(0, 11) != U"[NARRATIVE_" || instruction.button == GAME_MENU_BUTTONS) continue;
        if (!instruction.native_text.empty() &&
            message == controller_tutorial_narration_body(instruction.native_text)) return &instruction;
        auto plain = controller_tutorial_plain_text(instruction);
        if (message == controller_tutorial_narration_body(plain)) return &instruction;
        for (auto &character : plain)
            if (character == U'\n') character = U' ';
        if (message == controller_tutorial_narration_body(plain)) return &instruction;
    }
    return nullptr;
}

static bool menu_inline_narration_body(void *cpu)
{
    if (!game_controller_prompts(startup.input) || startup.keyboard) return false;
    const auto *x = cpu_x(cpu);
    const uint64_t actor = x[20];
    if (!actor || x[3] != actor + DIALOG_ACTOR_TEXT) return false;
    const auto *instruction = menu_narration_body_instruction(menu_narration_guest_text(cpu, x[3]));
    if (!instruction) return false;
    unsigned buttons[GAME_MENU_INLINE_GLYPHS];
    const size_t count = controller_tutorial_button_count(*instruction);
    if (!menu_inline_instruction_buttons(*instruction, buttons, count)) return false;
    startup_capture_narration_inline_text(cpu, actor);
    if (!menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, actor)) return false;

    // Compose inside the same rectangle as the native speech, apart from its advance prompt.
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, x[2]), sizeof rect);
    if (rect[2] <= 0 || rect[3] <= 0) return false;
    constexpr std::u32string_view token = U"{button}";
    auto text = controller_tutorial_narration_body(instruction->text);
    const size_t lines = 1 + std::count(text.begin(), text.end(), U'\n');
    menu_inline_line prepared[GAME_MENU_INLINE_GLYPHS] = {};
    if (lines > _countof(prepared)) return false;
    const float height = rect[3] / (float)lines;
    size_t first = 0;
    bool ready = true;
    for (size_t i = 0; i < lines && ready; ++i) {
        const auto end = text.find(U'\n');
        const auto line = text.substr(0, end);
        size_t line_buttons = 0;
        for (size_t pos = line.find(token); pos != line.npos; pos = line.find(token, pos + token.size()))
            ++line_buttons;
        if (!line_buttons || first + line_buttons > count) {
            ready = false;
            break;
        }
        const game_menu_rect row = {(float)rect[0], rect[1] + (float)i * height, (float)rect[2], height};
        prepared[i] = menu_inline_prepare_line(cpu, x[0], x[1], x[6], row, row.y + height * 0.5f,
                                               line, menu_inline_line_alignment::native_rect,
                                               buttons + first, line_buttons);
        ready = prepared[i].art[0].kind != 0;
        first += line_buttons;
        if (end != text.npos) text.remove_prefix(end + 1);
    }
    ready = ready && first == count;
    if (ready) {
        startup.narration_glyphs = {};
        startup.narration_glyphs.actor = actor;
        size_t glyph_index = 0;
        for (size_t i = 0; i < lines; ++i) {
            if (!prepared[i].draw(cpu, x[1])) continue;
            for (const auto &glyph : prepared[i].art)
                if (glyph.kind) startup.narration_glyphs.lines[glyph_index++] = glyph;
        }
        menu_inline_draw_in_scene(cpu, x[1], startup.narration_glyphs.lines, (unsigned)glyph_index);
    }
    for (const auto &row : prepared) row.release(cpu);
    return ready;
}

static void menu_draw_narration_body(void *cpu, unsigned long long pc)
{
    const uint64_t continuation = kGuestModules[3].base + DIALOG_RFL_NARRATION_BODY_RETURN;
    if (cpu_x(cpu)[30] == continuation && menu_inline_narration_body(cpu)) {
        cpu_u64(cpu, SNX_CPU_PC, continuation);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_narration_body)(cpu, pc);
}

static bool menu_inline_font_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                  uint64_t style, game_menu_rect line, float baseline, const char32_t *text)
{
    return !style && menu_inline_draw_line(cpu, font, graphics, color, line, baseline, text, false,
                                            {startup.menu_inline_target.button});
}

static bool menu_inline_advice_text(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                    game_menu_rect line, const gameplay_advice_instruction &instruction,
                                    bool scene_only = false,
                                    menu_inline_line_alignment alignment = menu_inline_line_alignment::native_rect)
{
    const float baseline = line.y + line.h * 0.5f;
    const size_t count = controller_tutorial_button_count(instruction);
    if (count) {
        unsigned buttons[GAME_MENU_INLINE_GLYPHS];
        if (!menu_inline_instruction_buttons(instruction, buttons, count)) return false;
        const std::u32string_view text = instruction.text;
        const auto line_break = text.find(U'\n');
        if (line_break == text.npos) {
            const auto prepared = menu_inline_prepare_line(cpu, font, graphics, color, line, baseline,
                                                           text, alignment, buttons, count);
            return menu_inline_publish_lines(cpu, graphics, &prepared, 1, scene_only);
        }

        const auto first = text.substr(0, line_break);
        constexpr std::u32string_view token = U"{button}";
        size_t first_count = 0;
        for (auto at = first.find(token); at != first.npos; at = first.find(token, at + token.size()))
            ++first_count;
        if (!first_count || first_count >= count) return false;
        const float row_height = line.h * 0.5f;
        const game_menu_rect upper = {line.x, line.y, line.w, row_height};
        const game_menu_rect lower = {line.x, line.y + row_height, line.w, row_height};
        const menu_inline_line prepared[] = {
            menu_inline_prepare_line(cpu, font, graphics, color, upper, upper.y + row_height * 0.5f,
                                     first, menu_inline_line_alignment::fitted_row, buttons, first_count),
            menu_inline_prepare_line(cpu, font, graphics, color, lower, lower.y + row_height * 0.5f,
                                     text.substr(line_break + 1), menu_inline_line_alignment::fitted_row,
                                     buttons + first_count, count - first_count),
        };
        return menu_inline_publish_lines(cpu, graphics, prepared, _countof(prepared), scene_only);
    }

    const uint64_t layout = menu_inline_make_run(cpu, font, color, instruction.text, baseline, &line);
    const auto run = menu_inline_measure_layout(cpu, layout);
    bool drawn = false;
    if (run.address && run.ink.w > 0) {
        const float scale = fminf(1, line.w / run.ink.w);
        if (scale >= 0.75f) {
            const float left = line.x + (line.w - run.ink.w * scale) * 0.5f;
            menu_inline_move_layout(run, scale, left - run.ink.x * scale, baseline);
            drawn = menu_inline_draw_layout(cpu, layout, graphics);
        }
    }
    menu_inline_free_layout(cpu, layout);
    return drawn;
}

static bool menu_inline_scene_advice(void *cpu, uint64_t widget, uint64_t font, uint64_t graphics, uint64_t color,
                                     game_menu_rect line, const gameplay_advice_instruction &instruction,
                                     menu_inline_line_alignment alignment)
{
    if (!font || !game_controller_prompts(startup.input) || startup.keyboard ||
        startup_current_thread(cpu) != &startup.main_thread ||
        !startup.video || !startup.video->draw_inline ||
        !menu_has_type(cpu, menu_read_pointer(cpu, graphics + INLINE_GRAPHICS_RENDER_DEVICE),
                       INLINE_ANDROID_RENDER_DEVICE_TYPE)) return false;
    const auto app = gameplay_lawn_app(cpu);
    const auto manager = app ? menu_read_pointer(cpu, app + MAP_APP_MANAGER) : 0;
    if (!menu_has_type(cpu, manager, MENU_MANAGER_TYPE)) return false;
    const auto saved_transform = startup.menu_inline_transform;
    if (!menu_inline_capture_transform(cpu, manager)) return false;
    const auto saved_target = startup.menu_inline_target;
    const auto saved_clip = startup.menu_inline_clip;
    startup.menu_inline_target = {};
    startup.menu_inline_target.widget = widget;
    startup.menu_inline_target.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
    startup.menu_inline_clip = {0, 0, (float)startup.surface.width, (float)startup.surface.height};
    const bool drawn = menu_inline_advice_text(cpu, font, graphics, color, line, instruction, true, alignment);
    startup.menu_inline_transform = saved_transform;
    startup.menu_inline_target = saved_target;
    startup.menu_inline_clip = saved_clip;
    return drawn;
}

static bool menu_inline_cannon_advice(void *cpu, uint64_t advice, uint64_t label, uint64_t graphics,
                                      const gameplay_advice_instruction &instruction)
{
    const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
    const unsigned long long args[] = {label};
    if (!description || !menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) return false;
    const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
    if (!layout.address || layout.ink.h <= 0) return false;
    const auto &ink = layout.ink;
    // The cannon banner spans the lawn. Leave room for artwork wider than the native letter A.
    const float width = fmaxf(ink.w + 2 * ink.h, (float)menu_read_int(cpu, description + INLINE_TEXT_RECT_WIDTH));
    const game_menu_rect line{ink.x + (ink.w - width) * 0.5f, ink.y, width, ink.h};
    const uint64_t font = menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT);
    return menu_inline_scene_advice(cpu, advice, font, graphics, description + INLINE_TEXT_COLOR, line, instruction,
                                     menu_inline_line_alignment::native_ink);
}

static void menu_draw_tutorial_advice(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    const uint64_t label = x[0];
    if (x[30] == kGuestModules[2].base + PLAY_ADVICE_LABEL_RETURN &&
        game_controller_prompts(startup.input) && startup_current_thread(cpu) == &startup.main_thread) {
        // Advice::Draw already has the correct live label while the intro is closing or Pause is opening.
        const uint64_t advice = x[20];
        if (advice && label == menu_read_pointer(cpu, advice + PLAY_ADVICE_LABEL)) {
            const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
            if (gameplay_cannon_fire_advice(instruction) &&
                menu_inline_cannon_advice(cpu, advice, label, x[1], *instruction)) {
                cpu_u64(cpu, SNX_CPU_PC, x[30]);
                return;
            }
        }
    }
    const uint64_t advice = startup.menu_inline_target.widget;
    if (x[30] == kGuestModules[2].base + PLAY_ADVICE_LABEL_RETURN &&
        menu_inline_matches(cpu, GAME_MENU_INLINE_TUTORIAL_ADVICE, advice) &&
        label == menu_read_pointer(cpu, advice + PLAY_ADVICE_LABEL)) {
        const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
        const unsigned long long args[] = {label};
        const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
        if (instruction && description) {
            game_menu_rect line = {};
            if (std::u32string_view(instruction->text).find(U'\n') != std::u32string_view::npos) {
                // At the label call, Advice::Draw retains the backdrop's y/height in w23/w27
                // and the label's inset x/width in w25/w21.
                line = {(float)(int32_t)x[25], (float)(int32_t)x[23], (float)(int32_t)x[21], (float)(int32_t)x[27]};
            } else if (menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) {
                const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
                if (layout.address) {
                    const auto &ink = layout.ink;
                    const float width = fmaxf(ink.w, (float)menu_read_int(cpu, description + INLINE_TEXT_RECT_WIDTH));
                    line = {ink.x + (ink.w - width) * 0.5f, ink.y, width, ink.h};
                }
            }
            const uint64_t font = menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT);
            if (line.w > 0 && line.h > 0 && font &&
                menu_inline_advice_text(cpu, font, x[1], description + INLINE_TEXT_COLOR, line, *instruction)) {
                cpu_u64(cpu, SNX_CPU_PC, x[30]);
                return;
            }
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_text_draw)(cpu, pc);
}

static void menu_draw_board_advice(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    if (startup.gameplay_forced_advice_source && x[0] == startup.gameplay_forced_advice_source &&
        x[30] == kGuestModules[2].base + PLAY_BOARD_ADVICE_DRAW_RETURN &&
        startup_current_thread(cpu) == &startup.main_thread) {
        const unsigned long long args[] = {startup.gameplay_forced_advice, x[1]};
        // The board retains its lesson while the hint temporarily owns the bottom banner.
        if (!gameplay_advice_countdown_visible(cpu, x[0]) &&
            gameplay_call_advice(cpu, PLAY_ADVICE_DRAW, args, 2)) {
            cpu_u64(cpu, SNX_CPU_PC, x[30]);
            return;
        }
    }
    ((void (*)(void *, unsigned long long))startup.gameplay_native_advice_draw)(cpu, pc);
}

static bool menu_inline_plant_card_text(void *cpu)
{
    const auto *x = cpu_x(cpu);
    const auto base = kGuestModules[2].base;
    if (x[30] != base + INLINE_PLANT_CARD_TEXT_RETURN) return false;

    const auto *hint = controller_plant_card_hint(menu_narration_guest_text(cpu, x[1]));
    if (!hint) return false;
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, x[2]), sizeof rect);
    const game_menu_rect line{(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3]};
    return menu_inline_scene_advice(cpu, x[20], x[3], x[0], x[4], line, *hint,
                                     menu_inline_line_alignment::fitted_row);
}

static void startup_set_tutorial_advice_drawing(void *cpu, bool install)
{
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + INLINE_TEXT_DRAW, (void *)menu_draw_tutorial_advice,
                        &startup.menu_native_text_draw, install);
    menu_set_guest_hook(kGuestModules[2].base + PLAY_ADVICE_DRAW, (void *)menu_draw_board_advice,
                        &startup.gameplay_native_advice_draw, install);
    if (!install && startup.gameplay_forced_advice) {
        const unsigned long long args[] = {startup.gameplay_forced_advice};
        if (gameplay_call_advice(cpu, PLAY_ADVICE_DESTROY, args, 1))
            HeapFree(startup.heap, 0, startup_host_ptr(cpu, args[0]));
        startup.gameplay_forced_advice = startup.gameplay_forced_advice_source = 0;
    }
}

// Replace at localization time as well as drawing time. Native banners, dialogue,
// help popups and the no-glyph fallback then all receive controller instructions.
// Keep the original resource key and narrative control tags intact.
static bool menu_return_tutorial_translation(void *cpu, std::u32string_view key)
{
    const auto *x = cpu_x(cpu);
    const auto *instruction = controller_tutorial_instruction(key);
    if (!x[8] || !instruction || instruction->inline_only) return false;
    const auto text = controller_tutorial_plain_text(*instruction);
    // Match the guest's owned libc++ UTF-32 string and malloc/free heap.
    const size_t capacity = (text.size() + 2) & ~size_t(1);
    auto *data = static_cast<char32_t *>(HeapAlloc(startup.heap, 0, capacity * sizeof(char32_t)));
    if (!data) return false;
    memcpy(data, text.c_str(), (text.size() + 1) * sizeof(char32_t));
    const uint64_t result[] = {capacity | 1u, text.size(), startup_guest_ptr(cpu, data)};
    memcpy(startup_host_ptr(cpu, x[8]), result, sizeof result);
    return true;
}

static void menu_translate_tutorial(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    if (x[0] && x[8]) {
        const auto *key = static_cast<const char32_t *>(startup_host_ptr(cpu, x[0]));
        if (*key == U'[') {
            size_t length = 0;
            while (length < 128 && key[length]) ++length;
            if (length < 128 && menu_return_tutorial_translation(cpu, {key, length})) {
                cpu_u64(cpu, SNX_CPU_PC, x[30]);
                return;
            }
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_tutorial_translate)(cpu, pc);
}

static bool menu_translate_tutorial_advice(void *cpu)
{
    const auto *x = cpu_x(cpu);
    // Advice::Set takes a guest std::u32string, including the Pirate Seas cannon lesson.
    return x[30] == kGuestModules[2].base + PLAY_ADVICE_TRANSLATE_RETURN &&
           game_controller_prompts(startup.input) &&
           menu_return_tutorial_translation(cpu, menu_narration_guest_text(cpu, x[0]));
}

static void startup_set_tutorial_localization(bool install)
{
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + DIALOG_TRANSLATE, (void *)menu_translate_tutorial,
                        &startup.menu_native_tutorial_translate, install);
}

static bool menu_inline_add_player(void *cpu)
{
    const auto *x = cpu_x(cpu);
    if (x[30] != kGuestModules[2].base + INLINE_ADD_PLAYER_RETURN || x[6] ||
        !menu_inline_matches(cpu, GAME_MENU_INLINE_ADD_PLAYER, x[20])) return false;
    const game_menu_rect line = {menu_inline_scalar(cpu, 0), menu_inline_scalar(cpu, 1),
                                 menu_inline_scalar(cpu, 2), menu_inline_scalar(cpu, 3)};
    if (!isfinite(line.x) || !isfinite(line.y) || !isfinite(line.w) || !isfinite(line.h) || line.h <= 0)
        return false;
    return menu_inline_draw_line(cpu, x[0], x[1], x[5], line, line.y + line.h * 0.5f,
                                 U"<press {button} to add player>", true, {startup.menu_inline_target.button});
}

static void menu_draw_boost_focus(void *cpu);

static bool menu_inline_map_almanac(void *cpu)
{
    const auto &target = startup.map_popup_inline_target;
    const auto *x = cpu_x(cpu);
    if (!target.widget || startup.map_popup_inline_drawn.kind ||
        x[30] != kGuestModules[2].base + MAP_ALMANAC_LABEL_RETURN ||
        map_label_text(cpu, x[2]) != map_label_text(cpu, target.widget + MAP_EVENT_BUTTON_TEXT)) return false;
    // Reuse the rectangle label renderer without consuming the event banner's
    // inline glyph when both controls are visible.
    const auto saved_target = startup.menu_inline_target;
    const auto saved_clip = startup.menu_inline_clip;
    const auto saved_drawn = startup.menu_inline_drawn;
    startup.menu_inline_target = target;
    startup.menu_inline_clip = target.bounds;
    const bool drawn = menu_inline_font_rect(cpu, x[2]);
    if (drawn) startup.map_popup_inline_drawn = startup.menu_inline_drawn;
    startup.menu_inline_drawn = saved_drawn;
    startup.menu_inline_clip = saved_clip;
    startup.menu_inline_target = saved_target;
    return drawn;
}

static bool startup_inline_draw_svc(void *cpu, uint32_t imm)
{
    if (imm == INLINE_PLANT_CARD_SVC || imm == INLINE_ADVICE_LOOKUP_SVC) {
        const bool handled = startup.menu_layout_supported &&
            (imm == INLINE_PLANT_CARD_SVC ? menu_inline_plant_card_text(cpu) : menu_translate_tutorial_advice(cpu));
        cpu_x(cpu)[16] = handled;
        return true;
    }
    if (imm < INLINE_WORLD_DETAILS_SVC || imm > INLINE_MAP_ALMANAC_WIDTH_SVC) return false;
    if (imm == INLINE_MAP_ALMANAC_WIDTH_SVC) {
        // The native draw projects this width through the UI scale for the
        // button background, hit box and centered label.
        auto *x = cpu_x(cpu);
        const auto &target = startup.map_popup_inline_target;
        x[1] = target.inline_widget && target.inline_widget == x[20] &&
               startup_current_thread(cpu) == &startup.main_thread ? 200 : 160;
        return true;
    }
    bool drawn = false;
    if (startup_current_thread(cpu) == &startup.main_thread) {
        if (imm == INLINE_ROCK_SVC) menu_draw_boost_focus(cpu);
        if (imm == INLINE_MAP_ALMANAC_SVC) drawn = menu_inline_map_almanac(cpu);
        else if (startup.menu_inline_target.inline_glyph) {
            if (imm == INLINE_WORLD_DETAILS_SVC) drawn = menu_draw_map_world_details_inline(cpu);
            else if (imm == INLINE_NARRATION_SVC)
                drawn = menu_draw_narration_inline(cpu, kGuestModules[2].base + DIALOG_NARRATION_INSTRUCTION_RETURN);
            else if (imm == INLINE_ROCK_SVC) drawn = menu_inline_rock(cpu);
            else drawn = menu_inline_add_player(cpu);
        }
    }
    cpu_x(cpu)[16] = drawn;
    return true;
}

#endif
