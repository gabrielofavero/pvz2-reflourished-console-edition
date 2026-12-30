/* Shared main-menu controller state. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_MENU_H
#define PVZ2_GAME_MENU_H

#include <math.h>
#include <stdint.h>

enum {
    GAME_MENU_A, GAME_MENU_B, GAME_MENU_X, GAME_MENU_Y,
    GAME_MENU_LB, GAME_MENU_RB, GAME_MENU_VIEW, GAME_MENU_MENU, GAME_MENU_LT,
    GAME_MENU_RT, GAME_MENU_LS, GAME_MENU_RS, GAME_MENU_BUTTONS,
    GAME_MENU_UP = 1u << GAME_MENU_BUTTONS, GAME_MENU_DOWN = GAME_MENU_UP << 1,
    GAME_MENU_LEFT = GAME_MENU_DOWN << 1, GAME_MENU_RIGHT = GAME_MENU_LEFT << 1,
    GAME_MENU_MOUSE_CLICK_BUTTONS = (1u << GAME_MENU_A) | (1u << GAME_MENU_RT),
    GAME_MENU_TARGETS = GAME_MENU_BUTTONS, GAME_MENU_ROWS = 128, GAME_MENU_ROW_FOREGROUND = 2,
};
enum { GAME_MENU_MAP_NONE, GAME_MENU_MAP_WORLDS, GAME_MENU_MAP_LEVELS };
enum { GAME_MENU_ALMANAC_NONE, GAME_MENU_ALMANAC_PLANTS, GAME_MENU_ALMANAC_ZOMBIES, GAME_MENU_ALMANAC_POWERS };
enum { GAME_MENU_OVERLAP, GAME_MENU_CENTER, GAME_MENU_TAB_LEFT, GAME_MENU_TAB_RIGHT,
       GAME_MENU_CIRCULAR_INSET, GAME_MENU_HEADER, GAME_MENU_DIALOG_CLOSE,
       GAME_MENU_DIALOG_TAB_LEFT, GAME_MENU_DIALOG_TAB_RIGHT, GAME_MENU_REPLACE_INFO, GAME_MENU_SHOVEL_PROMPT,
       GAME_MENU_STORE_PROMPT, GAME_MENU_BOARD_CORNER, GAME_MENU_REPLACE_ICON };
enum { GAME_MENU_INFO_WIDGETS = GAME_MENU_ROWS + 1 };
// Artwork indices outside the digital button range.
enum {
    GAME_MENU_RS_TILT = 16, GAME_MENU_DPAD_LEFT_GLYPH, GAME_MENU_DPAD_RIGHT_GLYPH,
    GAME_MENU_INLINE_GLYPHS = 6,
};
enum { GAME_MENU_INLINE_NONE, GAME_MENU_INLINE_BUTTON, GAME_MENU_INLINE_WORLD_DETAILS,
       GAME_MENU_INLINE_NARRATION, GAME_MENU_INLINE_ROCK, GAME_MENU_INLINE_ADD_PLAYER, GAME_MENU_INLINE_TUTORIAL_ADVICE,
       GAME_MENU_INLINE_MAP_ALMANAC, GAME_MENU_INLINE_PROFILE_PENCIL };

struct game_announcement_footer_item {
    unsigned button;
    float x, hit_right;
};

// Order matches the Select, Back, and News artwork. Back and News stay on the left.
static constexpr game_announcement_footer_item game_announcement_footer[] = {
    {GAME_MENU_A, 0.221f, 0.290f}, {GAME_MENU_B, 0.017f, 0.082f}, {GAME_MENU_Y, 0.091f, 0.209f},
};

static inline unsigned game_announcement_footer_press(float x, float y)
{
    if (!(y > 0.93f && y < 0.98f)) return 0;
    for (const auto &item : game_announcement_footer)
        if (x >= item.x - 0.002f && x < item.hit_right) return 1u << item.button;
    return 0;
}

typedef struct { float x, y, w, h; } game_menu_rect;

#include "game_gameplay.h"
#include "game_map_events.h"

enum {
    GAME_MENU_LIST_NONE, GAME_MENU_LIST_SETTINGS, GAME_MENU_LIST_PROFILES,
    GAME_MENU_LIST_QUEST_FIRST, GAME_MENU_QUEST_TABS = 16,
    GAME_MENU_LIST_CHOOSER = GAME_MENU_LIST_QUEST_FIRST + GAME_MENU_QUEST_TABS,
    GAME_MENU_LIST_STORE, GAME_MENU_LIST_ARCADE_HUB, GAME_MENU_LIST_ARCADE_LEVELS,
    GAME_MENU_LIST_DANGER_ROOM,
    GAME_MENU_LIST_EVENT_FIRST,
    GAME_MENU_LISTS = GAME_MENU_LIST_EVENT_FIRST + GAME_MAP_EVENT_LIMIT,
};

static inline bool game_menu_event_track(unsigned group)
{
    return group >= GAME_MENU_LIST_EVENT_FIRST && group < GAME_MENU_LISTS;
}

struct game_zen_view {
    uint64_t scene;
    unsigned columns, rows;
    bool shop, tool, show_cursor;
    game_menu_rect cell;
};

struct game_almanac_view {
    unsigned tab, count, selected;
    uint64_t content, entries, details_scroll;
    bool scroll_details;
};

typedef struct {
    game_menu_rect bounds;
    int ellipse;
} game_menu_foreground;

typedef struct {
    uint64_t widget;
    uint64_t listener, action_pc, action_argument;
    uint64_t inline_widget;
    game_menu_rect bounds, anchor_bounds, hit_bounds;
    /* Optional fractions of the native widget for decorative purchase artwork. */
    game_menu_rect face_icon;
    float face_left_fraction;
    unsigned button, anchor, inline_glyph;
    int enabled, hide_prompt, compact_prompt, selected_face;
    bool inline_in_mouse_mode;
} game_menu_target;

