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
    const auto *key = static_cast<const char32_t *>(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT));
    if (*key != U'[') return nullptr;
    // Native advice owns a terminated catalog key; bound reads to the longest expected key.
    size_t length = 0;
    while (length < 128 && key[length]) ++length;
    return length < 128 ? controller_tutorial_instruction({key, length}) : nullptr;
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
