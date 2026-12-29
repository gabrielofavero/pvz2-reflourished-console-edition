/* Silent desktop navigation using the same menu adapter as Xbox. SPDX-License-Identifier: GPL-2.0-only */
#ifndef AOTPROBE_SCREEN_AUDIT_H
#define AOTPROBE_SCREEN_AUDIT_H

struct audit_pad_command {
    unsigned buttons;
    float x, y, right_y;
    bool off;
};

typedef struct {
    char from[96], to[96], text[25];
    char level[84];
    char policy[12];
    char entity[80];
    unsigned buttons, row_id, hold_frames;
    unsigned smoke_seconds;
    char smoke_kind;
    char coop_probe;
    unsigned pad_frames;
    audit_pad_command pads[2];
    float x, y, right_y;
    bool keyboard, link, wait, advance, unchanged, scan_lawn, disable_pad, profile_return;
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
    float held_x, held_y, held_right_y;
    bool advance_ready;
    // Development-only state for bounded, controller-driven board exercise.
    const char *policy_stage;
    unsigned policy_button, policy_cooldown, policy_inputs, chooser_count;
    unsigned policy_chooser_moves, policy_dialog_actions, policy_sample_frames;
    uint32_t policy_plants[GAME_PLAY_LANES];
    int policy_sun, policy_food, policy_column, policy_row;
    uint64_t policy_board;
    bool policy_active, policy_placed_pending, policy_played, policy_won, policy_lost;
    bool policy_pause_requested, policy_paused, policy_resumed, policy_retry_requested;
    bool policy_scan_up;

    uint64_t smoke_board, smoke_started;
    unsigned smoke_frames, smoke_setup_actions, smoke_setup_cooldown;
    unsigned smoke_slot, smoke_tap, smoke_plant_wait;
    int smoke_x, smoke_y;

    bool maximum_speed, speed_configured, speed_setup_done, fast_forward_verified, fast_forward_active;
    unsigned speed_setup_button, speed_setup_cooldown, speed_setup_inputs, speed_settings_frames;
    unsigned fast_forward_attempts, fast_forward_wait;
    double speed_multiplier;

    bool unpaced;
    unsigned measured_frames;
    unsigned long long frame_input_us, frame_queue_us, frame_draw_us, frame_capture_us;
    unsigned long long frame_swap_us, frame_pace_us, frame_obb_bytes, frame_obb_us, frame_decompress_us;

    const char *screen;
    int settings_fps, sent, done;
    bool dismiss_keyboard, unexpected_transition, scenario;
    unsigned coop_frame;
    bool coop_started;
    struct { int column, row; uint64_t plant; } coop_targets[3];
    game_controller_sample coop_pads[2], timeline_roster[2];
    bool dual_input;
    unsigned pad_frames_left;
    uint64_t pad_ids[2], next_pad_id;
    audit_pad_command pad_commands[2];
} screen_audit;

static bool audit_entry_matches(void *cpu, uint64_t entry, const uint32_t (&prologue)[4])
{
    if (!memcmp(startup_host_ptr(cpu, entry), prologue, sizeof prologue)) return true;
    // Baked hooks replace the original entry with ADRP/LDR/CBNZ/B/BR;
    // validate the original ABI at its recorded trampoline and the entry's
    // actual dispatch instructions against the matching generated hook table.
    for (unsigned i = 0; i < HOOK_SITES_COUNT; ++i) {
        if (kHookSites[i] != entry) continue;
        const uint64_t slot = kHookSlots[i], trampoline = kHookTramps[i];
        if (kHookLens[i] < sizeof prologue || !startup_has_code(trampoline) ||
            memcmp(startup_host_ptr(cpu, trampoline), prologue, sizeof prologue)) return false;
        const int64_t pages = (int64_t)(slot >> 12) - (int64_t)(entry >> 12);
        const int64_t branch = (int64_t)trampoline - (int64_t)(entry + 12);
        if (pages < -(1ll << 20) || pages >= (1ll << 20) ||
            branch < -(1ll << 27) || branch >= (1ll << 27) || (branch & 3) || (slot & 7)) return false;
        const uint32_t immediate = (uint32_t)pages & 0x1fffff;
        const uint32_t dispatch[] = {
            0x90000010u | ((immediate & 3) << 29) | ((immediate >> 2) << 5),
            0xf9400210u | ((uint32_t)(slot & 0xfff) / 8 << 10),
            0xb5000050u,
            0x14000000u | ((uint32_t)(branch / 4) & 0x3ffffff),
            0xd61f0200u
        };
        if (memcmp(startup_host_ptr(cpu, entry), dispatch, sizeof dispatch)) return false;
        const uint64_t replacement = menu_read_pointer(cpu, slot);
        return !replacement || startup_has_code(replacement);
    }
    return false;
}

static bool audit_level_rejected(const char *reason)
{
    printf("audit scenario blocked: %s\n", reason);
    fflush(stdout);
    return false;
}

// The normal map launch tail call at libPVZ2+0x7aaf1c and the native
// development command at +0x11cccac share this transition routine.
// x0: transition manager, x1: const libc++ string&, w2: entry mode.
// Only the desktop probe can request it, between native frames.
static std::string_view audit_board_level(void *cpu, uint64_t board);

static bool audit_request_level(screen_audit &audit, const audit_step &step)
{
    void *cpu = audit.cpu;
    const char *level = step.level;
    if (!audit.scenario || !startup_menu_layout_supported(cpu) ||
        startup_current_thread(cpu) != &startup.main_thread)
        return audit_level_rejected("unsupported guest layout or game thread");
    const uint64_t base = kGuestModules[2].base;
    const uint64_t entry = map_call_entry(0xcad7cc);
    const uint64_t app = gameplay_lawn_app(cpu);
    if (!entry || !audit_entry_matches(cpu, entry, {0xd10203ff, 0xf9001bf9, 0xa9045ff8, 0xa90557f6}))
        return audit_level_rejected("translated level transition or its baked ABI does not match");
    if (!app) return audit_level_rejected("level transition requires an initialized application");
    const uint64_t board = menu_read_pointer(cpu, app + MENU_APP_BOARD);
    if (!strncmp(step.from, "initialized/", 12) || !strncmp(step.from, "soaked/", 7)) {
        // Explicit warm-load experiments may request another level from the
        // verified old board through the game's own development transition.
        if (!board || audit_board_level(cpu, board) != strchr(step.from, '/') + 1)
            return audit_level_rejected("warm level transition requires the previously verified board");
    } else if (board) {
        return audit_level_rejected("level transition requires a board-free native menu");
    }
    const uint64_t slot = menu_read_pointer(cpu, base + 0x2512458);
    const uint64_t manager = slot ? menu_read_pointer(cpu, slot) : 0;
    if (!manager || !menu_read_pointer(cpu, manager + 8))
        return audit_level_rejected("native transition manager is not initialized");
    const size_t length = strlen(level);
    alignas(8) uint8_t short_name[24] = {};
    const uint64_t long_name[] = {((length + 16) & ~15ull) | 1, length, startup_guest_ptr(cpu, level)};
    if (length < 23) {
        short_name[0] = (uint8_t)(length * 2);
        memcpy(short_name + 1, level, length);
    }
    const unsigned long long args[] = {manager, startup_guest_ptr(cpu,
        length < 23 ? (const void *)short_name : (const void *)long_name), 0};
    printf("audit stage: load/%s (waiting for native board and UI)\n", level);
    printf("audit scenario requested: %s\n", level);
    audit_phase("scenario native request");
    fflush(stdout);
    if (startup_guest_callback_parallel(cpu, entry, args, 3)) {
        // The request reached guest code. A case-specific callback fault must
        // fail this case, while independent levels remain eligible to run.
        printf("audit scenario rejected: native level transition callback faulted\n");
        fflush(stdout);
        return false;
    }
    return true;
}

