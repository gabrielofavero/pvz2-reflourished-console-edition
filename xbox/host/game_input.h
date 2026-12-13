/* Android UI events for controller and text input. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_INPUT_H
#define PVZ2_GAME_INPUT_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum {
    GAME_INPUT_TOUCH = 0, GAME_INPUT_KEY = 1, GAME_INPUT_TEXT = 6,
    GAME_TOUCH_DOWN = 0, GAME_TOUCH_MOVE = 1, GAME_TOUCH_UP = 3, GAME_TOUCH_CANCEL = 4,
    GAME_TEXT_COMMIT = 0, GAME_TEXT_DELETE = 3,
    GAME_KEY_BACK = 4, GAME_KEY_ENTER = 66,
    GAME_KEYBOARD_HIDDEN = 0, GAME_KEYBOARD_TEXT = 1, GAME_KEYBOARD_NUMERIC = 2,
    GAME_INPUT_SOUND_SVC = 4098,
};

typedef enum {
    GAME_SCREEN_UNKNOWN, GAME_SCREEN_TITLE, GAME_SCREEN_MAP, GAME_SCREEN_CHOOSER, GAME_SCREEN_LAWN,
    GAME_SCREEN_TUTORIAL_CHOICE
} game_input_screen;

enum {
    GAME_SPOT_PAUSE, GAME_SPOT_SPEED, GAME_SPOT_SHOVEL, GAME_SPOT_FOOD,
    GAME_SPOT_BACK, GAME_SPOT_ALMANAC, GAME_SPOT_ZEN, GAME_SPOT_TRAVEL_LOG, GAME_SPOT_SHOP,
    GAME_SPOT_VASEBREAKER, GAME_SPOT_EVENT, GAME_SPOT_ROCK, GAME_SPOT_RESELECT,
    GAME_SPOT_UPGRADE, GAME_SPOT_VIEW_LAWN, GAME_SPOT_LAST_STAND, GAME_SPOT_COUNT
};

typedef struct { float x, y; int present; } game_input_spot;

typedef struct {
    uint64_t board, dialog;
    game_input_screen screen;
    int columns, rows, seed_count, phase;
    int modal, conveyor, last_stand, targeting, hud_read, tutorial, tutorial_ready;
    game_input_spot spots[GAME_SPOT_COUNT];
} game_input_view;

typedef struct {
    unsigned generation, low, high, milliseconds;
} game_input_vibration;

typedef struct {
    uint32_t type, action;
    int x, y, previous_x, previous_y;
    double time;
    char text[256];
} game_input_event;

typedef struct {
    game_input_event events[32];
    unsigned count, delivered;
    game_input_view view;
    game_input_vibration sound;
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

/* UI_ProcessEvents uses a 16-byte header followed by little-endian Android records.
 * Leave an event queued if the caller cannot fit its complete record. */
static inline unsigned game_input_drain(game_input_queue *queue, void *destination, size_t capacity)
{
    if (capacity < 16) return 0;
    unsigned char *buffer = (unsigned char *)destination;
    memset(buffer, 0, capacity);
    size_t used = 16;
    unsigned sent = 0, records = 0;
    while (sent < queue->count) {
        const game_input_event *event = &queue->events[sent];
        const size_t length = event->type == GAME_INPUT_TEXT ? strlen(event->text) : 0;
        const size_t bytes = event->type == GAME_INPUT_TOUCH ? 48 :
                             event->type == GAME_INPUT_KEY ? 64 : 12 + ((length + 3) & ~(size_t)3);
        if (bytes > capacity - used) break;
        unsigned char *dest = buffer + used;
        if (event->type == GAME_INPUT_TOUCH) {
            uint32_t words[12] = {GAME_INPUT_TOUCH, 1, (uint32_t)event->x, (uint32_t)event->y,
                                  (uint32_t)event->previous_x, (uint32_t)event->previous_y, 1,
                                  0, 0, event->action, 0xdeadbeef, 0xdeadbeef};
            memcpy(words + 7, &event->time, sizeof event->time);
            memcpy(dest, words, sizeof words);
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