struct game_menu_inline_glyph {
    uint64_t widget;
    unsigned button, kind;
    game_menu_rect bounds, clip;
    bool drawn_in_scene = false;
};

struct game_narration_glyphs {
    uint64_t actor;
    game_menu_inline_glyph lines[GAME_MENU_INLINE_GLYPHS];
};

enum {
    GAME_MENU_FOCUS_NONE, GAME_MENU_FOCUS_TITLE, GAME_MENU_FOCUS_EDITOR,
    GAME_MENU_FOCUS_CONFIRMATION, GAME_MENU_FOCUS_PAUSE, GAME_MENU_FOCUS_GAME_DIALOG,
    GAME_MENU_FOCUS_CHOOSER_PLANT, GAME_MENU_FOCUS_CHOOSER_SLOT, GAME_MENU_FOCUS_DANGER_ROOM,
    GAME_MENU_FOCUS_GROUPS,
};

enum { GAME_MENU_FOCUS_SLOTS = 8 };

struct game_menu_focus_node {
    game_menu_target target;
    unsigned up, down, left, right;
    bool corners;
    uint64_t slider;
    const char *name;
};

struct game_menu_focus {
    unsigned group, default_slot, selected;
    game_menu_focus_node nodes[GAME_MENU_FOCUS_SLOTS];
    game_menu_rect corners;
};

struct game_menu_focus_state {
    uint64_t owner;
    unsigned slot;
};

typedef struct {
    uint64_t id, widget;
    game_menu_rect bounds;
    /* Live artwork that should cover the selection corners, such as a badge. */
    game_menu_foreground foreground[GAME_MENU_ROW_FOREGROUND];
    game_menu_target action;
    uint64_t slider;
    bool level;
} game_menu_row;

typedef struct {
    uint64_t owner, input_owner, manager, scroll_widget, preferred_row;
    const char *screen;
    unsigned selection_group;
    /* Native UI coordinates mapped to top-left surface coordinates. */
    game_menu_rect surface;
    game_menu_inline_glyph inline_label, inline_label_extra[GAME_MENU_INLINE_GLYPHS - 1];
    game_menu_inline_glyph profile_pencil_label;
    game_menu_inline_glyph map_popup_label;
    game_narration_glyphs narration_glyphs;
    game_menu_target inline_notice;
    float scale;
    game_menu_target targets[GAME_MENU_TARGETS];
    uint64_t hidden_info[GAME_MENU_INFO_WIDGETS];
    game_menu_row rows[GAME_MENU_ROWS];
    game_menu_focus focus;
    unsigned target_count, row_count;
    unsigned hidden_info_count;
    bool collect_info_art, keyboard_prompts;
    game_menu_rect viewport, scrollbar;
    game_menu_target chooser_header_hint;
    game_menu_rect chooser_grid_corners, chooser_join_anchor;
    uint64_t chooser_bank_slot;
    bool chooser_slot_offer, chooser_plant_details, chooser_costume;
    bool coop_red_focus;
    unsigned reconnect_player;
    game_menu_target coop_dropout;
    float scroll, scroll_min, scroll_max;
    int modal, settings, settings_subpage, free_scroll, scroll_with_dpad;
    /* Draw the shared selection corners around the active row, clipped to viewport. */
    int corner_focus;
    int announcements, announcement_step, announcement_select;
    int map;
    game_map_events map_events;
    uint64_t map_scroller, map_popup;
    float camera[2], camera_min[2], camera_max[2], camera_scale[2];
    game_gameplay_view gameplay;
    game_zen_view zen;
    game_almanac_view almanac;
} game_menu_view;

