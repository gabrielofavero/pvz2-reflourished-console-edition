/* Live board geometry and controller presentation. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_GAMEPLAY_H
#define PVZ2_GAME_GAMEPLAY_H

enum { GAME_PLAY_SEEDS = 16, GAME_PLAY_LANES = 8, GAME_PLAY_POWERS = 3 };
enum { GAME_PLAY_PREVIEW, GAME_PLAY_PLANT, GAME_PLAY_CANCEL, GAME_PLAY_USE_TOOL };

typedef struct {
    uint64_t board, reward, power_toss, power_snowball;
    game_menu_rect lawn, seeds[GAME_PLAY_SEEDS], mowers[GAME_PLAY_LANES];
    uint64_t seed_ids[GAME_PLAY_SEEDS];
    unsigned columns, rows, seed_count, seed_ready, mower_lanes, power_index, power_mask;
    unsigned seed_native_focus;
    bool conveyor, mower_enabled, shovel_enabled, tool_active, power_active, aiming_plant;

    bool level_won, show_cursor, shovel_holding, food_holding, rail_hint, camel_matching;
    uint64_t food_widget;
    game_menu_rect food_buy;
    game_menu_rect cell, seed_focus, mower_hold;
    float aim_x, aim_y, hold_progress, shovel_progress, food_progress;
    game_menu_rect reward_bounds;
    int reward_touch_x, reward_touch_y;
    double animation_time;
} game_gameplay_view;

#endif
