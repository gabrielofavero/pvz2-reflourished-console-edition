/* Controller focus during the guest's native ButtonWidget draw. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_BUTTON_FOCUS_H
#define PVZ2_GUEST_BUTTON_FOCUS_H

enum {
    BUTTON_HOT_DRAW = 0x8bda60, BUTTON_HOT_CHILD = 0x248, BUTTON_NATIVE_PRESSED = 0x288,
    BUTTON_NORMAL_IMAGE = 0x1d8,
    BUTTON_DRAW = 0x12bbc34, BUTTON_DRAW_ICON = 0x12bc1d4,
    BUTTON_DRAW_TEXT = 0x165129c, BUTTON_TEXT_LAYOUT = 0xb8, BUTTON_LAYOUT_TINT = 0x20,
    BUTTON_LABEL_RETURN = 0x12bc1ac,
    BUTTON_BACKGROUND_DRAW = 0x637880, BUTTON_BACKGROUND_RETURN = 0x12bc094,
    BUTTON_BACKGROUND_NORMAL = 0x1d0, BUTTON_BACKGROUND_PRESSED = 0x220,
    BUTTON_PART_LABEL_RETURN = 0x12bc824, BUTTON_PRICE_LABEL_RETURN = 0x12bc908,
    BUTTON_BOOST_TYPE = 0x242c930, BUTTON_BOOST_PRICE = 0x1f8, BUTTON_BOOST_PRICE_RETURN = 0xd50470,
    BUTTON_ROCK_LABEL_RETURN = 0x7ee3b0, BUTTON_ROCK_OVER = 0x73, BUTTON_ROCK_DOWN = 0x74,
};

static bool menu_draw_profile_pencil(void *cpu, uint64_t descriptor, uint64_t graphics)
{
    const auto &pencil = startup.menu_profile_pencil;
    if (!pencil.widget || !graphics ||
        (descriptor != pencil.widget + BUTTON_BACKGROUND_NORMAL &&
         descriptor != pencil.widget + BUTTON_BACKGROUND_PRESSED) ||
        menu_read_int(cpu, descriptor) != 1 ||
        !startup_has_code(kGuestModules[2].base + MAP_PICKER_DRAW_IMAGE)) return false;
    const auto image = menu_read_pointer(cpu, descriptor + 8);
    if (!image) return false;
    const int w = menu_read_int(cpu, image + GAME_HUD_IMAGE_WIDTH);
    const int h = menu_read_int(cpu, image + GAME_HUD_IMAGE_HEIGHT);
    if (w < 20 || h < 20) return false;

    const float sx = menu_read_float(cpu, graphics + 0x18), sy = menu_read_float(cpu, graphics + 0x1c);
    if (!(sx > 0 && sy > 0)) return false;
    const float ox = menu_read_float(cpu, graphics + 0x20), oy = menu_read_float(cpu, graphics + 0x24);
    const float tx = truncf(menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION));
    const float ty = truncf(menu_read_float(cpu, graphics + INLINE_GRAPHICS_TRANSLATION + 4));
    const float x = ox + (tx - ox) * sx, y = oy + (ty - oy) * sy;
    const int extra = (int)ceilf(h * 0.56f);
    const auto face = menu_inline_to_surface({x - extra * sx, y, (w + extra) * sx, h * sy});
    if (!game_menu_contains(pencil.hit_bounds, face)) return false;

    // The pencil is part of the native sprite. Extend a clear purple band
    // before it so the artwork keeps its original proportions and right edge.
    const int seam = w * 17 / 100;
    const float glyph_h = h * 0.44f, glyph_w = glyph_h * INLINE_ART_WIDTH / INLINE_ART_HEIGHT;
    const auto glyph = menu_inline_to_surface({x + (seam - (extra + glyph_w) * 0.5f) * sx,
                                              y + (h - glyph_h) * sy * 0.5f, glyph_w * sx, glyph_h * sy});
    auto *clip = static_cast<int32_t *>(startup_host_ptr(cpu, graphics + INLINE_GRAPHICS_CLIP));
    const int32_t left = clip[0], width = clip[2];
    if (width <= 0 || clip[3] <= 0 || (float)left > x + 1) return false;
    clip[0] = (std::min)(left, (int32_t)floorf(x - extra * sx));
    clip[2] = width + left - clip[0];
    const auto draw_slice = [&](int dst_x, int dst_w, int src_x, int src_w) {
        const int32_t dest[] = {dst_x, 0, dst_w, h};
        const int32_t src[] = {src_x, 0, src_w, h};
        const unsigned long long args[] = {graphics, image, startup_guest_ptr(cpu, dest), startup_guest_ptr(cpu, src)};
        return menu_inline_call(cpu, MAP_PICKER_DRAW_IMAGE, args, 4);
    };
    const bool drawn = draw_slice(-extra, seam, 0, seam) &&
        draw_slice(seam - extra, extra, seam, 1) && draw_slice(seam, w - seam, seam, w - seam);
    clip[0] = left;
    clip[2] = width;
    if (drawn)
        startup.menu_profile_pencil_drawn = {pencil.widget, GAME_MENU_X, GAME_MENU_INLINE_PROFILE_PENCIL,
                                             glyph, pencil.hit_bounds};
    return drawn;
}

static void menu_draw_button_background(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    if (x[30] == kGuestModules[2].base + BUTTON_BACKGROUND_RETURN &&
        startup_current_thread(cpu) == &startup.main_thread && menu_draw_profile_pencil(cpu, x[0], x[1])) {
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_button_background)(cpu, pc);
}

static void startup_capture_button_focus(void *cpu, const game_menu_view &view, uint64_t selected)
{
    startup.coop_dropout_draw = view.coop_dropout.widget;
    startup.menu_face_widget = 0;
    startup.menu_empty_heart_widget = 0;
    startup.menu_pause_volume_label = 0;
    const auto &mouse = startup.input.menu_mouse;
    const bool hover_focus = mouse.active && !mouse.native && !view.coop_dropout.widget &&
        !(startup.input.coop.secondary && view.selection_group == GAME_MENU_LIST_CHOOSER);
    if (!startup.menu_native_button_draw ||
        (!startup.input.menu_pad.enabled && !game_controller_prompts(startup.input) && !hover_focus) || startup.keyboard) return;

    const auto &focus = view.focus;
    if (focus.group == GAME_MENU_FOCUS_PAUSE && focus.nodes[focus.selected].slider) {
        const auto slider = focus.nodes[focus.selected].slider;
        const auto pause = view.input_owner;
        const auto music = menu_read_pointer(cpu, pause + DIALOG_PAUSE_MUSIC_SLIDER);
        const unsigned offset = slider == music ? DIALOG_PAUSE_MUSIC_LABEL : DIALOG_PAUSE_SOUND_LABEL;
        const auto label = menu_read_pointer(cpu, pause + offset);
        if (label && menu_read_pointer(cpu, label + MENU_WIDGET_PARENT) == pause)
            startup.menu_pause_volume_label = label;
        return;
    }
    if (focus.group == GAME_MENU_FOCUS_CHOOSER_PLANT && focus.selected == CHOOSER_FOCUS_HEART) {
        const auto &heart = focus.nodes[CHOOSER_FOCUS_HEART].target;
        if (!heart.enabled || !menu_has_type(cpu, heart.widget, MENU_BUTTON_TYPE)) return;
        // Match the art on the native button so the cue stops as soon as the favorite fills in.
        const unsigned long long args[] = {kGuestModules[2].base + CHOOSER_EMPTY_HEART_IMAGE};
        const uint64_t image = menu_query(cpu, GAME_HUD_ATLAS_IMAGE, args, 1);
        if (image && image == menu_read_pointer(cpu, heart.widget + BUTTON_NORMAL_IMAGE))
            startup.menu_empty_heart_widget = heart.widget;
        return;
    }

    const game_menu_target *target = nullptr;
    for (unsigned i = 0; i < view.target_count; ++i) {
        if (view.targets[i].enabled && (hover_focus ?
            game_menu_hit(view.targets[i].hit_bounds, mouse.x, mouse.y) : view.targets[i].selected_face)) {
            target = &view.targets[i];
            break;
        }
    }
    if (!target) {
        const unsigned row = hover_focus && view.selection_group == GAME_MENU_LIST_PROFILES ?
            game_menu_hover_row(view, mouse.x, mouse.y) : game_menu_row_index(&view, selected);
        if (row < view.row_count && view.rows[row].action.enabled && view.rows[row].action.selected_face)
            target = &view.rows[row].action;
    }
    if (!target || !target->widget || !(target->bounds.w > 0 && target->bounds.h > 0)) return;
    const auto &touch = startup.menu_touch;
    if (touch.widget == target->widget && touch.action == GAME_TOUCH_DOWN) return;

    uint64_t widget = target->widget;
    const uint64_t vtable = menu_read_pointer(cpu, widget);
    if (vtable && menu_read_pointer(cpu, vtable + 0x128) == kGuestModules[2].base + BUTTON_HOT_DRAW) {
        // HotUIButton and its purchase variants keep the drawn ButtonWidget as a child.
        widget = menu_read_pointer(cpu, widget + BUTTON_HOT_CHILD);
        if (!widget || menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT) != target->widget) return;
    }
    if (!menu_has_type(cpu, widget, MENU_BUTTON_TYPE) && !menu_has_type(cpu, widget, BUTTON_BOOST_TYPE)) return;
    startup.menu_face_widget = widget;
    startup.menu_face_left_fraction = target->face_left_fraction;
    startup.menu_face_icon = target->face_icon;
}

static void menu_draw_empty_heart(void *cpu, unsigned long long pc, uint64_t graphics)
{
    auto *color = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLOR);
    auto *colorize = (uint8_t *)startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLORIZE_IMAGES);
    int32_t saved[4];
    memcpy(saved, color, sizeof saved);
    const uint8_t saved_colorize = *colorize;
    const int32_t white[] = {255, 255, 255, 255};
    const auto *base = saved_colorize ? saved : white;
    constexpr double tau = 6.283185307179586;
    const double phase = 0.5 - 0.5 * cos(startup.input.menu_pad.time * (tau / 1.6));
    const double tone = 0.97 - 0.32 * phase;
    const int32_t tint[] = {base[0], (int32_t)lround(base[1] * tone), (int32_t)lround(base[2] * tone), base[3]};
    memcpy(color, tint, sizeof tint);
    *colorize = 1;
    ((void (*)(void *, unsigned long long))startup.menu_native_button_draw)(cpu, pc);
    *colorize = saved_colorize;
    memcpy(color, saved, sizeof saved);
}

static void menu_draw_button(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    const uint64_t widget = x[0];
    const bool main = startup_current_thread(cpu) == &startup.main_thread;
    const uint64_t inline_parent = main ? startup.menu_inline_button_drawing : 0;
    const auto dropout_parent = startup.coop_dropout_drawing;
    const auto dropout = startup.coop_dropout_draw;
    if (main && dropout && (dropout == widget || (menu_has_type(cpu, dropout, MENU_HOT_BUTTON_TYPE) &&
        menu_read_pointer(cpu, dropout + BUTTON_HOT_CHILD) == widget)))
        startup.coop_dropout_drawing = widget;
    if (main) startup.menu_inline_button_drawing = startup.menu_inline_button == widget &&
        !menu_flag(cpu, widget, MENU_WIDGET_DISABLED) ? widget : 0;
    if (main && startup.menu_face_widget == widget &&
        !menu_flag(cpu, widget, MENU_WIDGET_DISABLED) && !menu_flag(cpu, widget, BUTTON_NATIVE_PRESSED))
        startup.menu_button_drawing = widget;
    if (main && widget && startup.menu_empty_heart_widget == widget && x[1] &&
        !menu_flag(cpu, widget, MENU_WIDGET_DISABLED) && !menu_flag(cpu, widget, BUTTON_NATIVE_PRESSED))
        menu_draw_empty_heart(cpu, pc, x[1]);
    else
        ((void (*)(void *, unsigned long long))startup.menu_native_button_draw)(cpu, pc);
    if (main) startup.menu_inline_button_drawing = inline_parent;
    if (main) startup.coop_dropout_drawing = dropout_parent;
    if (main && startup.menu_button_drawing == widget)
        startup.menu_button_drawing = 0;
}

static void menu_fill_button_band(void *cpu, uint64_t graphics, int x, int y, int width, int height,
                                  const game_menu_rect &icon)
{
    const uint64_t fill = kGuestModules[2].base + MENU_GRAPHICS_FILL_RECT;
    const auto clipped = game_menu_clip({(float)x, (float)y, (float)width, (float)height}, icon);
    const auto rect = [&](int left, int top, int w, int h) {
        if (w <= 0 || h <= 0) return;
        const unsigned long long args[] = {graphics, (unsigned)left, (unsigned)top, (unsigned)w, (unsigned)h};
        startup_guest_callback(cpu, fill, args, 5);
    };
    if (clipped.w <= 0 || clipped.h <= 0) {
        rect(x, y, width, height);
        return;
    }
    const int left = (int)clipped.x, right = left + (int)clipped.w;
    const int top = (int)clipped.y, bottom = top + (int)clipped.h;
    rect(x, y, width, top - y);
    rect(x, bottom, width, y + height - bottom);
    rect(x, top, left - x, bottom - top);
    rect(right, top, x + width - right, bottom - top);
}

static void menu_draw_focus_face(void *cpu, uint64_t widget, uint64_t graphics)
{
    // The native background is already drawn. Its Graphics context clips the pulse before icons and labels.
    const int width = menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 8);
    const int height = menu_read_int(cpu, widget + MENU_WIDGET_BOUNDS + 12);
    const int inset = height / 10;
    const int radius = height / 12;
    const int left = (std::max)(inset, (int)lroundf(width * startup.menu_face_left_fraction));
    const int face_w = width - left - inset, face_h = height - 2 * inset;
    if (radius <= 0 || face_w <= 2 * radius || face_h <= 2 * radius) return;
    constexpr double pi = 3.141592653589793;
    const double phase = 0.5 - 0.5 * cos(startup.input.menu_pad.time * 2.0 * pi);
    const int32_t white[] = {255, 255, 255, (int32_t)lround(255.0 * (0.10 + 0.02 * phase))};
    auto *color = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLOR);
    int32_t original[4];
    memcpy(original, color, sizeof original);
    memcpy(color, white, sizeof white);
    const auto &art = startup.menu_face_icon;
    const float icon_x = floorf(art.x * width), icon_y = floorf(art.y * height);
    const game_menu_rect icon = {icon_x, icon_y, ceilf((art.x + art.w) * width) - icon_x,
                                                ceilf((art.y + art.h) * height) - icon_y};
    menu_fill_button_band(cpu, graphics, left, inset + radius, face_w, face_h - 2 * radius, icon);
    for (int row = 0; row < radius; ++row) {
        const double dy = radius - row - 0.5;
        const int edge = (int)lround(radius - sqrt(radius * radius - dy * dy));
        menu_fill_button_band(cpu, graphics, left + edge, inset + row, face_w - 2 * edge, 1, icon);
        menu_fill_button_band(cpu, graphics, left + edge, inset + face_h - row - 1, face_w - 2 * edge, 1, icon);
    }
    memcpy(color, original, sizeof original);
}

static void menu_draw_button_icon(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    if (startup_current_thread(cpu) == &startup.main_thread && startup.menu_button_drawing == x[0] &&
        !menu_legal_button(cpu, x[0]))
        menu_draw_focus_face(cpu, x[0], x[1]);
    ((void (*)(void *, unsigned long long))startup.menu_native_button_icon)(cpu, pc);
}

static bool menu_boost_focused(void *cpu, uint64_t widget)
{
    return widget && widget == startup.menu_face_widget && menu_has_type(cpu, widget, BUTTON_BOOST_TYPE) &&
           !menu_flag(cpu, widget, MENU_WIDGET_DISABLED) &&
           !(menu_flag(cpu, widget, BUTTON_ROCK_OVER) && menu_flag(cpu, widget, BUTTON_ROCK_DOWN));
}

static void menu_draw_boost_focus(void *cpu)
{
    const auto *x = cpu_x(cpu);
    if (x[30] != kGuestModules[2].base + BUTTON_ROCK_LABEL_RETURN || !x[1] || !x[3] ||
        !menu_boost_focused(cpu, x[20])) return;
    // Boost shares the Let's Rock background and label renderer. Its label color is a stack copy.
    menu_draw_focus_face(cpu, x[20], x[1]);
    const int32_t selected_rgb[] = {255, 243, 181};
    memcpy(startup_host_ptr(cpu, x[3]), selected_rgb, sizeof selected_rgb);
}

static void menu_draw_button_text(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    const uint64_t label = x[0];
    const uint64_t caller = x[30] - kGuestModules[2].base;
    const bool main = startup_current_thread(cpu) == &startup.main_thread;
    if (main && startup.coop_dropout_drawing &&
        (caller == BUTTON_LABEL_RETURN || caller == BUTTON_PART_LABEL_RETURN)) {
        const uint64_t graphics = x[1], return_pc = x[30];
        const uint64_t description = menu_read_pointer(cpu, label + INLINE_TEXT_DESCRIPTION);
        const unsigned long long args[] = {label};
        if (description && menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) {
            const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
            const auto font = menu_read_pointer(cpu, description + INLINE_TEXT_DESCRIPTION_FONT);
            constexpr gameplay_advice_instruction text{{}, U"Drop Out", GAME_MENU_BUTTONS, {}};
            if (layout.address && font && menu_inline_advice_text(cpu, font, graphics, description + INLINE_TEXT_COLOR,
                                                                  layout.ink, text)) {
                cpu_u64(cpu, SNX_CPU_PC, return_pc);
                return;
            }
        }
    }
    if (main && map_picker_countdown(cpu, label, x[1], caller)) {
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    const bool inline_label = main &&
        (caller == BUTTON_LABEL_RETURN || caller == BUTTON_PART_LABEL_RETURN);
    float shift = 0;
    const auto art = inline_label ? menu_inline_button_label(cpu, startup.menu_inline_button_drawing,
                                                             label, x[1], shift) : game_menu_inline_glyph{};
    const uint64_t graphics = x[1];
    const uint64_t drawing = main ? startup.menu_button_drawing : 0;
    const uint64_t parent = drawing ? menu_read_pointer(cpu, drawing + MENU_WIDGET_PARENT) : 0;
    const bool profile = drawing && menu_has_type(cpu, parent, MENU_TITLE_TYPE) &&
        menu_read_int(cpu, drawing + MENU_BUTTON_ID) == 5;
    const bool selected = drawing && !profile &&
        (caller == BUTTON_LABEL_RETURN || caller == BUTTON_PART_LABEL_RETURN || caller == BUTTON_PRICE_LABEL_RETURN);
    const uint64_t boost = main && caller == BUTTON_BOOST_PRICE_RETURN ? startup.menu_face_widget : 0;
    const bool boost_price = menu_boost_focused(cpu, boost) && label == menu_read_pointer(cpu, boost + BUTTON_BOOST_PRICE);
    const bool volume = main && label && label == startup.menu_pause_volume_label;
    const bool focused = selected || boost_price || volume;
    const bool legal = selected && menu_legal_button(cpu, drawing);
    uint64_t layout = focused ? menu_read_pointer(cpu, label + BUTTON_TEXT_LAYOUT) : 0;
    if (focused && !layout) {
        const unsigned long long args[] = {label};
        if (menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1))
            layout = menu_read_pointer(cpu, label + BUTTON_TEXT_LAYOUT);
    }
    uint32_t saved = 0;
    if (layout) {
        auto *tint = (uint32_t *)startup_host_ptr(cpu, layout + BUTTON_LAYOUT_TINT);
        saved = *tint;
        *tint = (saved & 0xff000000u) | (legal ? 0x00ffffffu : 0x00fff3b5u);
    }
    float translation = 0;
    if (art.kind) {
        auto *offset = (float *)startup_host_ptr(cpu, graphics + INLINE_GRAPHICS_TRANSLATION);
        translation = *offset;
        *offset = translation + shift;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_button_text)(cpu, pc);
    if (art.kind) {
        *(float *)startup_host_ptr(cpu, graphics + INLINE_GRAPHICS_TRANSLATION) = translation;
        startup.menu_inline_drawn = art;
    }
    if (layout && menu_read_pointer(cpu, label + BUTTON_TEXT_LAYOUT) == layout)
        *(uint32_t *)startup_host_ptr(cpu, layout + BUTTON_LAYOUT_TINT) = saved;
}

static void startup_set_button_focus_drawing(bool install)
{
    const uint64_t base = kGuestModules[2].base;
    if (!startup.menu_layout_supported || !startup_has_code(base + MENU_GRAPHICS_FILL_RECT) ||
        !startup_has_code(base + BUTTON_DRAW) || !startup_has_code(base + BUTTON_DRAW_ICON) ||
        !startup_has_code(base + BUTTON_DRAW_TEXT)) return;
    menu_set_guest_hook(base + BUTTON_DRAW, (void *)menu_draw_button, &startup.menu_native_button_draw, install);
    menu_set_guest_hook(base + BUTTON_DRAW_ICON, (void *)menu_draw_button_icon, &startup.menu_native_button_icon, install);
    menu_set_guest_hook(base + BUTTON_DRAW_TEXT, (void *)menu_draw_button_text, &startup.menu_native_button_text, install);
    menu_set_guest_hook(base + BUTTON_BACKGROUND_DRAW, (void *)menu_draw_button_background,
                        &startup.menu_native_button_background, install);
}

#endif
