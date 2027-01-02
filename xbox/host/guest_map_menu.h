/* Universe and level-map controller adapter for the pinned guest. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_MAP_MENU_H
#define PVZ2_GUEST_MAP_MENU_H

#include <string_view>

enum {
    MAP_APP_MANAGER = 0x380, MAP_APP_PREVIEW = 0xad0,
    MAP_UNIVERSE_WIDGET_TYPE = 0x239a3e0, MAP_LEVEL_WIDGET_TYPE = 0x239b130,
    MAP_PREVIEW_TYPE = 0x2426e10, MAP_UNIVERSE_WIDGET = 0x10,
    MAP_UNIVERSE_STATE = 0xe0, MAP_UNIVERSE_READY = 2, MAP_UNIVERSE_AREA = 0x228, MAP_UNIVERSE_SCROLL = 0x230,
    MAP_UNIVERSE_SNAPPER = 0x260, MAP_SNAP_NODES = 8, MAP_SNAP_SELECTED = 0x20,
    MAP_WORLD_TYPE = 0x23c1450, MAP_CLUSTER_TYPE = 0x249e380, MAP_WORLD_FLAGS = 0x190,
    MAP_SELECT_WORLD = 0x797c34, MAP_SNAP_WORLD = 0x12b2b7c,
    MAP_WORLD_DRAW = 0xa1ff3c, MAP_WORLD_DETAILS_LABEL_RETURN = 0xa21068,
    MAP_WORLD_UNLOCKED = 1u << 1, MAP_WORLD_NO_DETAILS = 1u << 2,
    MAP_HUD_TOUCH_BOUNDS = 0x5c1788, MAP_HUD_TOUCH_STYLE = 0x50,
    MAP_HUD_FLAGS = 0x90, MAP_HUD_ACCEPTS_TOUCH = 1u << 2,
    MAP_CLOSE_PREVIEW = 0x941800,
    MAP_LEVEL_DATA_SLOT = 0x25947e8, MAP_LEVEL_DATA_TYPE = 0x24312c0,
    MAP_LEVEL_STATE = 0xc0, MAP_LEVEL_READY = 4, MAP_LEVEL_CAMERA = 0x1f8,
    MAP_LEVEL_CAMERA_MIN = 0x200, MAP_LEVEL_CAMERA_RANGE = 0x208, MAP_LEVEL_TRANSFORM = 0x308,
    MAP_LEVEL_INPUT_READY = 0x337, MAP_LEVEL_TRANSITION = 0x438,
    MAP_NO_TRANSITION_VALUE = 0x1b8d218,
    MAP_LEVEL_NODE_SIZE = 0x180, MAP_LEVEL_NODE_POSITION = 8,
    MAP_LEVEL_NODE_KIND = 0x14, MAP_LEVEL_NODE_FIRST_PLAYABLE = 1, MAP_LEVEL_NODE_LAST_PLAYABLE = 4,
    MAP_LEVEL_NODE_VISIBLE = 0x170, MAP_LEVEL_NODE_UNLOCKED = 0x171,
    MAP_LEVEL_NODE_PLAYABLE = 0x172,
    MAP_LEVEL_POPUP = 0x278, MAP_POPUP_TYPE = 0x239af70, MAP_POPUP_BOUNDS = 0x1c,
    MAP_POPUP_OPEN = 0x48, MAP_POPUP_BUTTON = 0xe8, MAP_POPUP_BUTTON_TYPE = 0x24e1380,
    MAP_VIEW_IN_ALMANAC_KEY = 0x1ba8838, MAP_ALMANAC_LABEL_RETURN = 0x7a22a4,
    MAP_EVENT_BAR_TYPE = 0x24cb520, MAP_EVENT_BAR_ACTIVE = 0x1ea, MAP_EVENT_PLAY_BUTTON = 0x1f8,
    MAP_EVENT_REPLAY_COST = 0x200, MAP_EVENT_BUTTON_TEXT = 0x168,
    MAP_PLAY_NOW_KEY = 0x1c3b204, MAP_RESUME_EVENT_KEY = 0x1c3b26c,
    MAP_TRANSLATE = 0x14a2f54, MAP_FREE_TEXT = 0x531570,
    MAP_LOCALE_MANAGER_SLOT = 0x25110e0, MAP_LOCALE_TREE_ROOT = 0x758,
    MAP_EVENT_BUTTON_TYPE = 0x237a730,
};

static unsigned map_vector_size(void *cpu, uint64_t vector, unsigned stride, unsigned limit, uint64_t *first)
{
    *first = menu_read_pointer(cpu, vector);
    const uint64_t end = menu_read_pointer(cpu, vector + 8);
    if (!*first || end < *first || (end - *first) % stride || (end - *first) / stride > limit) return 0;
    return (unsigned)((end - *first) / stride);
}

static uint64_t map_call_entry(unsigned offset)
{
    const uint64_t entry = kGuestModules[2].base + offset;
    return startup_has_code(entry) ? entry : 0;
}

static uint64_t map_hud_widget(void *cpu, const char *name)
{
    if (!menu_read_pointer(cpu, kGuestModules[2].base + 0x256a0d8)) return 0;
    const size_t len = strlen(name);
    unsigned char short_key[24] = {0};
    const uint64_t long_key[] = { ((len + 1u + 15u) & ~15ull) | 1, len, startup_guest_ptr(cpu, name) };
    if (len < sizeof short_key - 1) {
        short_key[0] = (unsigned char)(2 * len);
        memcpy(short_key + 1, name, len);
    }
    const unsigned long long args[] = {startup_guest_ptr(cpu,
        len < sizeof short_key - 1 ? (const void *)short_key : (const void *)long_key)};
    return menu_query(cpu, 0x5beb44, args, 1);
}

static int map_hud_bounds(void *cpu, uint64_t widget, game_menu_rect *bounds, unsigned bounds_pc = MENU_UI_BOUNDS)
{
    const uint64_t entry = map_call_entry(bounds_pc);
    if (!entry) return 0;
    int32_t rect[4] = {0};
    const unsigned long long args[] = {widget};
    if (startup_guest_callback_args(cpu, entry, args, 1, NULL,
                                    startup_guest_ptr(cpu, rect), NULL) || rect[2] <= 0 || rect[3] <= 0) return 0;
    *bounds = {(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3]};
    return 1;
}

static void map_register_hud(game_menu_view *view, uint64_t widget, unsigned button,
                             game_menu_rect bounds, const int32_t *source, const int32_t *dest,
                             unsigned inline_glyph, bool inline_in_mouse_mode = false)
{
    if (bounds.w > source[2] || bounds.h > source[3]) return;
    game_menu_target target = {0};
    target.widget = widget;
    target.bounds = menu_surface_bounds(bounds, source, dest);
    target.button = button;
    target.enabled = 1;
    target.inline_glyph = inline_glyph;
    target.inline_in_mouse_mode = inline_in_mouse_mode;
    menu_register_control(view, target, view->surface);
}

static game_menu_rect map_hud_hit_bounds(void *cpu, uint64_t widget, game_menu_rect bounds,
                                        game_menu_rect surface, const int32_t *source, const int32_t *dest)
{
    const auto hit = game_menu_clip(menu_surface_bounds(bounds, source, dest), surface);
    if (hit.w < 1 || hit.h < 1) return {};
    // Check the same point the controller will tap, including any clipped edges.
    const int x = (int)(hit.x + hit.w * 0.5f), y = (int)(hit.y + hit.h * 0.5f);
    const unsigned long long args[] = {widget,
        (uint32_t)((x - dest[0]) * source[2] / dest[2] + source[0]),
        (uint32_t)((y - dest[1]) * source[3] / dest[3] + source[1])};
    return (menu_query(cpu, MENU_UI_HIT_TEST, args, 3) & 1) ? hit : game_menu_rect{};
}

static void map_capture_hud(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest,
                            unsigned anchor, unsigned mask = (1u << GAME_MENU_BUTTONS) - 1)
{
    static const struct { const char *name; unsigned type, button; } controls[] = {
        {"UIWorldMapBackButton", 0x23c4df0, GAME_MENU_B},
        {"UIWorldMapSettingsButton", 0x23aedb8, GAME_MENU_MENU},
        {"UIWorldMapAlmanacButton", 0x241b810, GAME_MENU_LB},
        {"UIWorldMapMiniGameButton", 0x242bc80, GAME_MENU_LT},
        {"UIWorldMapZenGardenButton", 0x23927f0, GAME_MENU_RB},
        {"UIWorldMapStoreButton", 0x23be580, GAME_MENU_VIEW},
        {"UIWorldMapQuestButton", MENU_QUEST_SHORTCUT_TYPE, GAME_MENU_X},
    };
    for (unsigned i = 0; i < sizeof controls / sizeof *controls; ++i) {
        const auto &control = controls[i];
        if (!(mask & (1u << control.button))) continue;
        const uint64_t widget = map_hud_widget(cpu, control.name);
        if (!menu_has_type(cpu, widget, control.type) ||
            !(menu_read_int(cpu, widget + MAP_HUD_FLAGS) & MAP_HUD_ACCEPTS_TOUCH)) continue;
        game_menu_rect art;
        if (!map_hud_bounds(cpu, widget, &art)) continue;
        auto hit = map_hud_hit_bounds(cpu, widget, art, view->surface, source, dest);
        if (!hit.w) {
            game_menu_rect touch;
            // The native touch bounds routine expects its style handle to resolve.
            if (!menu_reflected_object(cpu, widget + MAP_HUD_TOUCH_STYLE) ||
                !map_hud_bounds(cpu, widget, &touch, MAP_HUD_TOUCH_BOUNDS)) continue;
            hit = map_hud_hit_bounds(cpu, widget, touch, view->surface, source, dest);
            if (!hit.w) continue;
        }
        game_menu_target target = {};
        target.widget = widget;
        target.bounds = hit;
        target.anchor_bounds = menu_surface_bounds(art, source, dest);
        target.button = control.button;
        target.anchor = control.button == GAME_MENU_VIEW ? GAME_MENU_STORE_PROMPT : anchor;
        target.enabled = 1;
        menu_register_control(view, target, view->surface);
    }
}

struct map_label_cache {
    uint64_t catalog, widget;
    char32_t text[96];
    size_t length;
    bool matches;
};

static struct {
    map_label_cache play, resume, almanac;
} map_labels;

static std::u32string_view map_label_text(void *cpu, uint64_t address)
{
    const auto *object = (const uint8_t *)startup_host_ptr(cpu, address);
    const bool heap = (object[0] & 1) != 0;
    const uint64_t count = heap ? menu_read_pointer(cpu, address + 8) : object[0] >> 1;
    if (!count || count > (heap ? _countof(map_labels.play.text) : 4)) return {};
    if (!heap) return {(const char32_t *)(object + 4), (size_t)count};
    const uint64_t data = menu_read_pointer(cpu, address + 16);
    return data ? std::u32string_view((const char32_t *)startup_host_ptr(cpu, data), (size_t)count) :
                  std::u32string_view{};
}

static bool map_label_matches(void *cpu, uint64_t button, unsigned key, map_label_cache &cached)
{
    const auto label = map_label_text(cpu, button + MAP_EVENT_BUTTON_TEXT);
    if (label.empty()) return false;
    const uint64_t base = kGuestModules[2].base;
    const uint64_t manager = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MAP_LOCALE_MANAGER_SLOT));
    const uint64_t catalog = manager ? menu_read_pointer(cpu, manager + MAP_LOCALE_TREE_ROOT) : 0;
    if (!catalog) return false;

    if (cached.catalog == catalog && cached.widget == button &&
        label == std::u32string_view(cached.text, cached.length)) return cached.matches;

    const uint64_t translate = map_call_entry(MAP_TRANSLATE), free_text = map_call_entry(MAP_FREE_TEXT);
    if (!translate || !free_text) return false;
    alignas(16) uint64_t translated[3] = {};
    const unsigned long long args[] = {base + key};
    const uint64_t result = startup_guest_ptr(cpu, translated);
    const bool translated_ok = !startup_guest_callback_args(cpu, translate, args, 1, nullptr, result, nullptr);
    const bool matches = translated_ok && label == map_label_text(cpu, result);
    if (translated[0] & 1) {
        const unsigned long long free_args[] = {translated[2]};
        startup_guest_callback(cpu, free_text, free_args, 1);
    }
    if (!translated_ok) return false;
    cached.catalog = catalog;
    cached.widget = button;
    cached.length = label.size();
    memcpy(cached.text, label.data(), label.size() * sizeof(char32_t));
    cached.matches = matches;
    return matches;
}

static void menu_fit_inline_button(void *cpu, uint64_t button, float available_width,
                                   unsigned glyph, bool keep_right);

static bool menu_inline_mouse_mode()
{
    return startup.input.menu_pad.mouse_mode && !startup.input.keyboard_prompts;
}

static void map_capture_play_event(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t bar = map_hud_widget(cpu, "UIWorldMapEventBar");
    if (!menu_has_type(cpu, bar, MAP_EVENT_BAR_TYPE) || !menu_flag(cpu, bar, MAP_EVENT_BAR_ACTIVE)) return;
    const uint64_t button = menu_read_pointer(cpu, bar + MAP_EVENT_PLAY_BUTTON);
    if (!menu_has_type(cpu, button, MENU_BUTTON_TYPE) || !menu_flag(cpu, button, MENU_WIDGET_VISIBLE) ||
        menu_flag(cpu, button, MENU_WIDGET_DISABLED)) return;
    game_menu_rect origin;
    if (!map_hud_bounds(cpu, bar, &origin)) return;
    const bool resume = map_label_matches(cpu, button, MAP_RESUME_EVENT_KEY, map_labels.resume);
    if (resume && (game_controller_prompts(startup.input) || menu_inline_mouse_mode())) {
        // Keep the right edge clear of the event title and description.
        const int x = menu_read_int(cpu, button + MENU_WIDGET_BOUNDS);
        const int width = menu_read_int(cpu, button + MENU_WIDGET_BOUNDS + 8);
        const int height = menu_read_int(cpu, button + MENU_WIDGET_BOUNDS + 12);
        if (x > 0 && height > 0)
            menu_fit_inline_button(cpu, button, width + fminf((float)x, height * 0.25f), GAME_MENU_Y, true);
    }
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, button + MENU_WIDGET_BOUNDS), sizeof rect);
    if (rect[2] <= 0 || rect[3] <= 0) return;
    const game_menu_rect bounds = {origin.x + rect[0], origin.y + rect[1], (float)rect[2], (float)rect[3]};
    const bool play = !menu_read_int(cpu, bar + MAP_EVENT_REPLAY_COST) &&
                      map_label_matches(cpu, button, MAP_PLAY_NOW_KEY, map_labels.play);
    const unsigned placement = (resume || play) ?
        GAME_MENU_INLINE_BUTTON : GAME_MENU_INLINE_NONE;
    map_register_hud(view, button, GAME_MENU_Y, bounds, source, dest, placement, resume || play);
}

static void map_dismiss_popup(void *cpu, uint64_t popup)
{
    // The native dismiss routine clears this byte.
    *static_cast<uint8_t *>(startup_host_ptr(cpu, popup + MAP_POPUP_OPEN)) = 0;
    startup.level_map_confirm = 0;
    startup.menu_activity = 1;
}

static void map_capture_popup(void *cpu, game_menu_view *view, uint64_t map,
                              const int32_t *source, const int32_t *dest)
{
    const uint64_t popup = view->map_popup;
    if (!popup) return;
    game_menu_rect map_bounds;
    if (!menu_widget_rect(cpu, map, view->manager, &map_bounds)) return;
    // The popup draws in map coordinates with the native camera translation removed.
    const float x = map_bounds.x - view->camera[0], y = map_bounds.y - view->camera[1];
    int32_t rect[4];
    memcpy(rect, startup_host_ptr(cpu, popup + MAP_POPUP_BOUNDS), sizeof rect);
    const auto body = menu_surface_bounds({x + rect[0], y + rect[1], (float)rect[2], (float)rect[3]}, source, dest);
    if (body.w <= 0 || body.h <= 0) return;
    for (unsigned i = 0; i < view->row_count; ++i) view->rows[i].foreground[0] = {body, 0};

    const uint64_t button = menu_read_pointer(cpu, popup + MAP_POPUP_BUTTON);
    if (!menu_has_type(cpu, button, MAP_POPUP_BUTTON_TYPE) || !menu_flag(cpu, button, MENU_WIDGET_VISIBLE) ||
        !map_label_matches(cpu, button, MAP_VIEW_IN_ALMANAC_KEY, map_labels.almanac)) return;
    auto &notice = view->inline_notice;
    notice.widget = button;
    notice.inline_widget = popup;
    notice.bounds = body;
    notice.button = GAME_MENU_A;
    notice.inline_glyph = GAME_MENU_INLINE_MAP_ALMANAC;
    notice.enabled = 1;

    // The popup lays out the button during its draw. Route A through the same
    // touch path as pointer input once that rectangle is on screen.
    memcpy(rect, startup_host_ptr(cpu, button + MENU_WIDGET_BOUNDS), sizeof rect);
    game_menu_target action{};
    action.widget = button;
    action.bounds = menu_surface_bounds({x + rect[0], y + rect[1], (float)rect[2], (float)rect[3]}, source, dest);
    action.button = GAME_MENU_A;
    action.enabled = rect[2] > 0 && rect[3] > 0 && game_menu_contains(body, action.bounds);
    action.hide_prompt = 1;
    menu_register_control(view, action, view->surface);
}

static void map_capture_events(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    auto &events = view->map_events;
    constexpr const char *buttons[] = {"UIWorldMapThymedEventButton1", "UIWorldMapThymedEventButton2",
                                       "UIWorldMapThymedEventButton3"};
    static_assert(_countof(buttons) == GAME_MAP_EVENT_LIMIT);
    for (const char *name : buttons) {
        const uint64_t widget = map_hud_widget(cpu, name);
        game_menu_rect icon{};
        if (!menu_has_type(cpu, widget, MAP_EVENT_BUTTON_TYPE) || !map_hud_bounds(cpu, widget, &icon)) continue;
        const unsigned long long args[] = {widget, (uint32_t)(icon.x + icon.w * 0.5f),
                                                    (uint32_t)(icon.y + icon.h * 0.5f)};
        if (!(menu_query(cpu, MENU_UI_HIT_TEST, args, 3) & 1)) continue;
        const auto hit = menu_surface_bounds(icon, source, dest);
        if (!game_menu_contains(view->surface, hit)) continue;
        auto &event = events.entries[events.count++];
        event.widget = widget;
        event.hit_x = (int)(hit.x + hit.w * 0.5f);
        event.hit_y = (int)(hit.y + hit.h * 0.5f);
        if (widget == startup.map_event_selected) events.selected = events.count - 1;
    }
    if (events.count && view->owner == startup.map_events_owner) {
        events.open = true;
        view->screen = "select-event";
        view->input_owner = view->owner + 1; // Keep held map inputs outside the picker.
        view->modal = 1;
        view->target_count = 0;
        view->row_count = 0;
        view->corner_focus = 0;
        view->inline_notice = {};
    }
}

static void map_capture_worlds(void *cpu, game_menu_view *view, uint64_t universe,
                               const int32_t *source, const int32_t *dest)
{
    const uint64_t snapper = universe + MAP_UNIVERSE_SNAPPER;
    uint64_t nodes;
    const unsigned count = map_vector_size(cpu, snapper + MAP_SNAP_NODES, 8, GAME_MENU_ROWS, &nodes);
    const uint64_t selected = menu_read_pointer(cpu, snapper + MAP_SNAP_SELECTED);
    view->map_scroller = menu_read_pointer(cpu, universe + MAP_UNIVERSE_SCROLL);
    if (!count || !selected || !menu_has_type(cpu, view->map_scroller, MENU_SCROLL_PVZ2_TYPE)) return;
    view->map = GAME_MENU_MAP_WORLDS;
    view->preferred_row = selected;
    view->viewport = view->surface;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t node = menu_read_pointer(cpu, nodes + 8 * i);
        auto &row = view->rows[i];
        if (menu_has_type(cpu, node, MAP_WORLD_TYPE) || menu_has_type(cpu, node, MAP_CLUSTER_TYPE)) row.id = node;
    }
    view->row_count = count;
    if (game_menu_row_index(view, selected) == count || menu_flag(cpu, selected, MENU_WIDGET_DISABLED)) return;
    game_menu_target select = {0};
    select.widget = selected;
    select.action_pc = map_call_entry(MAP_SELECT_WORLD);
    select.action_argument = selected;
    select.listener = universe;
    select.button = GAME_MENU_A;
    select.enabled = select.action_pc != 0;
    view->targets[view->target_count++] = select;

    // Unlocked worlds draw Review below their progress counter. Locked worlds draw Preview higher up.
    if (!menu_has_type(cpu, selected, MAP_WORLD_TYPE)) return;
    const unsigned flags = menu_read_int(cpu, selected + MAP_WORLD_FLAGS);
    if (flags & MAP_WORLD_NO_DETAILS) return;
    const uint64_t area = menu_read_pointer(cpu, universe + MAP_UNIVERSE_AREA);
    const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu,
        kGuestModules[2].base + MENU_UI_SCALE_SLOT));
    if (!area || !scale_source) return;
    const float scale = menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE);
    if (!(scale > 0)) return;
    int32_t node[4], scroll[2], content[2];
    memcpy(node, startup_host_ptr(cpu, selected + MENU_WIDGET_BOUNDS), sizeof node);
    memcpy(scroll, startup_host_ptr(cpu, view->map_scroller + MENU_WIDGET_BOUNDS), sizeof scroll);
    memcpy(content, startup_host_ptr(cpu, area + MENU_WIDGET_BOUNDS), sizeof content);
    const float width = 130 * scale;
    const game_menu_rect bounds = {
        (float)(node[0] + scroll[0] + content[0]) + (node[2] - width) * 0.5f,
        (float)(node[1] + scroll[1] + content[1]) + ((flags & MAP_WORLD_UNLOCKED) ? 400 : 352) * scale,
        width, 48 * scale,
    };
    map_register_hud(view, selected, GAME_MENU_Y, bounds, source, dest, GAME_MENU_INLINE_WORLD_DETAILS);
}

static void map_capture_level_nodes(void *cpu, game_menu_view *view, uint64_t nodes, unsigned count,
                                    float scale_x, float scale_y, float origin_x, float origin_y,
                                    const int32_t *source, const int32_t *dest)
{
    for (unsigned i = 0; i < count && view->row_count < GAME_MENU_ROWS; ++i) {
        const uint64_t node = nodes + i * MAP_LEVEL_NODE_SIZE;
        const int kind = menu_read_int(cpu, node + MAP_LEVEL_NODE_KIND);
        /* Native level and minigame hit targets share their record with background scenery. */
        if (!menu_flag(cpu, node, MAP_LEVEL_NODE_VISIBLE) ||
            kind < MAP_LEVEL_NODE_FIRST_PLAYABLE || kind > MAP_LEVEL_NODE_LAST_PLAYABLE) continue;
        const float x = origin_x + menu_read_float(cpu, node + MAP_LEVEL_NODE_POSITION) * scale_x;
        const float y = origin_y + menu_read_float(cpu, node + MAP_LEVEL_NODE_POSITION + 4) * scale_y;
        if (!isfinite(x) || !isfinite(y)) continue;
        game_menu_row row = {0};
        row.id = node;
        row.level = true;
        row.bounds = menu_surface_bounds({x - 80 * scale_x, y - 59 * scale_y, 160 * scale_x, 98 * scale_y},
                                         source, dest);
        row.action.widget = node;
        row.action.button = GAME_MENU_A;
        row.action.enabled = menu_flag(cpu, node, MAP_LEVEL_NODE_UNLOCKED) &&
                             (kind != 2 || menu_flag(cpu, node, MAP_LEVEL_NODE_PLAYABLE));
        row.action.bounds = menu_surface_bounds({x - 4, y - 4, 8, 8}, source, dest);
        row.action.hit_bounds = game_menu_clip(row.action.bounds, view->viewport);

        /* Map segments can supply nodes in separate arrays. Keep spatial order across them. */
        unsigned next = view->row_count++;
        while (next && view->rows[next - 1].bounds.x > row.bounds.x) {
            view->rows[next] = view->rows[next - 1];
            --next;
        }
        view->rows[next] = row;
    }
}