typedef struct {
    uint64_t widget, selected;
    float scroll;
} game_menu_selection;

typedef struct {
    uint64_t device;
    unsigned buttons;
    float y;
    double time;
    int enabled;
    float x;
    float right_y;
    bool mouse_mode;
    unsigned key_pressed;
} game_menu_pad;

typedef struct {
    uint64_t owner, device;
    unsigned held;
    int direction, stick_armed;
    double repeat_at, last_poll;
    int horizontal, horizontal_armed, right_stick_armed;
    double horizontal_repeat_at;
} game_menu_edges;

typedef struct {
    unsigned pressed;
    int step;
    float scroll;
    int adjust;
    float right_scroll;
} game_menu_intent;

typedef bool (*game_inline_draw)(void *, const game_menu_inline_glyph *, unsigned count);
typedef void (*game_menu_present)(void *, const game_menu_view *, uint64_t selected, int controller_active);

static inline game_menu_rect game_menu_clip(game_menu_rect a, game_menu_rect b)
{
    const float left = a.x > b.x ? a.x : b.x;
    const float top = a.y > b.y ? a.y : b.y;
    const float right = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w;
    const float bottom = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    const game_menu_rect clipped = {left, top, right > left ? right - left : 0,
                                   bottom > top ? bottom - top : 0};
    return clipped;
}

static inline int game_menu_contains(game_menu_rect outer, game_menu_rect inner)
{
    return inner.w > 0 && inner.h > 0 && inner.x >= outer.x && inner.y >= outer.y &&
           inner.x + inner.w <= outer.x + outer.w && inner.y + inner.h <= outer.y + outer.h;
}

static inline bool game_menu_hit(game_menu_rect bounds, int x, int y)
{
    return bounds.w > 0 && bounds.h > 0 && x >= bounds.x && y >= bounds.y &&
           x < bounds.x + bounds.w && y < bounds.y + bounds.h;
}

static inline game_menu_rect game_play_key_bounds(const game_menu_view &view, unsigned key)
{
    const auto &board = view.gameplay;
    if (key < GAME_KEY_SHOVEL)
        return key < board.seed_count ? game_menu_clip(view.surface, board.seeds[key]) : game_menu_rect{};
    return key < GAME_KEY_COLLECT ? board.keyboard_hud[key - GAME_KEY_SHOVEL] : game_menu_rect{};
}

static inline unsigned game_menu_hover_row(const game_menu_view &view, int x, int y)
{
    for (unsigned i = view.row_count; i > 0; --i)
        if (game_menu_hit(game_menu_clip(view.rows[i - 1].bounds, view.viewport), x, y)) return i - 1;
    return view.row_count;
}

static constexpr int game_menu_repeat(int direction, int reset, double now, int *previous, double *repeat_at)
{
    int step = 0;
    if (reset || !direction) {
        *repeat_at = 0;
    } else if (direction != *previous || (*repeat_at && now >= *repeat_at)) {
        step = direction;
        *repeat_at = now + (direction != *previous ? 0.36 : 0.11);
    }
    *previous = direction;
    return step;
}

