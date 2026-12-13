/* EGL/D3D11 presentation for the translated guest. SPDX-License-Identifier: MIT */
#define NOMINMAX
#include "host.h"
#include "angle_surface.h"
#include "game_surface_input.h"

namespace {

void publish_step(void *context, const char *step, unsigned long long obb_bytes_read)
{
    auto &state = *static_cast<GameSurface *>(context);
    state.metrics->boot_launch_step = step;
    state.metrics->boot_obb_bytes_read = obb_bytes_read;
    phase0_log("game lifecycle: %s", step);
    phase0_report(state.metrics);
}

int present_game_frame(void *context, unsigned frames_drawn)
{
    auto &state = *static_cast<GameSurface *>(context);
    auto &m = *state.metrics;
    m.boot_frames_drawn = frames_drawn;
    state.overlay.draw(state.egl.width, state.egl.height, state.controller);
    if (!state.egl.swap(state.egl.display, state.egl.surface)) {
        m.angle_egl_error = state.egl.get_error();
        m.angle_step = "present game frame";
        return -1;
    }
    m.angle_presented = 1;
    ++m.boot_frames_presented;
    if (m.boot_frames_presented == 1 || m.boot_frames_presented % 120 == 0) {
        phase0_memory_numbers(&m.mem_usage, &m.mem_limit);
        phase0_report(&m);
    }
    return state.pump_window(state.window_context);
}

void check_clear(GameSurface &state, HMODULE gles)
{
    auto &m = *state.metrics;
    auto clear_color = reinterpret_cast<void (WINAPI *)(float, float, float, float)>(GetProcAddress(gles, "glClearColor"));
    auto clear = reinterpret_cast<void (WINAPI *)(unsigned)>(GetProcAddress(gles, "glClear"));
    auto read_pixels = reinterpret_cast<void (WINAPI *)(int, int, int, int, unsigned, unsigned, void *)>(
        GetProcAddress(gles, "glReadPixels"));
    m.angle_step = "clear and read back surface";
    if (!clear_color || !clear || !read_pixels) return;
    clear_color(1.0f, 0.0f, 1.0f, 1.0f);
    clear(0x4000); /* GL_COLOR_BUFFER_BIT */
    unsigned char rgba[4] = {};
    read_pixels(0, 0, 1, 1, 0x1908, 0x1401, rgba); /* GL_RGBA, GL_UNSIGNED_BYTE */
    if (rgba[0] != 255 || rgba[1] != 0 || rgba[2] != 255 || rgba[3] != 255) return;
    m.angle_step = "present cleared surface";
    m.angle_presented = state.egl.swap(state.egl.display, state.egl.surface) != 0;
    if (!m.angle_presented) m.angle_egl_error = state.egl.get_error();
}

} /* namespace */

void phase0_angle_run(void *window, phase0_metrics *m, int (*pump_window)(void *), void *window_context,
                      bool diagnostics)
{
    HMODULE egl = LoadPackagedLibrary(L"libEGL.dll", 0);
    HMODULE gles = egl ? LoadPackagedLibrary(L"libGLESv2.dll", 0) : nullptr;
    if (!gles) {
        m->angle_step = "load ANGLE";
        m->angle_load_error = GetLastError();
        if (egl) FreeLibrary(egl);
        if (diagnostics) phase0_guest_image_probe(m, nullptr, nullptr, nullptr, nullptr, nullptr);
        return;
    }
    m->angle_loaded = 1;

    /* Only one DXGI flip-model swapchain can own the CoreWindow. */
    if (diagnostics) phase0_render_destroy();
    GameSurface state = {{}, m, pump_window, window_context,
                         static_cast<ABI::Windows::UI::Core::ICoreWindow *>(window), game_overlay::Overlay(gles)};
    load_controller_settings(state.controller.settings);
    using namespace winrt::Windows::UI::Core;
    CoreWindow::Activated_revoker activation;
    winrt::Windows::Foundation::Collections::PropertySet native_window{nullptr};
    try {
        const auto core_window = CoreWindow::GetForCurrentThread();
        activation = core_window.Activated(winrt::auto_revoke,
            [&state](auto const &, auto const &args) {
                state.window_active = args.WindowActivationState() != CoreWindowActivationState::Deactivated;
            });
        bind_external_input(state, core_window);
        if (m->display_width > 0 && m->display_height > 0) {
            const winrt::Windows::Foundation::Collections::PropertySet properties;
            properties.Insert(L"EGLNativeWindowTypeProperty", core_window);
            properties.Insert(L"EGLRenderSurfaceSizeProperty", winrt::box_value(winrt::Windows::Foundation::Size{
                static_cast<float>(m->display_width), static_cast<float>(m->display_height)}));
            native_window = properties;
        }
    } catch (const winrt::hresult_error &error) {
        phase0_log("game window setup: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    bool ready = false;
    if (native_window) {
        ready = angle_surface_open(&state.egl, egl, winrt::get_abi(native_window), 0, 0) != 0;
        if (!ready) {
            phase0_log("ANGLE: display-sized surface rejected with EGL error 0x%x", state.egl.error);
            state.egl = {};
        }
    }
    if (!ready) ready = angle_surface_open(&state.egl, egl, window, 0, 0) != 0;
    m->angle_step = state.egl.step;
    m->angle_egl_error = state.egl.error;
    m->angle_width = state.egl.width;
    m->angle_height = state.egl.height;
    if (ready && diagnostics) check_clear(state, gles);
    if (ready && !diagnostics) {
        m->width = m->angle_width;
        m->height = m->angle_height;
        m->device_ok = m->swapchain_ok = 1;
    }
    phase0_log("ANGLE: %s, %dx%d, present=%d, EGL error=0x%x", m->angle_step,
               m->angle_width, m->angle_height, m->angle_presented, (unsigned)m->angle_egl_error);
    phase0_report(m);

    if (ready && m->angle_width > 8 && m->angle_height > 8)
        phase0_guest_image_probe(m, gles, &state, present_game_frame, publish_step, poll_game_input);
    else if (diagnostics)
        phase0_guest_image_probe(m, nullptr, nullptr, nullptr, nullptr, nullptr);

    phase0_report(m);
    if (state.vibration.low || state.vibration.high) phase0_pad_vibrate_at(state.vibration_device, 0, 0);
    angle_surface_close(&state.egl);
    FreeLibrary(gles);
    FreeLibrary(egl);
    if (diagnostics) {
        m->swapchain_ok = 0;
        m->d2d_ok = 0;
        phase0_render_create(window, m);
    }
}
