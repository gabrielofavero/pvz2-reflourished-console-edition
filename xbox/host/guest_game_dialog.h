/* Controller actions for the pinned guest's gameplay dialogs. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_GAME_DIALOG_H
#define PVZ2_GUEST_GAME_DIALOG_H

#include <string_view>

enum {
    DIALOG_NPC_TYPE = 0x24a7810,
    DIALOG_NPC_ACTORS = 0xb8,
    DIALOG_APP_NPC = 0xaf0, DIALOG_NPC_COMPLETION = 0x148, DIALOG_NPC_COMPLETION_OWNER = 0x158,
    DIALOG_NOTE_REWARD_COMPLETE = 0xdea9fc, DIALOG_AWARD_NOTE_COMPLETE = 0x13ec420,
    DIALOG_NPC_BLACKOUT = 0x1d7, DIALOG_NPC_STATE = 0x1e0,
    DIALOG_NPC_IDLE = 7, DIALOG_NPC_CLICK = 0x11f9230, DIALOG_NPC_CAN_ADVANCE = 0x11f9800,
    DIALOG_ACTOR_TEXT = 0x10, DIALOG_ACTOR_DATA_HANDLE = 0x38, DIALOG_ACTOR_STATE = 0x78,
    DIALOG_ACTOR_STYLE = 0x58, DIALOG_ACTOR_RIGHT_SIDE = 0x98,
    DIALOG_BUBBLE = 0, DIALOG_BOTTOM_BANNER = 1, DIALOG_TOP_BANNER = 2,
    DIALOG_BUBBLE_IMAGE_HANDLE = 0x258b630, DIALOG_IMAGE_WIDTH = 0x48, DIALOG_IMAGE_HEIGHT = 0x4c,
    DIALOG_APP_WIDTH = 0xf4, DIALOG_APP_HEIGHT = 0xf8,
    DIALOG_NARRATION_INSTRUCTION_RETURN = 0x1115260, DIALOG_NARRATION_FONT_DRAW = 0x16b3a3c,
    // libRFLib calls the font renderer indirectly for [CLICK_TO_CONTINUE].
#if defined(PVZ2_AUDIT_RFLIB_R02) || defined(PVZ2_AUDIT_RFLIB_BASE)
    DIALOG_RFL_NARRATION_INSTRUCTION_RETURN = 0x472fb0,
    DIALOG_RFL_NARRATION_BODY_RETURN = 0x472ec8,
#else
    DIALOG_RFL_NARRATION_INSTRUCTION_RETURN = 0x474354,
    DIALOG_RFL_NARRATION_BODY_RETURN = 0x47426c,
#endif
    DIALOG_NARRATION_BODY_DRAW = 0x16b41f4,
    DIALOG_TRANSLATE = 0x14a2f54, DIALOG_DELETE_STRING_DATA = 0x531570,
    DIALOG_HOT_CONFIRM_TYPE = 0x237a280, DIALOG_HOT_TUTORIAL_TYPE = 0x2428280,
    DIALOG_FEATURE_UNLOCK_TYPE = 0x248be40, DIALOG_FEATURE_UNLOCK_INSTANCE = 0xe8,
    DIALOG_AWARD_TYPE = 0x24d0c90, DIALOG_DEFEAT_TYPE = 0x248d010,
    DIALOG_AWARD_PANEL = 0xd0, DIALOG_AWARD_CONTINUE_ID = 1000, DIALOG_AWARD_QUEST_LOG_ID = 1004,
    DIALOG_AWARD_EXIT_TO_MAP_ID = 1002, DIALOG_AWARD_ZEN_GARDEN_ID = 1003,
    DIALOG_AWARD_ALTERNATE_CONTINUE_ID = 1005,
    DIALOG_PAUSE_TYPE = 0x24bcf00, DIALOG_PAUSE_SLIDER_TYPE = 0x24e0020,
    DIALOG_PAUSE_SAVE_EXIT_ID = 0, DIALOG_PAUSE_EXIT_MENU_ID = 1,
    DIALOG_PAUSE_RESTART_ID = 2, DIALOG_PAUSE_DANGER_ROOM_EXIT_ID = 5,
    DIALOG_PAUSE_BUTTONS_ID = 1000, DIALOG_PAUSE_RESUME_ID = 1001,
    DIALOG_PAUSE_MUSIC_SLIDER = 0x1c0, DIALOG_PAUSE_SOUND_SLIDER = 0x1c8,
    DIALOG_PAUSE_MUSIC_LABEL = 0x1d0, DIALOG_PAUSE_SOUND_LABEL = 0x1d8,
    DIALOG_EXIT_CANCEL = 0x12dc8fc, DIALOG_EXIT_CONFIRM = 0x12dc90c,
    DIALOG_LEAVE_CANCEL = 0x12dc954, DIALOG_LEAVE_CONFIRM = 0x12dc964,
    DIALOG_RESTART_CANCEL = 0x12dc9ac, DIALOG_RESTART_CONFIRM = 0x12dc9bc,
    DIALOG_DANGER_ROOM_CANCEL = 0x12dccbc, DIALOG_DANGER_ROOM_RETIRE = 0x12dcccc,
    DIALOG_JOUST_CANCEL = 0x12dcd04, DIALOG_JOUST_FORFEIT = 0x12dcd14,
    DIALOG_RIFT_CANCEL = 0x12dcd58, DIALOG_RIFT_FORFEIT = 0x12dcd68,
    DIALOG_RIFT_PERK_REPICK = 0x988d84, DIALOG_RIFT_PERK_CONTINUE = 0x988d88,
    DIALOG_PERK_REPICK = 0x1290514, DIALOG_PERK_CONTINUE = 0x12904e8,
    DIALOG_STREAK_CANCEL = 0x14362d0, DIALOG_STREAK_RESTART = 0x143632c,
    DIALOG_TUTORIAL_SKIP = 0x79414c, DIALOG_TUTORIAL_PLAY = 0x794808,
    DIALOG_TURBO_CONTINUE = 0x9e77bc,
    DIALOG_PLANT_PURCHASE_RECEIPT_CALLBACK = 0x24cfc68,
    DIALOG_LAYOUT_DIRTY = 0xe4, DIALOG_BUTTON_LIST = 0xe8, DIALOG_PRIMARY_BUTTON = 0xf0,
};

static std::u32string_view menu_narration_guest_text(void *cpu, uint64_t text)
{
    if (!text) return {};
    const auto tag = *(const uint8_t *)startup_host_ptr(cpu, text);
    const bool heap = (tag & 1) != 0;
    const uint64_t length = heap ? menu_read_pointer(cpu, text + 8) : tag >> 1;
    const uint64_t data = heap ? menu_read_pointer(cpu, text + 16) : text + 4;
    if (!length || length > 4096 || !data || (!heap && length > 4)) return {};
    return {static_cast<const char32_t *>(startup_host_ptr(cpu, data)), static_cast<size_t>(length)};
}

static game_menu_rect menu_narration_bounds(void *cpu, uint64_t app, uint64_t npc,
                                           uint64_t &instruction_actor, bool &awaits_gameplay)
{
    const uint64_t base = kGuestModules[2].base;
    uint64_t actors;
    const unsigned count = map_vector_size(cpu, npc + DIALOG_NPC_ACTORS, 8, 32, &actors);
    const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MENU_UI_SCALE_SLOT));
    if (!count || !scale_source) return {};
    const float width = (float)menu_read_int(cpu, app + DIALOG_APP_WIDTH);
    const float height = (float)menu_read_int(cpu, app + DIALOG_APP_HEIGHT);
    const float image_scale = menu_read_float(cpu, scale_source + 0x980);
    const float banner_scale = menu_read_float(cpu, scale_source + MENU_UI_PIXEL_SCALE);
    if (!(image_scale > 0 && image_scale <= 16 && banner_scale > 0 && banner_scale <= 16)) return {};

    // The narration manager draws its actors in order. Use the frontmost one with live text.
    for (unsigned i = count; i > 0; --i) {
        const uint64_t actor = menu_read_pointer(cpu, actors + (i - 1) * 8);
        if (!actor) continue;
        const int state = menu_read_int(cpu, actor + DIALOG_ACTOR_STATE);
        if (state < 1 || state > 10) continue;
        const auto text = menu_narration_guest_text(cpu, actor + DIALOG_ACTOR_TEXT);
        if (text.empty()) continue;
        const uint64_t data = menu_reflected_object(cpu, actor + DIALOG_ACTOR_DATA_HANDLE);
        if (!data) continue;
        const int style = menu_read_int(cpu, data + DIALOG_ACTOR_STYLE);
        if (style != DIALOG_BUBBLE && style != DIALOG_BOTTOM_BANNER && style != DIALOG_TOP_BANNER) continue;
        awaits_gameplay = text.find(U"{NO_CLICK}") != std::u32string_view::npos;
        // Match the native draws, including the guest's integer rounding and mirrored speaker art.
        if (style == DIALOG_BUBBLE) {
            const uint64_t image = menu_reflected_object(cpu, base + DIALOG_BUBBLE_IMAGE_HANDLE);
            if (!image) continue;
            const float w = (float)menu_read_int(cpu, image + DIALOG_IMAGE_WIDTH);
            const float h = (float)menu_read_int(cpu, image + DIALOG_IMAGE_HEIGHT);
            const float inset = (float)(int)(185 * image_scale);
            const float x = menu_flag(cpu, data, DIALOG_ACTOR_RIGHT_SIDE) ? width - w - inset : inset;
            instruction_actor = actor;
            return {x, height + (int)(-460 * image_scale), w, h};
        }
        if (style == DIALOG_BOTTOM_BANNER)
            return {0, height - (int)(150 * banner_scale), width, (float)(int)(110 * banner_scale)};
        if (style == DIALOG_TOP_BANNER)
            return {0, (float)(int)(220 * banner_scale), width, (float)(int)(110 * banner_scale)};
    }
    return {};
}

static bool menu_inline_matches(void *cpu, unsigned kind, uint64_t widget);
static void startup_capture_narration_inline_text(void *cpu, uint64_t actor);
static bool menu_inline_font_line(void *cpu, uint64_t font, uint64_t graphics, uint64_t color,
                                  uint64_t style, game_menu_rect line, float baseline, const char32_t *text);

static const char32_t *menu_narration_template(void *cpu, uint64_t native_text, char32_t (&localized)[128])
{
    // Read the controller-specific key from the same catalog as CLICK_TO_CONTINUE.
    // An unmodified catalog has just the touch instruction. Match its localized
    // value before choosing the corresponding controller wording.
    static constexpr char32_t key[] = U"[PRESS_BUTTON_TO_CONTINUE]";
    static constexpr std::u32string_view placeholder = U"{button}";
    const uint64_t translate = map_call_entry(DIALOG_TRANSLATE);
    const uint64_t release = map_call_entry(DIALOG_DELETE_STRING_DATA);
    if (translate && release) {
        uint64_t result[3] = {};
        const unsigned long long args[] = {startup_guest_ptr(cpu, key)};
        const uint64_t address = startup_guest_ptr(cpu, result);
        const int fault = startup_guest_callback_args(cpu, translate, args, 1, nullptr, address, nullptr);
        if (!fault) {
            const auto candidate = menu_narration_guest_text(cpu, address);
            const auto token = candidate.find(placeholder);
            if (candidate.size() < _countof(localized) && token != std::u32string_view::npos &&
                candidate.find(placeholder, token + placeholder.size()) == std::u32string_view::npos) {
                memcpy(localized, candidate.data(), candidate.size() * sizeof(char32_t));
                localized[candidate.size()] = U'\0';
            }
            if ((result[0] & 1) && result[2]) {
                const unsigned long long free_args[] = {result[2]};
                startup_guest_callback(cpu, release, free_args, 1);
            }
            if (localized[0]) return localized;
        }
    }

    static constexpr struct { std::u32string_view touch; const char32_t *controller; } templates[] = {
        {U"TAP TO CONTINUE", U"PRESS {button} TO CONTINUE"},
        {U"PRESS A TO CONTINUE", U"PRESS {button} TO CONTINUE"},
        {U"Zum Fortfahren antippen", U"ZUM FORTFAHREN {button} DR\u00dcCKEN"},
        {U"Tocar para continuar", U"PULSA {button} PARA CONTINUAR"},
        {U"Touchez pour continuer.", U"APPUYEZ SUR {button} POUR CONTINUER"},
        {U"Tocca per continuare", U"PREMI {button} PER CONTINUARE"},
        {U"Toque para continuar", U"PRESSIONE {button} PARA CONTINUAR"},
    };
    const auto touch = menu_narration_guest_text(cpu, native_text);
    for (const auto &translation : templates)
        if (translation.touch == touch) return translation.controller;
    return nullptr;
}

static bool menu_draw_narration_inline(void *cpu, uint64_t return_pc)
{
    const auto *x = cpu_x(cpu);
    if (x[30] != return_pc) return false;
    // Advancing can replace the actor inside Native_drawFrame, after the frame's
    // menu snapshot. Bind the replacement to the actor actually drawing now.
    startup_capture_narration_inline_text(cpu, x[20]);
    if (!menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, x[20])) return false;

    // The native draw supplies the currently positioned centered line and font.
    // Graphics already carries the bubble's translation and clip.
    float left, baseline, width;
    const auto *vectors = static_cast<const char *>(cpu) + SNX_CPU_V;
    memcpy(&left, vectors, sizeof left);
    memcpy(&baseline, vectors + 16, sizeof baseline);
    memcpy(&width, vectors + 32, sizeof width);
    if (!isfinite(left) || !isfinite(baseline) || !isfinite(width) || width <= 0) return false;
    char32_t localized[128] = {};
    const auto *instruction = menu_narration_template(cpu, x[2], localized);
    const game_menu_rect line = {left, baseline - width, width, width};
    return instruction && menu_inline_font_line(cpu, x[0], x[1], x[4], x[5], line, baseline, instruction);
}

static void menu_draw_narration_font(void *cpu, unsigned long long pc)
{
    // Reflourished replaces the stock actor renderer and calls the same font routine indirectly.
    const uint64_t continuation = kGuestModules[3].base + DIALOG_RFL_NARRATION_INSTRUCTION_RETURN;
    if (menu_draw_narration_inline(cpu, continuation)) {
        cpu_u64(cpu, SNX_CPU_PC, continuation);
        return;
    }
    ((void (*)(void *, unsigned long long))startup.menu_native_narration_font)(cpu, pc);
}

static void menu_draw_narration_body(void *cpu, unsigned long long pc);

static void startup_set_narration_inline_drawing(bool install)
{
    if (!startup.menu_layout_supported) return;
    menu_set_guest_hook(kGuestModules[2].base + DIALOG_NARRATION_BODY_DRAW, (void *)menu_draw_narration_body,
                        &startup.menu_native_narration_body, install);
    menu_set_guest_hook(kGuestModules[2].base + DIALOG_NARRATION_FONT_DRAW, (void *)menu_draw_narration_font,
                        &startup.menu_native_narration_font, install);
}

static bool menu_is_dialog_button(void *cpu, uint64_t widget)
{
    return menu_has_type(cpu, widget, MENU_BUTTON_TYPE) || menu_has_type(cpu, widget, MENU_HOT_BUTTON_TYPE);
}

static void menu_count_dialog_buttons(void *cpu, uint64_t widget, uint64_t manager, unsigned depth,
                                      unsigned *count, uint64_t *button)
{
    if (!widget || depth == 0 || *count > 1 ||
        menu_read_pointer(cpu, widget + MENU_WIDGET_MANAGER) != manager ||
        !menu_flag(cpu, widget, MENU_WIDGET_VISIBLE)) return;
    if (menu_is_dialog_button(cpu, widget)) {
        ++*count;
        *button = widget;
        return;
    }
    const uint64_t end = widget + 8;
    uint64_t node = menu_read_pointer(cpu, widget + 0x10);
    for (unsigned i = 0; i < 64 && node && node != end && *count < 2; ++i) {
        const uint64_t child = menu_read_pointer(cpu, node + 16);
        if (child && menu_read_pointer(cpu, child + MENU_WIDGET_PARENT) == widget)
            menu_count_dialog_buttons(cpu, child, manager, depth - 1, count, button);
        node = menu_read_pointer(cpu, node + 8);
    }
}

static void menu_fit_dialog_button(void *cpu, uint64_t button, float available_width);

static bool menu_capture_feature_unlock(void *cpu, game_menu_view *view, uint64_t modal,
                                        const int32_t *source, const int32_t *dest)
{
    const bool adaptor_is_modal = menu_has_type(cpu, modal, DIALOG_FEATURE_UNLOCK_TYPE);
    const uint64_t adaptor = adaptor_is_modal ? modal :
        menu_find_child(cpu, view->manager, DIALOG_FEATURE_UNLOCK_TYPE, -1);
    if (!adaptor) return false;
    const uint64_t instance = menu_read_pointer(cpu, adaptor + DIALOG_FEATURE_UNLOCK_INSTANCE);
    const uint64_t root = menu_hot_root_widget(cpu, instance);
    game_menu_rect bounds;
    // The HotUI root can own the native modal while the adaptor owns Continue.
    if (!adaptor_is_modal && ((modal && modal != root) ||
                             !menu_widget_rect(cpu, root, view->manager, &bounds))) return false;

    view->screen = "feature-unlock";
    view->owner = view->input_owner = adaptor;
    view->modal = 1;
    const uint64_t button = menu_hot_widget(cpu, instance, "ContinueButton");
    if (!menu_has_type(cpu, button, MENU_HOT_BUTTON_TYPE)) return true;
    if (!menu_widget_rect(cpu, button, view->manager, &bounds, 1)) return true;
    menu_fit_dialog_button(cpu, button, (float)source[2]);
    auto action = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
    action.inline_glyph = GAME_MENU_INLINE_BUTTON;
    action.hide_prompt = 1;
    menu_register_control(view, action, view->surface);
    return true;
}

static game_menu_target menu_game_dialog_button(void *cpu, const game_menu_view *view, uint64_t modal,
                                                const int32_t *source, const int32_t *dest)
{
    if (menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) && menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY)) return {};
    unsigned count = 0;
    uint64_t button = 0;
    // Only infer A from a single visible action. A choice may have disabled options as well.
    menu_count_dialog_buttons(cpu, modal, view->manager, 12, &count, &button);
    if (count != 1) return {};
    game_menu_rect dialog;
    if (menu_widget_rect(cpu, modal, view->manager, &dialog))
        menu_fit_dialog_button(cpu, button, fminf(dialog.w, (float)source[2]));
    auto target = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
    target.inline_glyph = GAME_MENU_INLINE_BUTTON;
    // The label draw owns this prompt, including while the button animates in.
    target.hide_prompt = 1;
    return target;
}

static uint64_t menu_game_dialog_primary_list(void *cpu, uint64_t modal, const game_menu_target &button)
{
    if (!button.enabled || !menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) ||
        menu_read_pointer(cpu, modal + DIALOG_PRIMARY_BUTTON) != button.widget) return 0;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    return menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) &&
           menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) == modal &&
           menu_read_pointer(cpu, button.widget + MENU_WIDGET_PARENT) == buttons ? buttons : 0;
}

static void menu_capture_pause(void *cpu, game_menu_view *view, uint64_t modal,
                               const int32_t *source, const int32_t *dest)
{
    view->screen = "pause";
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    enum { RESUME = 1, RESTART, EXIT, MUSIC, SOUND_FX };
    auto &focus = view->focus;
    focus.group = GAME_MENU_FOCUS_PAUSE;
    focus.default_slot = RESUME;
    const uint64_t buttons = menu_find_child(cpu, modal, MENU_BUTTON_LIST_TYPE, DIALOG_PAUSE_BUTTONS_ID);
    static constexpr struct { int id; unsigned slot, left, right; const char *name; } actions[] = {
        {DIALOG_PAUSE_RESUME_ID, RESUME, RESTART, 0, "resume"},
        {DIALOG_PAUSE_RESTART_ID, RESTART, EXIT, RESUME, "restart"},
        {DIALOG_PAUSE_SAVE_EXIT_ID, EXIT, 0, RESTART, "save-exit"},
    };
    const auto find_button = [&](int id) {
        const auto button = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, id);
        return button ? button : menu_find_child(cpu, buttons, MENU_HOT_BUTTON_TYPE, id);
    };
    const bool reconnecting = game_coop_missing(startup.input.coop) != 0;
    if (reconnecting && !startup.input.coop.primary_missing) focus.default_slot = EXIT;
    for (const auto &action : actions) {
        uint64_t button = find_button(action.id);
        // Endless Zones use this action for both Save and Exit and Retire.
        if (!button && action.slot == EXIT) button = find_button(DIALOG_PAUSE_DANGER_ROOM_EXIT_ID);
        const bool exit_to_menu = !button && action.slot == EXIT;
        if (exit_to_menu) button = find_button(DIALOG_PAUSE_EXIT_MENU_ID);
        auto target = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
        const bool dropout = action.slot == EXIT && startup.input.coop.secondary &&
            (startup.input.coop.secondary_missing || startup.coop.pause_owner == startup.input.coop.secondary);
        if (reconnecting && (!dropout || startup.input.coop.primary_missing)) target.enabled = false;
        if (dropout) view->coop_dropout = target;
        const char *name = dropout ? "drop-out" : exit_to_menu ? "exit-menu" : action.name;
        menu_focus_node(view, action.slot, target, MUSIC, 0, action.left, action.right, false, 0, name);
        if (action.slot == RESUME && !reconnecting) {
            target.hide_prompt = 1;
            target.button = GAME_MENU_MENU;
            menu_register_control(view, target, view->surface);
            target.button = GAME_MENU_B;
            menu_register_control(view, target, view->surface);
        }
    }

    const auto slider_target = [&](unsigned offset) -> game_menu_target {
        if (reconnecting) return {};
        const auto slider = menu_read_pointer(cpu, modal + offset);
        if (!menu_has_type(cpu, slider, DIALOG_PAUSE_SLIDER_TYPE) ||
            menu_read_pointer(cpu, slider + MENU_WIDGET_PARENT) != modal || !menu_slider_setter(cpu, slider)) return {};
        return menu_control(cpu, view, slider, GAME_MENU_A, source, dest);
    };
    const auto music = slider_target(DIALOG_PAUSE_MUSIC_SLIDER);
    const auto sound = slider_target(DIALOG_PAUSE_SOUND_SLIDER);
    menu_focus_node(view, MUSIC, music, 0, sound.enabled ? SOUND_FX : RESUME, 0, 0, false, music.widget, "music");
    menu_focus_node(view, SOUND_FX, sound, MUSIC, RESUME, 0, 0, false, sound.widget, "sound");
    menu_capture_focus(view, view->surface);
    if (!focus.nodes[MUSIC].target.enabled) {
        for (const auto &action : actions) focus.nodes[action.slot].up = SOUND_FX;
    }
    if (!focus.nodes[RESTART].target.enabled) {
        focus.nodes[EXIT].right = RESUME;
        focus.nodes[RESUME].left = EXIT;
    }
}

static void menu_capture_defeat(void *cpu, game_menu_view *view, uint64_t modal,
                                const int32_t *source, const int32_t *dest)
{
    view->screen = "level-defeat";
    if (menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY)) return;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != modal) return;

    uint64_t records;
    const unsigned count = map_vector_size(cpu, buttons + 0xc0, 0x40, 3, &records);
    if (!count) return;
    const auto sole_action = menu_game_dialog_button(cpu, view, modal, source, dest);
    auto &focus = view->focus;
    focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
    focus.default_slot = count;
    // Retry follows Exit and the optional Zen Garden button in the native list.
    for (unsigned i = 0; i < count; ++i) {
        const uint64_t widget = menu_read_pointer(cpu, records + 0x40 * i);
        if (!menu_is_dialog_button(cpu, widget) || menu_read_pointer(cpu, widget + MENU_WIDGET_PARENT) != buttons)
            continue;
        const char *name = count == 1 ? "continue" : i == 0 ? "exit" : i == count - 1 ? "retry" : "garden";
        const auto target = sole_action.widget == widget ? sole_action :
            menu_control(cpu, view, widget, GAME_MENU_A, source, dest);
        menu_focus_node(view, i + 1, target, 0, 0, 0, 0, false, 0, name);
    }
    menu_capture_focus(view, view->surface);
    unsigned previous = 0;
    for (unsigned slot = 1; slot <= count; ++slot) {
        auto &node = focus.nodes[slot];
        if (!node.target.enabled) continue;
        node.left = previous;
        if (previous) focus.nodes[previous].right = slot;
        previous = slot;
    }
}

static void menu_capture_dialog_choice(game_menu_view *view, game_menu_target cancel, game_menu_target confirm,
                                       const char *confirm_name, bool prefer_confirm = false,
                                       const char *cancel_name = "cancel")
{
    view->focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
    view->focus.default_slot = prefer_confirm ? 2 : 1;
    const bool cancel_on_left = cancel.bounds.x <= confirm.bounds.x;
    menu_focus_node(view, 1, cancel, 0, 0, cancel_on_left ? 0 : 2, cancel_on_left ? 2 : 0, false, 0, cancel_name);
    menu_focus_node(view, 2, confirm, 0, 0, cancel_on_left ? 1 : 0, cancel_on_left ? 0 : 1, false, 0, confirm_name);
    menu_capture_focus(view, view->surface);
}

static bool menu_capture_award_choice(void *cpu, game_menu_view *view, uint64_t award,
                                      const int32_t *source, const int32_t *dest)
{
    const auto panel = menu_read_pointer(cpu, award + DIALOG_AWARD_PANEL);
    if (!menu_has_type(cpu, panel, MENU_CONFIRM_TYPE) || menu_flag(cpu, panel, DIALOG_LAYOUT_DIRTY)) return false;
    const auto buttons = menu_read_pointer(cpu, panel + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != panel) return false;

    const auto capture = [&](int id) {
        auto widget = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, id);
        if (!widget) widget = menu_find_child(cpu, buttons, MENU_HOT_BUTTON_TYPE, id);
        auto target = menu_control(cpu, view, widget, GAME_MENU_A, source, dest);
        const auto hit = game_menu_clip(target.bounds, view->surface);
        target.enabled = target.enabled && hit.w >= target.bounds.w * 0.5f && hit.h >= target.bounds.h * 0.5f;
        return target;
    };
    enum { QUEST_LOG = 1, CONTINUE, EXIT_TO_MAP, ZEN_GARDEN };
    auto next = capture(DIALOG_AWARD_CONTINUE_ID);
    if (!next.enabled) next = capture(DIALOG_AWARD_ALTERNATE_CONTINUE_ID);
    if (!next.enabled) return false;

    const struct {
        unsigned slot;
        game_menu_target target;
        const char *name;
    } choices[] = {
        {EXIT_TO_MAP, capture(DIALOG_AWARD_EXIT_TO_MAP_ID), "exit-to-map"},
        {ZEN_GARDEN, capture(DIALOG_AWARD_ZEN_GARDEN_ID), "zen-garden"},
        {QUEST_LOG, capture(DIALOG_AWARD_QUEST_LOG_ID), "quest-log"},
        {CONTINUE, next, "continue"},
    };
    unsigned previous = 0;
    for (const auto &choice : choices) {
        if (!choice.target.enabled) continue;
        if (!previous && choice.slot == CONTINUE) return false;
        if (previous) view->focus.nodes[previous].right = choice.slot;
        menu_focus_node(view, choice.slot, choice.target, 0, 0, previous, 0, false, 0, choice.name);
        previous = choice.slot;
    }
    view->focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
    view->focus.default_slot = CONTINUE;
    menu_capture_focus(view, view->surface);
    return true;
}

static bool menu_capture_game_confirmation(void *cpu, game_menu_view *view, uint64_t modal,
                                           const int32_t *source, const int32_t *dest)
{
    if (!menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) || menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY)) return false;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != modal) return false;

    const uint64_t first = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1000);
    const uint64_t second = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, 1001);
    if (!first || !second) return false;
    const uint64_t first_handler = menu_confirm_handler(cpu, buttons, first);
    const uint64_t second_handler = menu_confirm_handler(cpu, buttons, second);
    const uint64_t base = kGuestModules[2].base;
    constexpr struct {
        uint64_t negative, positive;
        const char *action;
        const char *screen = "pause-confirmation";
        const char *cancel = "cancel";
        bool prefer_confirm = false;
    } choices[] = {
        {DIALOG_EXIT_CANCEL, DIALOG_EXIT_CONFIRM, "exit"},
        {DIALOG_LEAVE_CANCEL, DIALOG_LEAVE_CONFIRM, "exit"},
        {DIALOG_RESTART_CANCEL, DIALOG_RESTART_CONFIRM, "restart"},
        {DIALOG_DANGER_ROOM_CANCEL, DIALOG_DANGER_ROOM_RETIRE, "retire"},
        {DIALOG_JOUST_CANCEL, DIALOG_JOUST_FORFEIT, "forfeit"},
        {DIALOG_RIFT_CANCEL, DIALOG_RIFT_FORFEIT, "forfeit"},
        {DIALOG_RIFT_PERK_REPICK, DIALOG_RIFT_PERK_CONTINUE, "continue", "perk-confirmation", "repick"},
        {DIALOG_PERK_REPICK, DIALOG_PERK_CONTINUE, "continue", "perk-confirmation", "repick"},
        {DIALOG_STREAK_CANCEL, DIALOG_STREAK_RESTART, "restart", "streak-confirmation"},
        {DIALOG_TUTORIAL_SKIP, DIALOG_TUTORIAL_PLAY, "play-through", "tutorial-choice", "skip-over", true},
    };
    for (const auto &choice : choices) {
        const auto cancel_pc = base + choice.negative, confirm_pc = base + choice.positive;
        const bool reversed = first_handler == confirm_pc && second_handler == cancel_pc;
        if (!reversed && (first_handler != cancel_pc || second_handler != confirm_pc)) continue;
        const auto cancel = menu_control(cpu, view, reversed ? second : first, GAME_MENU_A, source, dest);
        const auto confirm = menu_control(cpu, view, reversed ? first : second, GAME_MENU_A, source, dest);
        if (!cancel.enabled || !confirm.enabled) return false;
        view->screen = choice.screen;
        menu_capture_dialog_choice(view, cancel, confirm, choice.action, choice.prefer_confirm, choice.cancel);
        return true;
    }
    return false;
}

static bool menu_capture_price_confirmation(void *cpu, game_menu_view *view, uint64_t modal,
                                            const int32_t *source, const int32_t *dest)
{
    if (!menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) || menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY))
        return false;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != modal) return false;

    // A price confirmation has one button in its list and a separate X above the panel.
    const uint64_t close = menu_find_child(cpu, modal, MENU_BUTTON_TYPE, -1);
    if (!close || menu_read_int(cpu, close + MENU_BUTTON_ID) != -1) return false;
    unsigned count = 0;
    uint64_t price = 0;
    menu_count_dialog_buttons(cpu, buttons, view->manager, 12, &count, &price);
    if (count != 1) return false;

    auto accept = menu_control(cpu, view, price, GAME_MENU_A, source, dest);
    const auto cancel = menu_dialog_close(cpu, view, close, source, dest);
    accept.selected_face = accept.hide_prompt = accept.enabled;
    menu_register_control(view, accept, view->surface);
    menu_register_control(view, cancel, view->surface);
    return true;
}

static bool menu_is_note_narration(void *cpu, uint64_t npc)
{
    if (!menu_has_type(cpu, npc, DIALOG_NPC_TYPE)) return false;
    // Both fancy pickups and the native award screen can present a collectible note.
    const auto completion = menu_read_pointer(cpu, npc + DIALOG_NPC_COMPLETION) - kGuestModules[2].base;
    return completion == DIALOG_NOTE_REWARD_COMPLETE || completion == DIALOG_AWARD_NOTE_COMPLETE;
}

static bool menu_capture_narration(void *cpu, game_menu_view *view, uint64_t app,
                                   const int32_t *source, const int32_t *dest, uint64_t npc = 0)
{
    if (!npc) npc = menu_find_child(cpu, view->manager, DIALOG_NPC_TYPE, -1);
    if (!npc || menu_read_int(cpu, npc + DIALOG_NPC_STATE) == DIALOG_NPC_IDLE) return false;
    const bool note = menu_is_note_narration(cpu, npc);
    game_menu_rect bounds;
    if (!note && !menu_widget_rect(cpu, npc, view->manager, &bounds, 1)) return false;
    if (note && (!menu_flag(cpu, npc, MENU_WIDGET_VISIBLE) ||
                 menu_read_pointer(cpu, npc + MENU_WIDGET_MANAGER) != view->manager)) return false;

    uint64_t instruction_actor = 0;
    bool awaits_gameplay = false;
    const bool blackout = menu_flag(cpu, npc, DIALOG_NPC_BLACKOUT);
    const game_menu_rect bubble = menu_narration_bounds(cpu, app, npc, instruction_actor, awaits_gameplay);
    // These lines stay up until the player performs a lawn action.
    if (awaits_gameplay) return false;

    view->screen = "narration";
    view->owner = view->input_owner = npc;
    view->modal = 1;
    game_menu_target advance = {};
    advance.widget = advance.listener = npc;
    advance.action_pc = map_call_entry(DIALOG_NPC_CLICK);
    advance.button = GAME_MENU_A;
    advance.enabled = advance.action_pc != 0;
    advance.hide_prompt = blackout || (!note && (bubble.w <= 0 || bubble.h <= 0));
    advance.bounds = note || advance.hide_prompt ? view->surface : menu_surface_bounds(bubble, source, dest);
    if (!note && instruction_actor && !advance.hide_prompt) {
        advance.inline_glyph = GAME_MENU_INLINE_NARRATION;
        advance.inline_widget = instruction_actor;
        // The native instruction can still draw while advancing is disabled.
        // Keep its presentation independent of whether A is actionable.
        view->inline_notice = advance;
    }
    const unsigned long long args[] = {npc};
    if (!(menu_query(cpu, DIALOG_NPC_CAN_ADVANCE, args, 1) & 1)) return true;
    menu_register_control(view, advance, view->surface);
    return true;
}

static bool menu_capture_foreground_narration(void *cpu, game_menu_view *view, uint64_t app, uint64_t modal,
                                              const int32_t *source, const int32_t *dest)
{
    if (menu_has_type(cpu, modal, DIALOG_NPC_TYPE))
        return menu_capture_narration(cpu, view, app, source, dest, modal);
    const uint64_t npc = menu_read_pointer(cpu, app + DIALOG_APP_NPC);
    if (!menu_is_note_narration(cpu, npc)) return false;
    // The award remains the native modal while the note it started covers it.
    if (modal && (!menu_has_type(cpu, modal, DIALOG_AWARD_TYPE) ||
                  menu_read_pointer(cpu, npc + DIALOG_NPC_COMPLETION) !=
                      kGuestModules[2].base + DIALOG_AWARD_NOTE_COMPLETE ||
                  menu_read_pointer(cpu, npc + DIALOG_NPC_COMPLETION_OWNER) != modal)) return false;
    return menu_capture_narration(cpu, view, app, source, dest, npc);
}

static void menu_capture_game_dialog(void *cpu, game_menu_view *view, uint64_t app, uint64_t modal,
                                     const int32_t *source, const int32_t *dest)
{
    view->screen = "board";
    if (!modal) {
        modal = menu_find_child(cpu, view->manager, DIALOG_HOT_TUTORIAL_TYPE, -1);
        if (!modal) modal = menu_find_child(cpu, view->manager, DIALOG_HOT_CONFIRM_TYPE, -1);
        if (!modal) modal = menu_find_child(cpu, view->manager, DIALOG_PAUSE_TYPE, -1);
        if (!modal) modal = menu_find_child(cpu, view->manager, DIALOG_AWARD_TYPE, -1);
    }
    if (modal) {
        view->screen = "game-dialog";
        view->owner = view->input_owner = modal;
        view->modal = 1;
        if (menu_has_type(cpu, modal, DIALOG_PAUSE_TYPE)) {
            menu_capture_pause(cpu, view, modal, source, dest);
            return;
        }
        if (menu_has_type(cpu, modal, DIALOG_DEFEAT_TYPE)) {
            menu_capture_defeat(cpu, view, modal, source, dest);
            return;
        }
        if (menu_has_type(cpu, modal, DIALOG_AWARD_TYPE)) {
            view->screen = "level-award";
            if (menu_capture_award_choice(cpu, view, modal, source, dest)) return;
        }
        if (menu_capture_game_confirmation(cpu, view, modal, source, dest)) return;
        if (menu_capture_price_confirmation(cpu, view, modal, source, dest)) {
            view->screen = "purchase-confirmation";
            return;
        }
        auto button = menu_game_dialog_button(cpu, view, modal, source, dest);
        const uint64_t primary_list = menu_game_dialog_primary_list(cpu, modal, button);
        if (primary_list && menu_confirm_handler(cpu, primary_list, button.widget, 1) ==
            kGuestModules[2].base + DIALOG_TURBO_CONTINUE) {
            view->screen = "turbo-tutorial";
            view->focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
            view->focus.default_slot = 1;
            menu_focus_node(view, 1, button, 0, 0, 0, 0, false, 0, "continue");
            menu_capture_focus(view, view->surface);
            return;
        }
        // The native receipt has a dedicated Continue delegate, independent of its localized label.
        if (primary_list && menu_has_type(cpu, menu_confirm_callback(cpu, primary_list, button.widget, 1),
                                          DIALOG_PLANT_PURCHASE_RECEIPT_CALLBACK)) {
            view->screen = "purchase-receipt";
            button.selected_face = button.enabled;
        }
        menu_register_control(view, button, view->surface);
        return;
    }
    startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {};
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    menu_capture_narration(cpu, view, app, source, dest);
}

#endif
