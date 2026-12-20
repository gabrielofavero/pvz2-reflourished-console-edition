/* Controller wording for native lawn advice. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_TUTORIAL_ADVICE_H
#define PVZ2_GUEST_TUTORIAL_ADVICE_H

enum {
    PLAY_BOARD_ADVICE = 0x318, PLAY_ADVICE_TEXT = 0x8, PLAY_ADVICE_LABEL = 0x618,
    PLAY_ADVICE_LABEL_RETURN = 0x142fd74,
};

struct gameplay_advice_instruction {
    std::u32string_view key;
    const char32_t *text;
    unsigned button;
};

static const gameplay_advice_instruction *gameplay_tutorial_instruction(void *cpu, uint64_t advice)
{
    // Advice retains the catalog key even after it has built its localized label.
    static constexpr gameplay_advice_instruction instructions[] = {
        {U"[ADVICE_CLICK_SEED_PACKET]", U"Move to the grass and press {button} to plant", GAME_MENU_A},
        {U"[ADVICE_CLICK_ON_GRASS]", U"Press {button} on the grass to plant", GAME_MENU_A},
        {U"[ADVICE_COLLECT_SUN]", U"Move the cursor over the sun to collect it", GAME_MENU_BUTTONS},
        {U"[ADVICE_CLICK_COIN]", U"Move the cursor over the coin to collect it", GAME_MENU_BUTTONS},
        {U"[ADVICE_COLLECT_PLANT]", U"Press {button} to collect your new plant", GAME_MENU_A},
        {U"[ADVICE_PLANTED_PEASHOOTER]", U"Nice work! Press {button} on a lawn tile to plant again", GAME_MENU_A},
        {U"[ADVICE_CLICK_PEASHOOTER]", U"Select Peashooter with LB or RB, then press {button} to plant", GAME_MENU_A},
        {U"[ADVICE_PLANT_SUNFLOWER2]", U"Select Sunflower with LB or RB and plant at least 3 with {button}", GAME_MENU_A},
        {U"[ADVICE_PLANT_SUNFLOWER3]", U"Select Sunflower with LB or RB, then press {button} to plant", GAME_MENU_A},
        {U"[ADVICE_PLANT_SUNFLOWER4]", U"Select Sunflower with LB or RB, then press {button} to plant", GAME_MENU_A},
        {U"[ADVICE_CLICK_SHOVEL]", U"Move to the plant and hold {button} to dig it up", GAME_MENU_B},
        {U"[ADVICE_CLICK_PLANT]", U"Hold {button} to dig up the selected plant", GAME_MENU_B},
        {U"[ADVICE_KEEP_DIGGING]", U"Move to each marked plant and hold {button}", GAME_MENU_B},
        {U"[ADVICE_KEEP_DIGGING_2]", U"Move to each marked plant and hold {button}", GAME_MENU_B},
        {U"[PLANT_FOOD_TUTORIAL_1]", U"Move to the marked plant and press {button} to feed it", GAME_MENU_Y},
        {U"[PLANT_FOOD_TUTORIAL_2]", U"Press {button} on a plant to take out those zombies", GAME_MENU_Y},
        {U"[CAULDRON_TUTORIAL_1]", U"Press {button} on the Cauldron to feed it Plant Food", GAME_MENU_Y},
        {U"[ADVICE_USE_MAGNIFYING_GRASS]", U"Press {button} on Magnifying Grass to spend sun and fire", GAME_MENU_RS},
        {U"[ADVICE_BUY_PLANTFOOD]", U"Press {button} to open the Plant Food offer", GAME_MENU_LS},
        {U"[CANNON_TUTORIAL_1]", U"Move to the cannon and press {button} to fire", GAME_MENU_RS},
        {U"[ADVICE_BANANA_TUTORIAL_SELECT]", U"Move to the launcher and press {button} to aim", GAME_MENU_RS},
        {U"[ADVICE_BANANA_TUTORIAL_SHOOT]", U"Move to the target and press {button} to fire", GAME_MENU_A},
        {U"[ADVICE_BANANA_TUTORIAL_GOOD_JOB]", U"Great! Press {button} to cancel while aiming", GAME_MENU_B},
        {U"[MINECART_TUTORIAL_1]", U"Hold {button} on the cart and move it along the rails", GAME_MENU_RS},
        {U"[MINECART_TUTORIAL_2]", U"Great! Press {button} to plant on an empty cart", GAME_MENU_A},
        {U"[MIRROR_TUTORIAL_2]", U"Move to the Mirror and hold {button}", GAME_MENU_RS},
        {U"[MIRROR_TUTORIAL_3]", U"Keep holding {button} and move to the marked tile", GAME_MENU_RS},
        {U"[CAMEL_MINIGAME_TUTORIAL_1]", U"Press {button} on a zombie to flip its panel", GAME_MENU_RS},
        {U"[CAMEL_MINIGAME_TUTORIAL_2]", U"Press {button} on another zombie", GAME_MENU_RS},
        {U"[ADVICE_VASEBREAKER_TUTORIAL_1]", U"Move to a vase and press {button} to break it", GAME_MENU_RS},
        {U"[ADVICE_TAP_POWERUP]", U"Select a power with LT or RT and press {button}", GAME_MENU_X},
        {U"[ADVICE_TAP_BUTTER_POWERUP]", U"Select Butter Zombie and press {button}", GAME_MENU_X},
        {U"[ADVICE_TAP_MOVEVASE_POWERUP]", U"Select Move Vase and press {button}", GAME_MENU_X},
        {U"[ADVICE_TAP_REVEAL_POWERUP]", U"Select Reveal Vase and press {button}", GAME_MENU_X},
        {U"[ADVICE_USE_BUTTER_POWERUP]", U"Press {button} on a zombie to butter it", GAME_MENU_A},
        {U"[ADVICE_USE_REVEAL_POWERUP]", U"Press {button} on a vase to reveal it", GAME_MENU_A},
        {U"[ADVICE_USE_MOVEVASE_POWERUP_SELECT_VASE]", U"Press {button} on the vase to select it", GAME_MENU_A},
        {U"[ADVICE_USE_MOVEVASE_POWERUP_SELECT_LOCATION]", U"Press {button} in the row protected by Repeaters", GAME_MENU_A},
        {U"[ADVICE_USE_MOVEVASE_POWERUP_BREAK_VASE]", U"Press {button} on the vase to break it", GAME_MENU_RS},
        {U"[TUTORIAL_POWERUPS_USE_POWERUP]", U"Use {button} on the lawn to apply the power", GAME_MENU_A},
        {U"[TUTORIAL_POWERUPS_TAP_TO_CONTINUE]", U"Press {button} on the lawn to continue", GAME_MENU_RS},
        {U"[ADVICE_USE_FLICK]", U"Hold {button} and move across a zombie to flick it", GAME_MENU_A},
        {U"[ADVICE_USE_FLICK_BETTER]", U"Hold {button} and move in the direction of the throw", GAME_MENU_A},
        {U"[ADVICE_USE_WIZARDFINGER]", U"Hold {button} near a zombie to zap it", GAME_MENU_A},
        {U"[ADVICE_USE_WIZARDFINGER_BETTER]", U"Keep holding {button} as you move between zombies", GAME_MENU_A},
    };
    if (!advice) return nullptr;
    const auto *key = static_cast<const char32_t *>(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT));
    if (*key != U'[') return nullptr;
    for (const auto &instruction : instructions) {
        const auto length = instruction.key.size();
        if (!memcmp(key, instruction.key.data(), length * sizeof *key) && key[length] == 0)
            return &instruction;
    }
    return nullptr;
}

static void gameplay_capture_tutorial_advice(void *cpu, game_menu_view *view)
{
    const uint64_t board = view->gameplay.board;
    const auto &state = startup.gameplay_controller;
    if (!startup.input.menu_pad.enabled || (state.board == board && state.pointer_active)) return;
    const uint64_t advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
    const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
    if (!instruction) return;

    view->inline_notice = gameplay_hud_target(advice, instruction->button, view->surface);
    view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
    if (instruction->button == GAME_MENU_Y) {
        for (unsigned i = 0; i < view->target_count; ++i) {
            auto &target = view->targets[i];
            if (target.button == GAME_MENU_Y || target.button == GAME_MENU_MENU) target.compact_prompt = 1;
        }
    }
}

#endif
