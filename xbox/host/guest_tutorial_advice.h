/* Controller wording for native lawn advice. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_TUTORIAL_ADVICE_H
#define PVZ2_GUEST_TUTORIAL_ADVICE_H

enum {
    PLAY_BOARD_ADVICE = 0x318, PLAY_BOARD_ADVICE_KEY = 0x360, PLAY_ADVICE_TEXT = 0x8, PLAY_ADVICE_LABEL = 0x618,
    PLAY_ADVICE_DURATION = 0x20c, PLAY_ADVICE_STYLE = 0x210, PLAY_ADVICE_SIZE = 0x620,
    PLAY_ADVICE_CREATE = 0x142eaac, PLAY_ADVICE_DESTROY = 0x142eaec, PLAY_ADVICE_SET = 0x142ec4c,
    PLAY_ADVICE_UPDATE = 0x142f4e4, PLAY_ADVICE_DRAW = 0x142f610,
    PLAY_BOARD_ADVICE_DRAW_RETURN = 0xab9bf8, PLAY_ADVICE_LABEL_RETURN = 0x142fd74,
    PLAY_ADVICE_BOTTOM_FIVE_SECONDS = 9, PLAY_ADVICE_CAMEL_READY = 25, PLAY_ADVICE_CAMEL_MATCH = 27,
};

#include "controller_tutorial_text.h"

static constexpr gameplay_advice_instruction tutorial1_plant_seed = {
    U"[ADVICE_CLICK_SEED_PACKET]", U"Press {button} to plant a seed packet on the grass!", GAME_MENU_A,
    U"Drag a seed packet to the grass!", true,
};
static constexpr gameplay_advice_instruction tutorial1_drag_seed = {
    U"[ADVICE_PLANTED_PEASHOOTER]", U"Nicely Done! You can also press {button} + {button} to toggle mouse,\n"
    U"{button} or {button} to click and {button} {button} to change the sensibility",
    GAME_MENU_LS, U"Nicely done! You can also plant by tapping\r\nthe seed packet and then the lawn.", true,
    {GAME_MENU_RS, GAME_MENU_A, GAME_MENU_RT, GAME_MENU_DPAD_LEFT_GLYPH, GAME_MENU_DPAD_RIGHT_GLYPH},
};

static const gameplay_advice_instruction *gameplay_tutorial1_planting_instruction(std::u32string_view text)
{
    if (text == tutorial1_plant_seed.key || text == tutorial1_plant_seed.native_text ||
        text == U"[ADVICE_CLICK_ON_GRASS]") return &tutorial1_plant_seed;
    if (text == tutorial1_drag_seed.key || text == tutorial1_drag_seed.native_text)
        return &tutorial1_drag_seed;
    return nullptr;
}

static constexpr gameplay_advice_instruction camel_mouse_hint = {
    {}, U"You can also press {button} + {button} to toggle mouse mode,\n"
    U"{button} or {button} to click and {button} {button} to change the sensibility",
    GAME_MENU_LS, U"You can also press LS + RS to toggle mouse mode,\r\n"
    U"A or RT to click and D-pad left/right to change the sensibility", true,
    {GAME_MENU_RS, GAME_MENU_A, GAME_MENU_RT, GAME_MENU_DPAD_LEFT_GLYPH, GAME_MENU_DPAD_RIGHT_GLYPH},
};

static bool gameplay_advice_countdown_visible(void *cpu, uint64_t advice)
{
    const int style = menu_read_int(cpu, advice + PLAY_ADVICE_STYLE);
    return style >= PLAY_ADVICE_CAMEL_READY && style <= PLAY_ADVICE_CAMEL_MATCH &&
           menu_read_float(cpu, advice + PLAY_ADVICE_DURATION) > 0;
}

static bool gameplay_call_advice(void *cpu, unsigned pc, const unsigned long long *args, unsigned count)
{
    const auto entry = kGuestModules[2].base + pc;
    return startup_has_code(entry) && !startup_guest_callback(cpu, entry, args, count);
}

// Keep the timed hint on its own native advice instance so the board's lesson can resume.
static bool gameplay_force_advice(void *cpu, std::u32string_view text)
{
    if (!startup.gameplay_native_advice_draw || text.empty() || text.size() >= 128) return false;
    if (!startup.gameplay_forced_advice) {
        auto *storage = HeapAlloc(startup.heap, HEAP_ZERO_MEMORY, PLAY_ADVICE_SIZE);
        if (!storage) return false;
        const unsigned long long args[] = {startup_guest_ptr(cpu, storage)};
        if (!gameplay_call_advice(cpu, PLAY_ADVICE_CREATE, args, 1)) {
            HeapFree(startup.heap, 0, storage);
            return false;
        }
        startup.gameplay_forced_advice = args[0];
    }
    char32_t buffer[128] = {};
    memcpy(buffer, text.data(), text.size() * sizeof(char32_t));
    const uint64_t string[] = {_countof(buffer) | 1u, text.size(), startup_guest_ptr(cpu, buffer)};
    const unsigned long long args[] = {startup.gameplay_forced_advice, startup_guest_ptr(cpu, string),
                                       PLAY_ADVICE_BOTTOM_FIVE_SECONDS};
    return gameplay_call_advice(cpu, PLAY_ADVICE_SET, args, 3);
}

static void gameplay_update_forced_advice(void *cpu, uint64_t board)
{
    const unsigned long long args[] = {startup.gameplay_forced_advice};
    if (args[0] && menu_read_float(cpu, args[0] + PLAY_ADVICE_DURATION) > 0 &&
        gameplay_call_advice(cpu, PLAY_ADVICE_UPDATE, args, 1) &&
        menu_read_float(cpu, args[0] + PLAY_ADVICE_DURATION) > 0)
        startup.gameplay_forced_advice_source = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
}

static const gameplay_advice_instruction *gameplay_tutorial_instruction(void *cpu, uint64_t advice)
{
    if (!advice) return nullptr;
    if (advice == startup.gameplay_forced_advice) return &camel_mouse_hint;
    const auto *text = static_cast<const char32_t *>(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT));
    // Advice can own either a catalog key or an already-resolved instruction.
    size_t length = 0;
    while (length < 128 && text[length]) ++length;
    if (length == 0 || length == 128) return nullptr;
    const std::u32string_view message{text, length};
    const auto *instruction = controller_tutorial_advice(message);

    // The board retains the catalog key when advice stores already-translated text.
    const auto app = gameplay_lawn_app(cpu);
    const auto board = app ? menu_read_pointer(cpu, app + MENU_APP_BOARD) : 0;
    if (!board || menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE) != advice) return instruction;
    const bool opening_lesson = gameplay_board_level(cpu, board) == "tutorial1";
    if (instruction && !opening_lesson) return instruction;
    const auto key = menu_narration_guest_text(cpu, board + PLAY_BOARD_ADVICE_KEY);
    if (opening_lesson) {
        if (const auto *planting = gameplay_tutorial1_planting_instruction(key)) return planting;
        if (const auto *planting = gameplay_tutorial1_planting_instruction(message)) return planting;
    }
    if (instruction) return instruction;
    const auto *key_instruction = controller_tutorial_instruction(key);
    return key_instruction && (key_instruction->inline_only || !key_instruction->native_text.empty())
        ? key_instruction : nullptr;
}

static void gameplay_capture_tutorial_advice(void *cpu, game_menu_view *view, uint64_t board)
{
    const uint64_t advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
    if (advice && advice == startup.gameplay_forced_advice_source) {
        view->inline_notice = gameplay_hud_target(startup.gameplay_forced_advice, camel_mouse_hint.button, view->surface);
        view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
        return;
    }
    const auto &state = startup.gameplay_controller;
    if (!game_controller_prompts(startup.input) || (state.board == board && state.pointer_active)) return;
    const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
    if (!instruction) return;

    view->inline_notice = gameplay_hud_target(advice, instruction->button, view->surface);
    view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
}

#endif
