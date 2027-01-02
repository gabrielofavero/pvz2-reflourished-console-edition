/* Timing of the guest work submitted for one frame. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_FRAME_TIMING_H
#define PVZ2_GAME_FRAME_TIMING_H

typedef struct {
    unsigned long long started_us;
    unsigned long long input_us, queue_us, draw_us, capture_us;
    unsigned long long native_draw_us, draw_lock_us;
    // Cumulative counters include guest worker activity.
    unsigned long long obb_bytes_read, obb_read_us, decompress_us;
} game_frame_timing;

#endif
