/* Silent desktop navigation using the same menu adapter as Xbox. SPDX-License-Identifier: MIT */
#ifndef AOTPROBE_SCREEN_AUDIT_H
#define AOTPROBE_SCREEN_AUDIT_H

typedef struct {
    char from[96], to[96], text[25];
    unsigned buttons, row_id, hold_frames;
    float x, y;
    bool keyboard, link, wait, advance, unchanged, scan_lawn, disable_pad;
} audit_step;

typedef struct {
    angle_surface *surface;
    void *cpu;
    audit_step steps[32];
    unsigned count, next, stable;
    unsigned row_direction, row_cooldown, target_fps, advance_cooldown;
    unsigned web_requests, expected_link, suspended_frames;
    unsigned held_buttons, hold_frames;
    int sun_before, food_before;
    int last_sun, last_food;
    uint64_t measured_board;
    uint64_t observed_board;
    int observed_phase;
    unsigned observed_controls;
    float held_x, held_y;
    bool advance_ready;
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
    // Start the contact on the selected tile before moving a cart or swiping.
    if (step->hold_frames && (!strncmp(action, "rs+", 3) || !strncmp(action, "a+", 2))) {
        step->buttons = 1u << (*action == 'a' ? GAME_MENU_A : GAME_MENU_RS);
        action = strchr(action, '+') + 1;
    }
    const bool stick = strncmp(action, "stick-", 6) == 0;
    const char *direction = stick ? action + 6 : action;
    for (unsigned i = 0; i < (sizeof directions / sizeof *directions); ++i) {
        if (strcmp(direction, directions[i])) continue;
        if (!stick) step->buttons |= GAME_MENU_UP << i;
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
    if (!strcmp(action, "wait")) {
        step->wait = true;
        return true;
    }
    if (!strcmp(action, "disable-pad")) {
        step->disable_pad = true;
        step->wait = true;
        return true;
    }
    if (!strcmp(action, "seek-plant") || !strcmp(action, "seek-tile")) {
        step->scan_lawn = true;
        return true;
    }
    if (!strcmp(action, "advance")) {
        step->buttons = 1u << GAME_MENU_A;
        step->advance = true;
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
    char copy[4096];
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
        const bool hold = strncmp(button, "hold=", 5) == 0;
        step->unchanged = strncmp(button, "ignore=", 7) == 0;
        if (hold) {
            button += 5;
            step->hold_frames = 30;
            if (char *duration = strchr(button, '*')) {
                *duration++ = 0;
                char *end;
                const unsigned long frames = strtoul(duration, &end, 10);
                if (*end || frames < 2 || frames > 600) return 0;
                step->hold_frames = (unsigned)frames;
            }
        }
        if (step->unchanged) button += 7;
        if (!audit_parse_action(step, button) || (step->keyboard && strcmp(token, "keyboard"))) return 0;
        if ((hold || step->unchanged) && (step->keyboard || step->link || step->wait || step->advance || step->scan_lawn)) return 0;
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
    if (step->keyboard || step->unchanged || step->wait) return true;
    if (step->scan_lawn) return view->gameplay.board && map_call_entry(PLAY_PLANT_AT_CELL);
    if (step->buttons >= GAME_MENU_UP || step->x || step->y) return view->input_owner != 0;
    if (view->map_events.open && (step->buttons & ((1u << GAME_MENU_A) | (1u << GAME_MENU_B)))) return true;
    if (view->map_events.count && step->buttons == (1u << GAME_MENU_LS)) return true;
    const unsigned row = game_menu_row_index(view, selected);
    if (step->row_id)
        return row < view->row_count && view->rows[row].id == step->row_id && view->rows[row].action.enabled;
    for (unsigned i = 0; i < view->target_count; ++i)
        if (view->targets[i].enabled && (step->buttons & (1u << view->targets[i].button))) return 1;
    if (view->gameplay.board && (step->buttons & (1u << GAME_MENU_RS)))
        return !view->gameplay.tool_active && !view->gameplay.power_active;
    if (view->gameplay.board && (step->buttons & (1u << GAME_MENU_Y)))
        return view->gameplay.food_widget || (!view->gameplay.tool_active && !view->gameplay.power_active);
    if (view->gameplay.board && step->buttons == (1u << GAME_MENU_A))
        return view->gameplay.reward || view->gameplay.seed_count || view->gameplay.tool_active ||
               view->gameplay.power_active;
    if (view->gameplay.seed_count && (step->buttons & ((1u << GAME_MENU_LB) | (1u << GAME_MENU_RB)))) return 1;
    return step->buttons == (1u << GAME_MENU_A) && row < view->row_count && view->rows[row].action.enabled;
}

static bool audit_screen_matches(const screen_audit &audit, const game_menu_view &view, const char *screen, const char *focus,
                                 uint64_t board, const char *expected)
{
    void *cpu = audit.cpu;
    const std::string_view spec = expected;
    const auto predicate = spec.find('?');
    const auto name = spec.substr(0, predicate);
    const auto separator = name.find('/');
    if (name.substr(0, separator) != screen) return false;
    if (separator != std::string_view::npos) {
        const auto label = name.substr(separator + 1);
        if (focus ? label != focus : !board || label != gameplay_board_level(cpu, board)) return false;
    }
    if (predicate == std::string_view::npos) return true;
    if (!board) return false;

    const auto &cursor = startup.gameplay_controller;
    for (auto remaining = spec.substr(predicate + 1); !remaining.empty();) {
        const auto next = remaining.find('&');
        const auto test = remaining.substr(0, next);
        const auto equals = test.find('=');
        if (equals == std::string_view::npos) return false;
        auto key = test.substr(0, equals), value = test.substr(equals + 1);
        if (key == "message") {
            const auto advice = menu_read_pointer(cpu, board + PLAY_BOARD_ADVICE);
            if (!advice || value.empty() || value.size() > 80) return false;
            std::u32string expected_key = U"[";
            for (char c : value) expected_key += (char32_t)c;
            expected_key += U']';
            const auto *instruction = gameplay_tutorial_instruction(cpu, advice);
            const auto *text = static_cast<const char32_t *>(startup_host_ptr(cpu, advice + PLAY_ADVICE_TEXT));
            if (instruction ? instruction->key != expected_key : std::u32string_view(text) != expected_key) return false;
            if (next == std::string_view::npos) return true;
            remaining.remove_prefix(next + 1);
            continue;
        }
        int actual;
        if (key == "food") actual = menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        else if (key == "spent-food" || key == "spent-sun") {
            if (audit.measured_board != board) return false;
            actual = key == "spent-food" ? audit.food_before - (menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255)
                                         : audit.sun_before - menu_read_int(cpu, board + 0x184);
        } else if (key == "sun") actual = menu_read_int(cpu, board + 0x184);
        else if (key == "phase") actual = menu_read_int(cpu, board + PLAY_BOARD_PHASE);
        else if (key == "cursor") actual = view.gameplay.show_cursor;
        else if (key == "shovel") actual = view.gameplay.shovel_enabled;
        else if (key == "food-wheel") actual = view.gameplay.food_holding;
        else if (key == "prompt-ls") {
            actual = 0;
            for (unsigned i = 0; i < view.target_count; ++i)
                actual |= view.targets[i].enabled && !view.targets[i].hide_prompt &&
                          view.targets[i].button == GAME_MENU_LS;
        }
        else if (key == "seeds") actual = (int)view.gameplay.seed_count;
        else if (key == "plants") {
            if (view.gameplay.board != board || !map_call_entry(PLAY_PLANT_AT_CELL)) return false;
            actual = 0;
            for (unsigned row = 0; row < view.gameplay.rows; ++row) {
                for (unsigned column = 0; column < view.gameplay.columns; ++column) {
                    actual += gameplay_plant_at_cell(cpu, column, row) != 0;
                }
            }
        }
        else if (key == "prompt-b" || key == "prompt-y" || key == "prompt-menu") {
            actual = 0;
            for (unsigned i = 0; i < view.target_count; ++i) {
                const auto &target = view.targets[i];
                if (target.button != (key == "prompt-b" ? GAME_MENU_B : key == "prompt-y" ? GAME_MENU_Y : GAME_MENU_MENU)) continue;
                // Native touch bounds may include a few pixels beyond the lawn surface.
                // The overlay clamps the glyph to the visible control rectangle.
                const auto &rect = target.hit_bounds;
                actual = target.enabled && !target.hide_prompt && rect.w > 0 && rect.h > 0 &&
                         rect.x >= 0 && rect.y >= 0 && rect.x + rect.w <= audit.surface->width &&
                         rect.y + rect.h <= audit.surface->height &&
                         (key == "prompt-menu" || target.anchor == GAME_MENU_SHOVEL_PROMPT);
            }
        }
        else if (key == "column") actual = cursor.column;
        else if (key == "row") actual = cursor.row;
        else if (key == "seed") actual = (int)cursor.seed;
        else if (key == "power") actual = view.gameplay.power_active;
        else if (key == "aiming") actual = view.gameplay.aiming_plant;
        else if (key == "preview") {
            if (gameplay_native.board != board) return false;
            const auto active = gameplay_active_controller_cursor(cpu, board);
            actual = active && active == gameplay_native.cursor && gameplay_native.preview &&
                     menu_read_int(cpu, active + PLAY_CURSOR_POSITION) >= 0 &&
                     menu_read_int(cpu, active + PLAY_CURSOR_POSITION + 4) >= 0;
        } else if (key == "ready") actual = (view.gameplay.seed_ready >> cursor.seed) & 1;
        else if (key == "conveyor") actual = view.gameplay.conveyor;
        else if (key == "inline-y" || key == "inline-b") {
            const auto &label = view.inline_label;
            const auto &rect = label.bounds;
            actual = label.kind == GAME_MENU_INLINE_TUTORIAL_ADVICE &&
                     label.button == (key == "inline-y" ? GAME_MENU_Y : GAME_MENU_B) &&
                     rect.w > 0 && rect.h > 0 && rect.x >= 0 && rect.y >= 0 &&
                     rect.x + rect.w <= audit.surface->width && rect.y + rect.h <= audit.surface->height;
        }
        else if (key == "plant") {
            if (view.gameplay.board != board || cursor.board != board || cursor.column < 0 || cursor.row < 0 ||
                !map_call_entry(PLAY_PLANT_AT_CELL)) return false;
            actual = gameplay_plant_at_cell(cpu, (unsigned)cursor.column, (unsigned)cursor.row) != 0;
        } else if (key == "offer" || key == "buy") {
            const auto food = map_hud_widget(cpu, "UIPlantfood");
            if (!menu_has_type(cpu, food, GAME_HUD_FOOD_TYPE)) return false;
            actual = menu_flag(cpu, food, key == "offer" ? GAME_HUD_FOOD_OFFER_OPEN : GAME_HUD_FOOD_BUY_ENABLED);
        } else if (key == "reward") actual = view.gameplay.reward != 0;
        else if (key == "advice") actual = view.inline_notice.enabled;
        else return false;
        char number[16];
        snprintf(number, sizeof number, "%d", actual);
        if (value != number) return false;
        if (next == std::string_view::npos) return true;
        remaining.remove_prefix(next + 1);
    }
    return false;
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
    const uint64_t app = gameplay_lawn_app(audit->cpu);
    const uint64_t board = app ? menu_read_pointer(audit->cpu, app + MENU_APP_BOARD) : 0;
    if (!audit->screen || strcmp(audit->screen, screen)) {
        audit->screen = screen;
        audit->stable = 0;
        printf("audit screen: %s\n", screen);
        fflush(stdout);
    }
    const int phase = board ? menu_read_int(audit->cpu, board + PLAY_BOARD_PHASE) : 0;
    if (board && (audit->observed_board != board || audit->observed_phase != phase)) {
        audit->observed_board = board;
        audit->observed_phase = phase;
        const auto level = gameplay_board_level(audit->cpu, board);
        printf("audit board: %.*s phase=%d food=%d sun=%d\n", (int)level.size(), level.empty() ? "" : level.data(),
               phase, menu_read_int(audit->cpu, board + PLAY_BOARD_FOOD_COUNT) & 255,
               menu_read_int(audit->cpu, board + 0x184));
        const auto sun = map_hud_widget(audit->cpu, "UISunBank");
        const auto shovel = map_hud_widget(audit->cpu, "UIShovel");
        const auto pause = menu_read_pointer(audit->cpu, board + PLAY_BOARD_PAUSE_REGISTRY);
        const unsigned long long args[] = {pause};
        printf("audit board controls: captured=%d sun=%d shovel=%d paused=%d\n",
               view->gameplay.board == board, sun ? menu_read_int(audit->cpu, sun + PLAY_UI_SHOWN) & 1 : 0,
               shovel ? menu_read_int(audit->cpu, shovel + PLAY_UI_SHOWN) & 1 : 0,
               pause ? (int)menu_query(audit->cpu, PLAY_BOARD_ANY_PAUSED, args, 1) : 0);
        fflush(stdout);
    }
    unsigned controls = unsigned(view->gameplay.show_cursor) | (unsigned(view->gameplay.shovel_enabled) << 1);
    for (unsigned i = 0; i < view->target_count; ++i)
        if (view->targets[i].enabled) controls |= 1u << (view->targets[i].button + 2);
    if (view->gameplay.board && controls != audit->observed_controls) {
        audit->observed_controls = controls;
        printf("audit gameplay controls: cursor=%d shovel=%d targets=0x%x\n",
               view->gameplay.show_cursor, view->gameplay.shovel_enabled, controls >> 2);
        for (unsigned i = 0; i < view->target_count; ++i) {
            const auto &target = view->targets[i];
            printf("audit prompt: button=%u bounds=%.0f,%.0f,%.0f,%.0f hidden=%d anchor=%u\n",
                   target.button, target.bounds.x, target.bounds.y, target.bounds.w, target.bounds.h,
                   target.hide_prompt, target.anchor);
        }
        fflush(stdout);
    }
    const audit_step *step = &audit->steps[audit->next];
    const bool source = audit_screen_matches(*audit, *view, screen, focus, board, step->from);
    if (!audit->sent && source && board && view->gameplay.board == board &&
        (strstr(step->to, "spent-sun=") || strstr(step->to, "spent-food="))) {
        audit->measured_board = board;
        audit->sun_before = menu_read_int(audit->cpu, board + 0x184);
        audit->food_before = menu_read_int(audit->cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        audit->last_sun = audit->sun_before;
        audit->last_food = audit->food_before;
    }
    if (audit->sent && board && board == audit->measured_board) {
        const int sun = menu_read_int(audit->cpu, board + 0x184);
        const int food = menu_read_int(audit->cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        if (sun != audit->last_sun || food != audit->last_food) {
            printf("audit stock: sun=%d food=%d cell=%d,%d\n", sun, food,
                   startup.gameplay_controller.column, startup.gameplay_controller.row);
            fflush(stdout);
            audit->last_sun = sun;
            audit->last_food = food;
        }
    }
    audit->advance_ready = step->advance && source && audit_target_available(view, selected, step);
    audit->row_direction = 0;
    if (!audit->sent && step->row_id && !strcmp(screen, step->from)) {
        const unsigned row = game_menu_row_index(view, selected);
        for (unsigned i = 0; row < view->row_count && i < view->row_count; ++i) {
            if (view->rows[i].id == step->row_id && i != row)
                audit->row_direction = i < row ? GAME_MENU_UP : GAME_MENU_DOWN;
        }
    }
    const bool destination = audit_screen_matches(*audit, *view, screen, focus, board, step->to);
    // Walk the lawn in a serpentine pattern with ordinary D-pad edges.
    if (audit->sent && step->scan_lawn && source && !destination && view->gameplay.board) {
        const auto &cursor = startup.gameplay_controller;
        const bool reverse = (cursor.row & 1) != 0;
        const int end = reverse ? 0 : (int)view->gameplay.columns - 1;
        if (cursor.column != end) audit->row_direction = reverse ? GAME_MENU_LEFT : GAME_MENU_RIGHT;
        else if (cursor.row + 1 < (int)view->gameplay.rows) audit->row_direction = GAME_MENU_DOWN;
    }
    if (audit->sent && step->unchanged && !destination && !audit->unexpected_transition) {
        audit->unexpected_transition = true;
        printf("audit unexpected transition from %s to %s\n", step->from, screen);
        fflush(stdout);
    }
    const int matches = audit->sent ? destination && !audit->unexpected_transition &&
                                     (!step->link || audit->web_requests == audit->expected_link) :
        source && audit_target_available(view, selected, step);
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
        queue->menu_pad.x = audit->held_x;
        queue->menu_pad.y = audit->held_y;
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
    const audit_step *step = &audit->steps[audit->next];
    if (audit->advance_cooldown) --audit->advance_cooldown;
    if (step->disable_pad && audit->sent) queue->menu_pad.enabled = 0;
    const bool native_route = strchr(step->from, '?') || strchr(step->to, '?');
    if (audit->stable < (native_route && !step->unchanged ? 8u : 24u)) {
        if (audit->sent && audit->advance_ready && !audit->advance_cooldown) {
            queue->menu_pad.buttons = step->buttons;
            audit->advance_cooldown = 12;
        }
        return;
    }
    if (audit->sent) {
        printf("audit reached: %s\n", step->to);
        if (++audit->next == audit->count) audit->done = 1;
        audit->sent = 0;
    } else {
        if (strstr(step->to, "spent-sun=") || strstr(step->to, "spent-food=")) {
            printf("audit before: sun=%d food=%d\n", audit->sun_before, audit->food_before);
        }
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
        if (step->disable_pad) queue->menu_pad.enabled = 0;
        if (step->link) audit->expected_link = audit->web_requests + 1;
        if (step->hold_frames) {
            audit->held_buttons = step->buttons;
            audit->held_x = step->x;
            audit->held_y = step->y;
            audit->hold_frames = step->hold_frames - 1;
        }
        if (step->advance) audit->advance_cooldown = 12;
        queue->menu_pad.buttons = step->buttons;
        queue->menu_pad.x = step->x;
        queue->menu_pad.y = step->y;
        const unsigned contact = step->buttons & ((1u << GAME_MENU_A) | (1u << GAME_MENU_RS));
        if (step->hold_frames && contact) {
            queue->menu_pad.buttons = contact;
            queue->menu_pad.x = queue->menu_pad.y = 0;
        }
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
