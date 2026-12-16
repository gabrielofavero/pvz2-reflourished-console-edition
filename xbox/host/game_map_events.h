/* Layout for the World Map's event picker. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_MAP_EVENTS_H
#define PVZ2_GAME_MAP_EVENTS_H

constexpr unsigned GAME_MAP_EVENT_LIMIT = 3; // Number of event buttons the guest creates per map.

struct game_map_event {
    uint64_t widget;
    game_menu_rect icon, timer;
    int hit_x, hit_y;
};

struct game_map_events {
    game_map_event entries[GAME_MAP_EVENT_LIMIT];
    unsigned count, selected;
    bool open;
    double time;
};

struct game_map_event_layout {
    game_menu_rect frame, content, back, cards[GAME_MAP_EVENT_LIMIT];
};

static inline game_map_event_layout game_map_layout_events(game_menu_rect surface, unsigned count)
{
    game_map_event_layout layout{};
    if (!count || count > GAME_MAP_EVENT_LIMIT) return layout;
    const float unit = surface.w < surface.h * 1.78f ? surface.w / 1.78f : surface.h;
    const float w = unit * (count == 3 ? 0.92f : 0.73f), h = unit * 0.37f;
    const float x = surface.x + (surface.w - w) * 0.5f;
    const float y = surface.y + (surface.h - h) * 0.52f;
    layout.frame = {x, y, w, h};
    const float margin = h * 0.16f;
    layout.content = {x + margin, y + h * 0.32f, w - margin * 2, h * 0.57f};
    layout.back = {x + margin * 0.92f, y + h * 0.09f, h * 0.19f, h * 0.19f};
    const auto &content = layout.content;
    const float spacing = content.w / count;
    const float card_h = content.h * 0.82f;
    const float card_w = spacing * 0.86f < card_h * 0.90f ? spacing * 0.86f : card_h * 0.90f;
    for (unsigned i = 0; i < count; ++i)
        layout.cards[i] = {content.x + spacing * (i + 0.5f) - card_w * 0.5f,
                           content.y + (content.h - card_h) * 0.5f, card_w, card_h};
    return layout;
}

#endif
