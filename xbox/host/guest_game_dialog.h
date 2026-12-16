/* Controller actions for the pinned guest's gameplay dialogs. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GUEST_GAME_DIALOG_H
#define PVZ2_GUEST_GAME_DIALOG_H

#include <string_view>

enum {
    DIALOG_NPC_TYPE = 0x24a7810,
    DIALOG_NPC_ACTORS = 0xb8,
    DIALOG_NPC_BLACKOUT = 0x1d7, DIALOG_NPC_STATE = 0x1e0,
    DIALOG_NPC_IDLE = 7, DIALOG_NPC_CLICK = 0x11f9230,
    DIALOG_ACTOR_TEXT = 0x10, DIALOG_ACTOR_DATA_HANDLE = 0x38, DIALOG_ACTOR_STATE = 0x78,
    DIALOG_ACTOR_STYLE = 0x58, DIALOG_ACTOR_RIGHT_SIDE = 0x98,
    DIALOG_BUBBLE = 0, DIALOG_BOTTOM_BANNER = 1, DIALOG_TOP_BANNER = 2,
    DIALOG_BUBBLE_IMAGE_HANDLE = 0x258b630, DIALOG_IMAGE_WIDTH = 0x48, DIALOG_IMAGE_HEIGHT = 0x4c,
    DIALOG_APP_WIDTH = 0xf4, DIALOG_APP_HEIGHT = 0xf8,
    DIALOG_NARRATION_INSTRUCTION_RETURN = 0x1115260,
    DIALOG_TRANSLATE = 0x14a2f54, DIALOG_DELETE_STRING_DATA = 0x531570,
    DIALOG_HOT_CONFIRM_TYPE = 0x237a280, DIALOG_HOT_TUTORIAL_TYPE = 0x2428280,
    DIALOG_AWARD_TYPE = 0x24d0c90, DIALOG_DEFEAT_TYPE = 0x248d010,
    DIALOG_DEFEAT_EXIT_ID = 1000, DIALOG_DEFEAT_RETRY_ID = 1001,
    DIALOG_PAUSE_TYPE = 0x24bcf00, DIALOG_PAUSE_SLIDER_TYPE = 0x24e0020,
    DIALOG_PAUSE_EXIT_ID = 0, DIALOG_PAUSE_RESTART_ID = 2,
    DIALOG_PAUSE_BUTTONS_ID = 1000, DIALOG_PAUSE_RESUME_ID = 1001,
    DIALOG_EXIT_CANCEL = 0x12dc8fc, DIALOG_EXIT_CONFIRM = 0x12dc90c,
    DIALOG_RESTART_CANCEL = 0x12dc9ac, DIALOG_RESTART_CONFIRM = 0x12dc9bc,
    DIALOG_TUTORIAL_SKIP = 0x79414c, DIALOG_TUTORIAL_PLAY = 0x794808,
    DIALOG_TURBO_CONTINUE = 0x9e77bc,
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

static game_menu_rect menu_narration_bounds(void *cpu, uint64_t app, uint64_t npc, uint64_t &instruction_actor)
{
    const uint64_t base = kGuestModules[2].base;
    uint64_t actors;
    const unsigned count = map_vector_size(cpu, npc + DIALOG_NPC_ACTORS, 8, 32, &actors);
    const uint64_t scale_source = menu_read_pointer(cpu, menu_read_pointer(cpu, base + MAP_GAME_SCALE_SLOT));
    if (!count || !scale_source) return {};
    const float width = (float)menu_read_int(cpu, app + DIALOG_APP_WIDTH);
    const float height = (float)menu_read_int(cpu, app + DIALOG_APP_HEIGHT);
    const float image_scale = menu_read_float(cpu, scale_source + 0x980);
    const float banner_scale = menu_read_float(cpu, scale_source + 0x988);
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
        // Match the native draws, including the guest's integer rounding and mirrored speaker art.
        if (style == DIALOG_BUBBLE) {
            const uint64_t image = menu_reflected_object(cpu, base + DIALOG_BUBBLE_IMAGE_HANDLE);
            if (!image) continue;
            const float w = (float)menu_read_int(cpu, image + DIALOG_IMAGE_WIDTH);
            const float h = (float)menu_read_int(cpu, image + DIALOG_IMAGE_HEIGHT);
            const float inset = (float)(int)(185 * image_scale);
            const float x = menu_flag(cpu, data, DIALOG_ACTOR_RIGHT_SIDE) ? width - w - inset : inset;
            if (text.find(U"{NO_CLICK}") == std::u32string_view::npos) instruction_actor = actor;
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

static bool menu_draw_narration_inline(void *cpu)
{
    const auto *x = cpu_x(cpu);
    if (x[30] != kGuestModules[2].base + DIALOG_NARRATION_INSTRUCTION_RETURN ||
        !menu_inline_matches(cpu, GAME_MENU_INLINE_NARRATION, x[20])) return false;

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

static game_menu_target menu_game_dialog_button(void *cpu, const game_menu_view *view, uint64_t modal,
                                                const int32_t *source, const int32_t *dest)
{
    if (menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) && menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY)) return {};
    unsigned count = 0;
    uint64_t button = 0;
    // Only infer A from a single visible action. A choice may have disabled options as well.
    menu_count_dialog_buttons(cpu, modal, view->manager, 12, &count, &button);
    return count == 1 ? menu_control(cpu, view, button, GAME_MENU_A, source, dest) : game_menu_target{};
}

static bool menu_is_turbo_continue(void *cpu, uint64_t modal, const game_menu_target &button)
{
    // StandardLevelIntro uses a shared dialog with a dedicated Continue delegate.
    if (!button.enabled || !menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) ||
        menu_read_pointer(cpu, modal + DIALOG_PRIMARY_BUTTON) != button.widget) return false;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    return menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) &&
           menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) == modal &&
           menu_read_pointer(cpu, button.widget + MENU_WIDGET_PARENT) == buttons &&
           menu_confirm_handler(cpu, buttons, button.widget, 1) == kGuestModules[2].base + DIALOG_TURBO_CONTINUE;
}

static void menu_capture_pause(void *cpu, game_menu_view *view, uint64_t modal,
                               const int32_t *source, const int32_t *dest)
{
    view->screen = "pause";
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    enum { RESUME = 1, RESTART, SAVE_AND_EXIT, MUSIC, SOUND_FX };
    view->focus.group = GAME_MENU_FOCUS_PAUSE;
    view->focus.default_slot = RESUME;
    const uint64_t buttons = menu_find_child(cpu, modal, MENU_BUTTON_LIST_TYPE, DIALOG_PAUSE_BUTTONS_ID);
    static const struct { int id; unsigned slot, up, left, right; const char *name; } actions[] = {
        {DIALOG_PAUSE_RESUME_ID, RESUME, MUSIC, RESTART, 0, "resume"},
        {DIALOG_PAUSE_RESTART_ID, RESTART, 0, SAVE_AND_EXIT, RESUME, "restart"},
        {DIALOG_PAUSE_EXIT_ID, SAVE_AND_EXIT, 0, 0, RESTART, "save-exit"},
    };
    for (const auto &action : actions) {
        uint64_t button = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, action.id);
        if (!button) button = menu_find_child(cpu, buttons, MENU_HOT_BUTTON_TYPE, action.id);
        auto target = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
        menu_focus_node(view, action.slot, target, action.up, 0, action.left, action.right,
                        false, 0, action.name);
        if (action.slot == RESUME) {
            target.button = GAME_MENU_MENU;
            menu_register_control(view, target, view->surface);
            target.button = GAME_MENU_B;
            target.hide_prompt = 1;
            menu_register_control(view, target, view->surface);
        }
    }

    game_menu_target sliders[2] = {};
    unsigned slider_count = 0;
    const uint64_t end = modal + 8;
    uint64_t node = menu_read_pointer(cpu, end + 8);
    for (unsigned i = 0; i < 32 && node && node != end && slider_count < 2; ++i) {
        const uint64_t slider = menu_read_pointer(cpu, node + 16);
        node = menu_read_pointer(cpu, node + 8);
        if (!menu_has_type(cpu, slider, DIALOG_PAUSE_SLIDER_TYPE) ||
            menu_read_pointer(cpu, slider + MENU_WIDGET_PARENT) != modal || !menu_slider_setter(cpu, slider)) continue;
        const auto target = menu_control(cpu, view, slider, GAME_MENU_A, source, dest);
        if (target.enabled) sliders[slider_count++] = target;
    }
    if (slider_count == 2 && sliders[0].bounds.y > sliders[1].bounds.y) {
        const auto music = sliders[1];
        sliders[1] = sliders[0];
        sliders[0] = music;
    }
    menu_focus_node(view, MUSIC, sliders[0], 0, slider_count == 2 ? SOUND_FX : RESUME, 0, 0,
                    true, sliders[0].widget, "music");
    menu_focus_node(view, SOUND_FX, sliders[1], MUSIC, RESUME, 0, 0,
                    true, sliders[1].widget, "sound");
    menu_capture_focus(view, view->surface);
}

static bool menu_capture_game_confirmation(void *cpu, game_menu_view *view, uint64_t modal,
                                           const int32_t *source, const int32_t *dest)
{
    if (!menu_has_type(cpu, modal, MENU_CONFIRM_TYPE) || menu_flag(cpu, modal, DIALOG_LAYOUT_DIRTY)) return false;
    const uint64_t buttons = menu_read_pointer(cpu, modal + DIALOG_BUTTON_LIST);
    if (!menu_has_type(cpu, buttons, MENU_BUTTON_LIST_TYPE) ||
        menu_read_pointer(cpu, buttons + MENU_WIDGET_PARENT) != modal) return false;

    game_menu_target cancel = {}, confirm = {};
    uint64_t cancel_handler = 0, confirm_handler = 0;
    const uint64_t base = kGuestModules[2].base;
    for (int id = 1000; id <= 1001; ++id) {
        const uint64_t button = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, id);
        if (!button) continue;
        const uint64_t handler = menu_confirm_handler(cpu, buttons, button);
        if (handler == base + DIALOG_EXIT_CANCEL || handler == base + DIALOG_RESTART_CANCEL ||
            handler == base + DIALOG_TUTORIAL_SKIP) {
            cancel = menu_control(cpu, view, button, GAME_MENU_B, source, dest);
            cancel_handler = handler;
        }
        if (handler == base + DIALOG_EXIT_CONFIRM || handler == base + DIALOG_RESTART_CONFIRM ||
            handler == base + DIALOG_TUTORIAL_PLAY) {
            confirm = menu_control(cpu, view, button, GAME_MENU_A, source, dest);
            confirm_handler = handler;
        }
    }
    if (!cancel.enabled || !confirm.enabled) return false;
    const bool tutorial_choice = cancel_handler == base + DIALOG_TUTORIAL_SKIP &&
                                 confirm_handler == base + DIALOG_TUTORIAL_PLAY;
    const bool restart_confirmation = cancel_handler == base + DIALOG_RESTART_CANCEL &&
                                      confirm_handler == base + DIALOG_RESTART_CONFIRM;
    view->screen = tutorial_choice ? "tutorial-choice" : "pause-confirmation";
    if (tutorial_choice || restart_confirmation) {
        view->focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
        view->focus.default_slot = tutorial_choice ? 2 : 1;
        menu_focus_node(view, 1, cancel, 0, 0, 0, 2, false, 0, tutorial_choice ? "skip-over" : "cancel");
        menu_focus_node(view, 2, confirm, 0, 0, 1, 0, false, 0, tutorial_choice ? "play-through" : "restart");
        menu_capture_focus(view, view->surface);
    } else {
        menu_register_control(view, cancel, view->surface);
        menu_register_control(view, confirm, view->surface);
    }
    return true;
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
    auto cancel = menu_control(cpu, view, close, GAME_MENU_B, source, dest);
    accept.compact_prompt = cancel.compact_prompt = 1;
    menu_register_control(view, accept, view->surface);
    menu_register_control(view, cancel, view->surface);
    return true;
}

static bool menu_capture_narration(void *cpu, game_menu_view *view, uint64_t app,
                                   const int32_t *source, const int32_t *dest)
{
    const uint64_t npc = menu_find_child(cpu, view->manager, DIALOG_NPC_TYPE, -1);
    game_menu_rect bounds;
    if (!npc || !menu_widget_rect(cpu, npc, view->manager, &bounds, 1) ||
        menu_read_int(cpu, npc + DIALOG_NPC_STATE) == DIALOG_NPC_IDLE) return false;

    view->screen = "narration";
    view->owner = view->input_owner = npc;
    view->modal = 1;
    if (menu_flag(cpu, npc, DIALOG_NPC_BLACKOUT)) return true;
    uint64_t instruction_actor = 0;
    const game_menu_rect bubble = menu_narration_bounds(cpu, app, npc, instruction_actor);
    if (!(bubble.w > 0 && bubble.h > 0)) return true;
    game_menu_target advance = {};
    advance.widget = advance.listener = npc;
    advance.action_pc = map_call_entry(DIALOG_NPC_CLICK);
    advance.button = GAME_MENU_A;
    advance.enabled = advance.action_pc != 0;
    advance.bounds = menu_surface_bounds(bubble, source, dest);
    if (instruction_actor) {
        advance.inline_glyph = GAME_MENU_INLINE_NARRATION;
        advance.inline_widget = instruction_actor;
    }
    menu_register_control(view, advance, view->surface);
    return true;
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
            view->screen = "level-defeat";
            const auto buttons = menu_find_child(cpu, modal, MENU_BUTTON_LIST_TYPE, -1);
            const auto retry = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, DIALOG_DEFEAT_RETRY_ID);
            const auto exit = menu_find_child(cpu, buttons, MENU_BUTTON_TYPE, DIALOG_DEFEAT_EXIT_ID);
            auto play_again = menu_control(cpu, view, retry, GAME_MENU_A, source, dest);
            auto leave = menu_control(cpu, view, exit, GAME_MENU_B, source, dest);
            play_again.compact_prompt = leave.compact_prompt = 1;
            menu_register_control(view, play_again, view->surface);
            menu_register_control(view, leave, view->surface);
            return;
        }
        if (menu_capture_game_confirmation(cpu, view, modal, source, dest)) return;
        if (menu_capture_price_confirmation(cpu, view, modal, source, dest)) {
            view->screen = "purchase-confirmation";
            return;
        }
        auto button = menu_game_dialog_button(cpu, view, modal, source, dest);
        if (menu_is_turbo_continue(cpu, modal, button)) {
            view->screen = "turbo-tutorial";
            view->focus.group = GAME_MENU_FOCUS_GAME_DIALOG;
            view->focus.default_slot = 1;
            menu_focus_node(view, 1, button, 0, 0, 0, 0, false, 0, "continue");
            menu_capture_focus(view, view->surface);
            return;
        }
        if (menu_has_type(cpu, modal, DIALOG_AWARD_TYPE)) {
            view->screen = "level-award";
            button.compact_prompt = 1;
        }
        menu_register_control(view, button, view->surface);
        return;
    }
    startup.menu_focus[GAME_MENU_FOCUS_PAUSE] = {};
    startup.menu_focus[GAME_MENU_FOCUS_GAME_DIALOG] = {};
    menu_capture_narration(cpu, view, app, source, dest);
}

#endif
