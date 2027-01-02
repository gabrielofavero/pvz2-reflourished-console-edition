/* Layout for the World Map's event picker. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_MAP_EVENTS_H
#define PVZ2_GAME_MAP_EVENTS_H

constexpr unsigned GAME_MAP_EVENT_LIMIT = 3; // Number of event buttons the guest creates per map.

struct game_map_event {
    uint64_t widget;
    int hit_x, hit_y;
};

struct game_map_events {
    game_map_event entries[GAME_MAP_EVENT_LIMIT];
    unsigned count, selected;
    bool open;
};

struct game_map_event_layout {
    game_menu_rect frame, content, close, cards[GAME_MAP_EVENT_LIMIT];
};

static inline game_menu_rect game_map_event_icon(game_menu_rect card)
{
    const float size = card.h * 0.70f;
    return {card.x + (card.w - size) * 0.5f, card.y + card.h * 0.04f, size, size};
}

static inline game_menu_rect game_map_event_timer(game_menu_rect card)
{
    return {card.x, card.y + card.h * 0.80f, card.w, card.h * 0.14f};
}

static inline game_map_event_layout game_map_layout_events(game_menu_rect surface, unsigned count)
{
    game_map_event_layout layout{};
    if (!count || count > GAME_MAP_EVENT_LIMIT) return layout;
    const float unit = surface.w < surface.h * 1.78f ? surface.w / 1.78f : surface.h;
    const float spacing = unit * 0.23f;
    const float w = unit * 0.25f + spacing * count, h = unit * 0.43f;
    const float x = surface.x + (surface.w - w) * 0.5f;
    const float y = surface.y + (surface.h - h) * 0.5f;
    layout.frame = {x, y, w, h};
    const float close_size = unit * 0.074f;
    const float inset = unit * 0.03f;
    layout.close = {x + w - inset - close_size, y + inset, close_size, close_size};
    const float content_x = x + (w - spacing * count) * 0.5f;
    const float card_y = y + unit * 0.135f;
    const float card_w = unit * 0.205f, card_h = unit * 0.25f;
    layout.content = {content_x, card_y - inset, spacing * count, card_h + 2 * inset};
    for (unsigned i = 0; i < count; ++i)
        layout.cards[i] = {content_x + spacing * (i + 0.5f) - card_w * 0.5f,
                           card_y, card_w, card_h};
    return layout;
}

#endif