static void map_capture_levels(void *cpu, game_menu_view *view, uint64_t map,
                               const int32_t *source, const int32_t *dest)
{
    const uint64_t base = kGuestModules[2].base;
    const uint64_t list = menu_read_pointer(cpu, base + MAP_LEVEL_DATA_SLOT);
    const uint64_t transform = menu_read_pointer(cpu, map + MAP_LEVEL_TRANSFORM);
    const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
    if (!menu_has_type(cpu, list, MAP_LEVEL_DATA_TYPE) || !transform || !scale_source) return;
    const float game_scale = menu_read_float(cpu, scale_source + 0x980);
    const float scale_x = menu_read_float(cpu, transform + 0x10);
    const float scale_y = menu_read_float(cpu, transform + 0x14);
    if (!(game_scale > 0 && scale_x > 0 && scale_y > 0)) return;

    /* Invert the map's native hit test to project level nodes into the widget manager. */
    const float pivot_x = menu_read_float(cpu, transform + 0x18);
    const float pivot_y = menu_read_float(cpu, transform + 0x1c);
    for (unsigned axis = 0; axis < 2; ++axis) {
        view->camera[axis] = menu_read_float(cpu, map + MAP_LEVEL_CAMERA + 4 * axis);
        view->camera_min[axis] = (float)menu_read_int(cpu, map + MAP_LEVEL_CAMERA_MIN + 4 * axis);
        view->camera_max[axis] = view->camera_min[axis] + menu_read_int(cpu, map + MAP_LEVEL_CAMERA_RANGE + 4 * axis);
        view->camera_scale[axis] = (float)dest[2 + axis] / source[2 + axis];
        if (!isfinite(view->camera[axis]) || view->camera_max[axis] < view->camera_min[axis]) return;
    }
    const float origin_x = pivot_x * (1 - scale_x) - view->camera[0];
    const float origin_y = pivot_y * (1 - scale_y) - view->camera[1];
    uint64_t groups;
    const unsigned count = map_vector_size(cpu, list + 8, 8, GAME_MENU_ROWS, &groups);
    view->viewport = view->surface;
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t group = menu_read_pointer(cpu, groups + i * 8);
        const uint64_t widget = menu_read_pointer(cpu, group + 0xc0);
        if (!widget || !menu_flag(cpu, widget, MENU_WIDGET_VISIBLE)) continue;
        const unsigned node_arrays[] = {8, 0x20};
        for (unsigned offset : node_arrays) {
            uint64_t nodes;
            const unsigned size = map_vector_size(cpu, group + offset, MAP_LEVEL_NODE_SIZE, 1024, &nodes);
            map_capture_level_nodes(cpu, view, nodes, size, scale_x * game_scale, scale_y * game_scale,
                                    origin_x, origin_y, source, dest);
        }
    }
    view->map = GAME_MENU_MAP_LEVELS;
    view->corner_focus = 1;
}

