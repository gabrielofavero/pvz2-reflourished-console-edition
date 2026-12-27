/* Controller wording for native lawn advice. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_TUTORIAL_ADVICE_H
#define PVZ2_GUEST_TUTORIAL_ADVICE_H

enum {
    PLAY_BOARD_ADVICE = 0x318, PLAY_BOARD_ADVICE_KEY = 0x360, PLAY_ADVICE_TEXT = 0x8, PLAY_ADVICE_LABEL = 0x618,
    PLAY_ADVICE_LABEL_RETURN = 0x142fd74,
};

#include "controller_tutorial_text.h"

static const gameplay_advice_instruction *gameplay_tutorial_instruction(void *cpu, uint64_t advice)
{
    if (!advice) return nullptr;
    const auto *text = static_cast<const char32_t *>(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT));
    // Advice can own either a catalog key or an already-resolved instruction.
    size_t length = 0;
    while (length < 128 && text[length]) ++length;
    if (length == 0 || length == 128) return nullptr;
    if (const auto *instruction = controller_tutorial_advice({text, length})) return instruction;

    // The Camel module also retains the catalog key on the board when the advice
    // stores translated text. Use it so controller prompts work in every locale.
    const auto app = gameplay_lawn_app(cpu);
    if (!app) return nullptr;
    const auto board = menu_read_pointer(cpu, app + MENU_APP_BOARD);
    if (!board || menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE) != advice) return nullptr;
    const auto key = board + PLAY_BOARD_ADVICE_KEY;
    if (!(menu_read_int(cpu, key) & 1)) return nullptr;
    const auto size = menu_read_pointer(cpu, key + 8);
    const auto data = menu_read_pointer(cpu, key + 16);
    if (!data || size != std::u32string_view(U"[CAMEL_MINIGAME_TUTORIAL_1]").size()) return nullptr;
    const auto *instruction = controller_tutorial_instruction(
        {static_cast<const char32_t *>(startup_host_ptr(cpu, data)), (size_t)size});
    return instruction && instruction->inline_only ? instruction : nullptr;
}

static void gameplay_capture_tutorial_advice(void *cpu, game_menu_view *view, uint64_t board)
{
    const auto &state = startup.gameplay_controller;
    if (!game_controller_prompts(startup.input) || (state.board == board && state.pointer_active)) return;
    const uint64_t advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
    const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
    if (!instruction) return;

    view->inline_notice = gameplay_hud_target(advice, instruction->button, view->surface);
    view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
}

#endif
