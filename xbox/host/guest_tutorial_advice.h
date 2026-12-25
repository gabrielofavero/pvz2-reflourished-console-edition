/* Controller wording for native lawn advice. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_TUTORIAL_ADVICE_H
#define PVZ2_GUEST_TUTORIAL_ADVICE_H

enum {
    PLAY_BOARD_ADVICE = 0x318, PLAY_ADVICE_TEXT = 0x8, PLAY_ADVICE_LABEL = 0x618,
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
    return length < 128 ? controller_tutorial_advice({text, length}) : nullptr;
}

static void gameplay_capture_tutorial_advice(void *cpu, game_menu_view *view, uint64_t board)
{
    const auto &state = startup.gameplay_controller;
    if (!game_controller_prompts(startup.input) || (state.board == board && state.pointer_active)) return;
    if (startup.power_demo_instruction && startup.power_demo_bar == map_hud_widget(cpu, "UITutorialDemoBar") &&
        gameplay_hud_visible(cpu, startup.power_demo_bar)) {
        view->inline_notice = gameplay_hud_target(startup.power_demo_bar, GAME_MENU_X, view->surface);
        view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
        return;
    }
    const uint64_t advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
    const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
    if (!instruction) return;

    view->inline_notice = gameplay_hud_target(advice, instruction->button, view->surface);
    view->inline_notice.inline_glyph = GAME_MENU_INLINE_TUTORIAL_ADVICE;
}

#endif