static int menu_capture_world_preview(void *cpu, game_menu_view *view, uint64_t app, uint64_t modal,
                                      const int32_t *source, const int32_t *dest)
{
    const uint64_t preview = menu_read_pointer(cpu, app + MAP_APP_PREVIEW);
    if (!menu_has_type(cpu, preview, MAP_PREVIEW_TYPE)) return 0;
    const uint64_t prefab = menu_read_pointer(cpu, preview + 0xe8);
    if (modal && modal != preview) {
        const unsigned long long args[] = {prefab};
        if (!menu_has_type(cpu, prefab, MENU_HOT_FILE_TYPE) || modal != menu_query(cpu, MENU_HOT_ROOT_WIDGET, args, 1))
            return 0;
    }
    view->screen = "world-preview";
    view->owner = view->input_owner = preview;
    view->modal = 1;
    const uint64_t close = menu_hot_widget(cpu, prefab, "CloseButton");
    game_menu_target back = menu_dialog_close(cpu, view, close, source, dest);
    if (back.enabled) {
        menu_register_control(view, back, view->surface);
        if (view->target_count) return 1;
    }
    back.widget = preview;
    back.listener = app;
    back.action_pc = map_call_entry(MAP_CLOSE_PREVIEW);
    back.button = GAME_MENU_B;
    back.enabled = back.action_pc != 0;
    view->targets[view->target_count++] = back;
    return 1;
}

