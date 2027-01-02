/* Android UI events for pointer and keyboard input. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_INPUT_H
#define PVZ2_GAME_INPUT_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "game_menu.h"
#include "game_coop_session.h"
#include "game_surface_geometry.h"

enum {
    GAME_INPUT_TOUCH = 0, GAME_INPUT_KEY = 1, GAME_INPUT_TEXT = 6,
    GAME_INPUT_MOUSE_WHEEL = 7, /* Host-only event handled by the menu scroll control. */
    GAME_TOUCH_DOWN = 0, GAME_TOUCH_MOVE = 1, GAME_TOUCH_UP = 3, GAME_TOUCH_CANCEL = 4,
    GAME_TEXT_COMMIT = 0, GAME_TEXT_DELETE = 3,
    GAME_KEY_BACK = 4, GAME_KEY_ENTER = 66, GAME_KEY_BACKSPACE = 67,
    GAME_KEYBOARD_HIDDEN = 0, GAME_KEYBOARD_TEXT = 1, GAME_KEYBOARD_NUMERIC = 2,
    GAME_EDIT_SNAPSHOT_CAPACITY = 256,
};

typedef struct {
    uint64_t widget;
    unsigned length;
    unsigned limit;
    bool profile_name;
    uint32_t text[GAME_EDIT_SNAPSHOT_CAPACITY];
} game_edit_field;

typedef struct {
    uint32_t type, action;
    int x, y, previous_x, previous_y;
    double time;
    uint64_t edit_target;
    char text[256];
    uint32_t touch_id;
} game_input_event;

typedef struct {
    game_input_event events[32];
    unsigned count, delivered, touches_down;
    struct { int x, y; bool active, native; } menu_mouse;
    game_edit_field edit_field;
    game_menu_pad menu_pad;
    game_controller_roster controllers; // Borrowed from the input provider until its next poll.
    game_coop_session coop;
    unsigned keyboard_shortcuts, controller_losses, controller_recoveries;
    bool retain_controller_prompts, keyboard_prompts, pointer_busy, pause_requested, primary_activated;
} game_input_queue;

static inline const game_controller_sample *game_input_route_controllers(
    game_input_queue &queue, game_controller_roster roster)
{
    queue.controllers = roster;
    const unsigned losses = game_coop_update_connections(queue.coop, roster);
    queue.controller_losses |= losses;
    queue.pause_requested |= losses != 0;
    const bool had_primary = queue.coop.primary != 0;
    const unsigned missing = game_coop_missing(queue.coop);
    const auto *primary = game_coop_primary(queue.coop, roster, !queue.pause_requested);
    if (!queue.pause_requested) game_coop_reconnect_secondary(queue.coop, roster);
    queue.controller_recoveries |= missing & ~game_coop_missing(queue.coop);
    queue.primary_activated = !had_primary && queue.coop.primary;
    return primary;
}

static constexpr bool game_controller_prompts(const game_input_queue &queue)
{
    return !queue.keyboard_prompts && !queue.menu_pad.mouse_mode &&
           (queue.menu_pad.enabled || queue.retain_controller_prompts);
}

typedef void (*game_input_poll)(void *, game_input_queue *, int *keyboard);

static inline game_input_event *game_input_push(game_input_queue *queue, uint32_t type, uint32_t action)
{
    if (queue->count == sizeof queue->events / sizeof *queue->events) return NULL;
    game_input_event *event = &queue->events[queue->count++];
    memset(event, 0, sizeof *event);
    event->type = type;
    event->action = action;
    return event;
}

static inline void game_input_write_key(unsigned char *dest, const game_input_event *event, unsigned down)
{
    uint32_t words[8] = {GAME_INPUT_KEY, event->action, down, 0, 0, 0, 0, 0xdeadbeef};
    memcpy(words + 4, &event->time, sizeof event->time);
    memcpy(dest, words, sizeof words);
}

static inline void game_input_write_touch(unsigned char *dest, uint32_t action, int x, int y,
                                          int previous_x, int previous_y, double time, uint32_t id = 1)
{
    uint32_t words[12] = {GAME_INPUT_TOUCH, id, (uint32_t)x, (uint32_t)y,
                          (uint32_t)previous_x, (uint32_t)previous_y, 1,
                          0, 0, action, 0xdeadbeef, 0xdeadbeef};
    memcpy(words + 7, &time, sizeof time);
    memcpy(dest, words, sizeof words);
}

/* UI_ProcessEvents uses a 16-byte header followed by little-endian Android records.
 * Leave an event queued if the caller cannot fit its complete record. */
static inline unsigned game_input_drain(game_input_queue *queue, void *destination, size_t capacity,
                                        const game_surface_geometry &surface)
{
    if (capacity < 16) return 0;
    unsigned char *buffer = (unsigned char *)destination;
    memset(buffer, 0, capacity);
    size_t used = 16;
    unsigned sent = 0, records = 0;
    const uint64_t edit_target = queue->count ? queue->events[0].edit_target : 0;
    while (sent < queue->count) {
        const game_input_event *event = &queue->events[sent];
        if (event->edit_target != edit_target) break;
        if (edit_target && edit_target != queue->edit_field.widget) {
            ++sent;
            continue;
        }
        if (event->type == GAME_INPUT_MOUSE_WHEEL) {
            /* Process against live menu geometry after preceding guest input runs. */
            break;
        }
        const size_t length = event->type == GAME_INPUT_TEXT ? strlen(event->text) : 0;
        const size_t bytes = event->type == GAME_INPUT_TOUCH ? 48 :
                             event->type == GAME_INPUT_KEY ? 64 :
                             12 + ((length + 3) & ~(size_t)3);
        if (bytes > capacity - used) break;
        unsigned char *dest = buffer + used;
        if (event->type == GAME_INPUT_TOUCH) {
            const auto id = event->touch_id ? event->touch_id : 1;
            game_input_write_touch(dest, event->action, game_surface_input_x(surface, event->x),
                                   game_surface_input_y(surface, event->y), game_surface_input_x(surface, event->previous_x),
                                   game_surface_input_y(surface, event->previous_y), event->time, id);
            if (id < 32) {
                if (event->action == GAME_TOUCH_DOWN) queue->touches_down |= 1u << id;
                if (event->action == GAME_TOUCH_UP || event->action == GAME_TOUCH_CANCEL)
                    queue->touches_down &= ~(1u << id);
            }
        } else if (event->type == GAME_INPUT_KEY) {
            game_input_write_key(dest, event, 1);
            game_input_write_key(dest + 32, event, 0);
            ++records;
        } else {
            const uint32_t header[] = {GAME_INPUT_TEXT, event->action, (uint32_t)length};
            memcpy(dest, header, sizeof header);
            memset(dest + sizeof header, 0, bytes - sizeof header);
            memcpy(dest + sizeof header, event->text, length);
        }
        used += bytes;
        ++sent;
        ++records;
    }
    memcpy(buffer, &records, sizeof records);
    queue->delivered += records;
    queue->count -= sent;
    memmove(queue->events, queue->events + sent, queue->count * sizeof *queue->events);
    return records;
}

#endif
