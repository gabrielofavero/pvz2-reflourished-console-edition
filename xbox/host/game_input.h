/* Android UI events for pointer and keyboard input. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_INPUT_H
#define PVZ2_GAME_INPUT_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "game_menu.h"

enum {
    GAME_INPUT_TOUCH = 0, GAME_INPUT_KEY = 1, GAME_INPUT_TEXT = 6,
    GAME_INPUT_MOUSE_WHEEL = 7, /* Host-only event expanded into a guest touch gesture. */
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
} game_input_event;

typedef struct {
    game_input_event events[32];
    unsigned count, delivered;
    int menu_wheel_allowed;
    game_edit_field edit_field;
    game_menu_pad menu_pad;
} game_input_queue;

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
                                          int previous_x, int previous_y, double time)
{
    uint32_t words[12] = {GAME_INPUT_TOUCH, 1, (uint32_t)x, (uint32_t)y,
                          (uint32_t)previous_x, (uint32_t)previous_y, 1,
                          0, 0, action, 0xdeadbeef, 0xdeadbeef};
    memcpy(words + 7, &time, sizeof time);
    memcpy(dest, words, sizeof words);
}

/* UI_ProcessEvents uses a 16-byte header followed by little-endian Android records.
 * Leave an event queued if the caller cannot fit its complete record. */
static inline unsigned game_input_drain(game_input_queue *queue, void *destination, size_t capacity)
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
            /* Recheck the modal after any preceding input has had a chance to run. */
            if (records) break;
            if (!queue->menu_wheel_allowed) {
                ++sent;
                continue;
            }
        }
        const size_t length = event->type == GAME_INPUT_TEXT ? strlen(event->text) : 0;
        const size_t bytes = event->type == GAME_INPUT_TOUCH ? 48 :
                             event->type == GAME_INPUT_KEY ? 64 :
                             event->type == GAME_INPUT_MOUSE_WHEEL ? 144 : 12 + ((length + 3) & ~(size_t)3);
        if (bytes > capacity - used) break;
        unsigned char *dest = buffer + used;
        if (event->type == GAME_INPUT_TOUCH) {
            game_input_write_touch(dest, event->action, event->x, event->y,
                                   event->previous_x, event->previous_y, event->time);
        } else if (event->type == GAME_INPUT_MOUSE_WHEEL) {
            /* Let Android hit-test from the hovered point. Cancel the gesture in place
             * of sending a button release. */
            game_input_write_touch(dest, GAME_TOUCH_DOWN, event->previous_x, event->previous_y,
                                   event->previous_x, event->previous_y, event->time);
            game_input_write_touch(dest + 48, GAME_TOUCH_MOVE, event->x, event->y,
                                   event->previous_x, event->previous_y, event->time);
            game_input_write_touch(dest + 96, GAME_TOUCH_CANCEL, event->x, event->y,
                                   event->x, event->y, event->time);
            records += 2;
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
        if (event->type == GAME_INPUT_MOUSE_WHEEL) break;
    }
    memcpy(buffer, &records, sizeof records);
    queue->delivered += records;
    queue->count -= sent;
    memmove(queue->events, queue->events + sent, queue->count * sizeof *queue->events);
    return records;
}

#endif
