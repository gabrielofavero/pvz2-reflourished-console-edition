/* Controller copy shared by native localization and inline lawn advice. SPDX-License-Identifier: MIT */
#ifndef PVZ2_CONTROLLER_TUTORIAL_TEXT_H
#define PVZ2_CONTROLLER_TUTORIAL_TEXT_H

#include <string>
#include <string_view>

struct gameplay_advice_instruction {
    std::u32string_view key;
    const char32_t *text;
    unsigned button;
    std::u32string_view native_text;
};

// The narrator strips its speaker tags before handing the body to the font renderer.
#define ESCAPE_ROOT_LESSON U"Press the right stick on Escape Root. Press A on another plant to swap. Press B to cancel."
static constexpr std::u32string_view escape_root_lesson = ESCAPE_ROOT_LESSON;

static constexpr gameplay_advice_instruction controller_tutorial_instructions[] = {
    {U"[ADVICE_CLICK_SEED_PACKET]", U"Use the left stick or D-pad to move, then press {button} to plant", GAME_MENU_A},
    {U"[ADVICE_CLICK_ON_GRASS]", U"Press {button} on the grass to plant", GAME_MENU_A},
    {U"[ADVICE_COLLECT_SUN]", U"Move over sun to collect it automatically", GAME_MENU_BUTTONS},
    {U"[ADVICE_CLICK_COIN]", U"Move over coins to collect them automatically", GAME_MENU_BUTTONS},
    {U"[ADVICE_COLLECT_PLANT]", U"Press {button} to collect your new plant", GAME_MENU_A},
    {U"[ADVICE_PLANTED_PEASHOOTER]", U"Nice work! Press {button} on a lawn tile to plant again", GAME_MENU_A},
    {U"[ADVICE_CLICK_PEASHOOTER]", U"Select Peashooter with LB or RB, then press {button} to plant", GAME_MENU_A},
    {U"[ADVICE_PLANT_SUNFLOWER2]", U"Select Sunflower with LB or RB and plant at least 3 with {button}", GAME_MENU_A},
    {U"[ADVICE_PLANT_SUNFLOWER3]", U"Select Sunflower with LB or RB; plant at least 3 with {button}", GAME_MENU_A},
    {U"[ADVICE_PLANT_SUNFLOWER4]", U"Select Sunflower with LB or RB; plant at least 3 with {button}", GAME_MENU_A},
    {U"[ADVICE_CLICK_SHOVEL]", U"Move to the plant and hold {button} to dig it up", GAME_MENU_B,
     U"Those backwards plants are in the way!\r\nDrag the shovel onto a plant to remove it!"},
    {U"[ADVICE_CLICK_PLANT]", U"Hold {button} to dig up the selected plant", GAME_MENU_B,
     U"Drag the shovel onto a plant to remove it!"},
    {U"[ADVICE_KEEP_DIGGING]", U"Move to each marked plant and hold {button}", GAME_MENU_B,
     U"Keep using the shovel to make room\r\nfor some Wall-nuts!"},
    {U"[ADVICE_KEEP_DIGGING_2]", U"Move to each marked plant and hold {button}", GAME_MENU_B},
    {U"[PLANT_FOOD_TUTORIAL_1]", U"Press {button} over the plant to use Plant Food", GAME_MENU_Y,
     U"Drag the Plant Food onto the plant"},
    {U"[PLANT_FOOD_TUTORIAL_2]", U"Press {button} on a plant to take out those zombies", GAME_MENU_Y},
    {U"[CAULDRON_TUTORIAL_1]", U"Press {button} on the Cauldron to feed it Plant Food", GAME_MENU_Y},
    {U"[ADVICE_USE_MAGNIFYING_GRASS]", U"Press {button} on Magnifying Grass to spend sun and fire", GAME_MENU_RS},
    {U"[ADVICE_BUY_PLANTFOOD]", U"Hold {button} to spend those coins on Plant Food!", GAME_MENU_Y,
     U"Spend those coins on more Plant Food!"},
    {U"[CANNON_TUTORIAL_1]", U"Move to the cannon and press {button} to fire", GAME_MENU_RS},
    {U"[ADVICE_BANANA_TUTORIAL_SELECT]", U"Move to the launcher and press {button} to aim", GAME_MENU_RS},
    {U"[ADVICE_BANANA_TUTORIAL_SHOOT]", U"Move to the target and press {button} to fire", GAME_MENU_A},
    {U"[ADVICE_BANANA_TUTORIAL_GOOD_JOB]", U"Great! Press {button} to cancel while aiming", GAME_MENU_B},
    {U"[ADVICE_INTENSIVECARROT_NOT_ON_PREVIOUSLY_PLANTED_SQUARE]",
     U"Press {button} on a plant ghost to revive it", GAME_MENU_A,
     U"You can only plant this on defeated plants."},
    {U"[ADVICE_GRAVEBUSTERS_ON_GRAVES]", U"Press {button} on a grave or another valid target", GAME_MENU_A,
     U"Grave Busters can only be planted on graves and certain objects."},
    {U"[ADVICE_HOTPOTATO_ONLY_ON_ICEBLOCKS]", U"Press {button} on an ice block to melt it", GAME_MENU_A,
     U"Hot Potato can only be planted on ice blocks."},
    {U"[ADVICE_HOTPOTATO_ONLY_ON_ICEBLOCKS_OR_SQUIDS]", U"Press {button} on ice or an octopus", GAME_MENU_A,
     U"Hot Potato can only be planted on ice blocks or octopuses."},
    {U"[ADVICE_PLANT_LILYPADS_ON_WET]", U"Press {button} in water right of the tide line", GAME_MENU_A,
     U"Lily Pads can only be planted to the right of the tide line."},
    {U"[ADVICE_PLANT_LILYPAD_ON_LILYPAD]", U"Press {button} in open water for a Lily Pad", GAME_MENU_A,
     U"Lily Pads can't be planted on Lily Pads."},
    {U"[ADVICE_PLANT_ONLY_ON_WAVES]", U"Press {button} in water to plant aquatic plants", GAME_MENU_A,
     U"Aquatic plants can only be planted in water."},
    {U"[ADVICE_PLANT_TANGLEKELP_ON_LILYPAD]", U"Press {button} in open water to plant Tangle Kelp", GAME_MENU_A,
     U"Tangle Kelp can only be planted in water."},
    {U"[ADVICE_POWERPLANT_ON_POWERTILE]", U"Press {button} on a square without a Power Tile", GAME_MENU_A,
     U"Tile Turnip cannot be planted on a Power Tile."},
    {U"[ADVICE_TILE_PLANTS_ON_TILES]", U"Press {button} on a square without a special tile", GAME_MENU_A,
     U"Tile plants cannot be planted on existing tiles."},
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
    {U"[ADVICE_USE_FLICK]", U"Press {button} on a zombie to lift it", GAME_MENU_A},
    {U"[ADVICE_USE_FLICK_BETTER]", U"Press {button} again to send it flying", GAME_MENU_A},
    {U"[ADVICE_USE_WIZARDFINGER]", U"Hold {button} near a zombie to zap it", GAME_MENU_A},
    {U"[ADVICE_USE_WIZARDFINGER_BETTER]", U"Keep holding {button} as you move between zombies", GAME_MENU_A},

    {U"[ADVICE_CLICK_KEY]", U"Move over the key to collect it automatically", GAME_MENU_BUTTONS},
    {U"[ADVICE_ALMANAC_FROM_PLANTS]", U"Select a plant on the map and press A to view its Almanac entry", GAME_MENU_BUTTONS},
    {U"[ADVICE_GOTO_UNIVERSE_VIEW]", U"Egypt complete! Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_OPEN_KEYGATE]", U"Select the gate and press A to unlock it", GAME_MENU_BUTTONS},
    {U"[ADVICE_RETURN_TO_UNIVERSE_VIEW]", U"You have a World Key! Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_START_NEW_LEVEL]", U"Select the new level and press A to start", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_EGYPT]", U"Need more Stars? Select Ancient Egypt and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_PIRATE]", U"Select Pirate Seas and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_STARGATE]", U"Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_THE_STARGATE]", U"Select the Star Gate and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TURBO_BUTTON_OFF]", U"Press View to turn Fast Forward off", GAME_MENU_BUTTONS},
    {U"[ADVICE_TURBO_BUTTON_ON]", U"Press View to turn Fast Forward on", GAME_MENU_BUTTONS},
    {U"[ADVICE_SUN_BOMBS_WARNING]", U"Wait for Sun Bombs to land before collecting them, or they will explode", GAME_MENU_BUTTONS},
    {U"[PLANT_FOOD_TUTORIAL_5]", U"Glowing zombies carry Plant Food! Move over the dropped leaf to collect it", GAME_MENU_BUTTONS},
    {U"[ADVICE_USE_PINCH]", U"Use Power Pinch to destroy a zombie", GAME_MENU_BUTTONS},
    {U"[ADVICE_USE_PINCH_BETTER]", U"Aim Power Pinch directly at a zombie", GAME_MENU_BUTTONS},
    {U"[TUTORIAL_PINCH_HELP]", U"Try Power Pinch on these zombies!", GAME_MENU_BUTTONS},
    {U"[TUTORIAL_FLICK_HELP]", U"Press {button} to select, then press {action} twice on a zombie", GAME_MENU_X},
    {U"[TUTORIAL_WIZARDFINGER_HELP]", U"Press {button} to select, then hold {action} over zombies to zap them", GAME_MENU_X},
    {U"[TUTORIAL_SNOWBALL_HELP]", U"Press {button} to select, then press {action} to throw snowballs", GAME_MENU_X},
    {U"[ZEN_GARDEN_BEE_TUTORIAL_USE_BEE]", U"Select a plant and press A. The bee will speed it up!", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_PLACE_SPROUT_ADVICE]", U"Select an empty pot and press A to plant another sprout", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_PLACE_SPROUT_ADVICE]", U"Select an empty pot and press A to plant the sprout", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_PLACE_SPROUT_ADVICE_2]", U"Select another empty pot and press A to plant a sprout", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_WATER_PLANT_FOR_COINS]", U"It's a Sunflower! Select her and press A to water", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_WATER_PLANT_FOR_BOOST]", U"She's ready for water! Select her and press A to keep her growing", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_WATER_PLANT_FOR_COINS]", U"It's a Marigold! Select her and press A to water", GAME_MENU_BUTTONS},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_WATER_PLANT_FOR_COINS_2]", U"Select the Marigold and press A to water", GAME_MENU_BUTTONS},
    {U"[CAULDRON_TUTORIAL_3]", U"The Cauldron explodes when empty. Select its packets with LB or RB and press A to plant", GAME_MENU_BUTTONS},
    {U"[CLICK_TO_CONTINUE]", U"PRESS A TO CONTINUE", GAME_MENU_BUTTONS},
    {U"[CLICK_TO_RESUME]", U"Press A to resume", GAME_MENU_BUTTONS},
    {U"[CLICK_TO_START]", U"PRESS A TO START!", GAME_MENU_BUTTONS},
    {U"[MAINMENU_CLICK_TO_ADD_PLAYER]", U"<press A to add player>", GAME_MENU_BUTTONS},
    {U"[WHO_ARE_YOU]", U"PRESS A TO ENTER NAME", GAME_MENU_BUTTONS},
    {U"[PINATA_REWARD_SCREEN_TAP_OPEN]", U"Press A to open", GAME_MENU_BUTTONS},
    {U"[PINATA_REWARD_SCREEN_TAP_PRIZE]", U"Press A to collect!", GAME_MENU_BUTTONS},
    {U"[LOD_OPEN_REWARDS_SUBHEADER]", U"Press A to open and discover your treasure", GAME_MENU_BUTTONS},
    {U"[LOD_OPEN_REWARDS_HEADER_HOLIDAY]", U"Press A to open 3 presents", GAME_MENU_BUTTONS},
    {U"[LOD_OPEN_REWARDS_HEADER_SUMMERNIGHTS]", U"Press A to launch 3 fireworks", GAME_MENU_BUTTONS},
    {U"[LOD_OPEN_BIG_REWARD_SUBHEADER_HOLIDAY]", U"Press A on the giant present 3 times to open the Mystery Treasure!", GAME_MENU_BUTTONS},
    {U"[LOD_OPEN_BIG_REWARD_SUBHEADER_SUMMERNIGHTS]", U"Press A on the fireworks box 3 times to open the Mystery Treasure!", GAME_MENU_BUTTONS},
    {U"[UPGRADE_MANUAL_MOWERS_DESCRIPTION_1]", U"Move to a mower at the left edge of the lawn and hold A to launch it", GAME_MENU_BUTTONS},
    {U"[FINISH_FUTURE_20_DESC]", U"Mower Launcher: move to a mower and hold A to launch it! Complete Far Future Day 20!", GAME_MENU_BUTTONS},
    {U"[UPGRADE_PF_REFRESH_INFO]", U"Plant Food can instantly refresh a seed packet", GAME_MENU_BUTTONS},
    {U"[FINISH_COWBOY_20_DESC]", U"Instant Recharge: Plant Food can instantly refresh a seed packet! Complete Wild West Day 20!", GAME_MENU_BUTTONS},
    {U"[POWERUP_FLAMETHROWER_DESCRIPTION]", U"Hold A and move across the lawn to thaw ice and burn zombies in Frostbite Caves!", GAME_MENU_BUTTONS},
    {U"[POWERUP_FLICK_DESCRIPTION]", U"Lift a zombie with one toss, then send it flying with a second!", GAME_MENU_BUTTONS},
    {U"[POWERUP_PINCH_DESCRIPTION]", U"Use Power Pinch to destroy a zombie!", GAME_MENU_BUTTONS},
    {U"[POWERUP_SNOWBALL_DESCRIPTION]", U"Hold A over a zombie to throw chilling snowballs!", GAME_MENU_BUTTONS},
    {U"[POWERUP_VASEBREAKER_BUTTER_DESCRIPTION]", U"Press A on a zombie to butter it in Vasebreaker!", GAME_MENU_BUTTONS},
    {U"[POWERUP_VASEBREAKER_MOVE_DESCRIPTION]", U"Press A on a vase, then on an empty tile to relocate it in Vasebreaker!", GAME_MENU_BUTTONS},
    {U"[POWERUP_VASEBREAKER_REVEAL_DESCRIPTION]", U"Press A on a vase to reveal its contents in Vasebreaker!", GAME_MENU_BUTTONS},
    {U"[POWERUP_WIZARDFINGER_DESCRIPTION]", U"Hold A over a zombie to electrocute it!", GAME_MENU_BUTTONS},
    {U"[POWERUP_CANNON_DESCRIPTION]", U"Press A on a zombie to fire powerful cannon blasts in Assault Airspace!", GAME_MENU_BUTTONS},
    {U"[POWERUP_IZOMBIE_SUN_DESCRIPTION]", U"Press A on the lawn for a burst of sun in I, Zombie!", GAME_MENU_BUTTONS},
    {U"[POWERUP_IZOMBIE_OCTO_DESCRIPTION]", U"Press A on a cardboard plant to disable it with an octopus in I, Zombie!", GAME_MENU_BUTTONS},
    {U"[POWERUP_IZOMBIE_POTION_DESCRIPTION]", U"Press A on a zombie to boost its health in I, Zombie!", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_BUY_POWERUPS_2]", U"{LONG}Choose a Power Up with LT or RT, then press X and you're in business!", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_ESCAPEROOT_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}" ESCAPE_ROOT_LESSON, GAME_MENU_BUTTONS},
    {U"[NARRATIVE_HOLLY_INTRO_1]", U"{NPC_ENTER:winnie}Press the right stick on Holly Barrier, then press A on the target to launch a barrier leaf.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_JACKOLANTERN_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press the right stick on Jack O' Lantern for a burst of flame.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_JACKOLANTERN_LOD_2]", U"{SAY:winnie}Keep the right stick pressed for a longer, stronger burst!", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_MISSILETOE_LOD_1]", U"{NPC_ENTER:Winnie}{SAY:Winnie}Press the right stick on Missile Toe to arm her, then press A on the target to fire.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_MODERN_19_INTRO_2]", U"{SAY:winnie}" ESCAPE_ROOT_LESSON, GAME_MENU_BUTTONS},
    {U"[NARRATIVE_RIFT_UNLOCK_1]", U"{NPC_ENTER:winnieicon}{SAY}Select a Thymed Event icon and press A to return to it!", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_RIFT_UNLOCK_2]", U"{SAY:winnieicon}For now, let's return to Adventure.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_STRAWBURST_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press the right stick on Strawburst to fire.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_EPIC_REALM_SKYCITY_18_INTRO_5]", U"{SAY:winnie}When Gatling Pea is charged, press the right stick on it to fire a powerful pea.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_CARNIVAL_10_INTRO_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press the right stick on Boom Balloon Flower, then A on a target tile to place a balloon.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_CARNIVAL_26_INTRO_9]", U"{SAY:winnie}Press the right stick on The Great Zucchini while he's awake to fire his magic projectile.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_HOLIDAY_31_INTRO_12]", U"{SAY:winnie}Press the right stick on Strawburst to fire an explosive projectile.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_N3XTUNIVERSE_31_INTRO_537]", U"{SAY:missinfo}To defeat him, hold A and move across him rapidly, as with Power Toss.", GAME_MENU_BUTTONS},
};
#undef ESCAPE_ROOT_LESSON

