/* Live board geometry and controller presentation. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_GAMEPLAY_H
#define PVZ2_GAME_GAMEPLAY_H

enum { GAME_PLAY_SEEDS = 16, GAME_PLAY_LANES = 8, GAME_PLAY_POWERS = 3 };
enum { GAME_PLAY_PREVIEW, GAME_PLAY_PLANT, GAME_PLAY_CANCEL, GAME_PLAY_USE_TOOL };
enum {
    GAME_KEY_SEED_1, GAME_KEY_SEED_2, GAME_KEY_SEED_3, GAME_KEY_SEED_4,
    GAME_KEY_SEED_Q, GAME_KEY_SEED_W, GAME_KEY_SEED_E, GAME_KEY_SEED_R, GAME_KEY_SEED_5, GAME_KEY_SEED_T,
    GAME_KEY_SHOVEL, GAME_KEY_FAST_FORWARD, GAME_KEY_PLANT_FOOD,
    GAME_KEY_POWER_Z, GAME_KEY_POWER_X, GAME_KEY_POWER_C, GAME_KEY_COLLECT, GAME_PLAY_KEYS,
};

inline constexpr const wchar_t *game_play_key_labels[GAME_KEY_COLLECT] = {
    L"1", L"2", L"3", L"4", L"Q", L"W", L"E", L"R", L"5", L"T",
    L"S", L"Tab", L"F", L"Z", L"X", L"C",
};

struct game_gameplay_cursor_view {
    bool show_cursor, shovel_holding, food_holding;
    game_menu_rect cell, seed_focus, mower_hold;
    uint64_t packet;
    float aim_x, aim_y, hold_progress, shovel_progress, food_progress;
    double animation_time;
};

struct game_gameplay_view : game_gameplay_cursor_view {
    uint64_t board, reward, power_toss, power_snowball;
    game_menu_rect lawn, seeds[GAME_PLAY_SEEDS], mowers[GAME_PLAY_LANES];
    game_menu_rect keyboard_hud[GAME_KEY_COLLECT - GAME_KEY_SHOVEL];
    uint64_t seed_ids[GAME_PLAY_SEEDS];
    uint64_t power_widgets[GAME_PLAY_POWERS];
    unsigned columns, rows, seed_count, seed_ready, mower_lanes, power_index, power_mask;
    unsigned seed_native_focus;
    bool conveyor, mower_enabled, shovel_enabled, tool_active, power_active, aiming_plant;

    bool level_won, rail_hint, camel_matching, cannon_minigame, mouse_legend;
    bool coop;
    game_gameplay_cursor_view second;
    uint64_t food_widget;
    game_menu_rect food_buy;
    game_menu_rect reward_bounds;
    int reward_touch_x, reward_touch_y;
};

#endif
