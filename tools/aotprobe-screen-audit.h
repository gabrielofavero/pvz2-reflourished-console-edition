/* Silent desktop navigation using the same menu adapter as Xbox. SPDX-License-Identifier: MIT */
#ifndef AOTPROBE_SCREEN_AUDIT_H
#define AOTPROBE_SCREEN_AUDIT_H

typedef struct {
    char from[32], to[32];
    unsigned button, row_id;
} audit_step;

typedef struct {
    angle_surface *surface;
    audit_step steps[16];
    unsigned count, next, stable;
    unsigned row_direction, row_cooldown, target_fps;
    const char *screen;
    int settings_fps, sent, done;
} screen_audit;

static int audit_parse(screen_audit *audit, const char *spec)
{
    static const char *buttons[] = {"a", "b", "x", "y", "lb", "rb", "view", "menu", "lt", "rt", "ls", "rs"};
    static_assert(sizeof buttons / sizeof *buttons == GAME_MENU_BUTTONS);
    char copy[1024];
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
            !strcmp(token, to) || (audit->count && strcmp(token, audit->steps[audit->count - 1].to)))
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
        for (step->button = 0; step->button < GAME_MENU_BUTTONS; ++step->button)
            if (!strcmp(buttons[step->button], button)) break;
        if (step->button == GAME_MENU_BUTTONS) return 0;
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
    const unsigned row = game_menu_row_index(view, selected);
    if (step->row_id)
        return row < view->row_count && view->rows[row].id == step->row_id && view->rows[row].action.enabled;
    for (unsigned i = 0; i < view->target_count; ++i)
        if (view->targets[i].enabled && view->targets[i].button == step->button) return 1;
    return step->button == GAME_MENU_A && row < view->row_count && view->rows[row].action.enabled;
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
    const int matches = audit->sent ? !strcmp(screen, step->to) :
        !strcmp(screen, step->from) && audit_target_available(view, selected, step);
    audit->stable = matches ? audit->stable + 1 : 0;
}

static void audit_input(void *context, game_input_queue *queue, int *keyboard)
{
    screen_audit *audit = (screen_audit *)context;
    queue->menu_pad.device = 1;
    queue->menu_pad.enabled = *keyboard == GAME_KEYBOARD_HIDDEN;
    queue->menu_pad.time = (double)GetTickCount64() / 1000.0;
    queue->menu_pad.buttons = 0;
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
        printf("audit action: %s -> %s\n", step->from, step->to);
        queue->menu_pad.buttons = 1u << step->button;
        audit->sent = 1;
    }
    audit->stable = 0;
    fflush(stdout);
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
