/* Render the event picker with the guest's dialog assets and live event widgets. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_MAP_EVENT_PICKER_H
#define PVZ2_GUEST_MAP_EVENT_PICKER_H

#include <vector>

enum {
    MAP_PICKER_EVENT_DRAW = 0x5e7294, MAP_PICKER_WIDGET_ORIGIN = 0x5bdd40,
    MAP_PICKER_IMAGE = 0x5e7aa4, MAP_PICKER_DRAW_IMAGE = 0x1550598,
    MAP_PICKER_FRAME = 0x258f988, MAP_PICKER_BORDER = 0x258f960,
    MAP_PICKER_CLOSE = 0x256aca8,
    MAP_PICKER_PUSH = 0x154e9ac, MAP_PICKER_POP = 0x154eb48,
};

static void *map_picker_native_event_draw, *map_picker_native_origin;
static uint64_t map_picker_drawing_widget;
static game_menu_rect map_picker_widget_transform;
static game_menu_rect map_picker_drawing_card;

static bool map_picker_countdown(void *cpu, uint64_t label, uint64_t graphics, uint64_t caller)
{
    if (!startup.map_events_owner || caller != 0x5e75bc) return false;
    if (!map_picker_drawing_widget) return true;
    const unsigned long long args[] = {label};
    if (!menu_inline_call(cpu, INLINE_TEXT_ENSURE_LAYOUT, args, 1)) return false;
    const auto layout = menu_inline_measure_layout(cpu, menu_read_pointer(cpu, label + INLINE_TEXT_CACHE));
    if (!layout.address) return false;
    const size_t bytes = layout.count * 3 * INLINE_VERTEX_STRIDE;
    std::vector<char> saved(layout.vertices, layout.vertices + bytes);
    const auto &card = map_picker_drawing_card;
    const float scale = fminf(card.w * 0.84f / layout.ink.w, card.h * 0.15f / layout.ink.h);
    const float left = card.x + (card.w - layout.ink.w * scale) * 0.5f;
    const float top = card.y + card.h * 0.68f;
    for (unsigned i = 0; i < layout.count * 3; ++i) {
        auto *point = (float *)(layout.vertices + i * INLINE_VERTEX_STRIDE);
        point[0] = left + (point[0] - layout.ink.x) * scale;
        point[1] = top + (point[1] - layout.ink.y) * scale;
    }
    float saved_transform[6];
    auto *transform = startup_host_ptr(cpu, graphics + MENU_GRAPHICS_OFFSET);
    memcpy(saved_transform, transform, sizeof saved_transform);
    const float identity[] = {0, 0, 1, 1, 0, 0};
    memcpy(transform, identity, sizeof identity);
    const bool drawn = menu_inline_draw_layout(cpu, layout.address, graphics);
    memcpy(transform, saved_transform, sizeof saved_transform);
    memcpy(layout.vertices, saved.data(), bytes);
    return drawn;
}

static void map_picker_origin(void *cpu, unsigned long long pc)
{
    auto *x = cpu_x(cpu);
    if (map_picker_drawing_widget && x[0] == map_picker_drawing_widget &&
        startup_current_thread(cpu) == &startup.main_thread) {
        const auto &t = map_picker_widget_transform;
        const float transform[] = {t.x, t.y, t.w, t.w, 0, 0};
        memcpy(startup_host_ptr(cpu, x[1] + MENU_GRAPHICS_OFFSET), transform, sizeof transform);
        cpu_u64(cpu, SNX_CPU_PC, x[30]);
        return;
    }
    ((void (*)(void *, unsigned long long))map_picker_native_origin)(cpu, pc);
}

static void map_picker_panel(void *cpu, uint64_t graphics, unsigned resource, game_menu_rect rect)
{
    const unsigned long long image_args[] = {kGuestModules[2].base + resource};
    unsigned long long image = 0;
    if (!menu_inline_call(cpu, MAP_PICKER_IMAGE, image_args, 1, &image) || !image) return;
    unsigned long long atlas = 0;
    if (!menu_inline_call(cpu, GAME_HUD_ATLAS_IMAGE, image_args, 1, &atlas) || !atlas) return;
    int32_t source[4]{};
    const unsigned long long cell_args[] = {atlas, 0};
    const uint64_t cell = kGuestModules[2].base + 0x152365c;
    if (startup_guest_callback_args(cpu, cell, cell_args, 2, nullptr,
                                    startup_guest_ptr(cpu, source), nullptr)) return;
    const int32_t bounds[] = {(int32_t)rect.x, (int32_t)rect.y, (int32_t)rect.w, (int32_t)rect.h};
    const unsigned long long args[] = {graphics, image, startup_guest_ptr(cpu, bounds), startup_guest_ptr(cpu, source)};
    menu_inline_call(cpu, MAP_PICKER_DRAW_IMAGE, args, 4);
}

static void map_picker_widget(void *cpu, uint64_t graphics, uint64_t widget,
                              game_menu_rect native_bounds, game_menu_rect card)
{
    if (!widget || native_bounds.w <= 0 || native_bounds.h <= 0) return;
    // Keep one uniform scale for the animation, its gold rim, and the entire countdown.
    const float scale = fminf(card.w / (native_bounds.w * 1.6f), card.h / (native_bounds.h * 1.6f));
    map_picker_drawing_widget = widget;
    map_picker_drawing_card = card;
    map_picker_widget_transform = {
        (card.x + (card.w - native_bounds.w * 1.5f * scale) * 0.5f) / scale,
        (card.y + (card.h - native_bounds.h * 1.5f * scale) * 0.5f) / scale, scale, scale};
    const uint64_t draw = menu_read_pointer(cpu, menu_read_pointer(cpu, widget) + 0x68);
    const unsigned long long args[] = {widget, graphics};
    if (startup_has_code(draw)) startup_guest_callback(cpu, draw, args, 2);
    map_picker_drawing_widget = 0;
}

static void map_picker_dialog_frame(void *cpu, uint64_t graphics, game_menu_rect frame)
{
    map_picker_panel(cpu, graphics, MAP_PICKER_FRAME, frame);
    const uint64_t scale = menu_read_pointer(cpu, menu_read_pointer(cpu, kGuestModules[2].base + MENU_UI_SCALE_SLOT));
    const auto metric = [&](int value) {
        const unsigned long long args[] = {scale, (unsigned)value};
        unsigned long long result = 0;
        menu_inline_call(cpu, 0x6d0e74, args, 2, &result);
        return (int32_t)result;
    };
    // Match PVZ2DialogPane's overlay, including its authored border overhang.
    const int32_t border[] = {(int32_t)frame.x + metric(-13), (int32_t)frame.y + metric(-9),
        (int32_t)frame.w + metric(26), (int32_t)frame.h + metric(23)};
    const unsigned long long image_args[] = {kGuestModules[2].base + MAP_PICKER_BORDER};
    unsigned long long image = 0;
    if (menu_inline_call(cpu, MAP_PICKER_IMAGE, image_args, 1, &image) && image) {
        const unsigned long long args[] = {graphics, startup_guest_ptr(cpu, border), image};
        menu_inline_call(cpu, 0x155e748, args, 3);
    }
}

static void map_picker_draw(void *cpu, uint64_t graphics, const game_menu_view &view)
{
    int32_t source[4], dest[4];
    memcpy(source, startup_host_ptr(cpu, view.manager + MENU_MANAGER_UI_RECT), sizeof source);
    memcpy(dest, startup_host_ptr(cpu, view.manager + MENU_MANAGER_SURFACE_RECT), sizeof dest);
    if (source[2] <= 0 || source[3] <= 0 || dest[2] <= 0 || dest[3] <= 0) return;
    const auto to_guest = [&](game_menu_rect r) {
        const float sx = (float)source[2] / dest[2], sy = (float)source[3] / dest[3];
        return game_menu_rect{source[0] + (r.x - dest[0]) * sx, source[1] + (r.y - dest[1]) * sy,
                              r.w * sx, r.h * sy};
    };
    const auto layout = game_map_layout_events(view.surface, view.map_events.count);
    const auto frame = to_guest(layout.frame);
    const unsigned long long graphics_args[] = {graphics};
    if (!menu_inline_call(cpu, MAP_PICKER_PUSH, graphics_args, 1)) return;
    const float transform[] = {0, 0, 1, 1, 0, 0};
    memcpy(startup_host_ptr(cpu, graphics + MENU_GRAPHICS_OFFSET), transform, sizeof transform);
    memcpy(startup_host_ptr(cpu, graphics + MENU_GRAPHICS_CLIP), source, sizeof source);
    const int32_t dim[] = {0, 0, 0, 170};
    memcpy(startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLOR), dim, sizeof dim);
    const unsigned long long fill_args[] = {graphics, (unsigned)source[0], (unsigned)source[1],
                                           (unsigned)source[2], (unsigned)source[3]};
    menu_inline_call(cpu, MENU_GRAPHICS_FILL_RECT, fill_args, 5);
    const int32_t white[] = {255, 255, 255, 255};
    memcpy(startup_host_ptr(cpu, graphics + MENU_GRAPHICS_COLOR), white, sizeof white);
    map_picker_dialog_frame(cpu, graphics, frame);

    const unsigned long long font_args[] = {
        menu_read_pointer(cpu, menu_read_pointer(cpu, kGuestModules[2].base + 0x250ffc0))};
    unsigned long long font = 0;
    if (menu_inline_call(cpu, 0x78dc64, font_args, 1, &font) && font) {
        const uint64_t text[] = {33, 12, startup_guest_ptr(cpu, U"Select Event")};
        const int32_t yellow[] = {255, 243, 150, 255};
        const unsigned long long args[] = {font, graphics, startup_guest_ptr(cpu, text), 1,
                                           startup_guest_ptr(cpu, yellow), 0};
        const float positions[] = {frame.x + frame.w * 0.1f, frame.y + frame.h * 0.20f, frame.w * 0.8f};
        menu_inline_call(cpu, 0x16b3a3c, args, 6, nullptr, positions, 3);
    }
    for (unsigned i = 0; i < view.map_events.count; ++i) {
        const auto &event = view.map_events.entries[i];
        map_picker_widget(cpu, graphics, event.widget, to_guest(event.bounds), to_guest(layout.cards[i]));
    }
    map_picker_panel(cpu, graphics, MAP_PICKER_CLOSE, to_guest(layout.close));
    menu_inline_call(cpu, MAP_PICKER_POP, graphics_args, 1);
}

static void map_picker_event_draw(void *cpu, unsigned long long pc)
{
    const auto *x = cpu_x(cpu);
    const uint64_t widget = x[0], graphics = x[1], continuation = x[30];
    if (startup.map_events_owner && !map_picker_drawing_widget && graphics &&
        startup_current_thread(cpu) == &startup.main_thread) {
        game_menu_view view{};
        startup_capture_main_menu(cpu, &view);
        if (view.map_events.open && view.map_events.count) {
            if (view.map_events.entries[view.map_events.count - 1].widget == widget)
                map_picker_draw(cpu, graphics, view);
            cpu_u64(cpu, SNX_CPU_PC, continuation);
            return;
        }
    }
    ((void (*)(void *, unsigned long long))map_picker_native_event_draw)(cpu, pc);
}

static void startup_set_map_picker_drawing(bool install)
{
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + MAP_PICKER_EVENT_DRAW, (void *)map_picker_event_draw,
                        &map_picker_native_event_draw, install);
    menu_set_guest_hook(kGuestModules[2].base + MAP_PICKER_WIDGET_ORIGIN, (void *)map_picker_origin,
                        &map_picker_native_origin, install);
}

#endif
