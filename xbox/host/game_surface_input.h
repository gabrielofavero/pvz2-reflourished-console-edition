/* CoreWindow input for the guest surface. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_SURFACE_INPUT_H
#define PVZ2_GAME_SURFACE_INPUT_H

#include "game_input.h"
#include "game_keyboard.h"
#include "game_mouse_cursor.h"
#include <cmath>
#include <iterator>
#include <windows.ui.core.h>
#include <winrt/Windows.Devices.Input.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.System.Profile.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Notifications.h>

namespace {

using winrt::Windows::Devices::Input::MouseDevice;
using winrt::Windows::Devices::Input::MouseCapabilities;
using winrt::Windows::Devices::Input::PointerDeviceType;
using winrt::Windows::Foundation::Point;
using winrt::Windows::UI::Core::CoreCursor;
using winrt::Windows::UI::Core::CoreCursorType;
using winrt::Windows::UI::Core::CoreWindow;
using winrt::Windows::UI::Core::SystemNavigationManager;
using winrt::Windows::UI::Input::PointerPoint;
using winrt::Windows::UI::Input::PointerUpdateKind;

struct GameFrameSample {
    game_frame_timing guest;
    unsigned long long frame_us, interframe_us, overlay_us, swap_us, report_us, window_us;
    unsigned frame;
    const char *screen;
};

struct GameFrameStats {
    unsigned long long started_us;
    unsigned frames, late;
    game_frame_timing assets_at_start;
    GameFrameSample worst;
};

struct GameSurface {
    angle_surface egl = {};
    xbox_metrics *metrics;
    int (*pump_window)(void *);
    void *window_context;
    ABI::Windows::UI::Core::ICoreWindow *window;
    unsigned target_fps = 60;
    unsigned long long last_frame_end = 0;
    game_frame_timing last_guest_timing{};
    GameFrameStats performance{};
    CoreWindow core_window{nullptr};
    CoreCursor system_cursor{nullptr};
    MouseDevice mouse_device{nullptr};
    GameSurfaceOverlay overlay;
    game_menu_view menu_view{};
    uint64_t menu_selected = 0;
    game_controller_tracker controllers;
    game_keyboard::Keyboard keyboard;
    game_input_queue pointer_events = {};
    Point pointer_last{}, mouse_position{0.5f, 0.5f};
    uint32_t pointer_id = 0;
    unsigned previous_pad_mask = 0;
    unsigned keys_held = 0, keys_pressed = 0, keyboard_shortcuts = 0;
    unsigned mouse_speed_index = 2;
    double next_mouse_check = 0, last_pad_mouse_poll = 0;
    bool xbox = false, physical_mouse = false, mouse_check_failed = false;
    bool mouse_presence_known = false;
    bool pad_mouse = false, pad_mouse_down = false, stick_chord_latched = false;
    bool controller_focus = false;
    bool keyboard_prompts = false;
    bool pointer_down = false, guest_pointer_down = false, pointer_is_mouse = false, mouse_captured = false;
    bool mouse_visible = false, relative_mouse = false, previous_stick_active = false;
    bool system_cursor_hidden = false, cursor_control_failed = false;
    bool window_active = true, input_reset = false, pause_requested = false;
    CoreWindow::PointerPressed_revoker pointer_pressed;
    CoreWindow::PointerReleased_revoker pointer_released;
    CoreWindow::PointerMoved_revoker pointer_moved;
    CoreWindow::PointerCaptureLost_revoker pointer_capture_lost;
    CoreWindow::PointerExited_revoker pointer_exited;
    CoreWindow::PointerWheelChanged_revoker pointer_wheel;
    MouseDevice::MouseMoved_revoker mouse_moved;
    CoreWindow::KeyDown_revoker key_down;
    CoreWindow::KeyUp_revoker key_up;
    SystemNavigationManager::BackRequested_revoker back_requested;
};

bool accepts_pointer_input(const GameSurface &state)
{
    return state.window_active && !state.input_reset && !state.metrics->game_keyboard && !state.keyboard.visible();
}

void show_controller_loss_toast(unsigned losses)
{
    using winrt::Windows::Data::Xml::Dom::XmlDocument;
    using namespace winrt::Windows::UI::Notifications;
    const wchar_t *title = losses == (game_coop_primary_lost | game_coop_secondary_lost)
        ? L"Controllers disconnected" : losses & game_coop_primary_lost
        ? L"Player 1 controller disconnected" : L"Player 2 controller disconnected";
    try {
        const auto notifier = ToastNotificationManager::CreateToastNotifier();
        if (notifier.Setting() != NotificationSetting::Enabled) return;
        const XmlDocument message;
        message.LoadXml(std::wstring(L"<toast><visual><binding template='ToastGeneric'><text>") + title +
                        L"</text><text>Reconnect a controller to continue.</text></binding></visual>"
                        L"<audio silent='true'/></toast>");
        notifier.Show(ToastNotification(message));
    } catch (const winrt::hresult_error &error) {
        xbox_log("game controller notification: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

void set_system_cursor_hidden(GameSurface &state, bool hidden)
{
    if (!state.core_window || state.system_cursor_hidden == hidden) return;
    try {
        state.core_window.PointerCursor(hidden ? CoreCursor{nullptr} : state.system_cursor);
        state.system_cursor_hidden = hidden;
        if (!hidden) state.relative_mouse = false;
    } catch (const winrt::hresult_error &error) {
        if (!state.cursor_control_failed)
            xbox_log("game mouse cursor: 0x%08x", static_cast<unsigned>(error.code().value));
        state.cursor_control_failed = true;
    }
}

void release_mouse_capture(GameSurface &state)
{
    if (!state.mouse_captured) return;
    state.mouse_captured = false;
    try {
        state.core_window.ReleasePointerCapture();
    } catch (const winrt::hresult_error &error) {
        xbox_log("game mouse release: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

bool normalized_position(const CoreWindow &window, const PointerPoint &point, Point &normalized)
{
    const auto position = point.Position();
    const auto bounds = window.Bounds();
    if (bounds.Width <= 0 || bounds.Height <= 0) return false;
    normalized = {position.X / bounds.Width, position.Y / bounds.Height};
    return true;
}

bool position_in_window(Point position)
{
    return position.X >= 0 && position.X <= 1 && position.Y >= 0 && position.Y <= 1;
}

int pointer_pixel(float position, int extent)
{
    return static_cast<int>(std::clamp(position, 0.0f, 1.0f) * (extent - 1));
}

void fill_touch(game_input_event &event, const GameSurface &state, Point position, Point previous, double time)
{
    event.x = pointer_pixel(position.X, state.egl.width);
    event.y = pointer_pixel(position.Y, state.egl.height);
    event.previous_x = pointer_pixel(previous.X, state.egl.width);
    event.previous_y = pointer_pixel(previous.Y, state.egl.height);
    event.time = time;
}

void push_pointer_key(GameSurface &state, uint32_t key)
{
    auto &pending = state.pointer_events;
    if (state.pointer_down && pending.count + 1 >= std::size(pending.events)) return;
    if (auto *event = game_input_push(&pending, GAME_INPUT_KEY, key))
        event->time = xbox_now_us() / 1000000.0;
}

bool push_pointer_touch(GameSurface &state, unsigned action, Point position)
{
    auto &pending = state.pointer_events;
    const double time = xbox_now_us() / 1000000.0;
    if (action == GAME_TOUCH_MOVE && pending.count) {
        auto &last = pending.events[pending.count - 1];
        if (last.type == GAME_INPUT_TOUCH && last.action == GAME_TOUCH_MOVE) {
            last.x = pointer_pixel(position.X, state.egl.width);
            last.y = pointer_pixel(position.Y, state.egl.height);
            last.time = time;
            state.pointer_last = position;
            return true;
        }
    }
    // Reserve a slot for the release or cancellation of the active press.
    if ((action == GAME_TOUCH_DOWN || action == GAME_TOUCH_MOVE) &&
        pending.count + 1 >= std::size(pending.events)) return false;
    auto *event = game_input_push(&pending, GAME_INPUT_TOUCH, action);
    if (!event) return false;
    const auto previous = action == GAME_TOUCH_DOWN ? position : state.pointer_last;
    fill_touch(*event, state, position, previous, time);
    state.pointer_last = position;
    return true;
}

void move_relative_mouse(GameSurface &state, int dx, int dy)
{
    if (state.xbox && !state.physical_mouse) return;
    if (!state.system_cursor_hidden || !accepts_pointer_input(state) || (!dx && !dy)) return;
    const auto bounds = state.core_window.Bounds();
    if (bounds.Width <= 0 || bounds.Height <= 0) return;

    // Hiding the system cursor can freeze absolute mouse coordinates.
    state.relative_mouse = true;
    state.mouse_visible = true;
    state.controller_focus = false;
    auto &position = state.mouse_position;
    position = {std::clamp(position.X + dx / bounds.Width, 0.0f, 1.0f),
                std::clamp(position.Y + dy / bounds.Height, 0.0f, 1.0f)};
    if (state.pointer_down && state.pointer_is_mouse)
        push_pointer_touch(state, GAME_TOUCH_MOVE, position);
}

void update_pointer(GameSurface &state, const CoreWindow &window, const PointerPoint &point, unsigned action)
{
    if (!accepts_pointer_input(state)) return;
    const bool mouse = point.PointerDevice().PointerDeviceType() == PointerDeviceType::Mouse;
    if ((mouse && state.xbox && !state.physical_mouse) || state.pad_mouse_down) return;
    if (mouse) state.controller_focus = false;
    const bool relative = mouse && state.relative_mouse;
    Point position = state.mouse_position;
    if (!relative && !normalized_position(window, point, position)) return;
    if (!relative) state.mouse_visible = mouse && position_in_window(position);
    if (mouse) {
        if (!relative && state.mouse_visible) state.mouse_position = position;
        const auto properties = point.Properties();
        const auto update = properties.PointerUpdateKind();
        if (state.pointer_down && state.pointer_is_mouse &&
            (state.pointer_id != point.PointerId() || update == PointerUpdateKind::LeftButtonPressed)) {
            push_pointer_touch(state, GAME_TOUCH_CANCEL, state.pointer_last);
            state.pointer_down = false;
            release_mouse_capture(state);
        }
        // CoreWindow can report additional mouse button changes in PointerMoved.
        if (update == PointerUpdateKind::RightButtonPressed) {
            if (relative) state.mouse_visible = true;
            if (!state.pointer_down) push_pointer_key(state, GAME_KEY_BACK);
            return;
        }
        if (update == PointerUpdateKind::LeftButtonPressed ||
            (action == GAME_TOUCH_DOWN && update == PointerUpdateKind::Other && properties.IsLeftButtonPressed()))
            action = GAME_TOUCH_DOWN;
        else if (update == PointerUpdateKind::LeftButtonReleased ||
                 (action == GAME_TOUCH_UP && update == PointerUpdateKind::Other && !properties.IsLeftButtonPressed()))
            action = GAME_TOUCH_UP;
        else if (action != GAME_TOUCH_MOVE) return;
        else if (state.pointer_down && state.pointer_is_mouse && !properties.IsLeftButtonPressed())
            action = GAME_TOUCH_CANCEL;
        else if (relative) return; // MouseMoved supplies the virtual cursor and drag motion.

        if (relative && (action == GAME_TOUCH_DOWN || action == GAME_TOUCH_UP)) state.mouse_visible = true;
    }

    if (action == GAME_TOUCH_DOWN) {
        if (state.pointer_down || !push_pointer_touch(state, action, position)) return;
        state.pointer_down = true;
        state.pointer_id = point.PointerId();
        state.pointer_is_mouse = mouse;
        if (mouse) {
            try {
                state.core_window.SetPointerCapture();
                state.mouse_captured = true;
            } catch (const winrt::hresult_error &error) {
                xbox_log("game mouse capture: 0x%08x", static_cast<unsigned>(error.code().value));
            }
        }
        return;
    }
    if (!state.pointer_down || state.pointer_id != point.PointerId() || state.pointer_is_mouse != mouse) return;
    if (push_pointer_touch(state, action, position) && action != GAME_TOUCH_MOVE) {
        state.pointer_down = false;
        release_mouse_capture(state);
    }
}

void bind_relative_mouse(GameSurface &state)
{
    if (state.mouse_device) return;
    if (const auto device = MouseDevice::GetForCurrentView()) {
        state.mouse_moved = device.MouseMoved(winrt::auto_revoke,
            [&state](auto const &, auto const &args) {
                const auto delta = args.MouseDelta();
                move_relative_mouse(state, delta.X, delta.Y);
            });
        state.mouse_device = device;
        xbox_log("game physical mouse: relative motion bound");
    }
}

void refresh_physical_mouse(GameSurface &state, double now)
{
    if (!state.xbox || now < state.next_mouse_check) return;
    state.next_mouse_check = now + 0.5;
    try {
        // MouseDevice is scoped to the view. MousePresent reports connected mice.
        const bool connected = MouseCapabilities{}.MousePresent() != 0;
        if (!state.mouse_presence_known || connected != state.physical_mouse)
            xbox_log("game physical mouse: %s", connected ? "connected" : "disconnected");
        state.mouse_presence_known = true;
        if (!connected && state.physical_mouse) {
            if (state.pointer_is_mouse && (state.pointer_down || state.guest_pointer_down)) state.input_reset = true;
            state.mouse_visible = false;
            state.relative_mouse = false;
        }
        state.physical_mouse = connected;
        if (connected && state.pad_mouse) {
            state.pad_mouse = false;
            state.input_reset = true;
        }
        if (connected) bind_relative_mouse(state);
        state.mouse_check_failed = false;
    } catch (const winrt::hresult_error &error) {
        if (!state.mouse_check_failed)
            xbox_log("game mouse detection: 0x%08x", static_cast<unsigned>(error.code().value));
        state.mouse_check_failed = true;
    }
}

unsigned navigation_key(game_keyboard::VirtualKey key)
{
    using Key = game_keyboard::VirtualKey;
    switch (key) {
    case Key::Up: return GAME_MENU_UP;
    case Key::Down: return GAME_MENU_DOWN;
    case Key::Left: return GAME_MENU_LEFT;
    case Key::Right: return GAME_MENU_RIGHT;
    case Key::Enter: return 1u << GAME_MENU_A;
    case Key::Escape: return 1u << GAME_MENU_B;
    default: return 0;
    }
}

unsigned gameplay_key(game_keyboard::VirtualKey key)
{
    using Key = game_keyboard::VirtualKey;
    switch (key) {
    case Key::Number1: return GAME_KEY_SEED_1;
    case Key::Number2: return GAME_KEY_SEED_2;
    case Key::Number3: return GAME_KEY_SEED_3;
    case Key::Number4: return GAME_KEY_SEED_4;
    case Key::Q: return GAME_KEY_SEED_Q;
    case Key::W: return GAME_KEY_SEED_W;
    case Key::E: return GAME_KEY_SEED_E;
    case Key::R: return GAME_KEY_SEED_R;
    case Key::Number5: return GAME_KEY_SEED_5;
    case Key::T: return GAME_KEY_SEED_T;
    case Key::S: return GAME_KEY_SHOVEL;
    case Key::Tab: return GAME_KEY_FAST_FORWARD;
    case Key::F: return GAME_KEY_PLANT_FOOD;
    case Key::Z: return GAME_KEY_POWER_Z;
    case Key::X: return GAME_KEY_POWER_X;
    case Key::C: return GAME_KEY_POWER_C;
    case Key::Space: return GAME_KEY_COLLECT;
    default: return GAME_PLAY_KEYS;
    }
}

void bind_external_input(GameSurface &state, const CoreWindow &window)
{
    state.core_window = window;
    try {
        using winrt::Windows::System::Profile::AnalyticsInfo;
        state.xbox = AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";
    } catch (const winrt::hresult_error &error) {
        xbox_log("game mouse device family: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    try {
        state.system_cursor = window.PointerCursor();
        if (!state.system_cursor) state.system_cursor = CoreCursor{CoreCursorType::Arrow, 0};
    } catch (const winrt::hresult_error &error) {
        state.cursor_control_failed = true;
        xbox_log("game system cursor: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    auto pointer = [&state](const auto &sender, const auto &args, unsigned action) {
        update_pointer(state, sender, args.CurrentPoint(), action);
    };
    state.pointer_pressed = window.PointerPressed(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_DOWN); });
    state.pointer_released = window.PointerReleased(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_UP); });
    state.pointer_moved = window.PointerMoved(winrt::auto_revoke,
        [pointer](auto const &sender, auto const &args) { pointer(sender, args, GAME_TOUCH_MOVE); });
    state.pointer_capture_lost = window.PointerCaptureLost(winrt::auto_revoke,
        [&state](auto const &, auto const &args) {
            if (!state.pointer_down || state.pad_mouse_down || state.pointer_id != args.CurrentPoint().PointerId()) return;
            state.pointer_down = false;
            state.mouse_captured = false;
            state.mouse_visible = false;
            push_pointer_touch(state, GAME_TOUCH_CANCEL, state.pointer_last);
        });
    state.pointer_exited = window.PointerExited(winrt::auto_revoke, [&state](auto const &, auto const &args) {
        if (state.pad_mouse) return;
        const auto point = args.CurrentPoint();
        if (point.PointerDevice().PointerDeviceType() == PointerDeviceType::Mouse && !state.relative_mouse)
            state.mouse_visible = false;
        if (state.pointer_down && state.pointer_id == point.PointerId() && !state.mouse_captured) {
            state.pointer_down = false;
            push_pointer_touch(state, GAME_TOUCH_CANCEL, state.pointer_last);
        }
    });
    state.pointer_wheel = window.PointerWheelChanged(winrt::auto_revoke, [&state](auto const &sender, auto const &args) {
        if (!accepts_pointer_input(state) || state.pointer_down || (state.xbox && !state.physical_mouse)) return;
        const auto point = args.CurrentPoint();
        const auto properties = point.Properties();
        if (point.PointerDevice().PointerDeviceType() != PointerDeviceType::Mouse ||
            properties.IsLeftButtonPressed() || properties.IsHorizontalMouseWheel()) return;
        Point position = state.mouse_position;
        if (!state.relative_mouse &&
            (!normalized_position(sender, point, position) || !position_in_window(position))) return;
        state.mouse_position = position;
        state.mouse_visible = true;
        state.controller_focus = false;
        const float distance = std::clamp(properties.MouseWheelDelta() / static_cast<float>(WHEEL_DELTA) * 0.07f,
                                          -0.20f, 0.20f);
        if (!distance) return;
        const Point end{position.X, position.Y + distance};
        auto &pending = state.pointer_events;
        if (auto *event = game_input_push(&pending, GAME_INPUT_MOUSE_WHEEL, 0)) {
            fill_touch(*event, state, end, position, xbox_now_us() / 1000000.0);
            // Preserve wheel travel at the window edges and on high-resolution wheels.
            event->y = event->previous_y + static_cast<int>(distance * state.egl.height);
        }
    });
    refresh_physical_mouse(state, xbox_now_us() / 1000000.0);
    state.key_down = window.KeyDown(winrt::auto_revoke, [&state](auto const &sender, auto const &args) {
        if (!accepts_pointer_input(state)) return;
        const auto key = args.VirtualKey();
        using Key = game_keyboard::VirtualKey;
        using winrt::Windows::UI::Core::CoreVirtualKeyStates;
        for (const auto modifier : {Key::Control, Key::Menu, Key::LeftWindows, Key::RightWindows})
            if ((sender.GetKeyState(modifier) & CoreVirtualKeyStates::Down) == CoreVirtualKeyStates::Down) return;
        const unsigned navigation = navigation_key(key);
        const unsigned shortcut = gameplay_key(key);
        if (!navigation && shortcut == GAME_PLAY_KEYS) return;
        args.Handled(true);
        if (args.KeyStatus().WasKeyDown) return;
        state.keys_held |= navigation;
        state.keys_pressed |= navigation;
        if (shortcut != GAME_PLAY_KEYS) state.keyboard_shortcuts |= 1u << shortcut;
        state.keyboard_prompts = true;
        state.controller_focus = true;
    });
    state.key_up = window.KeyUp(winrt::auto_revoke, [&state](auto const &, auto const &args) {
        state.keys_held &= ~navigation_key(args.VirtualKey());
    });
    try {
        /* The Xbox shell routes the controller B button through BackRequested.
         * Claim it so that button never suspends or closes the game. */
        const auto navigation = SystemNavigationManager::GetForCurrentView();
        state.back_requested = navigation.BackRequested(winrt::auto_revoke,
            [&state](auto const &, auto const &args) {
                if (state.keyboard.profile_name_active()) state.keyboard.dismiss();
                args.Handled(true);
            });
    } catch (const winrt::hresult_error &error) {
        xbox_log("game back request: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

bool forward_external_input(GameSurface &state, game_input_queue &queue, bool cancel, double time)
{
    auto &pending = state.pointer_events;
    if (cancel) {
        pending.count = 0;
        state.pointer_down = false;
        state.pad_mouse_down = false;
        state.mouse_visible = false;
        state.relative_mouse = false;
        release_mouse_capture(state);
        if (!state.guest_pointer_down) return true;
        auto *event = game_input_push(&queue, GAME_INPUT_TOUCH, GAME_TOUCH_CANCEL);
        if (!event) return false;
        fill_touch(*event, state, state.pointer_last, state.pointer_last, time);
        state.guest_pointer_down = false;
        return true;
    }
    const unsigned available = static_cast<unsigned>(std::size(queue.events)) - queue.count;
    const unsigned count = std::min(pending.count, available);
    for (unsigned i = 0; i < count; ++i) {
        const auto &event = pending.events[i];
        queue.events[queue.count++] = event;
        if (event.type == GAME_INPUT_TOUCH)
            state.guest_pointer_down = event.action == GAME_TOUCH_DOWN || event.action == GAME_TOUCH_MOVE;
    }
    pending.count -= count;
    memmove(pending.events, pending.events + count, sizeof(game_input_event) * pending.count);
    return true;
}

void update_pad_mouse(GameSurface &state, const xbox_pad &pad, unsigned mask, double now, bool enabled)
{
    const double elapsed = std::clamp(now - state.last_pad_mouse_poll, 0.0, 0.05);
    state.last_pad_mouse_poll = now;
    constexpr unsigned sticks = XBOX_PAD_LS | XBOX_PAD_RS;
    const bool chord = (pad.buttons & sticks) == sticks;
    if (chord && !state.stick_chord_latched) {
        state.stick_chord_latched = true;
        if (enabled && !state.physical_mouse) {
            state.pad_mouse = !state.pad_mouse;
            xbox_log("game controller mouse: %s", state.pad_mouse ? "enabled" : "disabled");
            state.mouse_visible = state.pad_mouse;
            state.controller_focus = false;
            if (!state.pad_mouse && state.pad_mouse_down) {
                push_pointer_touch(state, GAME_TOUCH_CANCEL, state.pointer_last);
                state.pad_mouse_down = state.pointer_down = false;
            }
            return;
        }
        if (enabled && state.physical_mouse)
            xbox_log("game controller mouse: shortcut ignored while a physical mouse is connected");
    } else if (!(pad.buttons & sticks) && pad.device) {
        state.stick_chord_latched = false;
    }
    if (!enabled || !state.pad_mouse) return;

    constexpr float speeds[] = {0.30f, 0.50f, 0.80f, 1.20f, 1.80f};
    constexpr unsigned speed_count = static_cast<unsigned>(std::size(speeds));
    const unsigned pressed = mask & ~state.previous_pad_mask;
    const int adjustment = !!(pressed & GAME_MENU_RIGHT) - !!(pressed & GAME_MENU_LEFT);
    state.mouse_speed_index = (state.mouse_speed_index + speed_count + adjustment) % speed_count;

    state.mouse_visible = true;
    constexpr float deadzone = 0.22f;
    const float magnitude = std::hypot(pad.lx, pad.ly);
    auto &position = state.mouse_position;
    if (magnitude > deadzone && state.egl.width > 0 && state.egl.height > 0) {
        const float strength = (std::min(magnitude, 1.0f) - deadzone) / (1 - deadzone);
        const float distance = speeds[state.mouse_speed_index] * static_cast<float>(elapsed) * strength / magnitude;
        const float aspect = static_cast<float>(state.egl.height) / state.egl.width;
        position = {std::clamp(position.X + pad.lx * distance * aspect, 0.0f, 1.0f),
                    std::clamp(position.Y - pad.ly * distance, 0.0f, 1.0f)};
        if (state.pad_mouse_down) push_pointer_touch(state, GAME_TOUCH_MOVE, position);
    }
    constexpr unsigned click = GAME_MENU_MOUSE_CLICK_BUTTONS;
    if (state.pad_mouse_down && !(mask & click)) {
        if (push_pointer_touch(state, GAME_TOUCH_UP, position))
            state.pad_mouse_down = state.pointer_down = false;
    } else if (!state.pointer_down && (mask & click) && !(state.previous_pad_mask & click)) {
        if (push_pointer_touch(state, GAME_TOUCH_DOWN, position))
            state.pad_mouse_down = state.pointer_down = true;
    }
}

unsigned menu_buttons(const xbox_pad &pad)
{
    unsigned mask = 0;
    constexpr unsigned buttons[] = {XBOX_PAD_A, XBOX_PAD_B, XBOX_PAD_X, XBOX_PAD_Y,
                                    XBOX_PAD_LB, XBOX_PAD_RB, XBOX_PAD_VIEW, XBOX_PAD_MENU};
    static_assert(std::size(buttons) == GAME_MENU_LT);
    for (unsigned i = 0; i < std::size(buttons); ++i)
        if (pad.buttons & buttons[i]) mask |= 1u << i;
    if (pad.lt >= 0.55f) mask |= 1u << GAME_MENU_LT;
    if (pad.rt >= 0.55f) mask |= 1u << GAME_MENU_RT;
    if (pad.buttons & XBOX_PAD_LS) mask |= 1u << GAME_MENU_LS;
    if (pad.buttons & XBOX_PAD_RS) mask |= 1u << GAME_MENU_RS;
    if (pad.buttons & XBOX_PAD_UP) mask |= GAME_MENU_UP;
    if (pad.buttons & XBOX_PAD_DOWN) mask |= GAME_MENU_DOWN;
    if (pad.buttons & XBOX_PAD_LEFT) mask |= GAME_MENU_LEFT;
    if (pad.buttons & XBOX_PAD_RIGHT) mask |= GAME_MENU_RIGHT;
    return mask;
}

void poll_game_input(void *context, game_input_queue *queue, int *keyboard)
{
    auto &state = *static_cast<GameSurface *>(context);
    auto &m = *state.metrics;
    boolean visible = false;
    state.window->get_Visible(&visible);
    const bool editing = *keyboard != GAME_KEYBOARD_HIDDEN;
    state.keyboard.update(*queue, *keyboard);
    m.game_keyboard = *keyboard;
    m.game_keyboard_visible = state.keyboard.visible();

    const bool window_ready = state.window_active && visible;
    const bool owns_pointer = window_ready && !editing && !m.game_keyboard_visible;
    const double now = xbox_now_us() / 1000000.0;
    refresh_physical_mouse(state, now);
    bool reset = state.input_reset;
    queue->pause_requested |= state.pause_requested;
    const auto roster = xbox_pad_poll();
    m.pad_count = roster.count;
    for (unsigned i = 0; i < roster.count; ++i) {
        const auto &sample = roster.pads[i];
        const game_menu_pad menu = {sample.device, menu_buttons(sample), sample.ly, sample.time, false,
                                    sample.lx, sample.ry, false, 0};
        game_controller_sample reading{menu, sample.rx, sample.lt, sample.rt, sample.readable, sample.active};
        reading.stamp = sample.stamp;
        state.controllers.add(reading, owns_pointer && !reset && !queue->pause_requested);
    }
    const unsigned previous_missing = game_coop_missing(queue->coop);
    const auto *primary = game_input_route_controllers(*queue, state.controllers.finish());
    const unsigned losses = game_coop_missing(queue->coop) & ~previous_missing;
    if (losses) {
        reset = true;
        if (state.xbox) show_controller_loss_toast(losses);
    }
    const uint64_t menu_pad_device = primary ? primary->pad.device : 0;
    const bool pad_ready = primary && primary->armed && !queue->coop.primary_wait;
    xbox_pad pad = {};
    unsigned mask = 0;
    if (pad_ready) {
        for (unsigned i = 0; i < roster.count; ++i) {
            if (roster.pads[i].device != menu_pad_device) continue;
            pad = roster.pads[i];
            break;
        }
        mask = primary->pad.buttons;
        ++m.pad_samples;
    }
    if (state.pad_mouse && window_ready && !menu_pad_device) {
        state.pad_mouse = false;
        state.stick_chord_latched = false;
        reset = true;
    }
    if (state.pad_mouse_down && !pad_ready) reset = true;
    constexpr float stick_deadzone_squared = 0.22f * 0.22f;
    const bool stick_active = pad.lx * pad.lx + pad.ly * pad.ly > stick_deadzone_squared ||
                              pad.rx * pad.rx + pad.ry * pad.ry > stick_deadzone_squared;
    const bool pad_used = (mask & ~state.previous_pad_mask) || (stick_active && !state.previous_stick_active);
    const bool keyboard_used = state.keys_pressed || state.keyboard_shortcuts;
    if (owns_pointer && !reset && pad_used && !keyboard_used && !queue->pause_requested) {
        state.keyboard_prompts = false;
        state.keys_held = 0;
        state.controller_focus = true;
        if (state.xbox && !state.physical_mouse && !state.pad_mouse) state.mouse_visible = false;
    }
    if (state.xbox && window_ready)
        update_pad_mouse(state, pad, mask, now, pad_ready && !queue->pause_requested &&
                                                 (!state.keyboard_prompts || state.pad_mouse_down));
    state.input_reset = !forward_external_input(state, *queue, !owns_pointer || reset, now);
    state.previous_pad_mask = mask;
    state.previous_stick_active = stick_active;
    const bool mouse_mode = state.pad_mouse && !state.keyboard_prompts;
    queue->menu_mouse = {pointer_pixel(state.mouse_position.X, state.egl.width),
                         pointer_pixel(state.mouse_position.Y, state.egl.height),
                         owns_pointer && !reset && state.mouse_visible && (mouse_mode || !state.controller_focus),
                         !mouse_mode};
    // A Guide open/close can occur between polls. Deliver the loss of focus once.
    state.pause_requested = false;
    queue->retain_controller_prompts = !editing && !m.game_keyboard_visible;
    queue->keyboard_prompts = state.keyboard_prompts;
    queue->pointer_busy = state.pointer_down || state.guest_pointer_down;
    const bool controls_enabled = owns_pointer && !reset && !queue->pause_requested;
    if (!controls_enabled) state.keys_held = state.keys_pressed = state.keyboard_shortcuts = 0;
    if (state.stick_chord_latched && !state.physical_mouse)
        mask &= ~((1u << GAME_MENU_LS) | (1u << GAME_MENU_RS));
    // The physical pad keeps its identity across prompt changes. Without a pad,
    // the keyboard owns a virtual device while it drives the existing navigation.
    const uint64_t device = menu_pad_device ? menu_pad_device : state.keyboard_prompts ? UINT64_MAX : 0;
    const bool pad_enabled = controls_enabled && (pad_ready || state.keyboard_prompts);
    const unsigned keys = state.keys_pressed | state.keys_held;
    // The controller mouse consumes A/RT before the keyboard buttons are merged.
    if (state.pad_mouse && !mouse_mode) mask &= ~GAME_MENU_MOUSE_CLICK_BUTTONS;
    queue->menu_pad = {device, mask | keys, pad.ly, now, pad_enabled, pad.lx, pad.ry, mouse_mode, state.keys_pressed};
    queue->keyboard_shortcuts = state.keyboard_shortcuts;
    state.keys_pressed = state.keyboard_shortcuts = 0;
    m.pad_connected = menu_pad_device != 0;
    m.pad_buttons = pad.buttons;
    m.pad_buttons_seen |= pad.buttons;
    m.game_pad_device = menu_pad_device;
    m.game_pad_enabled = pad_ready && controls_enabled;
    // Windows supplies absolute coordinates and its own cursor in native mouse mode.
    set_system_cursor_hidden(state, state.xbox && owns_pointer && !state.cursor_control_failed &&
                                   state.overlay.cursor_ready() && (!state.physical_mouse || state.mouse_device));
    m.game_input_events = queue->delivered;
}

}
#endif