static void menu_capture_map(void *cpu, game_menu_view *view, const int32_t *source, const int32_t *dest)
{
    const uint64_t universe = menu_find_child(cpu, view->manager, MAP_UNIVERSE_WIDGET_TYPE, -1);
    const uint64_t level_map = menu_find_child(cpu, view->manager, MAP_LEVEL_WIDGET_TYPE, -1);
    if (universe && menu_read_int(cpu, universe - MAP_UNIVERSE_WIDGET + MAP_UNIVERSE_STATE) == MAP_UNIVERSE_READY) {
        view->screen = "world-map";
        view->owner = view->input_owner = universe - MAP_UNIVERSE_WIDGET;
        map_capture_hud(cpu, view, source, dest, GAME_MENU_HEADER);
        map_capture_worlds(cpu, view, view->owner, source, dest);
    } else if (level_map && !universe && menu_read_int(cpu, level_map + MAP_LEVEL_STATE) == MAP_LEVEL_READY) {
        view->screen = "level-select";
        view->owner = view->input_owner = level_map;
        const uint64_t popup = menu_read_pointer(cpu, level_map + MAP_LEVEL_POPUP);
        if (menu_has_type(cpu, popup, MAP_POPUP_TYPE) && menu_flag(cpu, popup, MAP_POPUP_OPEN))
            view->map_popup = popup;
        unsigned hud_mask = (1u << GAME_MENU_BUTTONS) - 1;
        if (view->map_popup) hud_mask &= ~(1u << GAME_MENU_B);
        map_capture_hud(cpu, view, source, dest, GAME_MENU_HEADER, hud_mask);
        if (menu_flag(cpu, level_map, MAP_LEVEL_INPUT_READY) &&
            menu_read_float(cpu, level_map + MAP_LEVEL_TRANSITION) ==
                menu_read_float(cpu, kGuestModules[2].base + MAP_NO_TRANSITION_VALUE)) {
            map_capture_levels(cpu, view, level_map, source, dest);
            if (view->map == GAME_MENU_MAP_LEVELS) map_capture_popup(cpu, view, level_map, source, dest);
            map_capture_play_event(cpu, view, source, dest);
        }
    }
    if (view->map) map_capture_events(cpu, view, source, dest);
}

