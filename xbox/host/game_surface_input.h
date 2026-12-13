/* CoreWindow input for the guest surface. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_SURFACE_INPUT_H
#define PVZ2_GAME_SURFACE_INPUT_H

#include "game_keyboard.h"
#include "game_controller.h"
#include "game_overlay.h"
#include <windows.ui.core.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Input.h>

namespace {

using game_controller::Settings;
using winrt::Windows::Storage::ApplicationData;

constexpr wchar_t controller_settings_key[] = L"ControllerV1";

void load_controller_settings(Settings &settings)
{
    try {
        auto values = ApplicationData::Current().LocalSettings().Values();
        if (!values.HasKey(controller_settings_key)) return;
        const auto value = winrt::unbox_value<winrt::hstring>(values.Lookup(controller_settings_key));
        Settings loaded;
        int rumble = 0;
        if (swscanf_s(value.c_str(), L"%d %d %d %d %d %d %d %d %d", &loaded.device, &loaded.speed,
                     &loaded.deadzone, &loaded.bind[0], &loaded.bind[1], &loaded.bind[2],
                     &loaded.bind[3], &loaded.bind[4], &rumble) != 9) return;
        loaded.device = std::clamp(loaded.device, -1, 15);
        loaded.speed = std::clamp(loaded.speed, 20, 200);
        loaded.deadzone = std::clamp(loaded.deadzone, 5, 75);
        for (int &bind : loaded.bind) bind = std::clamp(bind, 0, int(game_controller::ActionCount) - 1);
        loaded.rumble = rumble != 0;
        settings = loaded;
    } catch (const winrt::hresult_error &error) {
        xbox_log("controller settings load: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

void save_controller_settings(const Settings &settings)
{
    wchar_t text[100];
    swprintf_s(text, L"%d %d %d %d %d %d %d %d %d", settings.device, settings.speed, settings.deadzone,
               settings.bind[0], settings.bind[1], settings.bind[2], settings.bind[3], settings.bind[4], settings.rumble);
    try {
        ApplicationData::Current().LocalSettings().Values().Insert(controller_settings_key,
                                                                   winrt::box_value(winrt::hstring(text)));
    } catch (const winrt::hresult_error &error) {
        xbox_log("controller settings save: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

struct GameSurface {
    angle_surface egl = {};
    xbox_metrics *metrics;
    int (*pump_window)(void *);
    void *window_context;
    ABI::Windows::UI::Core::ICoreWindow *window;
    game_overlay::Overlay overlay;
    game_controller::Controller controller;
    game_keyboard::Keyboard keyboard;
    game_controller::Vibration vibration;
    unsigned vibration_device = 0;
    uint32_t previous_buttons = 0, overlay_buttons = 0;
    bool pad_moving = false, external_mode = false, pointer_down = false;
    game_controller::Point pointer_last{};
    game_input_queue pointer_events = {};
    winrt::Windows::UI::Core::CoreWindow::PointerPressed_revoker pointer_pressed;
    winrt::Windows::UI::Core::CoreWindow::PointerReleased_revoker pointer_released;
    winrt::Windows::UI::Core::CoreWindow::PointerMoved_revoker pointer_moved;
    winrt::Windows::UI::Core::CoreWindow::PointerCaptureLost_revoker pointer_capture_lost;
    winrt::Windows::UI::Core::CoreWindow::KeyDown_revoker keys;
    bool window_active = true;
};

void bind_external_input(GameSurface &state, const winrt::Windows::UI::Core::CoreWindow &window)
{
    auto pointer = [&state](const auto &sender, const auto &args, unsigned action) {
        if (state.pad_moving || state.metrics->game_keyboard || !state.window_active) return;
        const auto point = args.CurrentPoint();
        const auto position = point.Position();
        const auto bounds = sender.Bounds();
        if (bounds.Width <= 0 || bounds.Height <= 0) return;
        const game_controller::Point next{
            std::clamp(position.X / bounds.Width, 0.0f, 1.0f), std::clamp(position.Y / bounds.Height, 0.0f, 1.0f)};
        if (state.controller.settings_open) {
            if (action != GAME_TOUCH_DOWN) return;
            if (point.Properties().IsRightButtonPressed()) { state.overlay_buttons |= XBOX_PAD_B; return; }
            const int row = static_cast<int>((next.y - 0.085f) / (0.83f / 13.0f)) - 2;
            if (next.x < 0.20f || next.x > 0.80f || row < 0 || row >= game_controller::SettingCount) return;
            auto &controls = state.controller;
            controls.settings_row = row;
            if ((row == game_controller::Speed || row == game_controller::Deadzone) && next.x > 0.50f) {
                const float position = std::clamp((next.x - 0.50f) / 0.20f, 0.0f, 1.0f);
                if (row == game_controller::Speed) controls.settings.speed = 20 + 10 * static_cast<int>(std::round(18 * position));
                else controls.settings.deadzone = 5 + 5 * static_cast<int>(std::round(14 * position));
                controls.changed = true;
            } else if (next.x > 0.50f) {
                state.overlay_buttons |= XBOX_PAD_A;
            }
            return;
        }
        state.external_mode = true;
        if (action == GAME_TOUCH_DOWN && !point.Properties().IsLeftButtonPressed()) {
            if (point.Properties().IsRightButtonPressed()) {
                auto *event = game_input_push(&state.pointer_events, GAME_INPUT_KEY, GAME_KEY_BACK);
                if (event) event->time = xbox_now_us() / 1000000.0;
            }
            if (point.Properties().IsRightButtonPressed() || !point.IsInContact()) return;
        }
        if ((action == GAME_TOUCH_DOWN) == state.pointer_down) return;
        auto *event = game_input_push(&state.pointer_events, GAME_INPUT_TOUCH, action);
        if (!event) return;
        const auto prev = action == GAME_TOUCH_DOWN ? next : state.pointer_last;
        event->x = static_cast<int>(next.x * (state.egl.width - 1));
        event->y = static_cast<int>(next.y * (state.egl.height - 1));
        event->previous_x = static_cast<int>(prev.x * (state.egl.width - 1));
        event->previous_y = static_cast<int>(prev.y * (state.egl.height - 1));
        event->time = xbox_now_us() / 1000000.0;
        state.pointer_last = next;
        state.pointer_down = action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE;
    };
    state.pointer_pressed = window.PointerPressed(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_DOWN); });
    state.pointer_released = window.PointerReleased(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_UP); });
    state.pointer_moved = window.PointerMoved(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_MOVE); });
    state.pointer_capture_lost = window.PointerCaptureLost(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_CANCEL); });
    state.keys = window.KeyDown(winrt::auto_revoke, [&state](auto const &, auto const &args) {
        if (state.pad_moving || state.metrics->game_keyboard || !state.window_active) return;
        const auto key = args.VirtualKey();
        if (state.controller.settings_open) {
            using game_keyboard::VirtualKey;
            switch (key) {
                case VirtualKey::Up: state.overlay_buttons |= XBOX_PAD_UP; return;
                case VirtualKey::Down: state.overlay_buttons |= XBOX_PAD_DOWN; return;
                case VirtualKey::Left: state.overlay_buttons |= XBOX_PAD_LEFT; return;
                case VirtualKey::Right: state.overlay_buttons |= XBOX_PAD_RIGHT; return;
                case VirtualKey::Enter: state.overlay_buttons |= XBOX_PAD_A; return;
                case VirtualKey::Escape: state.overlay_buttons |= XBOX_PAD_B; return;
                default: return;
            }
        }
        if (key != game_keyboard::VirtualKey::Escape && key != game_keyboard::VirtualKey::Enter) return;
        state.external_mode = true;
        auto *event = game_input_push(&state.pointer_events, GAME_INPUT_KEY,
                                      key == game_keyboard::VirtualKey::Escape ? GAME_KEY_BACK : GAME_KEY_ENTER);
        if (event) event->time = xbox_now_us() / 1000000.0;
    });
}

void forward_external_input(GameSurface &state, game_input_queue &queue, bool cancel, double time)
{
    if (cancel) {
        state.pointer_events.count = 0;
        if (!state.pointer_down) return;
        auto *event = game_input_push(&queue, GAME_INPUT_TOUCH, GAME_TOUCH_CANCEL);
        if (!event) return;
        event->x = event->previous_x = static_cast<int>(state.pointer_last.x * (state.egl.width - 1));
        event->y = event->previous_y = static_cast<int>(state.pointer_last.y * (state.egl.height - 1));
        event->time = time;
        state.pointer_down = false;
        return;
    }
    const unsigned available = static_cast<unsigned>(std::size(queue.events)) - queue.count;
    const unsigned count = std::min(state.pointer_events.count, available);
    memcpy(queue.events + queue.count, state.pointer_events.events, sizeof(game_input_event) * count);
    queue.count += count;
    state.pointer_events.count -= count;
    memmove(state.pointer_events.events, state.pointer_events.events + count,
            sizeof(game_input_event) * state.pointer_events.count);
}

void poll_game_input(void *context, game_input_queue *queue, int *keyboard)
{
    auto &state = *static_cast<GameSurface *>(context);
    auto &m = *state.metrics;
    auto &controls = state.controller;
    unsigned index = static_cast<unsigned>(std::max(controls.settings.device, 0));
    unsigned count = 0;
    xbox_pad pad = {};
    bool connected = xbox_pad_poll_at(index, &pad, &count) != 0;
    if (!connected && index && count) {
        index = 0;
        connected = xbox_pad_poll_at(index, &pad, &count) != 0;
    }
    boolean visible = false;
    state.window->get_Visible(&visible);
    const double time = xbox_now_us() / 1000000.0;
    const bool editing = *keyboard != GAME_KEYBOARD_HIDDEN;
    const bool back = (pad.buttons & XBOX_PAD_B) && !(state.previous_buttons & XBOX_PAD_B);
    state.previous_buttons = pad.buttons;
    state.pad_moving = connected && (pad.buttons || pad.lt > 0.25f || pad.rt > 0.25f ||
                                    std::hypot(pad.lx, pad.ly) > 0.25f || std::hypot(pad.rx, pad.ry) > 0.25f);
    if (state.pad_moving) state.external_mode = false;
    if (editing && m.pad_connected && connected && back) state.keyboard.dismiss();
    state.keyboard.update(*queue, *keyboard);
    const bool window_ready = state.window_active && visible;
    const bool suppress_external = !state.external_mode || !window_ready || editing;
    if (suppress_external) forward_external_input(state, *queue, true, time);
    pad.buttons |= state.overlay_buttons;
    state.overlay_buttons = 0;
    controls.update(*queue, pad, connected || controls.settings_open, window_ready && !state.external_mode, editing,
                    static_cast<int>(count), state.egl.width, state.egl.height, time);
    if (!suppress_external) forward_external_input(state, *queue, false, time);
    if (controls.changed) {
        save_controller_settings(controls.settings);
        controls.changed = false;
    }

    const auto next = connected && visible && state.window_active && !editing ?
        controls.vibration(time) : game_controller::Vibration{};
    if (state.vibration_device != index && (state.vibration.low || state.vibration.high)) {
        xbox_pad_vibrate_at(state.vibration_device, 0, 0);
        state.vibration = {};
    }
    if (next.low != state.vibration.low || next.high != state.vibration.high) {
        xbox_pad_vibrate_at(index, next.low, next.high);
        state.vibration = next;
        state.vibration_device = index;
    }
    m.pad_connected = connected;
    m.pad_buttons = pad.buttons;
    if (connected) ++m.pad_samples;
    m.game_input_events = queue->delivered;
    m.game_keyboard = *keyboard;
    m.game_keyboard_visible = state.keyboard.visible();
    m.game_controller_screen = queue->view.screen;
    m.game_controller_settings = controls.settings_open;
}

}
#endif
