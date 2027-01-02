/* Xbox UWP entry point and startup view. SPDX-License-Identifier: GPL-2.0-only */
#define NOMINMAX
#include "host.h"

#include <roapi.h>
#include <activation.h>
#include <winstring.h>
#include <wrl.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <wrl/wrappers/corewrappers.h>
#include <windows.foundation.h>
#include <windows.applicationmodel.core.h>
#include <windows.ui.core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.Graphics.Display.Core.h>
#include <winrt/Windows.System.Profile.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Popups.h>
#include <winrt/Windows.UI.ViewManagement.h>

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;
using Microsoft::WRL::WinRtClassicComMix;
using Microsoft::WRL::Wrappers::HStringReference;

using ABI::Windows::ApplicationModel::Core::ICoreApplicationView;
using ABI::Windows::ApplicationModel::Core::IFrameworkView;
using ABI::Windows::ApplicationModel::Core::IFrameworkViewSource;
using ABI::Windows::UI::Core::ICoreDispatcher;
using ABI::Windows::UI::Core::ICoreWindow;
using ABI::Windows::UI::Core::CoreProcessEventsOption_ProcessAllIfPresent;

namespace {

volatile bool g_closed = false;
float g_seconds = 0.0f;

/* Boot trace: the first thing that runs, using nothing but kernel32, so a crash
 * before the CRT logger still leaves evidence in the package's temp folder.
 * (The console showed exactly that: a process that died with no log at all.) */
void boot_trace(const char *step)
{
    wchar_t dir[MAX_PATH];
    DWORD n = GetTempPathW((DWORD)_countof(dir), dir);
    if (n == 0 || n >= (DWORD)_countof(dir)) {
        dir[0] = L'.';
        dir[1] = 0;
    }
    wchar_t path[MAX_PATH];
    size_t i = 0;
    while (dir[i] && i + 20 < _countof(path)) { path[i] = dir[i]; i++; }
    const wchar_t *name = L"host-boot.txt";
    for (size_t j = 0; name[j] && i + 1 < _countof(path); ++j) path[i++] = name[j];
    path[i] = 0;

    /* The package temp folder does not exist until something creates it, so a
     * trace written before the first log would otherwise vanish silently. */
    wchar_t partial[MAX_PATH];
    size_t k = 0;
    for (size_t j = 0; dir[j] && k + 2 < _countof(partial); ++j) {
        partial[k++] = dir[j];
        if (dir[j] == L'\\') { partial[k] = 0; CreateDirectoryW(partial, nullptr); }
    }

    /* CreateFile2 is the AppContainer-legal open; CreateFileW is desktop only. */
    HANDLE h = CreateFile2(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_ALWAYS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER zero = {};
    SetFilePointerEx(h, zero, nullptr, FILE_END);
    DWORD written = 0;
    size_t len = 0;
    while (step[len]) len++;
    WriteFile(h, step, (DWORD)len, &written, nullptr);
    WriteFile(h, "\r\n", 2, &written, nullptr);
    CloseHandle(h);
}

void pump(ICoreDispatcher *dispatcher)
{
    if (dispatcher) dispatcher->ProcessEvents(CoreProcessEventsOption_ProcessAllIfPresent);
}

void read_xbox_display(xbox_metrics &m)
{
    using namespace winrt::Windows::Graphics::Display;
    try {
        if (const auto hdmi = Core::HdmiDisplayInformation::GetForCurrentView()) {
            if (const auto mode = hdmi.GetCurrentDisplayMode()) {
                m.display_width = static_cast<int>(mode.ResolutionWidthInRawPixels());
                m.display_height = static_cast<int>(mode.ResolutionHeightInRawPixels());
            }
        }
    } catch (const winrt::hresult_error &error) {
        xbox_log("HDMI display mode: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    if (m.display_width > 0 && m.display_height > 0) return;

    try {
        const auto display = DisplayInformation::GetForCurrentView();
        m.display_width = static_cast<int>(display.ScreenWidthInRawPixels());
        m.display_height = static_cast<int>(display.ScreenHeightInRawPixels());
    } catch (const winrt::hresult_error &error) {
        xbox_log("display resolution: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

winrt::Windows::UI::Popups::IUICommand wait_for_dialog(
    const winrt::Windows::UI::Popups::MessageDialog &dialog, ICoreDispatcher *dispatcher)
{
    using winrt::Windows::Foundation::AsyncStatus;
    const auto response = dialog.ShowAsync();
    while (!g_closed && response.Status() == AsyncStatus::Started) {
        pump(dispatcher);
        Sleep(10);
    }
    if (g_closed) {
        response.Cancel();
        return nullptr;
    }
    return response.GetResults();
}

bool confirm_app_mode(ICoreDispatcher *dispatcher, xbox_metrics &m)
{
    using namespace winrt::Windows::UI::Popups;
    try {
        const MessageDialog notice(
            L"Game Mode gives PvZ2 Reflourished more memory. In Dev Home, highlight the game, open View details, "
            L"set App type to Game, and start it again.", L"Running in App Mode");
        notice.Commands().Append(UICommand(L"Continue"));
        notice.Commands().Append(UICommand(L"Exit"));
        notice.DefaultCommandIndex(0);
        notice.CancelCommandIndex(1);
        m.boot_launch_step = "app mode warning";
        xbox_report(&m);
        const auto command = wait_for_dialog(notice, dispatcher);
        return command && command.Label() == L"Continue";
    } catch (const winrt::hresult_error &error) {
        xbox_log("App Mode warning: 0x%08x", static_cast<unsigned>(error.code().value));
        return !g_closed;
    }
}

void run_game(ICoreWindow *window, ICoreDispatcher *dispatcher, xbox_metrics &m,
              const winrt::Windows::Foundation::Rect &splash_bounds)
{
    using winrt::Windows::System::Profile::AnalyticsInfo;
    using namespace winrt::Windows::UI::ViewManagement;

    const auto start = xbox_now_us();
    bool xbox = false;
    try {
        xbox = AnalyticsInfo::VersionInfo().DeviceFamily() == L"Windows.Xbox";
        if (xbox) ApplicationView::GetForCurrentView().SetDesiredBoundsMode(ApplicationViewBoundsMode::UseCoreWindow);
    } catch (const winrt::hresult_error &error) {
        xbox_log("Xbox window bounds: 0x%08x", static_cast<unsigned>(error.code().value));
    }
    pump(dispatcher);
    ABI::Windows::Foundation::Rect window_bounds{};
    if (SUCCEEDED(window->get_Bounds(&window_bounds))) {
        m.splash_window_width = static_cast<int>(window_bounds.Width);
        m.splash_window_height = static_cast<int>(window_bounds.Height);
    }
    m.splash_width = static_cast<int>(splash_bounds.Width);
    m.splash_height = static_cast<int>(splash_bounds.Height);
    if (xbox) read_xbox_display(m);
    xbox_memory_numbers(&m.mem_usage, &m.mem_limit);
    /* Xbox App Mode has a 1 GiB budget. Game Mode receives substantially more. */
    if (xbox && m.mem_limit && m.mem_limit < (2ull << 30) && !confirm_app_mode(dispatcher, m)) return;
    if (g_closed) return;
    m.boot_launch_step = "booting game";
    xbox_angle_run(window, &m, [](void *context) -> int {
        pump(static_cast<ICoreDispatcher *>(context));
        return !g_closed;
    }, dispatcher, false);
    m.run_ms = static_cast<unsigned>((xbox_now_us() - start) / 1000);
    xbox_report(&m);

    if (g_closed) return;
    try {
        const winrt::Windows::UI::Popups::MessageDialog notice(
            L"Try opening the game again from Dev Home.",
            m.boot_frames_presented ? L"PvZ2 Reflourished stopped" : L"PvZ2 Reflourished could not start");
        wait_for_dialog(notice, dispatcher);
    } catch (const winrt::hresult_error &error) {
        xbox_log("game exit dialog: 0x%08x", static_cast<unsigned>(error.code().value));
    }
}

bool window_size(ICoreWindow *window, int *width, int *height)
{
    ABI::Windows::Foundation::Rect bounds = {};
    if (!window || FAILED(window->get_Bounds(&bounds)) || bounds.Width < 64 || bounds.Height < 64)
        return false;
    *width = (int)bounds.Width;
    *height = (int)bounds.Height;
    return true;
}

void sync_render_size(ICoreWindow *window, xbox_metrics *m)
{
    int width, height;
    if (window_size(window, &width, &height))
        xbox_render_resize(width, height, m);
}

struct frame_stats {
    double fps;
    double p50_ms;
    double p99_ms;
};

double percentile(const double *sorted, int n, double p)
{
    if (n <= 0) return 0.0;
    int i = (int)floor(p * (double)(n - 1) + 0.5);
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return sorted[i];
}

/* Runs `frames` frames, returns the rate and the frame-time percentiles. */
frame_stats measure(ICoreWindow *window, ICoreDispatcher *dispatcher, xbox_metrics *m,
                    int frames, int vsync)
{
    static double times[600];
    if (frames > (int)_countof(times)) frames = (int)_countof(times);

    unsigned long long start = xbox_now_us();
    unsigned long long last = start;

    for (int i = 0; i < frames; i++) {
        pump(dispatcher);
        sync_render_size(window, m);
        xbox_render_frame(g_seconds, m, "measuring...");
        if (xbox_render_present(vsync) < 0) break;

        unsigned long long now = xbox_now_us();
        double dt = (double)(now - last) / 1000.0;
        last = now;
        times[i] = dt;
        g_seconds += (float)(dt / 1000.0);
        m->frames++;

        xbox_pad pad;
        if (xbox_pad_poll_diagnostic(&pad)) {
            m->pad_connected = 1;
            m->pad_buttons = pad.buttons;
            m->pad_samples++;
        }
    }

    double elapsed = (double)(xbox_now_us() - start) / 1e6;

    frame_stats s = {};
    s.fps = elapsed > 0.0 ? (double)frames / elapsed : 0.0;
    std::sort(times, times + frames);
    s.p50_ms = percentile(times, frames, 0.50);
    s.p99_ms = percentile(times, frames, 0.99);
    return s;
}

} /* namespace */

class XboxView : public RuntimeClass<RuntimeClassFlags<WinRtClassicComMix>, IFrameworkView>
{
public:
    HRESULT STDMETHODCALLTYPE Initialize(ICoreApplicationView *view) override
    {
        try {
            using winrt::Windows::ApplicationModel::Core::CoreApplicationView;
            CoreApplicationView app_view{nullptr};
            winrt::copy_from_abi(app_view, view);
            activated_ = app_view.Activated(winrt::auto_revoke, [this](auto const &, auto const &args) {
                try {
                    if (const auto splash = args.SplashScreen()) splash_bounds_ = splash.ImageLocation();
                } catch (const winrt::hresult_error &) {
                    // Some Xbox activation paths do not expose splash geometry.
                }
            });
        } catch (const winrt::hresult_error &) {
            // Launch can continue without splash geometry.
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE SetWindow(ICoreWindow *window) override
    {
        window_ = window;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Load(HSTRING) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE Uninitialize() override { return S_OK; }

    HRESULT STDMETHODCALLTYPE Run() override
    {
        if (window_) window_->Activate();
        xbox_log_start();
        boot_trace("10 view Run()");
        xbox_net_start();
        xbox_metrics m = {};
        xbox_identity(&m);
        xbox_log("== Xbox host start: app %s family %s ==",
                   xbox_utf8(m.app_version[0] ? m.app_version : L"?"),
                   xbox_utf8(m.family[0] ? m.family : L"-"));

        using winrt::Windows::ApplicationModel::Core::CoreApplication;
        CoreApplication::Suspending_revoker suspending;
        CoreApplication::Resuming_revoker resuming;
        try {
            suspending = CoreApplication::Suspending(winrt::auto_revoke, [](auto const &, auto const &) {
                xbox_log("Xbox application: suspending");
            });
            resuming = CoreApplication::Resuming(winrt::auto_revoke, [](auto const &, auto const &) {
                xbox_log("Xbox application: resumed");
            });
        } catch (const winrt::hresult_error &error) {
            xbox_log("Xbox application lifecycle events: 0x%08x", static_cast<unsigned>(error.code().value));
        }

        ComPtr<ICoreDispatcher> dispatcher;
        winrt::Windows::UI::Core::CoreWindow::Closed_revoker closed;
        if (window_) {
            window_->get_Dispatcher(dispatcher.GetAddressOf());
            if (const auto core = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread()) {
                closed = core.Closed(winrt::auto_revoke, [](auto const &, auto const &) { g_closed = true; });
            }
            if (xbox_game_packaged()) {
                run_game(window_.Get(), dispatcher.Get(), m, splash_bounds_);
                return S_OK;
            }
        } else {
            xbox_log("window: none was given to the view");
        }

        xbox_load_probe_dll(&m);
        xbox_check_modules(&m);
        xbox_report(&m);

        /* Gate 3 needs a device; when there is none the other gates still run. */
        if (window_ && m.has_d3d11 && m.has_dxgi) {
            pump(dispatcher.Get());
            m.width = 1280;
            m.height = 720;
            window_size(window_.Get(), &m.width, &m.height);
            xbox_render_create(window_.Get(), &m);
        } else {
            xbox_log("present: skipped, d3d11/dxgi not available on this system");
        }
        xbox_report(&m);

        frame_stats warm = measure(window_.Get(), dispatcher.Get(), &m, 30, 1);
        (void)warm;

        frame_stats vsync = measure(window_.Get(), dispatcher.Get(), &m, 240, 1);
        m.fps_vsync = vsync.fps;
        m.ms_p50 = vsync.p50_ms;
        m.ms_p99 = vsync.p99_ms;
        xbox_log("present: vsync %.2f fps, p50 %.2f ms, p99 %.2f ms", vsync.fps, vsync.p50_ms, vsync.p99_ms);

        frame_stats free_run = measure(window_.Get(), dispatcher.Get(), &m, 240, 0);
        m.fps_free = free_run.fps;
        xbox_log("present: unthrottled %.2f fps", free_run.fps);

        m.run_ms = (unsigned int)(xbox_now_us() / 1000);   /* UWP: adjusted below */
        xbox_report(&m);

        xbox_memory_probe(&m, false);
        xbox_report(&m);
        xbox_log("== Xbox diagnostics complete: %s ==", m.dll_called ? "GATE PASS" : "GATE FAIL");

        /* Phase 1's first question, answered after everything else is published so
         * a fault here cannot cost us the reports above. */
        xbox_guest_probe(&m);
        xbox_report(&m);
        xbox_codegen_probe(&m);
        xbox_report(&m);
        xbox_log("== codegen probe complete ==");

        /* The translated image, last of all: it is the largest thing the package carries, and
         * if the loader refuses it nothing above is affected. */
        xbox_aot_probe(&m);
        xbox_report(&m);
        xbox_log("== aot image probe complete ==");

        /* And then the point of all of it: translated code actually running. */
        xbox_exec_probe(&m);
        xbox_report(&m);
        xbox_log("== exec probe complete ==");

        /* The real guest: its four libraries' memory, the translated image, and the host's
         * side of the calls they make. Largest first, since it is the one that needs room. */
        xbox_render_frame(g_seconds, &m, "Checking translated game startup...");
        xbox_render_present(1);
        if (window_) {
            xbox_angle_run(window_.Get(), &m, [](void *context) -> int {
                pump(static_cast<ICoreDispatcher *>(context));
                return !g_closed;
            }, dispatcher.Get(), true);
        } else {
            xbox_guest_image_probe(&m, nullptr, nullptr, nullptr, nullptr, nullptr);
        }
        if (!m.gi_loaded) xbox_memory_probe(&m, true);
        m.probe_ms = (unsigned int)(xbox_now_us() / 1000);
        xbox_report(&m);
        xbox_log("== guest image probe complete ==");

        /* Stay up: the screenshot is the human-readable copy of the report. */
        while (!g_closed) {
            pump(dispatcher.Get());
            sync_render_size(window_.Get(), &m);
            char status[512];
            if (m.boot_launch_step) {
                snprintf(status, sizeof status, "%s\n%s%s%s",
                         m.boot_game_initialized ? "Native game initialization complete" : "Native game initialization stopped",
                         m.boot_fault ? m.boot_launch_step : "Launch callback complete",
                         m.boot_detail[0] ? "\n" : "", m.boot_detail);
            } else {
                snprintf(status, sizeof status, "%s", m.boot_attempted ?
                         "Native startup stopped before game initialization" : "Host diagnostics complete");
            }
            xbox_render_frame(g_seconds, &m, status);
            if (xbox_render_present(1) < 0) break;
            g_seconds += 1.0f / 60.0f;

            xbox_pad pad;
            if (xbox_pad_poll_diagnostic(&pad)) {
                m.pad_connected = 1;
                m.pad_buttons = pad.buttons;
            }
        }

        xbox_log("== Xbox host exit ==");
        xbox_render_destroy();
        return S_OK;
    }

private:
    ComPtr<ICoreWindow> window_;
    winrt::Windows::Foundation::Rect splash_bounds_{};
    winrt::Windows::ApplicationModel::Core::CoreApplicationView::Activated_revoker activated_;
};

class XboxViewSource
    : public RuntimeClass<RuntimeClassFlags<WinRtClassicComMix>, IFrameworkViewSource>
{
public:
    HRESULT STDMETHODCALLTYPE CreateView(IFrameworkView **view) override
    {
        if (!view) return E_POINTER;
        ComPtr<XboxView> made = Make<XboxView>();
        if (!made) return E_OUTOFMEMORY;
        *view = made.Detach();
        return S_OK;
    }
};

/* The shell activates the app by its manifest EntryPoint, so the class has to be
 * a real activatable class: the manifest registers it as an in-process server
 * pointing at this exe, and this is the factory that registration resolves to.
 * Without it, ActivateApplication fails with "failed to launch" and wWinMain is
 * never reached - which is exactly what the console reported the first time. */
class XboxAppFactory
    : public RuntimeClass<RuntimeClassFlags<WinRtClassicComMix>,
                          ::IActivationFactory>
{
public:
    HRESULT STDMETHODCALLTYPE ActivateInstance(IInspectable **instance) override
    {
        if (!instance) return E_POINTER;
        *instance = nullptr;
        ComPtr<IFrameworkViewSource> source = Make<XboxViewSource>();
        if (!source) return E_OUTOFMEMORY;
        return source->QueryInterface(IID_PPV_ARGS(instance));
    }
};

extern "C" __declspec(dllexport) HRESULT WINAPI
DllGetActivationFactory(HSTRING classId, ::IActivationFactory **factory)
{
    if (!factory) return E_POINTER;
    *factory = nullptr;
    /* Which name the shell asks for is worth knowing; it also documents the
     * manifest's ActivatableClassId. */
    const wchar_t *name = WindowsGetStringRawBuffer(classId, nullptr);
    xbox_log("DllGetActivationFactory: \"%s\"", xbox_utf8(name ? name : L"<null>"));
    if (!name || wcscmp(name, L"PvZ2Reflourished.App") != 0) return CLASS_E_CLASSNOTAVAILABLE;
    ComPtr<XboxAppFactory> made = Make<XboxAppFactory>();
    if (!made) return E_OUTOFMEMORY;
    return made->QueryInterface(IID_PPV_ARGS(factory));
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    /* Nothing but the runtime and CoreApplication::Run happens here: the framework
     * sets up the app's activation context before it calls into the view, and the
     * reference probe that runs on this console does exactly this. Touching WinRT
     * before Run is the difference between "black screen, back to the dashboard"
     * and an app that starts. */
    boot_trace("01 wWinMain");

    /* Multithreaded: no XAML owns this thread, and D3D work is ours. */
    Microsoft::WRL::Wrappers::RoInitializeWrapper initialize(RO_INIT_MULTITHREADED);
    if (FAILED(initialize)) {
        boot_trace("02 RoInitialize FAILED");
        return 1;
    }
    boot_trace("02 RoInitialize ok");

    ComPtr<ABI::Windows::ApplicationModel::Core::ICoreApplication> app;
    HRESULT hr = RoGetActivationFactory(
        HStringReference(RuntimeClass_Windows_ApplicationModel_Core_CoreApplication).Get(),
        IID_PPV_ARGS(&app));
    if (FAILED(hr) || !app) {
        boot_trace("03 CoreApplication activation FAILED");
        return 2;
    }
    boot_trace("03 CoreApplication bound");

    ComPtr<IFrameworkViewSource> source = Make<XboxViewSource>();
    boot_trace("06 view source made");
    hr = app->Run(source.Get());
    boot_trace("07 Run returned");
    xbox_log("CoreApplication::Run returned 0x%08lx", (unsigned long)hr);
    return (int)hr;
}