static std::string_view audit_board_level(void *cpu, uint64_t board)
{
    if (!board) return {};
    const auto *value = (const uint8_t *)startup_host_ptr(cpu, board + PLAY_BOARD_LEVEL);
    if (!(value[0] & 1)) return gameplay_board_level(cpu, board);
    const uint64_t length = menu_read_pointer(cpu, board + PLAY_BOARD_LEVEL + 8);
    const uint64_t address = menu_read_pointer(cpu, board + PLAY_BOARD_LEVEL + 16);
    if (!address || length > 83) return {};
    return {static_cast<const char *>(startup_host_ptr(cpu, address)), (size_t)length};
}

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
    if (!strcmp(action, "right-stick-up") || !strcmp(action, "right-stick-down")) {
        step->right_y = !strcmp(action, "right-stick-up") ? 1.0f : -1.0f;
        return true;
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

static bool audit_parse_pads(audit_step &step, char *spec)
{
    char *p1 = strchr(spec, '/');
    char *p2 = p1 ? strchr(p1 + 1, '/') : nullptr;
    if (!p2 || strchr(p2 + 1, '/')) return false;
    *p1++ = 0;
    *p2++ = 0;
    char *end;
    const auto frames = strtoul(spec, &end, 10);
    if (*spec < '1' || *spec > '9' || *end || frames > 600) return false;
    step.pad_frames = (unsigned)frames;
    char *const inputs[] = {p1, p2};
    for (unsigned i = 0; i < 2; ++i) {
        auto &output = step.pads[i];
        if (!strcmp(inputs[i], "off")) { output.off = true; continue; }
        if (!strcmp(inputs[i], "-")) continue;
        char *part = inputs[i];
        for (;;) {
            char *next = strchr(part, '+');
            if (next) *next++ = 0;
            audit_step action{};
            if (!audit_parse_action(&action, part) || action.keyboard || action.link || action.wait ||
                action.advance || action.scan_lawn) return false;
            output.buttons |= action.buttons;
            if (action.x) output.x = action.x;
            if (action.y) output.y = action.y;
            if (action.right_y) output.right_y = action.right_y;
            if (!next) break;
            part = next;
        }
    }
    return true;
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
        if (audit->scenario && !strncmp(button, "load=", 5)) {
            const char *level = button + 5;
            const size_t length = strlen(level);
            const std::string_view destination(to);
            const auto query = destination.find('?');
            const auto name = destination.substr(0, query);
            const audit_step *previous = audit->count ? &audit->steps[audit->count - 1] : NULL;
            const bool warm_source = previous &&
                ((!strncmp(token, "transition/", 11) && previous->policy[0]) ||
                 (!strncmp(token, "soaked/", 7) && previous->smoke_kind == 'l' && strcmp(previous->level, level)) ||
                 (!strncmp(token, "initialized/", 12) && !strchr(token, '?') &&
                  previous->level[0] && strcmp(previous->level, level)));
            if (!length || length >= sizeof step->level || hold || step->unchanged || row ||
                strspn(level, "abcdefghijklmnopqrstuvwxyz0123456789_-/") != length ||
                *level == '/' || level[length - 1] == '/' || strstr(level, "//") ||
                (strcmp(token, "title") && strcmp(token, "world-map") && !warm_source) ||
                name.substr(0, 12) != "initialized/" || name.substr(12) != level ||
                (query != std::string_view::npos && destination.substr(query + 1) != "ui=tutorial-choice/play-through")) return 0;
            strcpy_s(step->level, sizeof step->level, level);
        } else if (audit->scenario && !strncmp(button, "observe=", 8)) {
            const auto &previous = audit->steps[audit->count ? audit->count - 1 : 0];
            const std::string_view source(token), destination(to);
            const char *value = button + 8;
            const char kind = *value;
            const bool from_load = source.substr(0, 12) == "initialized/" && !previous.smoke_kind &&
                                   source.substr(12) == previous.level;
            const bool from_entity = (kind == 'p' || kind == 'z') && previous.smoke_kind == kind;
            if (!audit->count || !previous.level[0] || hold || step->unchanged || row ||
                (!from_load && !from_entity) ||
                !kind || value[1] != '/' || (kind != 'l' && kind != 'p' && kind != 'z')) return 0;
            const char *seconds = value + 2;
            char *end;
            const auto duration = strtoul(seconds, &end, 10);
            if (*seconds < '1' || *seconds > '9' || duration < 1 || duration > 60) return 0;
            if (kind == 'l') {
                if (*end || destination.substr(0, 7) != "soaked/" || destination.substr(7) != previous.level) return 0;
            } else {
                const char *entity = *end == '/' ? end + 1 : "";
                const auto length = strlen(entity);
                const std::string_view prefix = kind == 'p' ? "plant/" : "zombie/";
                if (!length || length >= sizeof step->entity ||
                    strspn(entity, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != length ||
                    destination.substr(0, prefix.size()) != prefix || destination.substr(prefix.size()) != entity) return 0;
                strcpy_s(step->entity, sizeof step->entity, entity);
            }
            step->smoke_seconds = (unsigned)duration;
            step->smoke_kind = kind;
            strcpy_s(step->level, sizeof step->level, previous.level);
        } else if (!strncmp(button, "pads=", 5)) {
            if (hold || row || !audit_parse_pads(*step, button + 5)) return 0;
            audit->dual_input = true;
        } else if (!strncmp(button, "coop=", 5)) {
            const std::string_view probe(button + 5), source(token), destination(to);
            if (hold || step->unchanged || row || source.substr(0, 8) != "gameplay" ||
                destination.substr(0, 5) != "coop-" || destination.substr(5) != probe) return 0;
            if (probe == "cursors") step->coop_probe = 'c';
            else if (probe == "shovel") step->coop_probe = 's';
            else if (probe == "food") step->coop_probe = 'f';
            else if (probe == "day3") step->coop_probe = 'd';
            else if (probe == "membership") step->coop_probe = 'm';
            else return 0;
            // A probe is terminal so no later route can use the mutated fixture.
            if (context && *context) return 0;
        } else if (audit->scenario && !strncmp(button, "exercise=", 9)) {
            const char *policy = button + 9;
            const std::string_view source(token), destination(to);
            if (hold || step->unchanged || row || audit->count == 0 ||
                source.substr(0, 12) != "initialized/" || destination.substr(0, 11) != "transition/" ||
                source.substr(12) != destination.substr(11) ||
                strcmp(audit->steps[audit->count - 1].level, token + 12) ||
                (strcmp(policy, "ordinary") && strcmp(policy, "conveyor") && strcmp(policy, "special"))) return 0;
            strcpy_s(step->policy, sizeof step->policy, policy);
        } else if (audit->scenario && !strcmp(button, "profile-return")) {
            if (hold || step->unchanged || row || strcmp(token, "onboarding-complete") || strcmp(to, "title")) return 0;
            step->profile_return = true;
            step->buttons = 1u << GAME_MENU_B;
        } else if (!audit_parse_action(step, button) || (step->keyboard && strcmp(token, "keyboard"))) return 0;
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

static int audit_target_available(void *cpu, const game_menu_view *view, uint64_t selected, const audit_step *step)
{
    if (step->level[0]) return view->owner && (!strncmp(step->from, "initialized/", 12) ?
        view->input_owner != 0 : !view->modal && !view->gameplay.board);
    if (step->profile_return && view->screen && !strcmp(view->screen, "title")) return true;
    if (step->keyboard || step->unchanged || step->wait || step->pad_frames) return true;
    if (step->scan_lawn) return view->gameplay.board && map_call_entry(PLAY_PLANT_AT_CELL);
    if (step->buttons >= GAME_MENU_UP || step->x || step->y || step->right_y) return view->input_owner != 0;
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
    if (audit.scenario && spec == "onboarding-complete")
        return view.owner && view.input_owner && (!strcmp(screen, "title") || !strcmp(screen, "profiles"));
    if (audit.scenario && name.substr(0, separator) == "transition" && audit.next > 0 &&
        audit.steps[audit.next - 1].policy[0] && spec == audit.steps[audit.next - 1].to)
        return !board && view.input_owner && !view.modal && (!strcmp(screen, "title") ||
            !strcmp(screen, "world-map") || (!strcmp(screen, "level-select") && view.map == GAME_MENU_MAP_LEVELS));
    if (audit.scenario && name.substr(0, separator) == "initialized") {
        if (!board || separator == std::string_view::npos ||
            name.substr(separator + 1) != audit_board_level(cpu, board)) return false;
        const int columns = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS);
        const int rows = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS + 4);
        if (columns <= 0 || rows <= 0 || !view.input_owner) return false;
        if (predicate != std::string_view::npos) {
            // A live native tutorial-choice dialog is an initialized board
            // with a required first-play decision, not active gameplay.
            return spec.substr(predicate + 1) == "ui=tutorial-choice/play-through" &&
                !strcmp(screen, "tutorial-choice") && focus && !strcmp(focus, "play-through") &&
                view.modal && menu_read_int(cpu, board + PLAY_BOARD_PHASE) == PLAY_CAMPAIGN_INTRO;
        }
        return (!strcmp(screen, "gameplay") && view.gameplay.board == board) ||
            !strcmp(screen, "plant-select") || !strcmp(screen, "narration") ||
            (!strcmp(screen, "tutorial-choice") && view.modal && focus && !strcmp(focus, "play-through") &&
             menu_read_int(cpu, board + PLAY_BOARD_PHASE) == PLAY_CAMPAIGN_INTRO);
    }
    if (audit.scenario && name.substr(0, separator) == "soaked")
        return board && separator != std::string_view::npos && name.substr(separator + 1) == audit_board_level(cpu, board) &&
            menu_read_int(cpu, board + PLAY_BOARD_PHASE) == PLAY_PLAYING_LEVEL;
    if (name.substr(0, separator) != screen) return false;
    if (separator != std::string_view::npos) {
        const auto label = name.substr(separator + 1);
        if (focus ? label != focus : !board || label != gameplay_board_level(cpu, board)) return false;
    }
    if (predicate == std::string_view::npos) return true;
    // Explicit native focus assertions use the existing short native-predicate
    // settling window. Require the selected control itself to be actionable;
    // ordinary imported routes keep their existing screen/focus behavior.
    if (audit.scenario && spec.substr(predicate + 1) == "focus=verified") {
        return separator != std::string_view::npos && focus && view.owner && view.input_owner &&
            view.focus.selected < GAME_MENU_FOCUS_SLOTS && view.focus.nodes[view.focus.selected].target.enabled;
    }
    const auto &cursor = startup.gameplay_controller;
    for (auto remaining = spec.substr(predicate + 1); !remaining.empty();) {
        const auto next = remaining.find('&');
        const auto test = remaining.substr(0, next);
        const auto equals = test.find('=');
        if (equals == std::string_view::npos) return false;
        auto key = test.substr(0, equals), value = test.substr(equals + 1);
        if (!board && key != "joined" && key != "turn" && key != "pause-owner") return false;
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
        if (key == "joined") actual = startup.input.coop.secondary != 0;
        else if (key == "turn") actual = 1 + startup.coop.turn;
        else if (key == "pause-owner") actual = startup.coop.pause_owner ?
            (startup.coop.pause_owner == startup.input.coop.secondary ? 2 : 1) : 0;
        else if (key == "p2-column") actual = startup.gameplay_second.column;
        else if (key == "p2-row") actual = startup.gameplay_second.row;
        else if (key == "p2-seed") actual = (int)startup.gameplay_second.seed;
        else if (key == "p2-cursor") actual = view.gameplay.second.show_cursor;
        else if (key == "p2-shovel") actual = view.gameplay.second.shovel_holding;
        else if (key == "bank") actual = startup.coop.chooser ?
            menu_read_int(cpu, startup.coop.chooser + CHOOSER_BANK_FILLED) : -1;
        else if (key == "food") actual = menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        else if (audit.scenario && key == "intro-board") {
            // The fresh profile begins with intro1 before ordinary tutorial
            // gameplay or a controller-owned chooser exists. Require the
            // actual opening board, initialized geometry and an observed
            // native intro phase; this milestone makes no gameplay claim.
            const int phase = menu_read_int(cpu, board + PLAY_BOARD_PHASE);
            actual = !strcmp(screen, "board") && audit_board_level(cpu, board) == "intro1" &&
                menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS) == 9 &&
                menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS + 4) == 5 &&
                (phase == 3 || phase == 6 || phase == 13);
        }
        else if (key == "spent-food" || key == "spent-sun") {
            if (audit.measured_board != board) return false;
            actual = key == "spent-food" ? audit.food_before - (menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255)
                                         : audit.sun_before - menu_read_int(cpu, board + 0x184);
        } else if (key == "sun") actual = menu_read_int(cpu, board + 0x184);
        else if (key == "phase") actual = menu_read_int(cpu, board + PLAY_BOARD_PHASE);
        else if (key == "cursor") actual = view.gameplay.show_cursor;
        else if (key == "rail-hint") actual = view.gameplay.rail_hint;
        else if (key == "cart") {
            if (view.gameplay.board != board || !map_call_entry(RAIL_FIND_CART)) return false;
            actual = gameplay_rail_tile(cpu, view.gameplay, cursor.column, cursor.row) &&
                     gameplay_rail_cart(cpu, cursor.column, cursor.row) != 0;
        }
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

static bool audit_button_enabled(const game_menu_view &view, unsigned button)
{
    for (unsigned i = 0; i < view.target_count; ++i)
        if (view.targets[i].button == button && view.targets[i].enabled) return true;
    return false;
}

static void audit_policy_stage(screen_audit &audit, const char *stage)
{
    if (audit.policy_stage && !strcmp(audit.policy_stage, stage)) return;
    audit.policy_stage = stage;
    printf("audit stage: %s\n", stage);
    fflush(stdout);
}

static void audit_policy_block(screen_audit &audit, const char *reason)
{
    printf("audit policy blocked: %s\n", reason);
    fflush(stdout);
    audit.done = -1;
}

static void audit_configure_gameplay_speed(screen_audit &audit, const game_menu_view &view, const char *screen)
{
    audit.speed_setup_button = 0;
    if (audit.speed_setup_cooldown) --audit.speed_setup_cooldown;
    if (!strcmp(screen, "title")) {
        if (audit.speed_configured) {
            audit.speed_setup_done = true;
            audit.stable = 0;
            return;
        }
        audit_policy_stage(audit, "speed setup: opening native settings");
        if (audit_button_enabled(view, GAME_MENU_MENU)) audit.speed_setup_button = 1u << GAME_MENU_MENU;
    } else if (!strcmp(screen, "settings")) {
        audit_policy_stage(audit, "speed setup: selecting maximum fast-forward speed");
        if (!audit.speed_configured) {
            for (unsigned i = 0; i < view.row_count; ++i) {
                const uint64_t slider = view.rows[i].slider;
                if (!slider || menu_slider_setter(audit.cpu, slider) != kGuestModules[3].base + MENU_SPEED_SLIDER_SET_VALUE)
                    continue;
                const int32_t divisions = menu_read_int(audit.cpu, slider + 0x110);
                if (divisions <= 0) return audit_policy_block(audit, "Native fast-forward slider has no valid divisions");
                const double maximum = 1.0;
                const unsigned long long args[] = {slider};
                // Use the same native slider setter as controller adjustment.
                if (startup_guest_callback_args(audit.cpu, menu_slider_setter(audit.cpu, slider), args, 1, &maximum, 0, NULL))
                    return audit_policy_block(audit, "Native fast-forward slider callback faulted");
                double value;
                memcpy(&value, startup_host_ptr(audit.cpu, slider + 0xc0), sizeof value);
                if (value != maximum) return audit_policy_block(audit, "Native fast-forward slider did not reach maximum");
                audit.speed_multiplier = 1.5 + 0.5 * divisions;
                audit.speed_configured = true;
                printf("audit speed setting: maximum value=%.1f multiplier=%.1fx divisions=%d\n",
                       value, audit.speed_multiplier, divisions);
                fflush(stdout);
                break;
            }
            if (!audit.speed_configured && ++audit.speed_settings_frames >= 120)
                return audit_policy_block(audit, "Native fast-forward slider was unavailable in settings");
        }
        if (audit.speed_configured && audit_button_enabled(view, GAME_MENU_B))
            audit.speed_setup_button = 1u << GAME_MENU_B;
    }
    if (audit.speed_setup_inputs >= 12) audit_policy_block(audit, "Fast-forward settings navigation budget exhausted");
}

static bool audit_select_fast_forward(screen_audit &audit, const game_menu_view &view)
{
    if (!audit.maximum_speed) return false;
    audit.fast_forward_active = false;
    if (audit.fast_forward_wait) --audit.fast_forward_wait;
    for (unsigned i = 0; i < view.target_count; ++i) {
        const auto &target = view.targets[i];
        if (!target.enabled || target.button != GAME_MENU_VIEW ||
            !menu_has_type(audit.cpu, target.widget, GAME_HUD_TURBO_TYPE)) continue;
        // FastForwardButton's native toggle flips its on/off byte at +0x19a.
        if (menu_flag(audit.cpu, target.widget, 0x19a)) {
            audit.fast_forward_active = true;
            if (!audit.fast_forward_verified) {
                printf("audit fast-forward: active multiplier=%.1fx\n", audit.speed_multiplier);
                fflush(stdout);
                audit.fast_forward_verified = true;
            }
        } else if (!audit.policy_cooldown && !audit.fast_forward_wait && audit.fast_forward_attempts < 3) {
            audit.policy_button = 1u << GAME_MENU_VIEW;
            return true;
        }
        break;
    }
    return false;
}

static void audit_complete_exercise(screen_audit &audit, const audit_step &step, bool board_free)
{
    printf("audit reached: %s\n", step.to);
    audit_phase("route milestone reached");
    fflush(stdout);
    if (++audit.next == audit.count) {
        audit.done = 1;
        return;
    }
    if (!board_free) return audit_policy_block(audit, "Next warm request requires a board-free native menu");
    // Keep the initialized guest and the user's chosen speed setting. Each new
    // exercise must independently observe its board, actions and outcome.
    audit.sent = 0;
    audit.stable = 0;
    audit.policy_stage = NULL;
    audit.policy_button = audit.policy_cooldown = audit.policy_inputs = 0;
    audit.chooser_count = audit.policy_chooser_moves = audit.policy_dialog_actions = audit.policy_sample_frames = 0;
    memset(audit.policy_plants, 0, sizeof audit.policy_plants);
    audit.policy_board = 0;
    audit.policy_active = audit.policy_placed_pending = audit.policy_played = audit.policy_won = audit.policy_lost = false;
    audit.policy_pause_requested = audit.policy_paused = audit.policy_resumed = audit.policy_retry_requested = false;
    audit.policy_scan_up = false;
    audit.fast_forward_verified = audit.fast_forward_active = false;
    audit.fast_forward_attempts = audit.fast_forward_wait = 0;
}

static void audit_policy_played(screen_audit &audit, const char *level)
{
    if (audit.policy_played) return;
    audit.policy_played = true;
    printf("audit played: %s\n", level);
}

// This policy uses the same physical-controller adapter as ordinary play.
// Readiness and placement come from native queries already used by the host.
// All successful actions are observed back through the board, never inferred
// from frame count or from issuing a controller input.
static void audit_exercise(screen_audit &audit, const audit_step &step, const game_menu_view &view,
                           const char *screen, const char *focus, uint64_t board, int phase)
{
    const char *level = step.from + 12;
    const auto actual = audit_board_level(audit.cpu, board);
    audit.policy_button = 0;
    if (audit.policy_cooldown) --audit.policy_cooldown;
    if (!audit.policy_board) {
        if (!board || actual != level) return audit_policy_block(audit, "Initialized board disappeared before exercise");
        audit.policy_board = board;
        audit.policy_sun = menu_read_int(audit.cpu, board + 0x184);
        audit.policy_food = menu_read_int(audit.cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        audit_policy_stage(audit, "intro: waiting for recognized dialogue, chooser or active board");
        if (!strcmp(step.policy, "special"))
            return audit_policy_block(audit, "Special-mode gameplay requires an authored objective policy");
    }
    const bool ready_level_select = !strcmp(screen, "level-select") && view.input_owner && !view.modal &&
        view.map == GAME_MENU_MAP_LEVELS;
    if (audit.policy_won && ((!board && (!strcmp(screen, "world-map") || !strcmp(screen, "title") || ready_level_select)) ||
            (board && !actual.empty() && actual != level && view.input_owner &&
             (!strcmp(screen, "gameplay") || !strcmp(screen, "narration") || !strcmp(screen, "plant-select") ||
              !strcmp(screen, "tutorial-choice")) && menu_read_int(audit.cpu, board + PLAY_BOARD_DIMENSIONS) > 0 &&
             menu_read_int(audit.cpu, board + PLAY_BOARD_DIMENSIONS + 4) > 0))) {
        printf("audit progress: natural win exit=%s next=%.*s\n", screen, (int)actual.size(), actual.empty() ? "" : actual.data());
        audit_complete_exercise(audit, step, !board);
        return;
    }
    if (audit.policy_retry_requested && strcmp(screen, "level-defeat")) {
        if (board && actual == level && (board != audit.policy_board || phase != PLAY_PLAYING_LEVEL) &&
            (!strcmp(screen, "narration") || !strcmp(screen, "plant-select") || !strcmp(screen, "gameplay"))) {
            printf("audit progress: native loss retry entered %s phase=%d\n", level, phase);
            audit_complete_exercise(audit, step, false);
            return;
        }
    }
    if (audit.policy_won && !strcmp(screen, "level-award")) {
        audit_policy_stage(audit, "reward: waiting for award acceptance and exit");
        if (audit_button_enabled(view, GAME_MENU_A)) audit.policy_button = 1u << GAME_MENU_A;
    } else if (board && actual == level && (phase == PLAY_LEVEL_WON || view.gameplay.level_won)) {
        if (!audit.policy_won) {
            printf("audit won: %s\n", level);
            audit.policy_won = true;
        }
        audit_policy_stage(audit, "reward: waiting for native reward pickup and exit");
        if (view.gameplay.reward) audit.policy_button = 1u << GAME_MENU_A;
    } else if (!strcmp(screen, "level-defeat") && board && actual == level) {
        if (!audit.policy_lost) {
            printf("audit lost: %s\n", level);
            audit.policy_lost = true;
        }
        audit_policy_stage(audit, "outcome: waiting for native loss retry");
        if (!audit.policy_retry_requested && focus && !strcmp(focus, "retry") &&
            view.focus.nodes[view.focus.selected].target.enabled) {
            audit.policy_button = 1u << GAME_MENU_A;
        } else if (focus && strcmp(focus, "retry") && !audit.policy_retry_requested) {
            return audit_policy_block(audit, "Defeat dialog has no verified Retry focus");
        }
    } else if (!strcmp(screen, "pause") && audit.policy_pause_requested && !audit.policy_resumed) {
        if (!audit.policy_paused) {
            audit.policy_paused = true;
            printf("audit progress: native pause dialog observed\n");
        }
        audit_policy_stage(audit, "pause: waiting for native resume");
        if (audit_button_enabled(view, GAME_MENU_MENU)) audit.policy_button = 1u << GAME_MENU_MENU;
    } else if (!strcmp(screen, "narration") || !strcmp(screen, "tutorial-choice") || !strcmp(screen, "turbo-tutorial")) {
        audit_policy_stage(audit, "intro: waiting for recognized dialogue to finish");
        if (audit_button_enabled(view, GAME_MENU_A) ||
            (((!strcmp(screen, "tutorial-choice") && focus && !strcmp(focus, "play-through")) ||
              !strcmp(screen, "turbo-tutorial")) && view.focus.nodes[view.focus.selected].target.enabled))
            audit.policy_button = 1u << GAME_MENU_A;
        if (audit.policy_dialog_actions >= 32)
            return audit_policy_block(audit, "Dialogue budget exhausted; native prompt did not advance");
    } else if (!strcmp(screen, "plant-select")) {
        audit_policy_stage(audit, "chooser: waiting for valid selection and Rock action");
        if (view.chooser_slot_offer || view.chooser_plant_details)
            return audit_policy_block(audit, "Chooser offer or details require an explicit scenario");
        uint64_t bank;
        const unsigned slots = map_vector_size(audit.cpu, view.owner + CHOOSER_BANK, CHOOSER_CARD_SIZE, 32, &bank);
        unsigned filled = 0;
        for (unsigned i = 0; i < slots; ++i) {
            const int state = menu_read_int(audit.cpu, bank + i * CHOOSER_CARD_SIZE + CHOOSER_CARD_STATE);
            filled += state == CHOOSER_SLOT_ARRIVING || state == CHOOSER_SLOT_PLANT;
        }
        if (filled != audit.chooser_count) {
            audit.chooser_count = filled;
            printf("audit progress: chooser filled=%u slots=%u\n", filled, slots);
        }
        if (audit_button_enabled(view, GAME_MENU_X)) audit.policy_button = 1u << GAME_MENU_X;
        else if (view.row_count && view.rows[0].action.enabled) audit.policy_button = 1u << GAME_MENU_A;
        else audit.policy_button = audit.policy_chooser_moves % 8 == 7 ? GAME_MENU_DOWN : GAME_MENU_RIGHT;
        if (audit.policy_chooser_moves >= 64)
            return audit_policy_block(audit, "Chooser navigation budget exhausted");
    } else if (!strcmp(screen, "gameplay") && board && actual == level && phase == PLAY_PLAYING_LEVEL) {
        const auto &play = view.gameplay;
        if (audit.policy_paused && !audit.policy_resumed) {
            audit.policy_resumed = true;
            printf("audit progress: native active board resumed\n");
        }
        if (!audit.policy_active) {
            audit.policy_active = true;
            audit.policy_sun = menu_read_int(audit.cpu, board + 0x184);
            audit.policy_food = menu_read_int(audit.cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
            printf("audit progress: active board phase=%d conveyor=%d\n", phase, play.conveyor);
        }
        audit_policy_stage(audit, "gameplay: waiting for accepted planting, resources or natural outcome");
        if (play.conveyor != !strcmp(step.policy, "conveyor"))
            return audit_policy_block(audit, "Native seed bank does not match inventory policy");
        if (play.tool_active || play.power_active || play.aiming_plant)
            return audit_policy_block(audit, "Native special tool or aiming mode requires authored actions");
        const int sun = menu_read_int(audit.cpu, board + 0x184);
        const int food = menu_read_int(audit.cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
        if (sun != audit.policy_sun || food != audit.policy_food) {
            printf("audit progress: resources sun=%d food=%d\n", sun, food);
            audit.policy_sun = sun;
            audit.policy_food = food;
        }
        if (audit.policy_placed_pending && audit.policy_cooldown == 0) {
            if (gameplay_plant_at_cell(audit.cpu, audit.policy_column, audit.policy_row)) {
                printf("audit progress: accepted plant cell=%d,%d\n", audit.policy_column, audit.policy_row);
                audit.policy_plants[audit.policy_row] |= 1u << audit.policy_column;
                audit_policy_played(audit, level);
            }
            audit.policy_placed_pending = false;
        }
        // Only inspect previously verified occupied cells. A disappearance
        // proves an entity-state change but does not identify its cause.
        if (++audit.policy_sample_frames >= 60) {
            audit.policy_sample_frames = 0;
            for (unsigned row = 0; row < play.rows && row < GAME_PLAY_LANES; ++row) {
                for (unsigned column = 0; column < play.columns && column < 32; ++column) {
                    const uint32_t mask = 1u << column;
                    if ((audit.policy_plants[row] & mask) && !gameplay_plant_at_cell(audit.cpu, column, row)) {
                        audit.policy_plants[row] &= ~mask;
                        printf("audit progress: previously planted cell now empty=%u,%u\n", column, row);
                    }
                }
            }
        }
        const bool enabling_fast_forward = audit_select_fast_forward(audit, view);
        if (!enabling_fast_forward && audit.policy_played && !audit.policy_pause_requested && audit_button_enabled(view, GAME_MENU_MENU)) {
            audit.policy_button = 1u << GAME_MENU_MENU;
        } else if (!enabling_fast_forward && play.seed_count && play.seed_ready && !audit.policy_cooldown) {
            const auto &cursor = startup.gameplay_controller;
            const unsigned seed = gameplay_seed_index(cursor, play);
            if (!(play.seed_ready & (1u << seed))) audit.policy_button = 1u << GAME_MENU_RB;
            else if (cursor.column >= 0 && cursor.row >= 0 &&
                     cursor.column < (int)play.columns && cursor.row < (int)play.rows &&
                     !gameplay_plant_at_cell(audit.cpu, cursor.column, cursor.row)) {
                const uint64_t preview = gameplay_active_controller_cursor(audit.cpu, board);
                if (preview && preview == gameplay_native.cursor && gameplay_native.preview &&
                    cursor.preview_column == cursor.column && cursor.preview_row == cursor.row &&
                    gameplay_seed_placement_allowed(audit.cpu, preview))
                    audit.policy_button = 1u << GAME_MENU_A;
            }
        }
        // Scan the entire lawn for legal empty cells and pickups, including when
        // packets are cooling down. The ordinary host collects on cursor hover.
        if (!audit.policy_button && !audit.policy_cooldown) {
            const auto &cursor = startup.gameplay_controller;
            const int end = (cursor.row & 1) ? 0 : (int)play.columns - 1;
            if (cursor.column < 0) audit.policy_button = GAME_MENU_RIGHT;
            else if (cursor.column != end) audit.policy_button = (cursor.row & 1) ? GAME_MENU_LEFT : GAME_MENU_RIGHT;
            else {
                if (cursor.row == 0) audit.policy_scan_up = false;
                else if (cursor.row + 1 == (int)play.rows) audit.policy_scan_up = true;
                audit.policy_button = audit.policy_scan_up ? GAME_MENU_UP : GAME_MENU_DOWN;
            }
        }
    } else if (!strcmp(screen, "game-dialog") || !strcmp(screen, "purchase-confirmation") ||
               !strcmp(screen, "pause-confirmation")) {
        return audit_policy_block(audit, "Unrecognized or purchase prompt requires an authored scenario");
    } else {
        audit_policy_stage(audit, "transition: waiting for recognized native board or UI");
    }
    if (audit.policy_inputs >= 10000) audit_policy_block(audit, "Controller input budget exhausted");
    fflush(stdout);
}

static uint64_t audit_smoke_entry(void *cpu, unsigned offset, const uint32_t (&signature)[4])
{
    const auto entry = map_call_entry(offset);
    return entry && audit_entry_matches(cpu, entry, signature) ? entry : 0;
}

static void audit_smoke_block(screen_audit &audit, const char *reason)
{
    audit_level_rejected(reason);
    audit.done = -1;
}

static bool audit_smoke_action(screen_audit &audit, const game_menu_target &action)
{
    if (action.action_pc) {
        const unsigned long long args[] = {action.listener, action.action_argument};
        return !startup_guest_callback_parallel(audit.cpu, action.action_pc, args, 2);
    }
    if (!audit.smoke_tap && action.hit_bounds.w > 0 && action.hit_bounds.h > 0) {
        audit.smoke_x = (int)(action.hit_bounds.x + action.hit_bounds.w / 2);
        audit.smoke_y = (int)(action.hit_bounds.y + action.hit_bounds.h / 2);
        audit.smoke_tap = 2;
    }
    return true;
}

// Call the native callbacks for required board setup without moving a cursor or
// synthesizing a controller route. Mutate at most one control per frame window.
static void audit_smoke_setup(screen_audit &audit, const game_menu_view &view, const char *screen)
{
    void *cpu = audit.cpu;
    if (audit.smoke_setup_cooldown) {
        --audit.smoke_setup_cooldown;
        return;
    }
    const game_menu_target *action = nullptr;
    if (!strcmp(screen, "plant-select") && !view.chooser_slot_offer && !view.chooser_plant_details) {
        action = menu_target(&view, 0, 1u << GAME_MENU_X);
        if (!action) {
            uint64_t first;
            const auto count = map_vector_size(cpu, view.owner + CHOOSER_ROSTER, CHOOSER_CARD_SIZE, 1024, &first);
            for (unsigned i = 0; i < count; ++i) {
                const auto card = first + i * CHOOSER_CARD_SIZE;
                if (menu_read_int(cpu, card + CHOOSER_CARD_STATE) != 0) continue;
                const auto entry = map_call_entry(CHOOSER_CHOOSE_PLANT);
                const unsigned long long args[] = {view.owner, card};
                if (!entry || startup_guest_callback_parallel(cpu, entry, args, 2))
                    return audit_smoke_block(audit, "Native seed selection failed");
                audit.smoke_setup_cooldown = 12;
                ++audit.smoke_setup_actions;
                break;
            }
        }
    } else if (!strcmp(screen, "narration")) {
        action = menu_target(&view, 0, 1u << GAME_MENU_A);
    } else if (!strcmp(screen, "tutorial-choice") || !strcmp(screen, "turbo-tutorial")) {
        const auto &focus = view.focus.nodes[view.focus.selected];
        if (focus.target.enabled) action = &focus.target;
    }
    if (action) {
        if (!audit_smoke_action(audit, *action)) return audit_smoke_block(audit, "Native board setup callback failed");
        audit.smoke_setup_cooldown = 12;
        ++audit.smoke_setup_actions;
    }
    if (audit.smoke_setup_actions >= 48) audit_smoke_block(audit, "Native board setup action budget exhausted");
}

static bool audit_smoke_has_no_plant_food(void *cpu, uint64_t group)
{
    // The native eligibility check first handles transient conditions, then
    // delegates to the plant framework. Only a constant-false implementation
    // establishes that this framework has no Plant Food action.
    uint64_t members;
    if (map_vector_size(cpu, group + 0x88, sizeof(uint64_t), 32, &members) != 1) return false;
    const auto plant = menu_reflected_object(cpu, members);
    const auto framework = plant ? menu_read_pointer(cpu, plant + 0x80) : 0;
    const auto vtable = framework ? menu_read_pointer(cpu, framework) : 0;
    const auto entry = vtable ? menu_read_pointer(cpu, vtable + 0x140) : 0;
    if (!startup_has_code(entry)) return false;
    uint32_t code[2];
    memcpy(code, startup_host_ptr(cpu, entry), sizeof code);
    return (code[0] == 0x2a1f03e0 || code[0] == 0x52800000) && code[1] == 0xd65f03c0;
}

static bool audit_smoke_plant(screen_audit &audit, const audit_step &step, uint64_t board, int column, int row, bool &ready)
{
    void *cpu = audit.cpu;
    // Native name-based placement loads the plant's resource groups before creating it.
    const auto plant = audit_smoke_entry(cpu, 0x9ba89c, {0xd10243ff, 0xa90467fa, 0xa9055ff8, 0xa90657f6});
    const auto manager = menu_read_pointer(cpu, kGuestModules[2].base + PLAY_PLANT_MANAGER);
    if (!plant || !manager || !map_call_entry(PLAY_PLANT_AT_CELL))
        return audit_level_rejected("Plant placement ABI/translation unavailable");
    const auto group = gameplay_plant_at_cell(cpu, (unsigned)column, (unsigned)row);
    if (!audit.smoke_plant_wait) {
        if (group) return audit_level_rejected("Plant fixture cell is occupied");
        const size_t length = strlen(step.entity);
        alignas(8) unsigned char name[24] = {};
        if (length < 23) {
            name[0] = (unsigned char)(length * 2);
            memcpy(name + 1, step.entity, length);
        } else {
            const uint64_t value[] = {((length + 16) & ~15ull) | 1, length, startup_guest_ptr(cpu, step.entity)};
            memcpy(name, value, sizeof name);
        }
        const unsigned long long args[] = {manager, startup_guest_ptr(cpu, name), (unsigned)column, (unsigned)row, 1};
        unsigned long long placed = 0;
        if (startup_guest_callback_parallel(cpu, plant, args, 5, &placed) || !placed)
            return audit_level_rejected("Native placement did not create the requested plant on this fixture");
        audit.smoke_plant_wait = 1;
        printf("audit progress: created %s cell=%d,%d; waiting for board registration\n", step.entity, column, row);
        fflush(stdout);
        return true;
    }
    if (!group) {
        if (++audit.smoke_plant_wait < 32) return true;
        return audit_level_rejected("Native placement never registered at the requested cell");
    }
    printf("audit progress: planted %s cell=%d,%d\n", step.entity, column, row);
    if (audit_smoke_has_no_plant_food(cpu, group)) {
        printf("audit progress: plant food not applicable %s\n", step.entity);
    } else {
        const auto set_food = audit_smoke_entry(cpu, 0xaa390c, {0xa9bd57f6, 0xa9014ff4, 0xa9027bfd, 0x910083fd});
        // The position-based release handler calls this routine after resolving the cell's group.
        const auto apply_food = audit_smoke_entry(cpu, 0xc35488, {0xa9bd57f6, 0xa9014ff4, 0xa9027bfd, 0x910083fd});
        const unsigned long long supply[] = {board, 1}, target[] = {group};
        unsigned long long accepted = 0;
        const char *reason = nullptr;
        if (!set_food || !apply_food) {
            reason = "ABI or translation unavailable";
        } else if (startup_guest_callback_parallel(cpu, set_food, supply, 2)) {
            return audit_level_rejected("Native Plant Food supply callback faulted");
        } else if ((menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255) != 1) {
            reason = "board rejected the one-unit setup";
        } else if (startup_guest_callback_parallel(cpu, apply_food, target, 1, &accepted)) {
            return audit_level_rejected("Native Plant Food activation callback faulted");
        } else if (!(accepted & 1) || (menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255) != 0) {
            reason = "native activation did not consume Plant Food";
        }
        if (reason) printf("audit progress: plant food unverified %s reason=%s\n", step.entity, reason);
        else printf("audit progress: fed %s\n", step.entity);
    }
    fflush(stdout);
    ready = true;
    return true;
}

static bool audit_smoke_zombie(screen_audit &audit, const audit_step &step, uint64_t board, int row)
{
    void *cpu = audit.cpu;
    const auto lookup = audit_smoke_entry(cpu, 0x5e5924, {0xa9bc5ff8, 0xa90157f6, 0xa9024ff4, 0xa9037bfd});
    const auto spawn = audit_smoke_entry(cpu, 0xaafe4c, {0xd102c3ff, 0xa90667fa, 0xa9075ff8, 0xa90857f6});
    const auto registry = menu_read_pointer(cpu, kGuestModules[2].base + 0x256a620);
    if (!lookup || !spawn || !registry) return audit_level_rejected("Zombie lookup or spawn ABI/translation unavailable");
    const size_t length = strlen(step.entity);
    alignas(8) unsigned char name[24] = {};
    if (length < 23) {
        name[0] = (unsigned char)(length * 2);
        memcpy(name + 1, step.entity, length);
    } else {
        const uint64_t value[] = {((length + 16) & ~15ull) | 1, length, startup_guest_ptr(cpu, step.entity)};
        memcpy(name, value, sizeof name);
    }
    const unsigned long long find[] = {registry + 8, startup_guest_ptr(cpu, name)};
    unsigned long long record = 0, zombie = 0;
    if (startup_guest_callback_result(cpu, lookup, find, 2, &record) || !record || record == registry + 0x10)
        return audit_level_rejected("Zombie TypeName is absent from the native registry");
    const unsigned long long args[] = {board, record + 0x38, (unsigned)row};
    if (startup_guest_callback_parallel(cpu, spawn, args, 3, &zombie) || !zombie)
        return audit_level_rejected("Native spawn did not create the requested zombie on this fixture");
    printf("audit progress: spawned %s row=%d\n", step.entity, row);
    fflush(stdout);
    return true;
}

static void audit_content_smoke(screen_audit &audit, const audit_step &step, const game_menu_view &view,
                                const char *screen, uint64_t board, int phase)
{
    void *cpu = audit.cpu;
    if (!board || audit_board_level(cpu, board) != step.level || (audit.smoke_board && audit.smoke_board != board))
        return audit_smoke_block(audit, "Requested board went away during the gameplay observation");
    if (phase != PLAY_PLAYING_LEVEL || view.modal) {
        if (audit.smoke_started) return audit_smoke_block(audit, "Active gameplay ended before the observation window elapsed");
        if (!strcmp(screen, "level-award") || !strcmp(screen, "level-defeat"))
            return audit_smoke_block(audit, "Level advanced to an outcome before active gameplay was observed");
        return audit_smoke_setup(audit, view, screen);
    }
    const auto pause = menu_read_pointer(cpu, board + PLAY_BOARD_PAUSE_REGISTRY);
    const unsigned long long pause_args[] = {pause};
    if (pause && menu_query(cpu, PLAY_BOARD_ANY_PAUSED, pause_args, 1)) {
        if (audit.smoke_started) audit_smoke_block(audit, "Native board paused during the gameplay observation");
        return;
    }
    if (!audit.smoke_started) {
        if (!startup_menu_layout_supported(cpu) || startup_current_thread(cpu) != &startup.main_thread)
            return audit_smoke_block(audit, "Unsupported guest layout or game thread");
        const int columns = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS);
        const int rows = menu_read_int(cpu, board + PLAY_BOARD_DIMENSIONS + 4);
        if (columns < 1 || rows < 1) return audit_smoke_block(audit, "Requested board has no initialized grid");
        const unsigned cell = (audit.smoke_slot + (columns / 3) * rows + rows / 2) % (columns * rows);
        if (step.smoke_kind == 'p') {
            bool ready = false;
            audit.smoke_board = board;
            if (!audit_smoke_plant(audit, step, board, cell / rows, cell % rows, ready)) audit.done = -1;
            if (!ready) return;
        }
        if (step.smoke_kind == 'z' && !audit_smoke_zombie(audit, step, board, cell % rows)) audit.done = -1;
        if (audit.done) return;
        printf("audit progress: observing %s for %u seconds\n", step.to, step.smoke_seconds);
        fflush(stdout);
        audit.smoke_board = board;
        audit.smoke_started = audit_clock_us();
    }
    ++audit.smoke_frames;
    const auto elapsed = audit_clock_us() - audit.smoke_started;
    if (elapsed < step.smoke_seconds * 1000000ull || audit.smoke_frames < 2) return;
    printf("audit progress: observed %s active_ms=%llu frames=%u\n", step.to, elapsed / 1000, audit.smoke_frames);
    printf("audit reached: %s\n", step.to);
    fflush(stdout);
    ++audit.smoke_slot;
    audit.smoke_started = 0;
    audit.smoke_frames = 0;
    audit.smoke_plant_wait = 0;
    if (step.smoke_kind == 'l') {
        audit.smoke_board = 0;
        audit.smoke_setup_actions = audit.smoke_setup_cooldown = audit.smoke_slot = 0;
    }
    if (++audit.next == audit.count) audit.done = 1;
}

static constexpr uint64_t audit_coop_p2_token = gameplay_drag_token + 1;

static int audit_coop_sun(void *cpu, uint64_t board)
{
    return menu_read_int(cpu, board + 0x184);
}

static unsigned audit_coop_food(void *cpu, uint64_t board)
{
    return (unsigned)menu_read_int(cpu, board + PLAY_BOARD_FOOD_COUNT) & 255;
}

static bool audit_coop_native_drag(void *cpu, uint64_t board, unsigned first, unsigned second, int column, int row)
{
    const auto event = map_call_entry(PLAY_CURSOR_EVENT);
    const auto cleanup = map_call_entry(PLAY_BOARD_CLEANUP);
    const unsigned long long args[] = {board};
    if (!event || !cleanup || !gameplay_press_packet(cpu, first, gameplay_drag_token)) return false;
    const auto p1 = gameplay_active_controller_cursor(cpu, board, gameplay_drag_token);
    if (!p1) return false;
    const auto &grid = gameplay_native.grid;
    const int x = (int)(gameplay_center_of_cell(column, row).x * grid.app_scale);
    const int y = (int)(gameplay_plant_y(cpu, p1, row) * grid.app_scale);
    if (!gameplay_pointer_event(cpu, event, p1, GAME_TOUCH_MOVE, x, y, gameplay_drag_token)) return false;
    const int before_x = menu_read_int(cpu, p1 + PLAY_CURSOR_POSITION);
    const int before_y = menu_read_int(cpu, p1 + PLAY_CURSOR_POSITION + 4);
    if (!gameplay_press_packet(cpu, second, audit_coop_p2_token)) return false;
    const auto p2 = gameplay_active_controller_cursor(cpu, board, audit_coop_p2_token);
    printf("co-op native creation: same_packet=%d p1=0x%llx p2=0x%llx flags=0x%x draw=%d pending=0x%llx\n",
           first == second, (unsigned long long)p1, (unsigned long long)p2,
           (unsigned)menu_read_int(cpu, gameplay_native.seeds[first] + PLAY_PACKET_FLAGS),
           menu_read_int(cpu, gameplay_native.seeds[first] + PLAY_PACKET_DRAW_STATE),
           (unsigned long long)menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR));
    fflush(stdout);
    // Probe the pinned guest's class-level rejection. If the guest changes,
    // fail here so the new cursor behavior gets tested before it is relied on.
    if (!gameplay_cancel_native_cursor(cpu, p2) || p2 ||
        gameplay_active_controller_cursor(cpu, board, gameplay_drag_token) != p1 ||
        menu_read_int(cpu, p1 + PLAY_CURSOR_POSITION) != before_x ||
        menu_read_int(cpu, p1 + PLAY_CURSOR_POSITION + 4) != before_y) return false;
    if (!gameplay_cancel_native_cursor(cpu, p1) ||
        !gameplay_find_controller_cursor(cpu, board, true, gameplay_drag_token) ||
        startup_guest_callback_parallel(cpu, cleanup, args, 1)) return false;
    return !gameplay_find_controller_cursor(cpu, board, true, gameplay_drag_token);
}

static bool audit_coop_seeds(screen_audit &audit, const game_gameplay_view &play)
{
    void *cpu = audit.cpu;
    const uint64_t board = play.board;
    unsigned first = play.seed_count, second = play.seed_count;
    for (unsigned i = 0; i < play.seed_count; ++i) {
        const auto packet = gameplay_native.seeds[i];
        if (!menu_has_type(cpu, packet, PLAY_PACKET_SEED) || !gameplay_packet_ready(cpu, packet)) continue;
        if (first == play.seed_count) first = i;
        else { second = i; break; }
    }
    constexpr int p1_column = 2, p2_column = 3, row = 0;
    if (second == play.seed_count || play.columns <= p2_column || !play.rows ||
        gameplay_plant_at_cell(cpu, p1_column, row) || gameplay_plant_at_cell(cpu, p2_column, row))
        return audit_level_rejected("Co-op cursor probe needs two ready ordinary packets and two empty top-row cells");
    const int before = audit_coop_sun(cpu, board);
    const auto packet = gameplay_native.seeds[first];
    if (!audit_coop_native_drag(cpu, board, first, second, p1_column, row) ||
        !audit_coop_native_drag(cpu, board, first, first, p1_column, row) ||
        audit_coop_sun(cpu, board) != before)
        return audit_level_rejected("Unexpected overlapping cursor or cancellation behavior");

    // Both players target independently with the same packet. Cancel the
    // second player's native preview in its own scope before either spends.
    if (!gameplay_press_packet(cpu, first, audit_coop_p2_token))
        return audit_level_rejected("P2 packet callback faulted");
    const auto p2 = gameplay_active_controller_cursor(cpu, board, audit_coop_p2_token);
    const auto event = map_call_entry(PLAY_CURSOR_EVENT);
    if (!p2 || !event) return audit_level_rejected("P2 did not receive its own cursor");
    const auto &grid = gameplay_native.grid;
    const int x = (int)(gameplay_center_of_cell(p2_column, row).x * grid.app_scale);
    const int y = (int)(gameplay_plant_y(cpu, p2, row) * grid.app_scale);
    if (!gameplay_pointer_event(cpu, event, p2, GAME_TOUCH_MOVE, x, y, audit_coop_p2_token) ||
        !gameplay_cancel_native_cursor(cpu, p2) || gameplay_active_controller_cursor(cpu, board, audit_coop_p2_token) ||
        audit_coop_sun(cpu, board) != before)
        return audit_level_rejected("P2's serialized cancellation changed the shared board");
    using result = gameplay_seed_commit_result;
    if (gameplay_commit_seed(cpu, board, gameplay_drag_token, packet, first, p1_column, row) != result::released)
        return audit_level_rejected("P1 native commit did not release");
    const int after = audit_coop_sun(cpu, board);
    if (after >= before ||
        gameplay_commit_seed(cpu, board, audit_coop_p2_token, packet, first, p2_column, row) != result::skipped ||
        audit_coop_sun(cpu, board) != after)
        return audit_level_rejected("Shared packet did not enforce a single native spend");
    audit.coop_targets[0] = {p1_column, row, 0};
    audit.coop_targets[1] = {p2_column, row, 0};
    printf("co-op serialized planting: p1=%d,%d p2=%d,%d sun=%d->%d\n",
           p1_column, row, p2_column, row, before, after);
    return true;
}

static bool audit_coop_place_peashooter(void *cpu, unsigned column, unsigned row)
{
    const auto place = audit_smoke_entry(cpu, 0x9ba89c, {0xd10243ff, 0xa90467fa, 0xa9055ff8, 0xa90657f6});
    const auto manager = menu_read_pointer(cpu, kGuestModules[2].base + PLAY_PLANT_MANAGER);
    alignas(8) const char name[24] = "\x14" "peashooter";
    const unsigned long long args[] = {manager, startup_guest_ptr(cpu, name), column, row, 1};
    unsigned long long placed = 0;
    return place && manager && !startup_guest_callback_parallel(cpu, place, args, 5, &placed) && placed;
}

static bool audit_coop_apply_tools(screen_audit &audit, uint64_t board, char kind)
{
    void *cpu = audit.cpu;
    auto &targets = audit.coop_targets;
    const unsigned count = kind == 'd' ? 3 : 2;
    if (kind == 'f') {
        const auto supply = audit_smoke_entry(cpu, 0xaa390c, {0xa9bd57f6, 0xa9014ff4, 0xa9027bfd, 0x910083fd});
        const unsigned long long args[] = {board, count};
        if (!supply || startup_guest_callback_parallel(cpu, supply, args, 2) || audit_coop_food(cpu, board) != count)
            return audit_level_rejected("Unable to set up two shared units of Plant Food");
    }
    if (kind == 'd' && menu_read_pointer(cpu, board + PLAY_BOARD_PENDING_CURSOR))
        return audit_level_rejected("Day 3 already has a pending tool");
    for (unsigned i = 0; i < count; ++i) {
        const auto &target = targets[i];
        const auto token = i == 1 ? audit_coop_p2_token : gameplay_drag_token;
        if (!target.plant || gameplay_plant_at_cell(cpu, target.column, target.row) != target.plant)
            return audit_level_rejected("Tool fixture target changed before commit");
        if (kind == 'f') {
            if (!gameplay_can_feed_cell(cpu, board, target.column, target.row) ||
                !gameplay_feed_cell(cpu, target.column, target.row) ||
                audit_coop_food(cpu, board) != count - i - 1)
                return audit_level_rejected("Native Plant Food did not spend one unit at an independent target");
        } else if (!gameplay_shovel_cell(cpu, board, target.column, target.row, token)) {
            return audit_level_rejected("Native shovel callback faulted");
        }
        if (kind == 'd' && gameplay_find_controller_cursor(cpu, board, true, token)) {
            const auto cleanup = map_call_entry(PLAY_BOARD_CLEANUP);
            const unsigned long long args[] = {board};
            if (!cleanup || startup_guest_callback_parallel(cpu, cleanup, args, 1))
                return audit_level_rejected("Day 3 deferred cursor cleanup failed");
        }
    }
    if (kind == 'f' && gameplay_can_feed_cell(cpu, board, targets[0].column, targets[0].row))
        return audit_level_rejected("Native Plant Food remained eligible with an empty shared stock");
    return true;
}

static void audit_coop_native(screen_audit &audit, const audit_step &step, const game_gameplay_view &play,
                              uint64_t board, int phase)
{
    void *cpu = audit.cpu;
    const char kind = step.coop_probe;
    if (kind == 'c') {
        if (audit.coop_frame == 1) {
            if (!audit_coop_seeds(audit, play)) audit.done = -1;
        } else {
            const auto &p1 = audit.coop_targets[0], &p2 = audit.coop_targets[1];
            if (gameplay_plant_at_cell(cpu, p2.column, p2.row))
                return audit_smoke_block(audit, "Second planting changed the rejected target");
            if (gameplay_plant_at_cell(cpu, p1.column, p1.row)) audit.done = 1;
            else if (audit.coop_frame == 32) audit_smoke_block(audit, "First planting never registered at the target");
        }
        return;
    }
    if (audit.coop_frame == 1) {
        auto &targets = audit.coop_targets;
        unsigned found = 0;
        const unsigned count = kind == 'f' ? 2 : 3;
        for (unsigned row = 0; row < play.rows && found < count; ++row)
            for (unsigned column = kind == 'd' ? 0 : 1; column < play.columns && found < count; ++column) {
                auto plant = gameplay_plant_at_cell(cpu, column, row);
                if (kind == 'd' ? !plant : plant) continue;
                if (kind != 'd' && !audit_coop_place_peashooter(cpu, column, row))
                    return audit_smoke_block(audit, "Could not create the ordinary tool fixture");
                targets[found++] = {(int)column, (int)row, plant};
            }
        if (found != count || (kind == 'd' &&
            (gameplay_board_level(cpu, board) != "tutorial3" || phase != PLAY_CAMPAIGN_INTRO)))
            return audit_smoke_block(audit, "Missing expected tool targets or Day 3 lesson");
    } else if (audit.coop_frame == 12) {
        if (kind != 'd')
            for (unsigned i = 0; i < (kind == 's' ? 3u : 2u); ++i) {
                auto &target = audit.coop_targets[i];
                target.plant = gameplay_plant_at_cell(cpu, target.column, target.row);
            }
        if (!audit_coop_apply_tools(audit, board, kind)) audit.done = -1;
        else if (kind == 'f') audit.done = 1;
    } else if (audit.coop_frame >= 13) {
        const unsigned count = kind == 'd' ? 3 : 2;
        bool removed = true;
        for (unsigned i = 0; i < count; ++i) {
            const auto &target = audit.coop_targets[i];
            removed &= !gameplay_plant_at_cell(cpu, target.column, target.row);
        }
        const auto &sentinel = audit.coop_targets[2];
        if (kind == 's' && (!sentinel.plant || gameplay_plant_at_cell(cpu, sentinel.column, sentinel.row) != sentinel.plant))
            return audit_smoke_block(audit, "Ordinary shovel changed an untargeted plant");
        if (removed && (kind != 'd' || phase == PLAY_PLAYING_LEVEL)) audit.done = 1;
        else if (audit.coop_frame == 120) audit_smoke_block(audit, "Native shovel targets or Day 3 advancement unverified");
    }
}

static void audit_coop_probe(screen_audit &audit, const audit_step &step, const game_menu_view &view,
                             const char *screen, const char *focus, uint64_t board, int phase)
{
    if (!audit.coop_started) {
        if (!board || !audit_screen_matches(audit, view, screen, focus, board, step.from)) return;
        audit.coop_started = true;
        audit.smoke_board = board;
        return;
    }
    if (board != audit.smoke_board ||
        (step.coop_probe == 'm' && audit.coop_frame < 5 && strcmp(screen, "gameplay")))
        return audit_smoke_block(audit, "Board changed during co-op probe");
    if (step.coop_probe == 'm') {
        const auto &session = startup.input.coop;
        const auto frame = audit.coop_frame;
        const auto *secondary = game_coop_secondary(session, startup.input.controllers);
        if ((frame >= 2 && session.primary != 1) ||
            (frame == 3 && (session.secondary != 2 || secondary)) ||
            (frame == 4 && (!secondary || secondary->pad.device != 2 || secondary->pressed)) ||
            (frame == 5 && (session.secondary != 2 || !session.secondary_missing || secondary)))
            return audit_smoke_block(audit, "Two-device replay join, release, or disconnect did not match");
        if (frame == 5) audit.done = 1;
    } else {
        audit_coop_native(audit, step, view.gameplay, board, phase);
    }
    if (audit.done == 1) {
        printf("audit reached: %s\n", step.to);
        fflush(stdout);
    }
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
        if (view->manager && !strcmp(screen, "title")) {
            int32_t source[4], dest[4];
            memcpy(source, startup_host_ptr(audit->cpu, view->manager + MENU_MANAGER_UI_RECT), sizeof source);
            memcpy(dest, startup_host_ptr(audit->cpu, view->manager + MENU_MANAGER_SURFACE_RECT), sizeof dest);
            const auto &play = view->focus.nodes[1].target;
            printf("audit title geometry: drawable=%dx%d ui=%d,%d,%d,%d destination=%d,%d,%d,%d play=%d bounds=%.0f,%.0f,%.0f,%.0f targets=%u\n",
                startup.surface.width, startup.surface.height, source[0], source[1], source[2], source[3], dest[0], dest[1], dest[2], dest[3],
                play.enabled, play.bounds.x, play.bounds.y, play.bounds.w, play.bounds.h, view->target_count);
        }
        fflush(stdout);
    }
    if (audit->maximum_speed && !audit->speed_setup_done) {
        audit_configure_gameplay_speed(*audit, *view, screen);
        return;
    }
    const int phase = board ? menu_read_int(audit->cpu, board + PLAY_BOARD_PHASE) : 0;
    if (board && (audit->observed_board != board || audit->observed_phase != phase)) {
        audit->observed_board = board;
        audit->observed_phase = phase;
        const auto level = audit->scenario ? audit_board_level(audit->cpu, board) : gameplay_board_level(audit->cpu, board);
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
    if (step->coop_probe) {
        audit_coop_probe(*audit, *step, *view, screen, focus, board, phase);
        return;
    }
    if (step->smoke_kind) {
        audit_content_smoke(*audit, *step, *view, screen, board, phase);
        return;
    }
    if (step->policy[0]) {
        audit_exercise(*audit, *step, *view, screen, focus, board, phase);
        return;
    }
    if (audit->sent && step->level[0] && board &&
        (!strcmp(screen, "gameplay") || !strcmp(screen, "plant-select") || !strcmp(screen, "narration") ||
         !strcmp(screen, "tutorial-choice"))) {
        const auto actual = audit_board_level(audit->cpu, board);
        const bool previous_board = ((!strncmp(step->from, "initialized/", 12) || !strncmp(step->from, "soaked/", 7)) &&
                                     actual == strchr(step->from, '/') + 1);
        if (!actual.empty() && actual != step->level && !previous_board) {
            printf("audit scenario rejected: expected %s, actual %.*s\n", step->level, (int)actual.size(), actual.data());
            fflush(stdout);
            audit->done = -1;
            return;
        }
    }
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
    audit->advance_ready = step->advance && source && audit_target_available(audit->cpu, view, selected, step);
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
        source && audit_target_available(audit->cpu, view, selected, step);
    audit->stable = matches ? audit->stable + 1 : 0;
}

static void audit_input_route(void *context, game_input_queue *queue, int *keyboard)
{
    screen_audit *audit = (screen_audit *)context;
    queue->menu_pad.device = 1;
    queue->menu_pad.enabled = *keyboard == GAME_KEYBOARD_HIDDEN;
    queue->menu_pad.time = (double)GetTickCount64() / 1000.0;
    queue->menu_pad.buttons = 0;
    queue->menu_pad.x = queue->menu_pad.y = queue->menu_pad.right_y = 0;
    if (audit->done) return;
    if (audit->coop_started) {
        const unsigned frame = ++audit->coop_frame;
        if (audit->steps[audit->next].coop_probe == 'm') {
            const unsigned buttons[] = {frame == 2 ? 1u << GAME_MENU_LB : 0,
                                        frame == 3 ? game_coop_menu_button | (1u << GAME_MENU_B) : 0};
            for (unsigned i = 0; i < 2; ++i) {
                game_controller_sample sample{};
                sample.pad = {i + 1, buttons[i], 0, queue->menu_pad.time, false, 0, 0, false, 0};
                sample.readable = true;
                sample.active = buttons[i] != 0;
                audit->coop_pads[i] = game_controller_track_sample(sample, &audit->coop_pads[i], true);
            }
            const auto *primary = game_input_route_controllers(*queue, {audit->coop_pads, frame < 5 ? 2u : 1u});
            if (primary) queue->menu_pad = primary->pad;
        } else {
            queue->menu_pad.enabled = false;
        }
        return;
    }
    if (audit->maximum_speed && !audit->speed_setup_done) {
        if (!audit->speed_setup_cooldown && audit->speed_setup_button) {
            queue->menu_pad.buttons = audit->speed_setup_button;
            audit->speed_setup_cooldown = 20;
            ++audit->speed_setup_inputs;
        }
        return;
    }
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
        queue->menu_pad.right_y = audit->held_right_y;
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
    if (step->smoke_kind) {
        if (audit->smoke_tap) {
            auto *event = game_input_push(queue, GAME_INPUT_TOUCH, audit->smoke_tap == 2 ? GAME_TOUCH_DOWN : GAME_TOUCH_UP);
            if (event) {
                event->x = event->previous_x = audit->smoke_x;
                event->y = event->previous_y = audit->smoke_y;
                event->time = queue->menu_pad.time;
                --audit->smoke_tap;
            }
        }
        return;
    }
    if (step->policy[0]) {
        if (audit->policy_cooldown || !audit->policy_button) return;
        const auto button = audit->policy_button;
        queue->menu_pad.buttons = button;
        audit->policy_cooldown = 12;
        if (!strcmp(audit->screen, "gameplay") && audit->fast_forward_active &&
            button != (1u << GAME_MENU_MENU) && button != (1u << GAME_MENU_VIEW)) {
            const unsigned frames = (unsigned)ceil(12.0 / audit->speed_multiplier);
            audit->policy_cooldown = frames < 3 ? 3 : frames;
        }
        ++audit->policy_inputs;
        if (!strcmp(audit->screen, "plant-select")) ++audit->policy_chooser_moves;
        if (!strcmp(audit->screen, "narration") || !strcmp(audit->screen, "tutorial-choice") ||
            !strcmp(audit->screen, "turbo-tutorial")) ++audit->policy_dialog_actions;
        if (!strcmp(audit->screen, "level-defeat")) audit->policy_retry_requested = true;
        if (!strcmp(audit->screen, "gameplay")) {
            if (button == (1u << GAME_MENU_VIEW)) {
                ++audit->fast_forward_attempts;
                audit->fast_forward_wait = 120;
            }
            if (button == (1u << GAME_MENU_MENU)) audit->policy_pause_requested = true;
            if (button == (1u << GAME_MENU_A)) {
                audit->policy_column = startup.gameplay_controller.column;
                audit->policy_row = startup.gameplay_controller.row;
                audit->policy_placed_pending = true;
            }
        }
        printf("audit input: screen=%s button=0x%x\n", audit->screen, button);
        fflush(stdout);
        return;
    }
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
        if (audit->pad_frames_left) return;
        printf("audit reached: %s\n", step->to);
        audit_phase("route milestone reached");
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
        if (step->level[0] && !audit_request_level(*audit, *step)) {
            audit->done = -1;
            return;
        }
        if (step->disable_pad) queue->menu_pad.enabled = 0;
        if (step->link) audit->expected_link = audit->web_requests + 1;
        if (step->hold_frames) {
            audit->held_buttons = step->buttons;
            audit->held_x = step->x;
            audit->held_y = step->y;
            audit->held_right_y = step->right_y;
            audit->hold_frames = step->hold_frames - 1;
        }
        if (step->advance) audit->advance_cooldown = 12;
        queue->menu_pad.buttons = step->buttons;
        if (step->profile_return && audit->screen && !strcmp(audit->screen, "title"))
            queue->menu_pad.buttons = 0;
        queue->menu_pad.x = step->x;
        queue->menu_pad.y = step->y;
        queue->menu_pad.right_y = step->right_y;
        const unsigned contact = step->buttons & ((1u << GAME_MENU_A) | (1u << GAME_MENU_RS));
        if (step->hold_frames && contact) {
            queue->menu_pad.buttons = contact;
            queue->menu_pad.x = queue->menu_pad.y = queue->menu_pad.right_y = 0;
        }
        audit->sent = 1;
    }
    audit->stable = 0;
    fflush(stdout);
}

static void audit_input(void *context, game_input_queue *queue, int *keyboard)
{
    auto &audit = *static_cast<screen_audit *>(context);
    const auto step = audit.next;
    const bool sent = audit.sent != 0;
    audit_input_route(context, queue, keyboard);
    if (!audit.dual_input || audit.done || audit.coop_started) return;
    if (!audit.next_pad_id) {
        audit.pad_ids[0] = 1;
        audit.pad_ids[1] = audit.next_pad_id = 2;
    }
    const auto &command = audit.steps[step];
    if (command.pad_frames && !sent && audit.sent) {
        audit.pad_frames_left = command.pad_frames;
        for (unsigned i = 0; i < 2; ++i) {
            audit.pad_commands[i] = command.pads[i];
            if (command.pads[i].off) audit.pad_ids[i] = 0;
            else if (!audit.pad_ids[i]) audit.pad_ids[i] = ++audit.next_pad_id;
        }
    }

    game_controller_sample tracked[2]{};
    unsigned count = 0;
    for (unsigned i = 0; i < 2; ++i) {
        if (!audit.pad_ids[i]) {
            audit.coop_pads[i] = {};
            continue;
        }
        auto pad = queue->menu_pad;
        if (audit.pad_frames_left || i == 1) {
            const auto input = audit.pad_frames_left ? audit.pad_commands[i] : audit_pad_command{};
            pad.buttons = input.buttons;
            pad.x = input.x;
            pad.y = input.y;
            pad.right_y = input.right_y;
        }
        pad.device = audit.pad_ids[i];
        game_controller_sample sample{};
        sample.pad = pad;
        sample.readable = true;
        sample.active = pad.buttons || pad.x || pad.y || pad.right_y;
        auto &previous = audit.coop_pads[i];
        previous = game_controller_track_sample(sample, previous.pad.device == pad.device ? &previous : nullptr, pad.enabled);
        tracked[count++] = previous;
    }
    if (audit.pad_frames_left) --audit.pad_frames_left;
    // The queue borrows its roster throughout the guest frame.
    for (unsigned i = 0; i < count; ++i) audit.timeline_roster[i] = tracked[i];
    const auto *primary = game_input_route_controllers(*queue, {audit.timeline_roster, count});
    if (primary && !queue->coop.primary_wait && !queue->pause_requested) queue->menu_pad = primary->pad;
    else queue->menu_pad = {primary ? primary->pad.device : 0, 0, 0, queue->menu_pad.time, false, 0, 0, false, 0};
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

static void audit_perf_report(const screen_audit *audit)
{
    printf("audit perf: frames=%u input_us=%llu queue_us=%llu draw_us=%llu capture_us=%llu "
           "swap_us=%llu pace_us=%llu obb_bytes=%llu obb_read_us=%llu decompress_us=%llu\n",
           audit->measured_frames, audit->frame_input_us, audit->frame_queue_us, audit->frame_draw_us,
           audit->frame_capture_us, audit->frame_swap_us, audit->frame_pace_us, audit->frame_obb_bytes,
           audit->frame_obb_us, audit->frame_decompress_us);
    fflush(stdout);
}

static void audit_coop_report()
{
    const auto &coop = startup.coop;
    printf("co-op perf: frames=%u input_and_commit_us=%llu event_queue_high_water=%u\n",
           coop.samples, (unsigned long long)coop.elapsed_us, coop.queue_high_water);
    constexpr unsigned capacity = sizeof startup.coop_trace / sizeof *startup.coop_trace;
    const unsigned first = coop.trace_count > capacity ? coop.trace_count - capacity : 0;
    for (unsigned i = first; i < coop.trace_count; ++i) {
        const auto &event = startup.coop_trace[i % capacity];
        printf("co-op event: %s time=%.3f player=%u device=%llu board_generation=%u turn=%u pause_device=%llu "
               "token=0x%llx packet=0x%llx cell=%d,%d\n",
               event.action, event.time, event.player + 1, (unsigned long long)event.device,
               event.generation, event.turn + 1, (unsigned long long)event.pause_owner,
               (unsigned long long)event.token, (unsigned long long)event.packet, event.column, event.row);
    }
    fflush(stdout);
}

static int audit_present(void *context, unsigned frames, unsigned target_fps, const game_frame_timing *timing)
{
    screen_audit *audit = (screen_audit *)context;
    audit->target_fps = target_fps;
    audit->measured_frames = frames;
    audit->frame_input_us += timing->input_us;
    audit->frame_queue_us += timing->queue_us;
    audit->frame_draw_us += timing->draw_us;
    audit->frame_capture_us += timing->capture_us;
    audit->frame_obb_bytes = timing->obb_bytes_read;
    audit->frame_obb_us = timing->obb_read_us;
    audit->frame_decompress_us = timing->decompress_us;
    const unsigned long long swap_start = audit_clock_us();
    if (!audit->surface->swap(audit->surface->display, audit->surface->surface)) return -1;
    const unsigned long long pace_start = audit_clock_us();
    audit->frame_swap_us += pace_start - swap_start;
    if (!audit->unpaced) Sleep(12);
    audit->frame_pace_us += audit_clock_us() - pace_start;
    if (frames % 120 == 0 || audit->done) audit_perf_report(audit);
    if (audit->done && (audit->dual_input || startup.coop.trace_count)) audit_coop_report();
    return !audit->done;
}

#endif
