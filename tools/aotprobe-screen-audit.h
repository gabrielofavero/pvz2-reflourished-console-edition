/* Silent desktop navigation using the same menu adapter as Xbox. SPDX-License-Identifier: MIT */
#ifndef AOTPROBE_SCREEN_AUDIT_H
#define AOTPROBE_SCREEN_AUDIT_H

typedef struct {
    char from[48], to[48], text[25];
    unsigned buttons, row_id;
    float x, y;
    bool keyboard, link, hold, unchanged;
} audit_step;

typedef struct {
    angle_surface *surface;
    audit_step steps[16];
    unsigned count, next, stable;
    unsigned row_direction, row_cooldown, target_fps;
    unsigned web_requests, expected_link, suspended_frames;
    unsigned held_buttons, hold_frames;
    const char *screen;
    int settings_fps, sent, done;
    bool dismiss_keyboard, unexpected_transition;
} screen_audit;

static bool audit_parse_action(audit_step *step, const char *action)
{
    static const char *buttons[] = {"a", "b", "x", "y", "lb", "rb", "view", "menu", "lt", "rt", "ls", "rs"};
    static_assert(sizeof buttons / sizeof *buttons == GAME_MENU_BUTTONS);
    for (unsigned i = 0; i < GAME_MENU_BUTTONS; ++i) {
        if (strcmp(action, buttons[i])) continue;
        step->buttons = 1u << i;
        return true;
    }
    static const char *directions[] = {"up", "down", "left", "right"};
    const bool stick = strncmp(action, "stick-", 6) == 0;
    const char *direction = stick ? action + 6 : action;
    for (unsigned i = 0; i < (sizeof directions / sizeof *directions); ++i) {
        if (strcmp(direction, directions[i])) continue;
        if (!stick) step->buttons = GAME_MENU_UP << i;
        else if (i < 2) step->y = i == 0 ? 1.0f : -1.0f;
        else step->x = i == 2 ? -1.0f : 1.0f;
        return true;
    }
    if (!strcmp(action, "dismiss")) {
        step->keyboard = true;
        return true;
    }
    if (!strcmp(action, "link")) {
        step->buttons = 1u << GAME_MENU_A;
        step->link = true;
        return true;
    }
    if (!strncmp(action, "commit=", 7)) {
        const char *value = action + 7;
        const size_t length = strlen(value);
        if (!length || length >= sizeof step->text ||
            strspn(value, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ") != length) return false;
        strcpy_s(step->text, sizeof step->text, value);
        step->keyboard = true;
        return true;
    }
    return false;
}

static int audit_parse(screen_audit *audit, const char *spec)
{
    char copy[2048];
    if (!*spec || strlen(spec) >= sizeof copy) return 0;
    strcpy_s(copy, sizeof copy, spec);
    char *context = NULL;
    for (char *token = strtok_s(copy, ",", &context); token;
         token = strtok_s(NULL, ",", &context)) {
        if (audit->count == sizeof audit->steps / sizeof *audit->steps) return 0;
        char *button = strchr(token, ':');
        char *to = button ? strchr(button + 1, ':') : NULL;
        if (!to) return 0;
        *button++ = 0;
        *to++ = 0;
        audit_step *step = &audit->steps[audit->count];
        if (!*token || !*to || strlen(token) >= sizeof step->from || strlen(to) >= sizeof step->to ||
            (audit->count && strcmp(token, audit->steps[audit->count - 1].to)))
            return 0;
        char *row = strchr(button, '@');
        if (row) {
            *row++ = 0;
            char *end;
            errno = 0;
            const unsigned long id = strtoul(row, &end, 10);
            if (*row < '0' || *row > '9' || *end || errno || !id || id > UINT32_MAX || strcmp(button, "a"))
                return 0;
            step->row_id = (unsigned)id;
        }
        step->hold = strncmp(button, "hold=", 5) == 0;
        step->unchanged = strncmp(button, "ignore=", 7) == 0;
        if (step->hold) button += 5;
        if (step->unchanged) button += 7;
        if (!audit_parse_action(step, button) || (step->keyboard && strcmp(token, "keyboard"))) return 0;
        if ((step->hold || step->unchanged) && (step->keyboard || step->link)) return 0;
        if (step->hold && (!step->buttons || step->buttons >= GAME_MENU_UP)) return 0;
        const bool same = strcmp(token, to) == 0;
        if (same != (step->link || step->unchanged)) return 0;
        strcpy_s(step->from, sizeof step->from, token);
        strcpy_s(step->to, sizeof step->to, to);
        if (!strcmp(token, "settings-60") || !strcmp(token, "settings-30") ||
            !strcmp(to, "settings-60") || !strcmp(to, "settings-30"))
            audit->settings_fps = 1;
        ++audit->count;
    }
    return audit->count != 0;
}

static int audit_target_available(const game_menu_view *view, uint64_t selected, const audit_step *step)
{
    if (step->keyboard || step->unchanged) return true;
    if (step->buttons >= GAME_MENU_UP || step->x || step->y) return view->input_owner != 0;
    const unsigned row = game_menu_row_index(view, selected);
    if (step->row_id)
        return row < view->row_count && view->rows[row].id == step->row_id && view->rows[row].action.enabled;
    for (unsigned i = 0; i < view->target_count; ++i)
        if (view->targets[i].enabled && (step->buttons & (1u << view->targets[i].button))) return 1;
    return step->buttons == (1u << GAME_MENU_A) && row < view->row_count && view->rows[row].action.enabled;
}

static bool audit_screen_matches(const char *screen, const char *focus, const char *expected)
{
    const char *separator = strchr(expected, '/');
    if (!separator) return strcmp(screen, expected) == 0;
    return focus && strlen(screen) == static_cast<size_t>(separator - expected) &&
           !strncmp(screen, expected, separator - expected) && !strcmp(focus, separator + 1);
}

static void audit_menu(void *context, const game_menu_view *view, uint64_t selected, int active)
{
    (void)active;
    static const char *tabs[] = {"quests-1", "quests-2", "quests-3", "quests-4"};
    screen_audit *audit = (screen_audit *)context;
    if (audit->done) return;
    const char *screen = view->screen ? view->screen : "unidentified";
    if (!strcmp(screen, "quests") && view->selection_group >= GAME_MENU_LIST_QUEST_FIRST) {
        const unsigned tab = view->selection_group - GAME_MENU_LIST_QUEST_FIRST;
        if (tab < sizeof tabs / sizeof *tabs) screen = tabs[tab];
    }
    if (audit->settings_fps && !strcmp(screen, "settings") && audit->target_fps)
        screen = audit->target_fps == 30 ? "settings-30" : "settings-60";
    const char *focus = view->focus.nodes[view->focus.selected].name;
    if (!audit->screen || strcmp(audit->screen, screen)) {
        audit->screen = screen;
        audit->stable = 0;
        printf("audit screen: %s\n", screen);
        fflush(stdout);
    }
    const audit_step *step = &audit->steps[audit->next];
    audit->row_direction = 0;
    if (!audit->sent && step->row_id && !strcmp(screen, step->from)) {
        const unsigned row = game_menu_row_index(view, selected);
        for (unsigned i = 0; row < view->row_count && i < view->row_count; ++i) {
            if (view->rows[i].id == step->row_id && i != row)
                audit->row_direction = i < row ? GAME_MENU_UP : GAME_MENU_DOWN;
        }
    }
    const bool destination = audit_screen_matches(screen, focus, step->to);
    if (audit->sent && step->unchanged && !destination && !audit->unexpected_transition) {
        audit->unexpected_transition = true;
        printf("audit unexpected transition from %s to %s\n", step->from, screen);
        fflush(stdout);
    }
    const int matches = audit->sent ? destination && !audit->unexpected_transition &&
                                     (!step->link || audit->web_requests == audit->expected_link) :
        audit_screen_matches(screen, focus, step->from) && audit_target_available(view, selected, step);
    audit->stable = matches ? audit->stable + 1 : 0;
}

static void audit_input(void *context, game_input_queue *queue, int *keyboard)
{
    screen_audit *audit = (screen_audit *)context;
    queue->menu_pad.device = 1;
    queue->menu_pad.enabled = *keyboard == GAME_KEYBOARD_HIDDEN;
    queue->menu_pad.time = (double)GetTickCount64() / 1000.0;
    queue->menu_pad.buttons = 0;
    queue->menu_pad.x = queue->menu_pad.y = 0;
    if (audit->dismiss_keyboard && !queue->count) {
        *keyboard = GAME_KEYBOARD_HIDDEN;
        audit->dismiss_keyboard = false;
    }
    if (audit->suspended_frames) {
        --audit->suspended_frames;
        queue->menu_pad.enabled = 0;
        return;
    }
    if (audit->hold_frames) {
        --audit->hold_frames;
        queue->menu_pad.buttons = audit->held_buttons;
        return;
    }
    if (audit->row_direction) {
        if (audit->row_cooldown) --audit->row_cooldown;
        else {
            queue->menu_pad.buttons = audit->row_direction;
            audit->row_cooldown = 5;
        }
        return;
    }
    audit->row_cooldown = 0;
    if (audit->stable < 24) return;
    const audit_step *step = &audit->steps[audit->next];
    if (audit->sent) {
        printf("audit reached: %s\n", step->to);
        if (++audit->next == audit->count) audit->done = 1;
        audit->sent = 0;
    } else {
        if (step->keyboard) {
            if (*keyboard == GAME_KEYBOARD_HIDDEN || (step->text[0] && !queue->edit_field.widget) || queue->count)
                return;
            for (const char *c = step->text; *c; ++c) {
                auto *event = game_input_push(queue, GAME_INPUT_TEXT, GAME_TEXT_COMMIT);
                event->text[0] = *c;
                event->edit_target = queue->edit_field.widget;
            }
            audit->dismiss_keyboard = true;
        }
        printf("audit action: %s -> %s\n", step->from, step->to);
        if (step->link) audit->expected_link = audit->web_requests + 1;
        if (step->hold) {
            audit->held_buttons = step->buttons;
            audit->hold_frames = 30;
        }
        queue->menu_pad.buttons = step->buttons;
        queue->menu_pad.x = step->x;
        queue->menu_pad.y = step->y;
        audit->sent = 1;
    }
    audit->stable = 0;
    fflush(stdout);
}

static int audit_web_link(void *context, const char *url, int launch)
{
    if (!url || (strncmp(url, "https://", 8) && strncmp(url, "http://", 7))) return 0;
    if (launch) {
        auto *audit = (screen_audit *)context;
        ++audit->web_requests;
        audit->suspended_frames = 5;
        printf("audit web handoff: %s\n", url);
        fflush(stdout);
    }
    return 1;
}

static int audit_present(void *context, unsigned frames, unsigned target_fps, const game_frame_timing *timing)
{
    (void)timing;
    (void)frames;
    screen_audit *audit = (screen_audit *)context;
    audit->target_fps = target_fps;
    if (!audit->surface->swap(audit->surface->display, audit->surface->surface)) return -1;
    Sleep(12);
    return !audit->done;
}

#endif