static unsigned map_event_pointer_target(const game_map_event_layout &layout, unsigned count, int x, int y)
{
    const game_menu_rect point = {(float)x, (float)y, 1, 1};
    if (game_menu_contains(layout.close, point)) return GAME_MAP_EVENT_LIMIT + 1;
    for (unsigned i = 0; i < count; ++i)
        if (game_menu_contains(layout.cards[i], point)) return i + 1;
    return 0;
}

static int menu_update_map_events(const game_menu_view &view, game_menu_intent intent)
{
    const auto &events = view.map_events;
    unsigned selected = events.selected;
    if (intent.adjust < 0 && selected > 0) --selected;
    if (intent.adjust > 0 && selected + 1 < events.count) ++selected;

    const auto layout = game_map_layout_events(view.surface, events.count);
    if (startup.input.menu_mouse.active) {
        const unsigned hovered = map_event_pointer_target(layout, events.count,
            startup.input.menu_mouse.x, startup.input.menu_mouse.y);
        if (hovered && hovered <= events.count) selected = hovered - 1;
    }
    for (unsigned i = 0; i < startup.input.count; ++i) {
        const auto &input = startup.input.events[i];
        if (input.type == GAME_INPUT_KEY && input.action == GAME_KEY_BACK) intent.pressed |= 1u << GAME_MENU_B;
        if (input.type != GAME_INPUT_TOUCH) continue;
        const unsigned target = map_event_pointer_target(layout, events.count, input.x, input.y);
        if (input.action == GAME_TOUCH_DOWN) {
            startup.map_events_down = true;
            startup.map_event_pointer = target;
        } else if (input.action == GAME_TOUCH_CANCEL) {
            startup.map_events_down = false;
        } else if (input.action == GAME_TOUCH_UP && startup.map_events_down) {
            startup.map_events_down = false;
            if (!target || target != startup.map_event_pointer) continue;
            if (target == GAME_MAP_EVENT_LIMIT + 1) {
                intent.pressed |= 1u << GAME_MENU_B;
            } else {
                selected = target - 1;
                intent.pressed |= 1u << GAME_MENU_A;
            }
        }
    }
    startup.input.count = 0;
    startup.map_event_selected = events.entries[selected].widget;
    if (intent.pressed || intent.adjust) startup.menu_activity = 1;
    if (intent.pressed & (1u << GAME_MENU_B)) {
        startup.map_events_owner = 0;
    } else if (intent.pressed & (1u << GAME_MENU_A)) {
        startup.map_events_owner = 0;
        startup.menu_tap_owner = view.owner;
        startup.menu_tap_widget = startup.map_event_selected;
        startup.menu_tap_button = GAME_MENU_BUTTONS; // Revalidate the native map button before launching it.
    }
    return 1;
}

