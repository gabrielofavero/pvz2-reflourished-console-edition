/* Compose controller glyphs with the pinned guest's native text layouts. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_INLINE_TEXT_H
#define PVZ2_GUEST_INLINE_TEXT_H

enum {
    INLINE_WORLD_DETAILS_SVC = 4101, INLINE_NARRATION_SVC = 4102, INLINE_ROCK_SVC = 4103,
    INLINE_ADD_PLAYER_SVC = 4104, INLINE_ADD_PLAYER_RETURN = 0x5f6ae8,
    INLINE_TEXT_MEASURE = 0x16b5150, INLINE_LAYOUT_POINT = 0x16b386c,
    INLINE_LAYOUT_LINE = 0x16b3b9c, INLINE_LAYOUT_RECT = 0x16b3f6c,
    INLINE_POWER_TEXT = 0x16b3df4, INLINE_POWER_TEXT_RETURN = 0x112ebd8,
    POWER_TUTORIAL_TRANSITION = 0xde83e0, POWER_TUTORIAL_HELP = 0xd8,
    POWER_BAR_SET_TEXT = 0x112e7dc, POWER_BAR_SHOW = 0x112ecbc,
    INLINE_LAYOUT_DRAW = 0x16b6be0, INLINE_LAYOUT_DESTROY = 0x16b5c2c, INLINE_LAYOUT_FREE = 0x531570,
    INLINE_TEXT_ENSURE_LAYOUT = 0x16511dc, INLINE_TEXT_CACHE = 0xb8,
    INLINE_TEXT_DESCRIPTION = 0xc0, INLINE_TEXT_DESCRIPTION_FONT = 0x8,
    INLINE_TEXT_DRAW = 0x165129c, INLINE_TEXT_RECT_WIDTH = 0x30, INLINE_TEXT_COLOR = 0x40,
    INLINE_HOT_BUTTON_DRAW = 0x8bda60, INLINE_HOT_BUTTON_CHILD = 0x248,
    INLINE_BUTTON_LABEL = 0x248, INLINE_BUTTON_CONTENT = 0x258,
    INLINE_LAYOUT_VERTICES = 0x38, INLINE_LAYOUT_TRIANGLES = 0x44,
    INLINE_VERTEX_STRIDE = 0x20, INLINE_GRAPHICS_TRANSLATION = 0x10, INLINE_GRAPHICS_CLIP = 0x28,
    INLINE_ART_WIDTH = 139, INLINE_ART_HEIGHT = 147,
};

static uint64_t startup_menu_frame_selection(const game_menu_view &view)
{
    const auto &mouse = startup.input.menu_mouse;
    if (mouse.active) {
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
    if (view.inline_notice.enabled) return &view.inline_notice;
    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &target = view.targets[i];
        if (target.enabled && target.inline_glyph) return &target;
    }
    const unsigned row = game_menu_row_index(&view, selected);
    if (row == view.row_count) return nullptr;
    const auto &action = view.rows[row].action;
    return action.enabled && action.inline_glyph && game_menu_contains(view.viewport, action.bounds) ? &action : nullptr;
}

static void startup_capture_inline_text(void *cpu, const game_menu_view &view, uint64_t selected)
{
    startup.menu_inline_drawn = {};
    startup.menu_inline_extra = {};
    startup.menu_inline_target = {};
    startup.menu_inline_button = 0;
    if (!startup.menu_layout_supported || !startup.video || !startup.video->inline_glyphs ||
        !game_controller_prompts(startup.input) || startup.keyboard || !view.manager) return;
    const auto *target = menu_inline_target(view, selected);
    if (!target || !target->widget) return;
    const bool text_only = target->inline_glyph == GAME_MENU_INLINE_TUTORIAL_ADVICE &&
                           target->button == GAME_MENU_BUTTONS;
    if (!text_only && (target->button >= GAME_MENU_BUTTONS ||
        !(startup.video->inline_glyphs & (1u << target->button)))) return;
    const uint64_t base = kGuestModules[2].base;
    if (!startup_has_code(base + INLINE_TEXT_MEASURE)) return;
    if (target->inline_glyph != GAME_MENU_INLINE_BUTTON &&
        (!startup_has_code(base + INLINE_LAYOUT_DRAW) || !startup_has_code(base + INLINE_LAYOUT_DESTROY) ||
         !startup_has_code(base + INLINE_LAYOUT_FREE))) return;

    int32_t source[4], dest[4];
    memcpy(source, startup_host_ptr(cpu, view.manager + MENU_MANAGER_UI_RECT), sizeof source);
    menu_read_surface_rect(cpu, view.manager, dest);
    if (source[2] <= 0 || source[3] <= 0 || dest[2] <= 0 || dest[3] <= 0) return;
    const float sx = (float)dest[2] / source[2], sy = (float)dest[3] / source[3];
    startup.menu_inline_transform = {dest[0] - source[0] * sx, dest[1] - source[1] * sy, sx, sy};
    startup.menu_inline_clip = game_menu_clip(view.surface, target->bounds);
    const unsigned row = game_menu_row_index(&view, selected);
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

static void startup_present_inline_text(game_menu_view &view, uint64_t selected)
{
    if (view.inline_notice.inline_widget == startup.narration_glyphs.actor)
        view.narration_glyphs = startup.narration_glyphs;
    const auto &drawn = startup.menu_inline_drawn;
    if (!drawn.kind) return;
    const auto *target = menu_inline_target(view, selected);
    if (target && target->widget == drawn.widget && target->button == drawn.button && target->inline_glyph == drawn.kind) {
        view.inline_label = drawn;
        view.inline_label_extra = startup.menu_inline_extra;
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

static void menu_fit_dialog_button(void *cpu, uint64_t button, float available_width)
{
    if (!startup.menu_layout_supported || !startup.video ||
        !(startup.video->inline_glyphs & (1u << GAME_MENU_A)) ||
        !startup.input.menu_pad.enabled || startup.keyboard ||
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
    const auto resize = [&](uint64_t widget, bool center, int target_width) {
        int32_t rect[4];
        memcpy(rect, startup_host_ptr(cpu, widget + MENU_WIDGET_BOUNDS), sizeof rect);
        const unsigned long long resize_args[] = {widget, (unsigned)(rect[0] - (center ? extra / 2 : 0)),
            (unsigned)rect[1], (unsigned)target_width, (unsigned)rect[3]};
        return menu_inline_call(cpu, MENU_WIDGET_RESIZE, resize_args, 5);
    };
    // Resize through the guest so its artwork, dirty region and hit bounds agree.
    // HotUIButton owns a separate ButtonWidget face; only the outer control moves.
    const int outer_width = menu_read_int(cpu, button + MENU_WIDGET_BOUNDS + 8) + extra;
    if (!resize(button, true, outer_width) || (face != button && !resize(face, false, width))) return;
    if (content[2] > 0 && content[3] > 0) {
        content[2] += extra;
        memcpy(startup_host_ptr(cpu, face + INLINE_BUTTON_CONTENT), content, sizeof content);
    }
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

static void menu_inline_move_layout(const menu_inline_layout &layout, float scale, float x, float baseline)
{
    for (unsigned i = 0; i < layout.count * 3; ++i) {
        auto *vertex = layout.vertices + i * INLINE_VERTEX_STRIDE;
        float point[2];
        memcpy(point, vertex, sizeof point);
        point[0] = point[0] * scale + x;
        point[1] = baseline + (point[1] - baseline) * scale;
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
    uint64_t left, right;
    game_menu_inline_glyph art;

    bool draw(void *cpu, uint64_t graphics) const
    {
        return art.kind && (!left || menu_inline_draw_layout(cpu, left, graphics)) &&
               (!right || menu_inline_draw_layout(cpu, right, graphics));
    }

    void release(void *cpu) const
    {
        menu_inline_free_layout(cpu, left);
        menu_inline_free_layout(cpu, right);
    }
};

static menu_inline_line menu_inline_prepare_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                                 game_menu_rect line, float baseline, const char32_t *text,
                                                 bool center_in_rect, unsigned button)
{
    if (!(line.w > 0)) return {};
    constexpr std::u32string_view token = U"{button}";
    const std::u32string_view instruction = text;
    const size_t at = instruction.find(token);
    if (at == std::u32string_view::npos || instruction.find(token, at + token.size()) != std::u32string_view::npos)
        return {};
    auto before = instruction.substr(0, at), after = instruction.substr(at + token.size());
    while (!before.empty() && before.back() == U' ') before.remove_suffix(1);
    while (!after.empty() && after.front() == U' ') after.remove_prefix(1);
    const auto *rect = center_in_rect ? &line : nullptr;
    const uint64_t left = menu_inline_make_run(cpu, font, color, before, baseline, rect);
    const uint64_t right = menu_inline_make_run(cpu, font, color, after, baseline, rect);
    const auto a = menu_inline_measure_layout(cpu, left), b = menu_inline_measure_layout(cpu, right);
    menu_inline_line prepared{left, right, {}};
    if ((before.empty() || a.address) && (after.empty() || b.address) && (a.address || b.address)) {
        const float upper = a.address && b.address ? fminf(a.ink.y, b.ink.y) : a.address ? a.ink.y : b.ink.y;
        const float lower = a.address && b.address ? fmaxf(a.ink.y + a.ink.h, b.ink.y + b.ink.h) :
                            a.address ? a.ink.y + a.ink.h : b.ink.y + b.ink.h;
        const float glyph_h = lower - upper;
        const float glyph_w = button == GAME_MENU_RS ? glyph_h * 145 / 157 : glyph_h * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
        const float measured_space = menu_inline_space(cpu, font);
        // Some native fonts do not report a space advance for an inline image.
        const float space = measured_space > 0 ? measured_space : glyph_h * 0.25f;
        const float start_width = a.address ? a.ink.w + space : 0;
        const float full_width = start_width + glyph_w + (b.address ? space + b.ink.w : 0);
        const float scale = fminf(1, line.w / full_width);
        const float start = line.x + (line.w - full_width * scale) * 0.5f;
        const auto art = menu_inline_art(cpu, graphics, {start + start_width * scale,
            baseline + (upper - baseline) * scale, glyph_w * scale, glyph_h * scale});
        if (art.kind && scale >= 0.75f) {
            if (a.address) menu_inline_move_layout(a, scale, start - a.ink.x * scale, baseline);
            if (b.address) menu_inline_move_layout(b, scale,
                start + (start_width + glyph_w + space - b.ink.x) * scale, baseline);
            prepared.art = art;
            prepared.art.button = button;
        }
    }
    return prepared;
}

static bool menu_inline_draw_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                  game_menu_rect line, float baseline, const char32_t *text,
                                  bool center_in_rect)
{
    const auto prepared = menu_inline_prepare_line(cpu, font, graphics, color, line, baseline, text,
                                                   center_in_rect, startup.menu_inline_target.button);
    const bool drawn = prepared.draw(cpu, graphics);
    if (drawn) startup.menu_inline_drawn = prepared.art;
    prepared.release(cpu);
    return drawn;
}

static bool menu_inline_escape_root(void *cpu)
{
    const auto *x = cpu_x(cpu);
    const uint64_t actor = x[20];
    if (x[3] != actor + DIALOG_ACTOR_TEXT || menu_narration_guest_text(cpu, x[3]) != escape_root_lesson)
        return false;
    constexpr unsigned required = (1u << GAME_MENU_RS) | (1u << GAME_MENU_A) | (1u << GAME_MENU_B);
    if (!startup.video || (startup.video->inline_glyphs & required) != required) return false;
    startup_capture_narration_inline_text(cpu, actor);
    if (!menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, actor)) return false;

    // R02 supplies a centered text rectangle for the body, separate from the advance hint.
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, x[2]), sizeof rect);
    if (rect[2] <= 0 || rect[3] <= 0) return false;
    static constexpr struct { unsigned button; const char32_t *text; } lines[] = {
        {GAME_MENU_RS, U"Press {button} on Escape Root."},
        {GAME_MENU_A, U"Press {button} on another plant to swap."},
        {GAME_MENU_B, U"Press {button} to cancel."},
    };
    menu_inline_line prepared[_countof(lines)] = {};
    const float height = rect[3] / (float)_countof(lines);
    bool ready = true;
    for (unsigned i = 0; i < _countof(lines); ++i) {
        const game_menu_rect row = {(float)rect[0], rect[1] + i * height, (float)rect[2], height};
        prepared[i] = menu_inline_prepare_line(cpu, x[0], x[1], x[6], row, row.y + height * 0.5f,
                                               lines[i].text, true, lines[i].button);
        ready &= prepared[i].art.kind != 0;
    }
    // Fall back to readable native text as a whole if any of the three rows cannot fit.
    if (ready) {
        startup.narration_glyphs.actor = actor;
        for (unsigned i = 0; i < _countof(lines); ++i)
            if (prepared[i].draw(cpu, x[1])) startup.narration_glyphs.lines[i] = prepared[i].art;
    }
    for (const auto &row : prepared) row.release(cpu);
    return ready;
}

static void menu_draw_narration_body(void *cpu, unsigned long long pc)
{
    const uint64_t continuation = kGuestModules[3].base + DIALOG_RFL_NARRATION_BODY_RETURN;
    if (cpu_x(cpu)[30] == continuation && menu_inline_escape_root(cpu)) {
        cpu_u64(cpu, SNX_CPU_PC, continuation);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_narration_body)(cpu, pc);
}

static bool menu_inline_font_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                  uint64_t style, game_menu_rect line, float baseline, const char32_t *text)
{
    return !style && menu_inline_draw_line(cpu, font, graphics, color, line, baseline, text, false);
}

static bool menu_inline_power_text(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                   game_menu_rect line, std::u32string_view text);

static bool menu_inline_advice_text(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                    game_menu_rect line, const gameplay_advice_instruction &instruction)
{
    const float baseline = line.y + line.h * 0.5f;
    if (std::u32string_view(instruction.text).find(U"{action}") != std::u32string_view::npos)
        return menu_inline_power_text(cpu, font, graphics, color, line, instruction.text);
    if (instruction.button < GAME_MENU_BUTTONS)
        return menu_inline_draw_line(cpu, font, graphics, color, line, baseline, instruction.text, true);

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

static void menu_draw_tutorial_advice(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    const uint64_t advice = startup.menu_inline_target.widget;
    const uint64_t label = x[0];
    if (x[30] == kGuestModules[2].base + PLAY_ADVICE_LABEL_RETURN &&
        menu_inline_matches(cpu, GAME_MENU_INLINE_TUTORIAL_ADVICE, advice) &&
        label == menu_read_pointer(cpu, advice + PLAY_ADVICE_LABEL)) {
        const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
        const unsigned long long args[] = {label};
        const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
        if (instruction && description && menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) {
            const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
            if (layout.address) {
                const float width = fmaxf(layout.ink.w, (float)menu_read_int(cpu, description + INLINE_TEXT_RECT_WIDTH));
                const auto &ink = layout.ink;
                const game_menu_rect line = {ink.x + (ink.w - width) * 0.5f, ink.y, width, ink.h};
                const uint64_t font = menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT);
                if (font && menu_inline_advice_text(cpu, font, x[1], description + INLINE_TEXT_COLOR,
                                                   line, *instruction)) {
                    cpu_u64(cpu, SNX_CPU_PC, x[30]);
                    return;
                }
            }
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_text_draw)(cpu, pc);
}

// UITutorialDemoBar draws a centered font rectangle directly, bypassing the
// regular advice label. Keep its background, animation and native dismissal.
static bool menu_inline_power_text(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                   game_menu_rect line, std::u32string_view text)
{
    if (!(line.w > 0 && line.h > 0) || !(startup.video->inline_glyphs & (1u << GAME_MENU_A))) return false;
    constexpr std::u32string_view select_token = U"{button}", apply_token = U"{action}";
    const size_t select = text.find(select_token), apply = text.find(apply_token);
    if (select == text.npos || apply == text.npos || apply <= select + select_token.size()) return false;
    const size_t middle = select + select_token.size();
    const std::u32string_view parts[] = {text.substr(0, select), text.substr(middle, apply - middle),
                                         text.substr(apply + apply_token.size())};
    const float baseline = line.y + line.h * 0.5f;
    menu_inline_layout runs[3] = {};
    float width = 0, top = INFINITY, bottom = -INFINITY;
    bool ready = true;
    for (unsigned i = 0; i < 3; ++i) {
        auto part = parts[i];
        while (!part.empty() && part.front() == U' ') part.remove_prefix(1);
        while (!part.empty() && part.back() == U' ') part.remove_suffix(1);
        const auto layout = menu_inline_make_run(cpu, font, color, part, baseline, &line);
        runs[i] = menu_inline_measure_layout(cpu, layout);
        if (!runs[i].address) {
            menu_inline_free_layout(cpu, layout);
            ready = false;
            break;
        }
        const auto &ink = runs[i].ink;
        width += ink.w;
        top = fminf(top, ink.y);
        bottom = fmaxf(bottom, ink.y + ink.h);
    }
    if (ready) {
        const float height = bottom - top;
        const float glyph = height * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
        const float space = fmaxf(menu_inline_space(cpu, font), height * 0.25f);
        width += 2 * glyph + 4 * space;
        const float scale = fminf(1, line.w / width);
        float left = line.x + (line.w - width * scale) * 0.5f;
        game_menu_inline_glyph art[2] = {};
        for (unsigned i = 0; i < 3; ++i) {
            const auto &run = runs[i];
            menu_inline_move_layout(run, scale, left - run.ink.x * scale, baseline);
            left += run.ink.w * scale;
            if (i == 2) break;
            art[i] = menu_inline_art(cpu, graphics, {left + space * scale, baseline + (top - baseline) * scale,
                                                glyph * scale, height * scale});
            ready &= art[i].kind != 0;
            left += (glyph + 2 * space) * scale;
        }
        if (ready) {
            for (const auto &run : runs) ready &= menu_inline_draw_layout(cpu, run.address, graphics);
            if (ready) {
                startup.menu_inline_drawn = art[0];
                art[1].button = GAME_MENU_A;
                startup.menu_inline_extra = art[1];
            }
        }
    }
    for (const auto &run : runs) menu_inline_free_layout(cpu, run.address);
    return ready;
}

static void menu_draw_power_text(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    if (x[30] == kGuestModules[2].base + INLINE_POWER_TEXT_RETURN &&
        x[20] == startup.power_demo_bar && startup.power_demo_instruction &&
        menu_inline_matches(cpu, GAME_MENU_INLINE_TUTORIAL_ADVICE, x[20])) {
        const game_menu_rect line = {menu_inline_scalar(cpu, 0), menu_inline_scalar(cpu, 1),
                                     menu_inline_scalar(cpu, 2), menu_inline_scalar(cpu, 3)};
        if (menu_inline_power_text(cpu, x[0], x[1], x[5], line, startup.power_demo_instruction)) {
            cpu_u64(cpu, SNX_CPU_PC, x[30]);
            return;
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_power_text)(cpu, pc);
}

static void menu_set_power_bar(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    auto key = menu_narration_guest_text(cpu, x[1]);
    // The demo bar normally receives the name of the power. The tutorial
    // stores its help key separately and uses it for the later lawn advice.
    if (key == U"[POWERUP_SNOWBALL]") key = U"[TUTORIAL_SNOWBALL_HELP]";
    if (key == U"[POWERUP_FLICK]") key = U"[TUTORIAL_FLICK_HELP]";
    if (key == U"[POWERUP_WIZARDFINGER]") key = U"[TUTORIAL_WIZARDFINGER_HELP]";
    const auto *instruction = controller_tutorial_instruction(key);
    startup.power_demo_bar = x[0];
    const bool power_lesson = instruction && std::u32string_view(instruction->text).find(U"{action}") !=
                                            std::u32string_view::npos;
    startup.power_demo_instruction = power_lesson ? instruction->text : nullptr;
    const auto native = (void (*)(void *, unsigned long long))startup.menu_native_power_bar;
    if (!power_lesson || !game_controller_prompts(startup.input) || startup.gameplay_controller.pointer_active) {
        native(cpu, pc);
        return;
    }
    // The bar copies the UTF-32 string synchronously. Supply readable text
    // for the guest's own draw path when controller artwork is unavailable.
    const auto text = controller_tutorial_plain_text(*instruction);
    const size_t capacity = (text.size() + 2) & ~size_t(1);
    const uint64_t value[] = {capacity | 1, text.size(), startup_guest_ptr(cpu, text.data())};
    x[1] = startup_guest_ptr(cpu, value);
    native(cpu, pc);
}

static void menu_power_tutorial_transition(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    const uint64_t tutorial = x[0];
    const auto &state = startup.gameplay_controller;
    if (x[1] == 5 && game_controller_prompts(startup.input) && !state.pointer_active &&
        startup_current_thread(cpu) == &startup.main_thread) {
        // Redirect the demonstration before the guest creates the glove or
        // schedules its scripted inputs. The practice stage spawns the targets.
        x[1] = 6;
        const uint64_t bar = map_hud_widget(cpu, "UITutorialDemoBar");
        const uint64_t set = map_call_entry(POWER_BAR_SET_TEXT), show = map_call_entry(POWER_BAR_SHOW);
        if (bar && set && show) {
            const unsigned long long args[] = {bar, tutorial + POWER_TUTORIAL_HELP};
            if (!startup_guest_callback(cpu, set, args, 2))
                startup_guest_callback(cpu, show, args, 1);
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_power_demo)(cpu, pc);
}

static void startup_set_tutorial_advice_drawing(bool install)
{
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + INLINE_TEXT_DRAW, (void *)menu_draw_tutorial_advice,
                        &startup.menu_native_text_draw, install);
    const uint64_t base = kGuestModules[2].base;
    menu_set_guest_hook(base + POWER_TUTORIAL_TRANSITION, (void *)menu_power_tutorial_transition,
                        &startup.menu_native_power_demo, install);
    menu_set_guest_hook(base + POWER_BAR_SET_TEXT, (void *)menu_set_power_bar, &startup.menu_native_power_bar, install);
    menu_set_guest_hook(base + INLINE_POWER_TEXT, (void *)menu_draw_power_text, &startup.menu_native_power_text, install);
}

// Replace at localization time as well as drawing time. Native banners, dialogue,
// help popups and the no-glyph fallback then all receive controller instructions.
// Keep the original resource key and narrative control tags intact.
static void menu_translate_tutorial(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    if (x[0] && x[8]) {
        const auto *key = static_cast<const char32_t *>(startup_host_ptr(cpu, x[0]));
        if (*key == U'[') {
            size_t length = 0;
            while (length < 128 && key[length]) ++length;
            const auto *instruction = length < 128 ? controller_tutorial_instruction({key, length}) : nullptr;
            if (instruction) {
                const auto text = controller_tutorial_plain_text(*instruction);
                // This is the same libc++ UTF-32 string ABI used by the native
                // translator and the same heap used by guest malloc/free.
                const size_t capacity = (text.size() + 2) & ~size_t(1);
                auto *data = static_cast<char32_t *>(HeapAlloc(startup.heap, 0, capacity * sizeof(char32_t)));
                if (data) {
                    memcpy(data, text.c_str(), (text.size() + 1) * sizeof(char32_t));
                    const uint64_t result[] = {capacity | 1u, text.size(), startup_guest_ptr(cpu, data)};
                    memcpy(startup_host_ptr(cpu, x[8]), result, sizeof result);
                    cpu_u64(cpu, SNX_CPU_PC, x[30]);
                    return;
                }
            }
        }
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_tutorial_translate)(cpu, pc);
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
                                 U"<press {button} to add player>", true);
}

static void menu_draw_boost_focus(void *cpu);

static bool startup_inline_draw_svc(void *cpu, uint32_t imm)
{
    if (imm < INLINE_WORLD_DETAILS_SVC || imm > INLINE_ADD_PLAYER_SVC) return false;
    bool drawn = false;
    if (startup_current_thread(cpu) == &startup.main_thread) {
        if (imm == INLINE_ROCK_SVC) menu_draw_boost_focus(cpu);
        if (startup.menu_inline_target.inline_glyph) {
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