static constexpr game_menu_intent game_menu_read_pad(game_menu_edges *edges, const game_menu_pad *pad,
                                                     uint64_t owner)
{
    const float deadzone = 0.30f;
    const float axis = pad->y > deadzone ? (pad->y - deadzone) / (1 - deadzone) :
                       pad->y < -deadzone ? (pad->y + deadzone) / (1 - deadzone) : 0;
    const float right_axis = pad->right_y > deadzone ? (pad->right_y - deadzone) / (1 - deadzone) :
                             pad->right_y < -deadzone ? (pad->right_y + deadzone) / (1 - deadzone) : 0;
    const int up = (pad->buttons & GAME_MENU_UP) != 0;
    const int down = (pad->buttons & GAME_MENU_DOWN) != 0;
    const int reset = !owner || !pad->enabled || !pad->device ||
                      owner != edges->owner || pad->device != edges->device;
    const bool reset_navigation = reset || pad->mouse_mode;
    if (reset_navigation) edges->stick_armed = edges->horizontal_armed = edges->right_stick_armed = 0;
    if (!axis) edges->stick_armed = 1;
    if (!right_axis) edges->right_stick_armed = 1;
    if (pad->x > -deadzone && pad->x < deadzone) edges->horizontal_armed = 1;
    const int stick_direction = !edges->stick_armed ? 0 : axis >= 0.22f ? -1 : axis <= -0.22f ? 1 : 0;
    const int direction = up || down ? down - up : stick_direction;
    game_menu_intent intent = {0};
    const int left = (pad->buttons & GAME_MENU_LEFT) != 0, right = (pad->buttons & GAME_MENU_RIGHT) != 0;
    const int horizontal_stick = !edges->horizontal_armed ? 0 : pad->x > 0.45f ? 1 : pad->x < -0.45f ? -1 : 0;
    const int horizontal = left || right ? right - left : horizontal_stick;
    /* A direction held through the transition must return to neutral before repeating. */
    intent.step = game_menu_repeat(direction, reset_navigation, pad->time, &edges->direction, &edges->repeat_at);
    intent.adjust = game_menu_repeat(horizontal, reset_navigation, pad->time, &edges->horizontal, &edges->horizontal_repeat_at);
    if (!reset) {
        intent.pressed = (pad->buttons & ~edges->held) & ((1u << GAME_MENU_BUTTONS) - 1);
        const double dt = pad->time - edges->last_poll;
        const float elapsed = dt <= 0 ? 0 : (float)(dt < 0.05 ? dt : 0.05);
        if (pad->mouse_mode) intent.pressed &= ~GAME_MENU_MOUSE_CLICK_BUTTONS;
        else {
            if (edges->stick_armed) intent.scroll = -elapsed * axis;
            if (edges->right_stick_armed) intent.right_scroll = -elapsed * right_axis;
        }
    }
    if (owner && pad->enabled && !pad->mouse_mode) {
        // Fresh keyboard presses also work on the first frame of a screen or
        // without a connected pad. Only the held state survives into later frames.
        const unsigned keys = pad->key_pressed;
        if (keys & (GAME_MENU_UP | GAME_MENU_DOWN)) {
            intent.step = down - up;
            edges->repeat_at = pad->time + 0.36;
        }
        if (keys & (GAME_MENU_LEFT | GAME_MENU_RIGHT)) {
            intent.adjust = right - left;
            edges->horizontal_repeat_at = pad->time + 0.36;
        }
        intent.pressed |= keys & ((1u << GAME_MENU_BUTTONS) - 1);
    }
    edges->owner = pad->enabled ? owner : 0;
    edges->device = pad->device;
    edges->held = pad->buttons;
    edges->last_poll = pad->time;
    return intent;
}

static inline unsigned game_menu_row_index(const game_menu_view *view, uint64_t selected)
{
    if (selected)
        for (unsigned i = 0; i < view->row_count; ++i)
            if (view->rows[i].id == selected) return i;
    return view->row_count;
}

static inline uint64_t game_menu_step(const game_menu_view *view, uint64_t selected, int direction)
{
    const unsigned current = game_menu_row_index(view, selected);
    if (!direction && current < view->row_count) return selected;
    int index = current < view->row_count ? (int)current + direction : 0;
    const int stride = current < view->row_count && direction < 0 ? -1 : 1;
    for (; index >= 0 && index < (int)view->row_count; index += stride)
        if (view->rows[index].id) return view->rows[index].id;
    return current < view->row_count ? selected : 0;
}

static inline float game_menu_reveal(const game_menu_view *view, game_menu_rect bounds)
{
    const float bottom = bounds.y + bounds.h - view->viewport.y - view->viewport.h;
    const float top = bounds.y - view->viewport.y;
    return top < 0 ? top : bottom > 0 && bounds.h <= view->viewport.h ? bottom : 0;
}

#endif