static int menu_update_worlds(void *cpu, const game_menu_view *view, game_menu_intent intent)
{
    if (!intent.adjust) return 1;
    const uint64_t next = game_menu_step(view, view->preferred_row, intent.adjust);
    const uint64_t entry = map_call_entry(MAP_SNAP_WORLD);
    if (!next || next == view->preferred_row || !entry) return 1;
    const unsigned long long args[] = {view->owner + MAP_UNIVERSE_SNAPPER,
                                      game_menu_row_index(view, next), view->map_scroller};
    startup.menu_activity = 1;
    return !startup_guest_callback(cpu, entry, args, 3);
}

static int menu_update_levels(void *cpu, const game_menu_view *view, game_menu_intent intent, double time)
{
    if (!view->row_count) return 1;
    const float center[] = {view->surface.x + view->surface.w * 0.5f,
                            view->surface.y + view->surface.h * 0.5f};
    if (startup.level_map_owner != view->owner ||
        game_menu_row_index(view, startup.level_map_selected) == view->row_count) {
        float distance = INFINITY;
        for (unsigned i = 0; i < view->row_count; ++i) {
            const auto &bounds = view->rows[i].action.bounds;
            const float dx = fabsf(bounds.x + bounds.w * 0.5f - center[0]);
            if (dx < distance) {
                distance = dx;
                startup.level_map_selected = view->rows[i].id;
            }
        }
        startup.level_map_owner = view->owner;
        startup.level_map_camera_time = time;
        startup.level_map_centering = startup.level_map_confirm = 0;
    }
    const uint64_t next = game_menu_step(view, startup.level_map_selected, intent.adjust);
    const auto &action = view->rows[game_menu_row_index(view, next)].action;
    if (next != startup.level_map_selected) {
        if (view->map_popup) map_dismiss_popup(cpu, view->map_popup);
        startup.level_map_selected = next;
        const float focus[] = {action.bounds.x + action.bounds.w * 0.5f,
                               action.bounds.y + action.bounds.h * 0.5f};
        for (unsigned axis = 0; axis < 2; ++axis) {
            const float desired = view->camera[axis] + (focus[axis] - center[axis]) / view->camera_scale[axis];
            startup.level_map_target[axis] = fmaxf(view->camera_min[axis], fminf(view->camera_max[axis], desired));
        }
        startup.level_map_camera_time = time;
        startup.level_map_centering = 1;
        startup.level_map_confirm = 0;
        startup.menu_activity = 1;
    }
    if (intent.pressed & (1u << GAME_MENU_A)) {
        startup.level_map_confirm = action.enabled;
        startup.menu_activity = 1;
    }
    if (startup.level_map_confirm && game_menu_contains(view->viewport, action.bounds)) {
        startup.level_map_confirm = 0;
        startup.menu_tap_widget = action.widget;
        startup.menu_tap_owner = view->input_owner;
        startup.menu_tap_button = GAME_MENU_A;
        startup.level_map_centering = 0;
        return 1;
    }
    if (startup.level_map_centering) {
        const double elapsed = time - startup.level_map_camera_time;
        const float dt = (float)fmax(0.0, fmin(0.05, elapsed));
        startup.level_map_camera_time = time;
        const float blend = -expm1f(-12 * dt);
        float position[2];
        int finished = 1;
        for (unsigned axis = 0; axis < 2; ++axis) {
            const float remaining = startup.level_map_target[axis] - view->camera[axis];
            const int arrived = fabsf(remaining) < 0.75f;
            finished &= arrived;
            position[axis] = arrived ? startup.level_map_target[axis] : view->camera[axis] + remaining * blend;
        }
        memcpy(startup_host_ptr(cpu, view->owner + MAP_LEVEL_CAMERA), position, sizeof position);
        startup.level_map_centering = !finished;
        if (finished) startup.level_map_confirm = 0;
    }
    return 1;
}

