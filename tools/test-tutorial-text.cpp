/* Exercise tutorial localization's guest ABI and controller copy without video/audio.
 * cl /nologo /O2 /std:c++17 /EHsc /Fe:out/test-tutorial-text.exe /Fo:out/ tools/test-tutorial-text.cpp
 * SPDX-License-Identifier: GPL-2.0-only */
#define main aotprobe_main
#include "aotprobe.c"
#undef main
#include <set>

static unsigned tutorial_fallbacks;
static void tutorial_native_fallback(void *, unsigned long long) { ++tutorial_fallbacks; }
static void require_tutorial(bool condition, const char *message)
{
    if (!condition) { fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}

int main()
{
    alignas(16) unsigned char cpu[SNX_CPU_SIZE] = {};
    cpu_ptr(cpu, SNX_CPU_MEM, nullptr);
    startup.heap = HeapCreate(0, 0, 0);
    startup.menu_native_tutorial_translate = (void *)tutorial_native_fallback;
    uint64_t result[3] = {};
    auto *x = cpu_x(cpu);
    x[8] = (uintptr_t)result;
    x[30] = 0x12345678;
    std::set<std::u32string_view> keys;
    unsigned inline_only_keys = 0;
    for (const auto &instruction : controller_tutorial_instructions) {
        require_tutorial(keys.insert(instruction.key).second, "duplicate tutorial key");
        const std::u32string_view copy = instruction.text;
        constexpr std::u32string_view token = U"{button}";
        size_t tokens = 0;
        for (auto at = copy.find(token); at != copy.npos; at = copy.find(token, at + token.size()))
            ++tokens;
        require_tutorial(tokens == controller_tutorial_button_count(instruction) && tokens <= GAME_MENU_INLINE_GLYPHS,
                         "each inline button has a token");
        x[0] = (uintptr_t)instruction.key.data();
        cpu_u64(cpu, SNX_CPU_PC, 0);
        menu_translate_tutorial(cpu, 0);
        if (instruction.inline_only) {
            ++inline_only_keys;
            require_tutorial(tutorial_fallbacks == inline_only_keys, "inline-only key keeps native translation");
            require_tutorial(controller_tutorial_advice(instruction.key) == &instruction,
                             "inline-only key still resolves to controller advice");
            continue;
        }
        require_tutorial(tutorial_fallbacks == inline_only_keys, "mapped key fell through to native translation");
        const auto expected = controller_tutorial_plain_text(instruction);
        const auto text = menu_narration_guest_text(cpu, (uintptr_t)result);
        require_tutorial(text == expected, "guest UTF-32 return text and length");
        require_tutorial(cpu_x(cpu)[30] == *(uint64_t *)(cpu + SNX_CPU_PC), "return PC restored");
        require_tutorial((result[0] & 1) && (result[0] & ~1ull) > result[1], "owned string capacity includes terminator");
        require_tutorial(((char32_t *)(uintptr_t)result[2])[result[1]] == 0, "UTF-32 terminator");
        require_tutorial(text.find(U"{button}") == text.npos, "no unresolved glyph token in native text");
        require_tutorial(text.find(U"Tap ") == text.npos && text.find(U"Drag ") == text.npos &&
                         text.find(U"finger") == text.npos && text.find(U"swipe") == text.npos,
                         "no touch gesture instruction in replacement");
        require_tutorial(HeapFree(startup.heap, 0, (void *)(uintptr_t)result[2]), "native-compatible string ownership");
    }
    for (const auto *key : {U"[ADVICE_CLICK_SEED_PACKET_EXTRA]", U"[UNRELATED]", U"Touching story dialogue", U""}) {
        x[0] = (uintptr_t)key;
        menu_translate_tutorial(cpu, 0);
    }
    x[0] = 0;
    menu_translate_tutorial(cpu, 0);
    x[0] = (uintptr_t)U"[CLICK_TO_CONTINUE]";
    x[8] = 0;
    menu_translate_tutorial(cpu, 0);
    require_tutorial(tutorial_fallbacks == inline_only_keys + 6, "unrelated/invalid input preserved");
    constexpr std::u32string_view cannon_key = U"[CANNON_TUTORIAL_1]";
    const uint64_t advice_key[] = {((cannon_key.size() + 2) & ~size_t(1)) | 1u,
                                   cannon_key.size(), (uintptr_t)cannon_key.data()};
    const auto advice_return = kGuestModules[2].base + PLAY_ADVICE_TRANSLATE_RETURN;
    x[0] = (uintptr_t)advice_key;
    x[8] = (uintptr_t)result;
    x[30] = advice_return;
    startup.input.menu_pad.enabled = true;
    startup.menu_layout_supported = true;
    require_tutorial(startup_inline_draw_svc(cpu, INLINE_ADVICE_LOOKUP_SVC) && x[16] &&
                     menu_narration_guest_text(cpu, (uintptr_t)result) == U"Press A on the cannon to fire",
                     "Advice::Set string overload returns controller copy for the cannon");
    require_tutorial(HeapFree(startup.heap, 0, (void *)(uintptr_t)result[2]), "advice translation ownership");
    startup.input.menu_pad.mouse_mode = true;
    require_tutorial(startup_inline_draw_svc(cpu, INLINE_ADVICE_LOOKUP_SVC) && !x[16],
                     "Advice::Set preserves native pointer wording");
    startup.input.menu_pad.mouse_mode = false;
    x[30] = advice_return + 4;
    require_tutorial(startup_inline_draw_svc(cpu, INLINE_ADVICE_LOOKUP_SVC) && !x[16],
                     "unrelated string callers retain their native translation");
    startup.menu_layout_supported = false;
    startup.input.menu_pad.enabled = false;
    for (const auto *key : {U"[CAMEL_MINIGAME_TUTORIAL_1]", U"[CAMEL_MINIGAME_TUTORIAL_2]"}) {
        const auto *camel = controller_tutorial_instruction(key);
        require_tutorial(camel && camel->inline_only && camel->button == GAME_MENU_A,
                         "camel panel instructions use inline A and preserve pointer wording");
    }
    const auto *rail = controller_tutorial_advice(U"Drag the mine cart to a new location");
    require_tutorial(rail && rail->button == GAME_MENU_RS_TILT &&
                     controller_tutorial_plain_text(*rail) == U"On the rails, tilt the right stick up or down to move the cart",
                     "rail advice shows a right-stick tilt glyph and a plain-text fallback");
    const auto *cart_planting = controller_tutorial_advice(U"Great work! You can plant on empty mine carts");
    require_tutorial(cart_planting && cart_planting->button == GAME_MENU_A,
                     "planting on a cart uses inline A");
    const auto *food = controller_tutorial_instruction(U"[PLANT_FOOD_TUTORIAL_1]");
    const auto *shovel = controller_tutorial_instruction(U"[ADVICE_CLICK_SHOVEL]");
    require_tutorial(food && food->button == GAME_MENU_Y, "Plant Food uses inline Y");
    require_tutorial(controller_tutorial_advice(U"Drag the Plant Food onto the plant") == food,
                     "resolved Plant Food lesson uses the controller instruction");
    require_tutorial(controller_tutorial_advice(controller_tutorial_plain_text(*food)) == food,
                     "already-localized Plant Food lesson keeps its inline Y");
    const auto *power = controller_tutorial_instruction(U"[TUTORIAL_POWERUPS_USE_POWERUP]");
    require_tutorial(power && power->button == GAME_MENU_A &&
                     std::u32string_view(power->text) == U"Great! Now press {button} to use the Power Up!",
                     "Power Ups tutorial places inline A after press");
    require_tutorial(controller_tutorial_advice(U"Great! Now use the Power Up!") == power &&
                     controller_tutorial_advice(controller_tutorial_plain_text(*power)) == power,
                     "native and localized Power Ups advice both use inline A");
    const auto *buy = controller_tutorial_advice(U"Spend those coins on more Plant Food!");
    require_tutorial(buy && buy == controller_tutorial_instruction(U"[ADVICE_BUY_PLANTFOOD]") &&
                     buy->button == GAME_MENU_Y &&
                     std::u32string_view(buy->text) == U"Hold {button} to spend those coins on Plant Food!",
                     "resolved purchase lesson uses the inline Y hold instruction");
    require_tutorial(controller_tutorial_advice(U"Hold Y to spend those coins on Plant Food!") == buy,
                     "localized purchase lesson keeps its inline Y");
    require_tutorial(shovel && shovel->button == GAME_MENU_B && std::u32string_view(shovel->text).find(U"hold") != std::u32string_view::npos,
                     "shovel uses hold B");
    require_tutorial(controller_tutorial_advice(U"Those backwards plants are in the way!\r\nDrag the shovel onto a plant to remove it!") == shovel,
                     "resolved shovel intro selects the controller instruction");
    require_tutorial(controller_tutorial_advice(controller_tutorial_plain_text(*shovel)) == shovel,
                     "already-localized shovel advice keeps its inline B");
    const auto *removal = controller_tutorial_advice(U"Drag the shovel onto a plant to remove it!");
    const auto *repeat = controller_tutorial_advice(U"Keep using the shovel to make room\r\nfor some Wall-nuts!");
    require_tutorial(removal && removal->button == GAME_MENU_B,
                     "resolved shovel removal uses B");
    require_tutorial(repeat && repeat->button == GAME_MENU_B,
                     "resolved repeated shovel advice uses B");
    require_tutorial(!controller_tutorial_advice(U"Those backwards zombies are in the way!"),
                     "unrelated resolved advice is preserved");
    const game_menu_inline_glyph drawn = {123, GAME_MENU_A, GAME_MENU_INLINE_NARRATION,
                                         {60, 12, 20, 20}, {0, 0, 120, 60}};
    startup.menu_inline_drawn = drawn;
    game_menu_view transition{};
    startup_present_inline_text(transition, 0);
    require_tutorial(transition.inline_label.kind == drawn.kind &&
                     transition.inline_label.bounds.x == drawn.bounds.x,
                     "a drawn narration glyph survives a missing post-draw actor");
    startup.menu_inline_drawn = {};
    transition = {};
    startup_present_inline_text(transition, 0);
    require_tutorial(!transition.inline_label.kind, "a frame without narration drawing has no glyph");
    const auto *narrative = controller_tutorial_instruction(U"[NARRATIVE_ESCAPEROOT_LOD_1]");
    require_tutorial(narrative && std::u32string_view(narrative->text).find(U"{NPC_ENTER:winnie}{SAY:winnie}") == 0,
                     "narration control tags preserved");
    const auto *sunflower = controller_tutorial_advice(U"Plant at least 3 Sunflowers!");
    require_tutorial(sunflower && controller_tutorial_button_count(*sunflower) == 3 &&
                     controller_tutorial_button(*sunflower, 0) == GAME_MENU_LB &&
                     controller_tutorial_button(*sunflower, 1) == GAME_MENU_RB &&
                     controller_tutorial_button(*sunflower, 2) == GAME_MENU_A,
                     "resolved Sunflower advice uses the seed shortcuts and plant button");
    require_tutorial(controller_tutorial_button_count(tutorial1_drag_seed) == 2 &&
                     controller_tutorial_button(tutorial1_drag_seed, 0) == GAME_MENU_LS &&
                     controller_tutorial_button(tutorial1_drag_seed, 1) == GAME_MENU_RS &&
                     controller_tutorial_plain_text(tutorial1_drag_seed) ==
                         U"Nicely done! You can also press the left stick + the right stick to toggle mouse mode.",
                     "opening tutorial mouse advice shows only the toggle shortcut");
    require_tutorial(controller_tutorial_button_count(camel_mouse_hint) == 2 &&
                     controller_tutorial_button(camel_mouse_hint, 0) == GAME_MENU_LS &&
                     controller_tutorial_button(camel_mouse_hint, 1) == GAME_MENU_RS &&
                     controller_tutorial_plain_text(camel_mouse_hint) ==
                         U"Press the left stick + the right stick to toggle mouse mode." &&
                     camel_mouse_hint.native_text == U"Press LS + RS to toggle mouse mode.",
                     "Camel mouse advice shows only the toggle shortcut");
    const auto *turbo = controller_tutorial_advice(U"Tap the Turbo button to activate it.");
    require_tutorial(turbo && turbo->button == GAME_MENU_VIEW &&
                     controller_tutorial_plain_text(*turbo) == U"Press View to turn Fast Forward on",
                     "Fast Forward advice uses View with a readable fallback");
    const auto *cannon = controller_tutorial_advice(U"Tap on the coconut cannon to make it fire");
    require_tutorial(cannon && cannon->button == GAME_MENU_A &&
                     controller_tutorial_plain_text(*cannon) == U"Press A on the cannon to fire",
                     "Coconut Cannon advice uses inline A and a matching fallback");
    require_tutorial(gameplay_cannon_fire_advice(cannon) && !gameplay_cannon_fire_advice(food),
                     "cannon advice uses the live label path without changing Plant Food");
    game_gameplay_view cannon_challenge{};
    cannon_challenge.cannon_minigame = true;
    require_tutorial(gameplay_lawn_gesture_button(cpu, cannon_challenge, 1, 2, 1u << GAME_MENU_A) == GAME_MENU_A &&
                     gameplay_lawn_gesture_button(cpu, cannon_challenge, 1, 2, 1u << GAME_MENU_RS) == GAME_MENU_BUTTONS &&
                     gameplay_lawn_gesture_button(cpu, cannon_challenge, -1, 2, 1u << GAME_MENU_A) == GAME_MENU_BUTTONS,
                     "the seedless cannon challenge uses A even when no plant lookup is available");
    for (const auto &hint : controller_plant_card_hints) {
        const std::u32string_view text = hint.text;
        const auto first = text.find(U"{button}");
        const auto second = first == text.npos ? text.npos : text.find(U"{button}", first + 8);
        require_tutorial(controller_plant_card_hint(hint.native_text) == &hint &&
                         hint.button == GAME_MENU_A && first != text.npos &&
                         controller_tutorial_button_count(hint) == (second == text.npos ? 1u : 2u) &&
                         controller_tutorial_plain_text(hint).find(U"{button}") == text.npos,
                         "plant card hints match native text and provide an A glyph for every action");
    }
    require_tutorial(!controller_plant_card_hint(U"Tap when charged to release tarot card powers"),
                     "Magic-shroom keeps its native card text until its action is covered");
    const auto *escape_root = menu_narration_body_instruction(escape_root_lesson);
    require_tutorial(escape_root && controller_tutorial_button_count(*escape_root) == 3 &&
                     controller_tutorial_button(*escape_root, 0) == GAME_MENU_A &&
                     controller_tutorial_button(*escape_root, 1) == GAME_MENU_A &&
                     controller_tutorial_button(*escape_root, 2) == GAME_MENU_B,
                     "Escape Root uses A to select both plants and B to cancel");
    const auto *missiletoe = controller_tutorial_instruction(U"[NARRATIVE_MISSILETOE_LOD_1]");
    require_tutorial(missiletoe && controller_tutorial_button_count(*missiletoe) == 2 &&
                     controller_tutorial_button(*missiletoe, 0) == GAME_MENU_A &&
                     controller_tutorial_button(*missiletoe, 1) == GAME_MENU_A &&
                     menu_narration_body_instruction(controller_tutorial_narration_body(
                         controller_tutorial_plain_text(*missiletoe))) == missiletoe &&
                     menu_narration_body_instruction(controller_tutorial_narration_body(missiletoe->native_text)) ==
                         missiletoe,
                     "Missile Toe accepts both native and adapted narration copy");
    require_tutorial(!menu_narration_body_instruction(U"Press A to read unrelated story text."),
                     "only mapped narration bodies replace their native text");
    HeapDestroy(startup.heap);
    startup.heap = nullptr;
    printf("PASS: %zu controller text keys, resolved shovel advice, guest UTF-32 ownership, glyph fallbacks, narrative tags and unrelated text\n", keys.size());
}
