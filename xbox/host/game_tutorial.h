/* Rendering recovery for the first tutorial in Reflourished 1.5.0. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_TUTORIAL_H
#define PVZ2_GAME_TUTORIAL_H

enum {
    TRANSITION_OVERLAY_TYPE = 0x24c3e80,
    TRANSITION_OVERLAY_ACTIVE = 0xf8,
};

static uint64_t startup_tutorial_read_pointer(void *cpu, uint64_t address)
{
    uint64_t value = 0;
    if (address) memcpy(&value, startup_host_ptr(cpu, address), sizeof value);
    return value;
}

static int startup_tutorial_draw_flag(void *cpu, uint8_t **draw_flag)
{
    const uint64_t pvz2 = kGuestModules[2].base;
    const uint64_t finish_transition = pvz2 + 0x1327ee0;
    const uint64_t hide_busy_animation = pvz2 + 0x12c6d54;
    uint64_t app, board;
    __try {
        const uint64_t app_slot = startup_tutorial_read_pointer(cpu, pvz2 + 0x2511918);
        app = startup_tutorial_read_pointer(cpu, app_slot);
        board = app ? startup_tutorial_read_pointer(cpu, app + 0x9a8) : 0;
        if (board != startup.tutorial_direct_board) startup.tutorial_direct_board = 0;
        if (!board) return 1;
        if (!startup.tutorial_direct_board) {
            int32_t phase;
            memcpy(&phase, startup_host_ptr(cpu, board + 0xe0), sizeof phase);
            if (phase != 4) return 1;
            const uint64_t board_manager = startup_tutorial_read_pointer(cpu, board + 0x20);
            if (!board_manager || !startup_tutorial_read_pointer(cpu, board_manager + 0xe0)) return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        startup.tutorial_direct_board = 0;
        return 1;
    }

    __try {
        if (!startup.tutorial_direct_board) {
            const uint64_t manager = startup_tutorial_read_pointer(cpu, app + 0x380);
            const uint64_t modal = manager ? startup_tutorial_read_pointer(cpu, manager + 0xe0) : 0;
            if (startup_tutorial_read_pointer(cpu, modal) != pvz2 + 0x24936e0) return 1; /* PVZ2UIDialog */

            uint64_t transition = 0, busy = 0;
            uint64_t node = startup_tutorial_read_pointer(cpu, manager + 0x10);
            for (unsigned i = 0; i < 64 && node && node != manager + 8; ++i) {
                const uint64_t widget = startup_tutorial_read_pointer(cpu, node + 0x10);
                const uint64_t type = startup_tutorial_read_pointer(cpu, widget);
                if (type == pvz2 + TRANSITION_OVERLAY_TYPE) transition = widget;
                if (type == pvz2 + 0x24bc2c0) busy = widget; /* BusyAnimationManager */
                if (transition && busy) break;
                node = startup_tutorial_read_pointer(cpu, node + 8);
            }

            uint32_t busy_requests;
            if (!transition || !busy) return 1;
            memcpy(&busy_requests, startup_host_ptr(cpu, busy + 0x110), sizeof busy_requests);
            if (busy_requests || !*(const uint8_t *)startup_host_ptr(cpu, busy + 0x115) ||
                !*(const uint8_t *)startup_host_ptr(cpu, transition + TRANSITION_OVERLAY_ACTIVE)) return 1;
            if (!startup_has_code(finish_transition) || !startup_has_code(hide_busy_animation)) return 1;

            /* The tutorial choice can become modal before the loading widgets finish.
             * Deliver their pending cleanup now that the busy requests have drained. */
            const unsigned long long transition_args[] = {transition};
            const unsigned long long busy_args[] = {busy};
            startup.result->launch_step = "finish tutorial loading transition";
            startup.result->entry = finish_transition;
            if (startup_guest_callback(cpu, finish_transition, transition_args, 1)) return 0;
            startup.result->entry = hide_busy_animation;
            if (startup_guest_callback(cpu, hide_busy_animation, busy_args, 1)) return 0;
            startup.result->entry = 0;
            startup.tutorial_direct_board = board;
        }

        /* The tutorial board can retain the loading scene's offscreen target.
         * Draw it directly to the game surface until the next board takes over. */
        *draw_flag = (uint8_t *)startup_host_ptr(cpu, app + 0x868);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

#endif