static void menu_set_guest_hook(uint64_t entry, void *hook, void **native, bool install);
static bool menu_inline_matches(void *cpu, unsigned kind, uint64_t widget);
static bool menu_inline_font_rect(void *cpu, uint64_t label);

static void menu_draw_map_world(void *cpu, unsigned long long pc)
{
    const bool main = startup_current_thread(cpu) == &startup.main_thread;
    const uint64_t previous = main ? startup.menu_world_drawing : 0;
    if (main) startup.menu_world_drawing = cpu_x(cpu)[0];
    ((void (*)(void *, unsigned long long))startup.menu_native_world_draw)(cpu, pc);
    if (main) startup.menu_world_drawing = previous;
}

static bool menu_draw_map_world_details_inline(void *cpu)
{
    const auto *x = cpu_x(cpu);
    if (x[30] != kGuestModules[2].base + MAP_WORLD_DETAILS_LABEL_RETURN ||
        !menu_inline_matches(cpu, GAME_MENU_INLINE_WORLD_DETAILS, startup.menu_world_drawing)) return false;
    uint64_t label = x[2];
    constexpr char32_t preview[] = U"Preview";
    const uint64_t title_case[] = {_countof(preview) | 1u, _countof(preview) - 1, startup_guest_ptr(cpu, preview)};
    // Keep the guest's localized label. The English Preview string uses all caps.
    if (map_label_text(cpu, label) == U"PREVIEW") label = startup_guest_ptr(cpu, title_case);
    return menu_inline_font_rect(cpu, label);
}

static void startup_set_map_inline_drawing(bool install)
{
    map_labels = {};
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + MAP_WORLD_DRAW, (void *)menu_draw_map_world,
                        &startup.menu_native_world_draw, install);
}

#endif
