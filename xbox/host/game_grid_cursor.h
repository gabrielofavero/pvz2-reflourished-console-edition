/* Shared analog aim and discrete grid navigation. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_GRID_CURSOR_H
#define PVZ2_GAME_GRID_CURSOR_H

#include "game_menu.h"
#include <math.h>

struct game_grid_cursor {
    uint64_t device;
    int column, row;
    float aim_x, aim_y;
    double last_time, rest_time;
    int horizontal, vertical;
    double next_horizontal, next_vertical;
    bool input_active, stick_armed, pointer_active;
};

static inline float game_grid_clamp(float value, float low, float high)
{
    return fminf(high, fmaxf(low, value));
}

static inline int game_grid_repeat(int direction, bool entering, double now, int &previous, double &at,
                                   bool fresh = false)
{
    const bool changed = fresh || direction != previous;
    previous = direction;
    if ((entering && !fresh) || !direction) {
        at = 0;
        return 0;
    }
    if (changed || (at && now >= at)) {
        at = now + (changed ? 0.36 : 0.13);
        return direction;
    }
    return 0;
}

static inline bool game_grid_move(game_grid_cursor &state, const game_menu_pad &pad,
                                  int first, unsigned columns, unsigned rows)
{
    const bool entering = !state.input_active || state.device != pad.device;
    const double dt = entering ? 0 : fmin(0.05, fmax(0.0, pad.time - state.last_time));
    state.input_active = true;
    state.device = pad.device;
    state.last_time = pad.time;
    if (entering) state.stick_armed = false;

    const int horizontal = ((pad.buttons & GAME_MENU_RIGHT) != 0) - ((pad.buttons & GAME_MENU_LEFT) != 0);
    const int vertical = ((pad.buttons & GAME_MENU_DOWN) != 0) - ((pad.buttons & GAME_MENU_UP) != 0);
    const int dx = game_grid_repeat(horizontal, entering, pad.time, state.horizontal, state.next_horizontal,
                                   pad.key_pressed & (GAME_MENU_LEFT | GAME_MENU_RIGHT));
    const int dy = game_grid_repeat(vertical, entering, pad.time, state.vertical, state.next_vertical,
                                   pad.key_pressed & (GAME_MENU_UP | GAME_MENU_DOWN));
    const float magnitude = sqrtf(pad.x * pad.x + pad.y * pad.y);
    constexpr float deadzone = 0.22f;
    if (magnitude <= deadzone) state.stick_armed = true;
    const bool stick = state.stick_armed && magnitude > deadzone && !horizontal && !vertical;
    const bool moved = dx || dy || stick;

    if (dx || dy || state.column < first || state.column >= (int)columns || state.row >= (int)rows) {
        state.column = (int)game_grid_clamp((float)(state.column + dx), (float)first, (float)(columns - 1));
        state.row = (int)game_grid_clamp((float)(state.row + dy), 0, (float)(rows - 1));
        state.aim_x = state.column + 0.5f;
        state.aim_y = state.row + 0.5f;
        state.rest_time = 0;
    } else if (stick) {
        const float speed = 6.5f * fminf(1, (magnitude - deadzone) / (1 - deadzone)) / magnitude;
        state.aim_x = game_grid_clamp(state.aim_x + (float)dt * speed * pad.x, first - 0.24f, columns + 0.24f);
        state.aim_y = game_grid_clamp(state.aim_y - (float)dt * speed * pad.y, -0.24f, rows + 0.24f);
        state.column = (int)game_grid_clamp(floorf(state.aim_x), (float)first, (float)(columns - 1));
        state.row = (int)game_grid_clamp(floorf(state.aim_y), 0, (float)(rows - 1));
        state.rest_time = 0;
    } else {
        /* Repeated blends from the live aim give a soft return while preserving immediate reversals. */
        state.rest_time += dt;
        const float blend = (float)fmin(1, state.rest_time * (0.5 * dt * 60));
        state.aim_x += (state.column + 0.5f - state.aim_x) * blend;
        state.aim_y += (state.row + 0.5f - state.aim_y) * blend;
    }

    return moved;
}

#endif
