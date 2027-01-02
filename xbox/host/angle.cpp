/* EGL/D3D11 presentation for the translated guest. SPDX-License-Identifier: GPL-2.0-only */
#define NOMINMAX
#include "host.h"
#include "angle_surface.h"
#include "game_surface_input.h"
#include "startup_artwork.h"
#include <algorithm>
#include <gamingdeviceinformation.h>

namespace {

bool is_series_x()
{
    GAMING_DEVICE_MODEL_INFORMATION model{};
    const HRESULT result = GetGamingDeviceModelInformation(&model);
    if (FAILED(result)) {
        xbox_log("Xbox device model: 0x%08x", static_cast<unsigned>(result));
        return false;
    }
    return model.deviceId == GAMING_DEVICE_DEVICE_ID_XBOX_SERIES_X ||
           model.deviceId == GAMING_DEVICE_DEVICE_ID_XBOX_SERIES_X_DEVKIT;
}

void launch_system_uri(const winrt::Windows::Foundation::Uri &uri)
{
    using winrt::Windows::System::Launcher;
    try {
        const auto window = CoreWindow::GetForCurrentThread();
        if (!window || !window.Visible()) return;
        Launcher::LaunchUriAsync(uri).Completed([](const auto &operation, auto status) {
            try {
                if (status != winrt::Windows::Foundation::AsyncStatus::Canceled && !operation.GetResults())
                    xbox_log("game web link: browser request declined");
            } catch (const winrt::hresult_error &error) {
                xbox_log("game web link result: 0x%08x", static_cast<unsigned>(error.code().value));
            }
        });
    } catch (const winrt::hresult_error &error) {
        xbox_log("game web link: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

void launch_game_web_link(const winrt::Windows::Foundation::Uri &uri)
{
    using winrt::Windows::Foundation::Uri;
    using namespace winrt::Windows::System;
    try {
        const auto window = CoreWindow::GetForCurrentThread();
        if (!window || !window.Visible()) return;
        const auto dispatcher = window.Dispatcher();
        const Uri edge(L"microsoft-edge:" + std::wstring(uri.AbsoluteUri()));
        Launcher::QueryUriSupportAsync(edge, LaunchQuerySupportType::Uri).Completed(
            [dispatcher, uri, edge](const auto &query, auto status) {
                Uri target = uri;
                try {
                    if (status == winrt::Windows::Foundation::AsyncStatus::Completed &&
                        query.GetResults() == LaunchQuerySupportStatus::Available) target = edge;
                    dispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
                        [target] { launch_system_uri(target); });
                } catch (const winrt::hresult_error &error) {
                    xbox_log("game web link dispatch: 0x%08x", static_cast<unsigned>(error.code().value));
                }
            });
    } catch (const winrt::hresult_error &) {
        launch_system_uri(uri);
    }
}

int game_web_link(void *context, const char *url, int launch)
{
    auto &state = *static_cast<GameSurface *>(context);
    if (!url || !*url || strnlen_s(url, 4096) == 4096) return 0;
    try {
        const winrt::Windows::Foundation::Uri uri(winrt::to_hstring(url));
        const auto scheme = uri.SchemeName();
        if ((scheme != L"http" && scheme != L"https") || uri.Host().empty() ||
            !uri.UserName().empty() || !uri.Password().empty()) return 0;
        if (!launch) return 1;
        if (!state.core_window) return 0;
        state.core_window.Dispatcher().RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
            [uri] { launch_game_web_link(uri); });
        return 1;
    } catch (const winrt::hresult_error &error) {
        if (launch) xbox_log("game web link request: 0x%08x", static_cast<unsigned>(error.code().value));
        return 0;
    }
}

void publish_step(void *context, const char *step, unsigned long long obb_bytes_read)
{
    auto &state = *static_cast<GameSurface *>(context);
    state.metrics->boot_launch_step = step;
    state.metrics->boot_obb_bytes_read = obb_bytes_read;
    xbox_log("game lifecycle: %s", step);
    xbox_report(state.metrics);
}

bool draw_inline_in_scene(void *context, const game_menu_inline_glyph *glyphs, unsigned count)
{
    auto &state = *static_cast<GameSurface *>(context);
    return state.overlay.draw_inline_in_scene(glyphs, count, state.egl.width, state.egl.height);
}

void capture_menu_frame(void *context, const game_menu_view *view, uint64_t selected, int)
{
    auto &state = *static_cast<GameSurface *>(context);
    state.menu_view = *view;
    state.menu_selected = selected;
    state.metrics->boot_screen = view->screen;
}

void log_frame_performance(GameSurface &state)
{
    auto &stats = state.performance;
    if (!stats.frames) return;
    const auto &worst = stats.worst;
    const auto &guest = worst.guest;
    const auto &assets = state.last_guest_timing;
    const auto duration = state.last_frame_end - stats.started_us;
    xbox_log("game performance: target=%u fps actual=%.1f frames=%u late=%u window_ms=%.1f "
             "surface=%dx%d memory_mb=%llu/%llu obb_kib=%.1f obb_read_ms=%.1f decompress_ms=%.1f "
             "worst_frame=%u screen=%s frame_ms=%.2f interframe_ms=%.2f input_ms=%.2f queue_ms=%.2f draw_ms=%.2f "
             "capture_ms=%.2f overlay_ms=%.2f swap_ms=%.2f report_ms=%.2f window_pump_ms=%.2f "
             "worst_obb_kib=%.1f worst_obb_read_ms=%.2f worst_decompress_ms=%.2f "
             "native_draw_ms=%.2f draw_lock_ms=%.2f",
             state.target_fps, stats.frames * 1000000.0 / duration, stats.frames, stats.late, duration / 1000.0,
             state.egl.width, state.egl.height, state.metrics->mem_usage / (1024 * 1024),
             state.metrics->mem_limit / (1024 * 1024),
             (assets.obb_bytes_read - stats.assets_at_start.obb_bytes_read) / 1024.0,
             (assets.obb_read_us - stats.assets_at_start.obb_read_us) / 1000.0,
             (assets.decompress_us - stats.assets_at_start.decompress_us) / 1000.0,
             worst.frame, worst.screen, worst.frame_us / 1000.0, worst.interframe_us / 1000.0, guest.input_us / 1000.0,
             guest.queue_us / 1000.0, guest.draw_us / 1000.0, guest.capture_us / 1000.0,
             worst.overlay_us / 1000.0, worst.swap_us / 1000.0, worst.report_us / 1000.0, worst.window_us / 1000.0,
             guest.obb_bytes_read / 1024.0, guest.obb_read_us / 1000.0, guest.decompress_us / 1000.0,
             guest.native_draw_us / 1000.0, guest.draw_lock_us / 1000.0);
    stats = {};
}

void sample_frame_performance(GameSurface &state, GameFrameSample sample, unsigned long long finished)
{
    auto &stats = state.performance;
    if (!stats.frames) {
        stats.started_us = state.last_frame_end;
        stats.assets_at_start = state.last_guest_timing;
    }
    sample.frame_us = finished - state.last_frame_end;
    sample.interframe_us = sample.guest.started_us - state.last_frame_end;
    ++stats.frames;
    // Allow for refresh-rate and scheduler jitter while counting missed refreshes.
    if (sample.frame_us * state.target_fps > 1400000) ++stats.late;
    if (sample.frame_us >= stats.worst.frame_us) {
        stats.worst = sample;
        stats.worst.guest.obb_bytes_read -= state.last_guest_timing.obb_bytes_read;
        stats.worst.guest.obb_read_us -= state.last_guest_timing.obb_read_us;
        stats.worst.guest.decompress_us -= state.last_guest_timing.decompress_us;
    }
    state.last_frame_end = finished;
    state.last_guest_timing = sample.guest;
    if (finished - stats.started_us >= 5000000) log_frame_performance(state);
}

int present_game_frame(void *context, unsigned frames_drawn, unsigned target_fps, const game_frame_timing *timing)
{
    auto &state = *static_cast<GameSurface *>(context);
    auto &m = *state.metrics;
    m.boot_frames_drawn = frames_drawn;
    m.boot_obb_bytes_read = timing->obb_bytes_read;
    const auto overlay_start = xbox_now_us();
    if (state.target_fps != target_fps) {
        log_frame_performance(state);
        state.last_frame_end = 0;
        state.target_fps = target_fps;
        // Present every other refresh for the 30 FPS mode on the Xbox's 60 Hz surface.
        if (state.egl.swap_interval && !state.egl.swap_interval(state.egl.display, target_fps == 30 ? 2 : 1))
            xbox_log("game frame rate: swap interval rejected for %u FPS (EGL 0x%x)",
                     target_fps, state.egl.get_error());
    }
    const double overlay_time = overlay_start / 1000000.0;
    const auto action = state.overlay.update_announcements(state.menu_view, overlay_time);
    if (!action.empty() && accepts_pointer_input(state)) {
        const auto url = winrt::to_string(action);
        game_web_link(context, url.c_str(), 1);
    }
    const bool cursor = accepts_pointer_input(state) && state.system_cursor_hidden && state.mouse_visible;
    state.overlay.draw(state.menu_view, state.menu_selected, cursor,
                       pointer_pixel(state.mouse_position.X, state.egl.width),
                       pointer_pixel(state.mouse_position.Y, state.egl.height),
                       overlay_time, state.egl.width, state.egl.height);
    const auto swap_start = xbox_now_us();
    if (!state.egl.swap(state.egl.display, state.egl.surface)) {
        m.angle_egl_error = state.egl.get_error();
        m.angle_step = "present game frame";
        xbox_log("game present failed: frame=%u screen=%s EGL=0x%x", frames_drawn,
                 m.boot_screen ? m.boot_screen : "unknown", static_cast<unsigned>(m.angle_egl_error));
        return -1;
    }
    const auto report_start = xbox_now_us();
    m.angle_presented = 1;
    ++m.boot_frames_presented;
    if (m.boot_frames_presented == 1 || m.boot_frames_presented % 120 == 0) {
        xbox_memory_numbers(&m.mem_usage, &m.mem_limit);
        xbox_report(&m);
    }
    const auto window_start = xbox_now_us();
    const int next = state.pump_window(state.window_context);
    const auto finished = xbox_now_us();
    if (state.last_frame_end) {
        sample_frame_performance(state, {*timing, 0, 0, swap_start - overlay_start, report_start - swap_start,
                                         window_start - report_start, finished - window_start, frames_drawn,
                                         m.boot_screen ? m.boot_screen : "unknown"}, finished);
    } else {
        state.last_frame_end = finished;
        state.last_guest_timing = *timing;
    }
    return next;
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

void xbox_angle_run(void *window, xbox_metrics *m, int (*pump_window)(void *), void *window_context,
                      bool diagnostics)
{
    const auto started = xbox_now_us();
    HMODULE egl = LoadPackagedLibrary(L"libEGL.dll", 0);
    HMODULE gles = egl ? LoadPackagedLibrary(L"libGLESv2.dll", 0) : nullptr;
    if (!gles) {
        m->angle_step = "load ANGLE";
        m->angle_load_error = GetLastError();
        if (egl) FreeLibrary(egl);
        if (diagnostics) xbox_guest_image_probe(m, nullptr, nullptr, nullptr, nullptr, nullptr);
        return;
    }
    m->angle_loaded = 1;

    /* Only one DXGI flip-model swapchain can own the CoreWindow. */
    if (diagnostics) xbox_render_destroy();
    GameSurface state = {{}, m, pump_window, window_context,
                         static_cast<ABI::Windows::UI::Core::ICoreWindow *>(window)};
    using namespace winrt::Windows::UI::Core;
    CoreWindow core_window{nullptr};
    CoreWindow::Activated_revoker activation;
    winrt::Windows::Foundation::Collections::PropertySet native_window{nullptr};
    int render_width = m->display_width;
    int render_height = m->display_height;
    try {
        core_window = CoreWindow::GetForCurrentThread();
        if (render_width > 0 && render_height > 0) {
            constexpr int max_width = 2560, max_height = 1440;
            if (!diagnostics && (render_width > max_width || render_height > max_height) && is_series_x()) {
                // ANGLE stretches the swap chain to the CoreWindow at presentation.
                const double scale = std::min(static_cast<double>(max_width) / render_width,
                                              static_cast<double>(max_height) / render_height);
                render_width = static_cast<int>(render_width * scale + 0.5);
                render_height = static_cast<int>(render_height * scale + 0.5);
                xbox_log("ANGLE: targeting %dx%d for %dx%d display", render_width, render_height,
                         m->display_width, m->display_height);
            }
            const winrt::Windows::Foundation::Collections::PropertySet properties;
            properties.Insert(L"EGLNativeWindowTypeProperty", core_window);
            properties.Insert(L"EGLRenderSurfaceSizeProperty", winrt::box_value(winrt::Windows::Foundation::Size{
                static_cast<float>(render_width), static_cast<float>(render_height)}));
            native_window = properties;
        }
    } catch (const winrt::hresult_error &error) {
        xbox_log("game window setup: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    bool ready = false;
    if (native_window) {
        ready = angle_surface_open(&state.egl, egl, winrt::get_abi(native_window), 0, 0) != 0;
        if (!ready) {
            xbox_log("ANGLE: %dx%d surface rejected with EGL error 0x%x", render_width, render_height,
                     state.egl.error);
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
        m->angle_presented = draw_startup_artwork(gles, state.egl);
        if (m->angle_presented)
            xbox_log("startup artwork: presented after %llu ms", (xbox_now_us() - started) / 1000);
        else
            xbox_log("startup artwork: could not present");
    }
    if (ready && (!state.overlay.open(gles) || !state.overlay.cursor_ready()))
        xbox_log("game mouse cursor: using the system pointer");
    try {
        if (core_window) {
            activation = core_window.Activated(winrt::auto_revoke,
                [&state](auto const &, auto const &args) {
                    const bool active = args.WindowActivationState() != CoreWindowActivationState::Deactivated;
                    if (state.window_active != active)
                        xbox_log("game window: %s", active ? "activated" : "deactivated");
                    if (state.window_active && !active) {
                        state.pause_requested = !state.metrics->game_keyboard && !state.keyboard.visible();
                        state.input_reset = true;
                        set_system_cursor_hidden(state, false);
                    }
                    state.window_active = active;
                });
            bind_external_input(state, core_window);
        }
    } catch (const winrt::hresult_error &error) {
        xbox_log("game input setup: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    xbox_log("ANGLE: %s, %dx%d, present=%d, EGL error=0x%x", m->angle_step,
               m->angle_width, m->angle_height, m->angle_presented, (unsigned)m->angle_egl_error);
    xbox_report(m);

    if (ready && m->angle_width > 8 && m->angle_height > 8 && pump_window(window_context))
        xbox_guest_image_probe(m, gles, &state, present_game_frame, publish_step,
                               poll_game_input, game_web_link, capture_menu_frame, state.overlay.inline_glyphs(), draw_inline_in_scene);
    else if (diagnostics)
        xbox_guest_image_probe(m, nullptr, nullptr, nullptr, nullptr, nullptr);

    log_frame_performance(state);
    xbox_report(m);
    set_system_cursor_hidden(state, false);
    angle_surface_close(&state.egl);
    FreeLibrary(gles);
    FreeLibrary(egl);
    if (diagnostics) {
        m->swapchain_ok = 0;
        m->d2d_ok = 0;
        xbox_render_create(window, m);
    }
}
