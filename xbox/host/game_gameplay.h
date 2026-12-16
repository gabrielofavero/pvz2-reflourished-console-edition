/* Live board geometry and controller presentation. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_GAMEPLAY_H
#define PVZ2_GAME_GAMEPLAY_H

enum { GAME_PLAY_SEEDS = 16, GAME_PLAY_LANES = 8, GAME_PLAY_POWERS = 3 };
enum { GAME_PLAY_PREVIEW, GAME_PLAY_PLANT, GAME_PLAY_CANCEL, GAME_PLAY_USE_TOOL };

typedef struct {
    uint64_t board;
    game_menu_rect lawn, seeds[GAME_PLAY_SEEDS], mowers[GAME_PLAY_LANES];
    uint64_t seed_ids[GAME_PLAY_SEEDS];
    unsigned columns, rows, seed_count, seed_ready, mower_lanes, power_index, power_mask;
    unsigned seed_native_focus;
    bool conveyor, mower_enabled, tool_active, power_active;

    bool show_cursor;
    game_menu_rect cell, seed_focus, mower_hold;
    float aim_x, aim_y, hold_progress;
    double animation_time;
} game_gameplay_view;

#endif