static const gameplay_advice_instruction *controller_tutorial_instruction(std::u32string_view key)
{
    for (const auto &instruction : controller_tutorial_instructions)
        if (instruction.key == key) return &instruction;
    return nullptr;
}

static std::u32string controller_tutorial_plain_text(const gameplay_advice_instruction &instruction)
{
    std::u32string text = instruction.text;
    constexpr std::u32string_view token = U"{button}";
    const auto at = text.find(token);
    static constexpr const char32_t *buttons[] = {
        U"A", U"B", U"X", U"Y", U"LB", U"RB", U"View", U"Menu",
        U"LT", U"RT", U"the left stick", U"the right stick",
    };
    static_assert(sizeof buttons / sizeof *buttons == GAME_MENU_BUTTONS);
    if (at != std::u32string::npos && instruction.button < GAME_MENU_BUTTONS)
        text.replace(at, token.size(), buttons[instruction.button]);
    constexpr std::u32string_view action_token = U"{action}";
    const auto action = text.find(action_token);
    if (action != std::u32string::npos) text.replace(action, action_token.size(), buttons[GAME_MENU_A]);
    return text;
}

static const gameplay_advice_instruction *controller_tutorial_advice(std::u32string_view text)
{
    if (const auto *instruction = controller_tutorial_instruction(text)) return instruction;
    // Some lessons store the resolved English catalog text instead of its resource key.
    for (const auto &instruction : controller_tutorial_instructions)
        if (!instruction.native_text.empty() &&
            (instruction.native_text == text || controller_tutorial_plain_text(instruction) == text))
            return &instruction;
    return nullptr;
}

#endif
