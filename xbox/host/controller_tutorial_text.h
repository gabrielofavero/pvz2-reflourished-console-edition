/* Controller copy shared by native localization and inline lawn advice. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_CONTROLLER_TUTORIAL_TEXT_H
#define PVZ2_CONTROLLER_TUTORIAL_TEXT_H

#include <optional>
#include <string>
#include <string_view>

struct gameplay_advice_instruction {
    std::u32string_view key;
    const char32_t *text;
    unsigned button;
    std::u32string_view native_text;
    bool inline_only = false;
    std::optional<unsigned> additional_buttons[GAME_MENU_INLINE_GLYPHS - 1] = {};
};

// The narrator strips its speaker tags before handing the body to the font renderer.
#define ESCAPE_ROOT_LESSON U"Press A on Escape Root. Press A on another plant to swap. Press B to cancel."
static constexpr std::u32string_view escape_root_lesson = ESCAPE_ROOT_LESSON;

static constexpr gameplay_advice_instruction controller_tutorial_instructions[] = {
    {U"[ADVICE_CLICK_SEED_PACKET]", U"Move to the lawn and press {button} to plant", GAME_MENU_A},
    {U"[ADVICE_CLICK_ON_GRASS]", U"Press {button} on the grass to plant", GAME_MENU_A},
    {U"[ADVICE_COLLECT_SUN]", U"Move over sun to collect it automatically", GAME_MENU_BUTTONS,
     U"Touch the falling sun to collect it!"},
    {U"[ADVICE_CLICK_COIN]", U"Move over coins to collect them automatically", GAME_MENU_BUTTONS,
     U"Touch the coin to pick it up!"},
    {U"[ADVICE_COLLECT_PLANT]", U"Press {button} to collect your new plant", GAME_MENU_A,
     U"Tap on the plant to add\r\nit to your collection!"},
    {U"[ADVICE_PLANTED_PEASHOOTER]", U"Nice work! Press {button} on a lawn tile to plant again", GAME_MENU_A},
    {U"[ADVICE_CLICK_PEASHOOTER]", U"Press {button} to plant another Peashooter!", GAME_MENU_A,
     U"Drag a peashooter seed packet\r\nto plant another one!"},
    {U"[ADVICE_PLANT_SUNFLOWER2]", U"Select Sunflower with {button} or {button}, then plant at least 3 with {button}", GAME_MENU_LB,
     U"Plant at least 3 Sunflowers!", false, {GAME_MENU_RB, GAME_MENU_A}},
    {U"[ADVICE_PLANT_SUNFLOWER3]", U"Select Sunflower with {button} or {button}, then plant at least 3 with {button}", GAME_MENU_LB,
     U"Planting at least 3 Sunflowers improves your\r\nchances of surviving a zombie attack!", false, {GAME_MENU_RB, GAME_MENU_A}},
    {U"[ADVICE_PLANT_SUNFLOWER4]", U"Select Sunflower with {button} or {button}, then plant at least 3 with {button}", GAME_MENU_LB,
     U"Plant at least 3 Sunflowers!", false, {GAME_MENU_RB, GAME_MENU_A}},
    {U"[ADVICE_CLICK_SHOVEL]", U"Move to the plant and hold {button} to dig it up", GAME_MENU_B,
     U"Those backwards plants are in the way!\r\nDrag the shovel onto a plant to remove it!"},
    {U"[ADVICE_CLICK_PLANT]", U"Hold {button} to dig up the selected plant", GAME_MENU_B,
     U"Drag the shovel onto a plant to remove it!"},
    {U"[ADVICE_KEEP_DIGGING]", U"Move to each marked plant and hold {button}", GAME_MENU_B,
     U"Keep using the shovel to make room\r\nfor some Wall-nuts!"},
    {U"[ADVICE_KEEP_DIGGING_2]", U"Move to each marked plant and hold {button}", GAME_MENU_B,
     U"Keep using the shovel to make room\r\nfor some Wall-nuts!"},
    {U"[PLANT_FOOD_TUTORIAL_1]", U"Press {button} over the plant to use Plant Food", GAME_MENU_Y,
     U"Drag the Plant Food onto the plant"},
    {U"[PLANT_FOOD_TUTORIAL_2]", U"Press {button} on a plant to take out those zombies", GAME_MENU_Y,
     U"Use Plant Food to take out those zombies!"},
    {U"[CAULDRON_TUTORIAL_1]", U"Press {button} on the Cauldron to feed it Plant Food", GAME_MENU_Y,
     U"Feed Plant Food into the Cauldron."},
    {U"[ADVICE_USE_MAGNIFYING_GRASS]", U"Press {button} on Magnifying Grass to spend sun and fire", GAME_MENU_A,
     U"Tap to spend sun on attack"},
    {U"[ADVICE_BUY_PLANTFOOD]", U"Hold {button} to spend those coins on Plant Food!", GAME_MENU_Y,
     U"Spend those coins on more Plant Food!"},
    {U"[CANNON_TUTORIAL_1]", U"Press {button} on the cannon to fire", GAME_MENU_A,
     U"Tap on the coconut cannon to make it fire"},
    {U"[ADVICE_BANANA_TUTORIAL_SELECT]", U"Move to the launcher and press {button} to aim", GAME_MENU_A,
     U"Tap on the banana to select it."},
    {U"[ADVICE_BANANA_TUTORIAL_SHOOT]", U"Move to the target and press {button} to fire", GAME_MENU_A,
     U"Tap to pick target tile for attack."},
    {U"[ADVICE_BANANA_TUTORIAL_GOOD_JOB]", U"Great! Press {button} to cancel while aiming", GAME_MENU_B,
     U"Great! You can also drag and drop to target attacks."},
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
    {U"[MINECART_TUTORIAL_1]", U"On the rails, tilt {button} up or down to move the cart", GAME_MENU_RS_TILT,
     U"Drag the mine cart to a new location"},
    {U"[MINECART_TUTORIAL_2]", U"Press {button} on an empty mine cart to plant", GAME_MENU_A,
     U"Great work! You can plant on empty mine carts"},
    {U"[MIRROR_TUTORIAL_2]", U"Move to the Mirror and hold {button}", GAME_MENU_RS,
     U"Tap and hold the Mirror to start!"},
    {U"[MIRROR_TUTORIAL_3]", U"Keep holding {button} and move to the marked tile", GAME_MENU_RS,
     U"Great, now drag it here!"},
    {U"[CAMEL_MINIGAME_TUTORIAL_1]", U"Move to a zombie and press {button} to flip its panel", GAME_MENU_A,
     U"Tap on a zombie to flip its panel", true},
    {U"[CAMEL_MINIGAME_TUTORIAL_2]", U"Great! Move to another zombie and press {button}", GAME_MENU_A,
     U"Great! Now tap on another one", true},
    {U"[ADVICE_VASEBREAKER_TUTORIAL_1]", U"Move to a vase and press {button} to break it", GAME_MENU_RS,
     U"Tap on a vase to see what's inside!"},
    {U"[ADVICE_TAP_POWERUP]", U"Select a Power Up with {button} or {button}, then press {button}", GAME_MENU_LT,
     U"Tap on the Power Up!", false, {GAME_MENU_RT, GAME_MENU_X}},
    {U"[ADVICE_TAP_BUTTER_POWERUP]", U"Select Butter Zombie and press {button}", GAME_MENU_X,
     U"Tap on the Butter Zombie Power Up!"},
    {U"[ADVICE_TAP_MOVEVASE_POWERUP]", U"Select Move Vase and press {button}", GAME_MENU_X,
     U"Tap on the Move Vase Power Up!"},
    {U"[ADVICE_TAP_REVEAL_POWERUP]", U"Select Reveal Vase and press {button}", GAME_MENU_X,
     U"Tap on the Reveal Vase Power Up!"},
    {U"[ADVICE_USE_BUTTER_POWERUP]", U"Press {button} on a zombie to butter it", GAME_MENU_A,
     U"Tap the zombie to butter it!"},
    {U"[ADVICE_USE_REVEAL_POWERUP]", U"Press {button} on a vase to reveal it", GAME_MENU_A,
     U"Now tap on a vase!"},
    {U"[ADVICE_USE_MOVEVASE_POWERUP_SELECT_VASE]", U"Press {button} on the vase to select it", GAME_MENU_A,
     U"Now tap the vase!"},
    {U"[ADVICE_USE_MOVEVASE_POWERUP_SELECT_LOCATION]", U"Press {button} in the row protected by Repeaters", GAME_MENU_A,
     U"Move the vase to the row protected by Repeaters!"},
    {U"[ADVICE_USE_MOVEVASE_POWERUP_BREAK_VASE]", U"Press {button} on the vase to break it", GAME_MENU_RS,
     U"Now break the vase!"},
    {U"[TUTORIAL_POWERUPS_USE_POWERUP]", U"Great! Now press {button} to use the Power Up!", GAME_MENU_A,
     U"Great! Now use the Power Up!"},
    {U"[TUTORIAL_POWERUPS_TAP_TO_CONTINUE]", U"Press {button} on the lawn to continue", GAME_MENU_RS,
     U"Tap the screen to continue"},
    {U"[ADVICE_USE_FLICK]", U"Press {button} on a zombie to lift it", GAME_MENU_A,
     U"Swipe your finger across a zombie."},
    {U"[ADVICE_USE_FLICK_BETTER]", U"Press {button} again to send it flying", GAME_MENU_A,
     U"Swipe the zombie in the direction you want it to move!"},
    {U"[ADVICE_USE_WIZARDFINGER]", U"Hold {button} near a zombie to zap it", GAME_MENU_A,
     U"Hold your finger down near your target"},
    {U"[ADVICE_USE_WIZARDFINGER_BETTER]", U"Keep holding {button} as you move between zombies", GAME_MENU_A,
     U"Make sure to hold your finger on the screen!"},

    {U"[ADVICE_CLICK_KEY]", U"Move over the key to collect it automatically", GAME_MENU_BUTTONS,
     U"Tap on the key to pick it up!"},
    {U"[ADVICE_ALMANAC_FROM_PLANTS]", U"Select a plant on the map and press A to view its Almanac entry", GAME_MENU_BUTTONS},
    {U"[ADVICE_GOTO_UNIVERSE_VIEW]", U"Egypt complete! Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_OPEN_KEYGATE]", U"Select the gate and press A to unlock it", GAME_MENU_BUTTONS},
    {U"[ADVICE_RETURN_TO_UNIVERSE_VIEW]", U"You have a World Key! Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_START_NEW_LEVEL]", U"Select the new level and press A to start", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_EGYPT]", U"Need more Stars? Select Ancient Egypt and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_PIRATE]", U"Select Pirate Seas and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_STARGATE]", U"Use the World Map shortcut", GAME_MENU_BUTTONS},
    {U"[ADVICE_TAP_THE_STARGATE]", U"Select the Star Gate and press A", GAME_MENU_BUTTONS},
    {U"[ADVICE_TURBO_BUTTON_OFF]", U"Press {button} to turn Fast Forward off", GAME_MENU_VIEW,
     U"Tap an active Turbo button to turn it off."},
    {U"[ADVICE_TURBO_BUTTON_ON]", U"Press {button} to turn Fast Forward on", GAME_MENU_VIEW,
     U"Tap the Turbo button to activate it."},
    {U"[ADVICE_SUN_BOMBS_WARNING]", U"Wait for Sun Bombs to land before collecting them, or they will explode", GAME_MENU_BUTTONS,
     U"Wait for Sun Bombs to land or they will explode on touch."},
    {U"[PLANT_FOOD_TUTORIAL_5]", U"Glowing zombies carry Plant Food! Move over the dropped leaf to collect it", GAME_MENU_BUTTONS,
     U"Glowing green zombies carry Plant Food!\r\nCollect that Plant Food the zombie dropped!"},
    {U"[ADVICE_USE_PINCH]", U"Use Power Pinch to destroy a zombie", GAME_MENU_BUTTONS,
     U"Pinch your fingers on a zombie."},
    {U"[ADVICE_USE_PINCH_BETTER]", U"Aim Power Pinch directly at a zombie", GAME_MENU_BUTTONS,
     U"Pinch your fingers right over the zombie!"},
    {U"[TUTORIAL_PINCH_HELP]", U"Try Power Pinch on these zombies!", GAME_MENU_BUTTONS,
     U"Try pinching them yourself!"},
    {U"[ZEN_GARDEN_BEE_TUTORIAL_USE_BEE]", U"Select a plant and press {button}. The bee will speed it up!", GAME_MENU_A,
     U"Tap a plant. The bee will speed it up!"},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_PLACE_SPROUT_ADVICE]", U"Select an empty pot and press {button} to plant another sprout", GAME_MENU_A,
     U"Place another sprout."},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_PLACE_SPROUT_ADVICE]", U"Select an empty pot and press {button} to plant the sprout", GAME_MENU_A,
     U"Place the sprout."},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_PLACE_SPROUT_ADVICE_2]", U"Select another empty pot and press {button} to plant a sprout", GAME_MENU_A,
     U"You may plant another sprout now!"},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_WATER_PLANT_FOR_COINS]", U"It's a Sunflower! Select her and press {button} to water", GAME_MENU_A,
     U"It's a Sunflower! She's thirsty for water."},
    {U"[ZEN_GARDEN_INTRO_TUTORIAL_WATER_PLANT_FOR_BOOST]", U"She's ready for water! Select her and press {button} to keep her growing", GAME_MENU_A,
     U"She's ready for water. Keep her growing to get a boost!"},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_WATER_PLANT_FOR_COINS]", U"It's a Marigold! Select her and press {button} to water", GAME_MENU_A,
     U"It's a Marigold! She needs water."},
    {U"[ZEN_GARDEN_MARIGOLD_TUTORIAL_WATER_PLANT_FOR_COINS_2]", U"Select the Marigold and press {button} to water", GAME_MENU_A,
     U"The Marigold is ready for water."},
    {U"[CAULDRON_TUTORIAL_3]", U"Select Cauldron packets with {button} or {button} and plant with {button}. It explodes when empty!", GAME_MENU_LB,
     U"When depleted of all its packets, the Cauldron will explode, removing it from the lawn. Try placing the seed packets down!", false, {GAME_MENU_RB, GAME_MENU_A}},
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
    {U"[NARRATIVE_BUY_POWERUPS_2]", U"{LONG}Choose a Power Up with {button} or {button},\nthen press {button} and you're in business!", GAME_MENU_LT,
     U"{LONG}Just tap on that doohickey down there and you're in business!", false, {GAME_MENU_RT, GAME_MENU_X}},
    {U"[NARRATIVE_FUTURE_MANUAL_MOWERS_2]", U"{EXCITED:winnie}Move to a mower and hold {button} to launch it.", GAME_MENU_A,
     U"{EXCITED:winnie}Just press and hold a mower when the time is right."},
    {U"[NARRATIVE_ESCAPEROOT_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}" ESCAPE_ROOT_LESSON, GAME_MENU_BUTTONS},
    {U"[NARRATIVE_HOLLY_INTRO_1]", U"{NPC_ENTER:winnie}Press {button} on Holly Barrier,\nthen press {button} on the target to launch a barrier leaf.", GAME_MENU_A,
     U"{NPC_ENTER:winnie}Tap Holly Barrier, then tap the target to launch barrier leaf.", false, {GAME_MENU_A}},
    {U"[NARRATIVE_JACKOLANTERN_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press {button} on Jack O' Lantern for a burst of flame.", GAME_MENU_A,
     U"{NPC_ENTER:winnie}{SAY:winnie}Tap Jack O' Lantern for a burst of flame."},
    {U"[NARRATIVE_JACKOLANTERN_LOD_2]", U"{SAY:winnie}Hold {button} for a longer, stronger burst!", GAME_MENU_A,
     U"{SAY:winnie}Tap and HOLD for an extended burst that does increasing damage!"},
    {U"[NARRATIVE_MISSILETOE_LOD_1]", U"{NPC_ENTER:Winnie}{SAY:Winnie}Press {button} on Missile Toe to arm her,\nthen press {button} on the target to fire.", GAME_MENU_A,
     U"{NPC_ENTER:Winnie}{SAY:Winnie}Tap Missile Toe to arm her, then tap the target to fire.", false, {GAME_MENU_A}},
    {U"[NARRATIVE_MODERN_19_INTRO_2]", U"{SAY:winnie}" ESCAPE_ROOT_LESSON, GAME_MENU_BUTTONS},
    {U"[NARRATIVE_RIFT_UNLOCK_1]", U"{NPC_ENTER:winnieicon}{SAY}Select a Thymed Event icon and press {button} to return to it!", GAME_MENU_A,
     U"{NPC_ENTER:winnieicon}{SAY}You can return to a Thymed Event whenever by tapping its icon!"},
    {U"[NARRATIVE_RIFT_UNLOCK_2]", U"{SAY:winnieicon}For now, let's return to Adventure.", GAME_MENU_BUTTONS},
    {U"[NARRATIVE_STRAWBURST_LOD_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press {button} on Strawburst to fire.", GAME_MENU_A,
     U"{NPC_ENTER:winnie}{SAY:winnie}Tap the Strawburst to fire."},
    {U"[NARRATIVE_EPIC_REALM_SKYCITY_18_INTRO_5]", U"{SAY:winnie}Press {button} on a charged Gatling Pea to fire a large pea.", GAME_MENU_A,
     U"{SAY:winnie}When ready, you can tap Gatling Pea and it will fire a large pea that does more damage."},
    {U"[NARRATIVE_CARNIVAL_10_INTRO_1]", U"{NPC_ENTER:winnie}{SAY:winnie}Press {button} on Boom Balloon Flower,\nthen press {button} on a tile to place a balloon.", GAME_MENU_A,
     U"{NPC_ENTER:winnie}{SAY:winnie}Tap Boom Balloon Flower to place explosive balloons.", false, {GAME_MENU_A}},
    {U"[NARRATIVE_CARNIVAL_26_INTRO_9]", U"{SAY:winnie}Press {button} on The Great Zucchini while he's awake to fire.", GAME_MENU_A,
     U"{SAY:winnie}To fire the magic projectile, simply tap The Great Zucchini while he's not sleeping."},
    {U"[NARRATIVE_HOLIDAY_31_INTRO_12]", U"{SAY:winnie}Press {button} on Strawburst to fire an explosive projectile.", GAME_MENU_A,
     U"{SAY:winnie}Tap Strawbursts to fire an explosive projectile."},
    {U"[NARRATIVE_N3XTUNIVERSE_31_INTRO_537]", U"{SAY:missinfo}Hold {button} and move across him rapidly, as with Power Toss.", GAME_MENU_A,
     U"{SAY:missinfo}In order to destroy him, the player must swipe him away with their finger rapidly in a similar fashion to Power Toss."},
};
#undef ESCAPE_ROOT_LESSON

static constexpr gameplay_advice_instruction controller_plant_card_hints[] = {
    {U"[BANANA_TOOLTIP]", U"Press {button} to aim\n{button} on a tile to fire", GAME_MENU_A,
     U"Tap on banana, then a tile, to launch explosive banana", true, {GAME_MENU_A}},
    {U"[BOOMFLOWER_TOOLTIP]", U"Press {button} to aim\n{button} stacks mines on a tile", GAME_MENU_A,
     U"Tap to place a mine, mines can be stacked for more damage", true, {GAME_MENU_A}},
    {U"[COCONUTCANNON_TOOLTIP]", U"{button} fires explosive coconuts", GAME_MENU_A,
     U"Tap on the cannon to fire an explosive coconut", true},
    {U"[GATLING_TOOLTIP]", U"{button} fires a charged giant pea", GAME_MENU_A,
     U"Tap on Gatling Pea when charged to fire a giant pea", true},
    {U"[GREATZUCCHINI_TOOLTIP]", U"{button} transforms zombies when charged", GAME_MENU_A,
     U"Tap when charged to transform zombies into basics", true},
    {U"[HOLLYKNIGHT_TOOLTIP]", U"Press {button} to aim\n{button} on a tile to launch", GAME_MENU_A,
     U"Damages attacking zombies, tap to launch barriers", true, {GAME_MENU_A}},
    {U"[MAGNIFYINGGRASS_TOOLTIP]", U"Press {button} to spend sun and fire", GAME_MENU_A,
     U"Tap to spend sun for a powerful attack", true},
};

static const gameplay_advice_instruction *controller_plant_card_hint(std::u32string_view text)
{
    for (const auto &hint : controller_plant_card_hints)
        if (text == hint.native_text) return &hint;
    return nullptr;
}

static const gameplay_advice_instruction *controller_tutorial_instruction(std::u32string_view key)
{
    for (const auto &instruction : controller_tutorial_instructions)
        if (instruction.key == key) return &instruction;
    return nullptr;
}

static constexpr size_t controller_tutorial_button_count(const gameplay_advice_instruction &instruction)
{
    if (instruction.button == GAME_MENU_BUTTONS) return 0;
    size_t count = 1;
    for (const auto &button : instruction.additional_buttons) {
        if (!button) break;
        ++count;
    }
    return count;
}

static constexpr unsigned controller_tutorial_button(const gameplay_advice_instruction &instruction, size_t index)
{
    return index ? *instruction.additional_buttons[index - 1] : instruction.button;
}

static std::u32string controller_tutorial_plain_text(const gameplay_advice_instruction &instruction)
{
    std::u32string text = instruction.text;
    constexpr std::u32string_view token = U"{button}";
    static constexpr const char32_t *buttons[] = {
        U"A", U"B", U"X", U"Y", U"LB", U"RB", U"View", U"Menu",
        U"LT", U"RT", U"the left stick", U"the right stick",
    };
    static_assert(sizeof buttons / sizeof *buttons == GAME_MENU_BUTTONS);
    size_t from = 0;
    for (size_t i = 0; i < controller_tutorial_button_count(instruction); ++i) {
        const auto at = text.find(token, from);
        if (at == std::u32string::npos) break;
        const auto button = controller_tutorial_button(instruction, i);
        const std::u32string_view name = button == GAME_MENU_RS_TILT ? U"the right stick" :
            button == GAME_MENU_DPAD_LEFT_GLYPH ? U"D-pad left" :
            button == GAME_MENU_DPAD_RIGHT_GLYPH ? U"D-pad right" : buttons[button];
        text.replace(at, token.size(), name);
        from = at + name.size();
    }
    return text;
}

static std::u32string_view controller_tutorial_narration_body(std::u32string_view text)
{
    while (!text.empty() && text.front() == U'{') {
        const auto end = text.find(U'}');
        if (end == text.npos) break;
        text.remove_prefix(end + 1);
    }
    return text;
}

static const gameplay_advice_instruction *controller_tutorial_advice(std::u32string_view text)
{
    if (const auto *instruction = controller_tutorial_instruction(text)) return instruction;
    // Some lessons store the resolved English catalog text instead of its resource key.
    for (const auto &instruction : controller_tutorial_instructions)
        if (instruction.native_text == text && !text.empty()) return &instruction;
    for (const auto &instruction : controller_tutorial_instructions)
        if (!instruction.native_text.empty() && controller_tutorial_plain_text(instruction) == text) return &instruction;
    return nullptr;
}

#endif
