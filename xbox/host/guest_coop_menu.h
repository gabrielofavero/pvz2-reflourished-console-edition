/* Route co-op turns, overlays and pause through the native menu adapter. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_COOP_MENU_H
#define PVZ2_GUEST_COOP_MENU_H

static bool coop_chooser_screen(const game_menu_view &view)
{
    return view.screen && (std::string_view(view.screen) == "plant-select" ||
                           std::string_view(view.screen) == "plant-select-lawn");
}

static bool coop_pause_screen(const game_menu_view &view)
{
    return view.screen && std::string_view(view.screen) == "pause";
}

static void coop_clear_pause()
{
    auto &coop = startup.coop;
    coop.pause_owner = coop.pause_board = coop.pause_widget = 0;
    coop.pause_pending = coop.dropout_down = coop.dropout_resume = false;
    coop.pause_wait_frames = 0;
}

static bool coop_remove_secondary(void *cpu, uint64_t device, double now)
{
    auto &coop = startup.coop;
    if (!gameplay_coop_leave(cpu, device, now)) return false;
    coop.secondary = 0;
    coop.pending_pick = 0;
    if (coop.turn && coop.chooser) chooser_coop_set_turn(cpu, 0);
    coop.turn = 0;
    coop.chooser_focus[1] = {};
    if (coop.pause_owner == device) {
        coop.pause_owner = startup.input.coop.primary;
        startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {};
        startup.menu_focus[GAME_MENU_FOCUS_CONFIRMATION] = {};
    }
    if (coop.modal_owner == device) coop.modal_owner = startup.input.coop.primary;
    if (coop.routed_device == device) coop.routed_wait = true;
    return true;
}

static bool coop_dropout(void *cpu, double now)
{
    const auto device = game_coop_dropout(startup.input.coop);
    if (!device) return true;
    gameplay_coop_trace("drop-out", 1, device, now);
    startup.coop.dropout_resume = true;
    startup.coop.resume_wait[0] = true;
    return coop_remove_secondary(cpu, device, now);
}

static void coop_update_scene(void *cpu, const game_menu_view &view, double now)
{
    auto &coop = startup.coop;
    const auto app = gameplay_lawn_app(cpu);
    const auto board = app ? menu_read_pointer(cpu, app + MENU_APP_BOARD) : 0;
    if (board != coop.board) {
        gameplay_coop_cancel_contact(0, now);
        gameplay_coop_cancel_contact(1, now);
        startup.gameplay_second = {};
        coop.board = board;
        ++coop.generation;
        coop.active = false;
        coop.chooser = coop.pending_pick = 0;
        coop.chooser_focus[0] = coop.chooser_focus[1] = {};
        coop.turn = 0;
        coop.tool_cursor = coop.tool_owner = coop.power_owner = 0;
        coop.modal_owner = 0;
        coop_clear_pause();
    }
    if (coop_chooser_screen(view) && view.owner != coop.chooser) {
        coop.chooser = view.owner;
        coop.chooser_board = board;
        coop.pending_pick = 0;
        coop.chooser_focus[0] = coop.chooser_focus[1] = {};
        coop.turn = 0;
        coop.routed_wait = startup.input.coop.secondary != 0;
        coop.active = false;
    } else if (!view.modal && view.gameplay.board) {
        coop.chooser = coop.pending_pick = 0;
        coop.turn = 0;
    }
    if (coop.pause_board) {
        if (coop_pause_screen(view)) {
            coop.pause_widget = view.input_owner;
            coop.pause_pending = false;
        } else if (coop.pause_widget) {
            const std::string_view screen = view.screen ? view.screen : "";
            const bool pause_child = view.modal && view.manager &&
                (screen == "pause-confirmation" ||
                 ((screen == "settings" || screen == "news" || screen == "game-dialog") &&
                  menu_find_child(cpu, view.manager, DIALOG_PAUSE_TYPE, -1) == coop.pause_widget));
            if (!pause_child) coop_clear_pause();
        } else if (!coop.pause_widget && !coop.pause_pending && ++coop.pause_wait_frames >= 30) {
            coop_clear_pause();
        }
    }
    if (coop.modal_owner) {
        const std::string_view screen = view.screen ? view.screen : "";
        if (!board || board != coop.modal_board || view.gameplay.level_won) {
            coop.modal_owner = 0;
        } else if (view.modal && view.input_owner != coop.modal_source && !coop_chooser_screen(view)) {
            if (screen == "purchase-confirmation" || screen == "game-dialog") coop.modal_seen = true;
            else coop.modal_owner = 0;
        } else if (coop.modal_seen || ++coop.modal_wait_frames >= 20) {
            coop.modal_owner = 0;
        }
    }
}

static int coop_pause_barrier(void *cpu, const game_menu_view &view, const game_menu_pad &p1, bool focus_loss)
{
    auto &coop = startup.coop;
    const bool controller_missing = game_coop_missing(startup.input.coop) != 0;
    if (!startup.input.coop.secondary && !coop.pause_board && !controller_missing) return false;
    const bool eligible = (view.gameplay.board && !view.gameplay.level_won && !view.modal) ||
        (coop_chooser_screen(view) && (controller_missing || (!view.chooser_slot_offer && !view.chooser_plant_details)));
    if (!eligible) return false;
    const auto pause = menu_target(&view, 0, game_coop_menu_button);
    if (!pause) return false;
    if (!coop.pause_board) {
        const auto roster = startup.input.controllers;
        const auto *primary = roster.find(startup.input.coop.primary);
        const auto *secondary = game_coop_secondary(startup.input.coop, roster);
        const bool p1_edge = (!coop.resume_wait[0] && primary && (primary->pressed & game_coop_menu_button)) ||
            (p1.key_pressed & (game_coop_menu_button | (1u << GAME_MENU_B)));
        const bool p2_edge = !coop.resume_wait[1] && secondary && (secondary->pressed & game_coop_menu_button);
        const bool automatic = focus_loss || controller_missing;
        if (!automatic && !p1_edge && !p2_edge) return false;
        const bool p2_pause = !automatic && !p1_edge && p2_edge;
        coop.pause_owner = p2_pause ? secondary->pad.device : startup.input.coop.primary;
        gameplay_coop_trace("pause", p2_pause, coop.pause_owner, p1.time);
        coop.pause_board = coop.board;
        coop.pause_pending = true;
        coop.routed_wait = true;
        coop.resume_wait[0] = coop.resume_wait[1] = true;
    }
    gameplay_coop_suspend(p1.time);
    gameplay_cancel_touch(p1.time);
    gameplay_food_offer(cpu, view.gameplay.food_widget, false);
    if (!gameplay_cancel_preview(cpu, startup.gameplay_controller)) return -1;
    if (startup.menu_touch.widget) {
        if (startup.menu_touch.widget == pause->widget) {
            startup.menu_touch.action = GAME_TOUCH_UP;
            coop.pause_pending = false;
        } else {
            startup.menu_touch.action = GAME_TOUCH_CANCEL;
        }
    } else if (coop.pause_pending && !startup.input.count && !startup.input.pointer_busy) {
        gameplay_schedule_hud_tap(view, *pause);
        startup.menu_tap_automatic = true;
        coop.pause_pending = false;
    }
    return true;
}

static game_menu_pad coop_route_menu(const game_menu_view &view, game_menu_pad p1)
{
    auto &coop = startup.coop;
    const auto &input = startup.input;
    const auto p2 = input.coop.secondary;
    const bool draft = p2 && (coop_chooser_screen(view) ||
        (coop.chooser && coop.chooser_board == coop.board && view.modal && !view.gameplay.level_won &&
         view.screen && (std::string_view(view.screen) == "purchase-confirmation" ||
                         std::string_view(view.screen) == "game-dialog")));
    uint64_t device = p1.device;
    if (coop.pause_widget && view.modal && !coop_chooser_screen(view)) {
        if (p2 && coop.pause_owner == p2) device = p2;
    } else if (coop.modal_owner && view.modal && !coop_chooser_screen(view)) {
        if (p2 && coop.modal_owner == p2) device = p2;
    } else if (draft && coop.turn) {
        device = p2;
    }
    if (input.coop.secondary_missing && view.modal && !coop_chooser_screen(view)) device = p1.device;
    game_menu_pad routed = p1;
    if (device && device == p2) {
        const auto *sample = game_coop_secondary(input.coop, input.controllers);
        routed = sample && p1.enabled ? sample->pad : game_menu_pad{};
        routed.device = device;
        routed.time = p1.time;
    }
    if (draft) routed.mouse_mode = false;
    if (device != coop.routed_device && (device == p2 || (p2 && coop.routed_device == p2))) coop.routed_wait = true;
    coop.routed_device = device;
    if (coop.routed_wait) {
        const auto *sample = input.controllers.find(device);
        if ((!sample && !p2) || (routed.enabled && sample && sample->armed && !sample->active)) {
            coop.routed_wait = false;
        } else {
            routed.buttons = routed.key_pressed = 0;
            routed.enabled = false;
            routed.x = routed.y = routed.right_y = 0;
        }
    }
    return routed;
}

static bool coop_filter_menu_pointer(const game_menu_view &view)
{
    auto &queue = startup.input;
    auto &coop = startup.coop;
    const bool p2_pause = queue.coop.secondary && coop.pause_widget &&
        coop.pause_owner == queue.coop.secondary && view.modal && !coop_chooser_screen(view);
    const bool p2_modal = queue.coop.secondary && coop.modal_seen && view.modal &&
        coop.modal_owner == queue.coop.secondary;
    const bool reconnect_pause = coop_pause_screen(view) && game_coop_missing(queue.coop);
    if (!reconnect_pause && !p2_pause && !p2_modal && !(queue.coop.secondary && coop_chooser_screen(view)))
        return false;
    bool dropout = false;
    for (unsigned i = 0; i < queue.count; ++i) {
        const auto &event = queue.events[i];
        if ((!p2_pause && !reconnect_pause) || queue.coop.primary_missing ||
            event.type != GAME_INPUT_TOUCH || event.touch_id >= 2) continue;
        const bool over = view.coop_dropout.enabled && game_menu_hit(view.coop_dropout.hit_bounds, event.x, event.y);
        if (event.action == GAME_TOUCH_DOWN) coop.dropout_down = over;
        if (event.action == GAME_TOUCH_UP || event.action == GAME_TOUCH_CANCEL) {
            dropout |= event.action == GAME_TOUCH_UP && coop.dropout_down && over;
            coop.dropout_down = false;
        }
    }
    queue.count = (unsigned)(std::remove_if(queue.events, queue.events + queue.count, [](const game_input_event &event) {
        return event.type == GAME_INPUT_TOUCH ? event.touch_id < 2 && event.action != GAME_TOUCH_CANCEL :
                                               event.type != GAME_INPUT_TEXT;
    }) - queue.events);
    queue.pointer_busy = false;
    return dropout;
}

struct coop_seed_focus_draw {
    struct entry {
        uint64_t packet;
        uint32_t flags, draw;
    } saved[GAME_PLAY_SEEDS + 2];
    unsigned count = 0;

    void hide(void *cpu, uint64_t packet)
    {
        if (!packet || count == sizeof saved / sizeof *saved || !menu_has_type(cpu, packet, PLAY_PACKET_SEED) ||
            !gameplay_packet_has_focus(cpu, packet)) return;
        auto *flags = static_cast<uint32_t *>(startup_host_ptr(cpu, packet + PLAY_PACKET_FLAGS));
        auto *draw = static_cast<uint32_t *>(startup_host_ptr(cpu, packet + PLAY_PACKET_DRAW_STATE));
        saved[count++] = {packet, *flags, *draw};
        *flags &= ~PLAY_PACKET_FOCUSED;
        if (*draw == PLAY_PACKET_NATIVE_FOCUS) *draw = 0;
    }

    void hide(void *cpu, const game_menu_view &view)
    {
        if (!startup.input.coop.secondary) return;
        if (view.gameplay.coop)
            for (unsigned i = 0; i < view.gameplay.seed_count; ++i) hide(cpu, view.gameplay.seed_ids[i]);
        if (view.selection_group == GAME_MENU_LIST_CHOOSER) {
            if (view.row_count) hide(cpu, menu_reflected_object(cpu, view.rows[0].widget + CHOOSER_CARD_PACKET));
            if (view.chooser_bank_slot)
                hide(cpu, menu_reflected_object(cpu, view.chooser_bank_slot + CHOOSER_CARD_PACKET));
        }
    }

    void restore(void *cpu) const
    {
        for (unsigned i = 0; i < count; ++i) {
            const auto &item = saved[i];
            if (!menu_has_type(cpu, item.packet, PLAY_PACKET_SEED)) continue;
            auto *flags = static_cast<uint32_t *>(startup_host_ptr(cpu, item.packet + PLAY_PACKET_FLAGS));
            auto *draw = static_cast<uint32_t *>(startup_host_ptr(cpu, item.packet + PLAY_PACKET_DRAW_STATE));
            *flags |= item.flags & PLAY_PACKET_FOCUSED;
            if (!*draw && item.draw == PLAY_PACKET_NATIVE_FOCUS) *draw = item.draw;
        }
    }
};

#endif
