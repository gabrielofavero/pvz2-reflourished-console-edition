/* Shared Xbox host interfaces for game startup, rendering, input, and diagnostics.
 * SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_XBOX_HOST_H
#define PVZ2_XBOX_HOST_H

#include <windows.h>
#include <stdint.h>
#include "game_frame_timing.h"
#include "game_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- pad ---------------------------------------------------------------- */
enum {
    XBOX_PAD_MENU   = 1u << 0,
    XBOX_PAD_VIEW   = 1u << 1,
    XBOX_PAD_A      = 1u << 2,
    XBOX_PAD_B      = 1u << 3,
    XBOX_PAD_X      = 1u << 4,
    XBOX_PAD_Y      = 1u << 5,
    XBOX_PAD_UP     = 1u << 6,
    XBOX_PAD_DOWN   = 1u << 7,
    XBOX_PAD_LEFT   = 1u << 8,
    XBOX_PAD_RIGHT  = 1u << 9,
    XBOX_PAD_LB     = 1u << 10,
    XBOX_PAD_RB     = 1u << 11,
    XBOX_PAD_LS     = 1u << 12,
    XBOX_PAD_RS     = 1u << 13,
};

typedef struct xbox_pad {
    uint32_t buttons;
    float lx, ly, rx, ry;
    float lt, rt;
    uint64_t device, stamp;
    double time;
    bool readable, active;
} xbox_pad;

typedef struct xbox_pad_roster {
    const xbox_pad *pads;
    unsigned count;
} xbox_pad_roster;

/* ---- results ------------------------------------------------------------ */
typedef struct xbox_metrics {
    /* gate 1: packaged code runs */
    int dll_loaded;          /* 1 when LoadPackagedLibrary succeeded */
    int dll_called;          /* 1 when its export returned the expected value */
    int dll_value;
    char dll_build[64];      /* a string read out of the DLL's .rdata */
    char dll_via[16];        /* "packaged", "loadlibrary" or "none" */

    /* gate 2: memory */
    unsigned long long mem_usage;    /* MemoryManager::AppMemoryUsage */
    unsigned long long mem_limit;    /* MemoryManager::AppMemoryUsageLimit (0 = unknown) */
    unsigned long long mem_ceiling;  /* bytes committed and touched by the probe */
    int mem_ceiling_complete;        /* 1 when the probe ran, 0 when skipped */

    /* gate 3: presentation */
    int device_ok;
    int feature_level;       /* D3D_FEATURE_LEVEL as an int, 0 when no device */
    int swapchain_ok;
    int width, height;       /* back buffer */
    int d2d_ok;
    double fps_vsync;
    double fps_free;
    double ms_p50, ms_p99;

    /* what this SystemOS actually ships (0 = the module is not there) */
    int has_d3d11;
    int has_dxgi;
    int has_d2d1;
    int has_dwrite;

    /* gate 4: input */
    int pad_connected;
    uint32_t pad_buttons;
    int pad_samples;         /* frames that saw a reading */
    unsigned pad_count;
    uint32_t pad_buttons_seen;
    uint64_t game_pad_device;
    int game_pad_enabled;
    unsigned game_input_events;
    int game_keyboard;
    int game_keyboard_visible;

    /* housekeeping */
    unsigned int frames;
    unsigned int run_ms;
    unsigned int probe_ms;            /* when the probe finished, from app start */
    wchar_t app_version[32];
    wchar_t family[128];

    /* Phase 1 prerequisite: can this process create and run code at run time?
     * "Sanctioned" is VirtualAllocFromApp + VirtualProtectFromApp; "rwx" is the
     * plain Win32 allocation desktop allows. A value other than -1 means the stub
     * ran and returned it. */
    int codegen_fromapp_alloc;
    int codegen_fromapp_exec;
    int codegen_fromapp_value;
    int codegen_rwx_alloc;
    int codegen_rwx_value;

    /* The Phase 1 seam: the guest image shipped in the package, initialised with
     * the host services and called back. */
    int guest_loaded;
    int guest_init;               /* 0 from the guest means it accepted the API */
    int guest_probe_value;
    int guest_probe_ok;
    unsigned long long guest_entry;
    char guest_via[16];
    char guest_build[64];

    /* The translated image: the module the build-time translator produced, loaded from the
     * package and asked for its descriptor. This is the part that cannot use a JIT, so it is
     * the part the console has to accept on its own terms. */
    int aot_loaded;
    int aot_ok;                   /* descriptor sane and its code inside the loaded image */
    unsigned int aot_abi;
    unsigned int aot_entries;
    unsigned long long aot_first_entry;
    int aot_fn_in_image;          /* the first translated function really lives in that module */
    char aot_via[16];

    /* Execution: a translated guest with nothing in it but arithmetic, called through the
     * descriptor. If these numbers come back right, translated code runs here. */
    int exec_loaded;
    int exec_ok;
    int exec_fault;               /* which call faulted, 0 for none */
    unsigned int exec_entries;
    int exec_mul3;                /* snx_probe_mul3(5) should be 22 */
    long long exec_add;           /* snx_probe_add(100000, 234000) should be 334000 */
    int exec_sum;                 /* snx_probe_sum(10) should be 45 */
    char exec_via[16];

    /* Guest memory: the probe's two globals, stored and loaded through translated code.
     * The answer decides how the real guest's four libraries get mapped — `cpu->mem` is a
     * flat base (mem = arena - base; the offset placement), or guest addresses must be real
     * host addresses (the image at its own base, mem = 0; the absolute placement). */
    int exec_mem_loaded;          /* 1 when snx_probe.img was read and its size matched */
    unsigned int exec_mem_span;   /* bytes the guest's address space occupies */
    int exec_mem_seed;            /* what .data held: 0x5a5a1234 */
    int exec_mem_put;             /* what the store returned */
    int exec_mem_get;             /* what a later call loaded */
    int exec_mem_fault;
    int exec_mem_ok;              /* the offset placement passed */
    int exec_mem_absolute;        /* 1 passed, 0 failed, -2 the address range was not free */

    /* The real guest: the game's four libraries at the runtime's addresses, their memory
     * image (relocations and host-call stubs in place), and calls that prove the pieces
     * meet. guard1/guard2 are libc++abi's once-guard answers (1, then 0), guard_word what
     * it wrote to guest memory, stub_value what stub 0 answered through the host. */
    int gi_loaded;
    int gi_ok;
    unsigned int gi_entries;
    unsigned int gi_span_mb;
    unsigned int gi_dispatch_mb;
    int gi_guard1, gi_guard2;
    unsigned long long gi_guard_word;
    int gi_stub_value;
    int gi_svc_calls, gi_svc_missing, gi_svc_first;
    int gi_hook_before, gi_hook_after, gi_hook_tramp;  /* 7, 9, 7: the hook self-test */
    int gi_hook_miss;
    int gi_fault;                 /* which call faulted, 0 for none */
    unsigned long long gi_miss_pc, gi_undef_pc;
    int boot_attempted, boot_jni_entered, boot_jni_version, boot_fault, boot_unhandled_svc;
    int boot_nimble_jni_version;
    const char *boot_service;
    unsigned boot_constructors;
    unsigned boot_natives_registered, boot_hooks_installed, boot_hooks_baked;
    unsigned boot_threads_started, boot_threads_exited;
    const char *boot_launch_step;
    unsigned boot_launch_natives;
    int boot_game_initialized, boot_will_finish;
    unsigned boot_frames_drawn, boot_frames_presented;
    unsigned long long boot_obb_bytes_read;
    char boot_detail[128];
    const char *angle_step;
    DWORD angle_load_error;
    int angle_loaded, angle_presented, angle_width, angle_height, angle_egl_error;
    int display_width, display_height;
    int boot_ok;
    unsigned long long boot_entry, boot_stop_pc, boot_worker_entry, boot_first_uninstalled_hook;
    unsigned long long boot_miss_pc, boot_undef_pc, boot_brk_pc;
    const char *boot_screen;
    int splash_width, splash_height, splash_window_width, splash_window_height;
} xbox_metrics;

/* ---- paths, log, report ------------------------------------------------- */
/* Creates/truncates host.log in LocalFolder; safe to call before anything else. */
void xbox_log_start(void);
void xbox_log(const char* fmt, ...);
const char* xbox_utf8(const wchar_t* in);
const wchar_t* xbox_local_folder(void);
/* Writes host-report.json beside the log. Call after each probe so a later
 * hang or kill still leaves the last known answer on disk. */
void xbox_report(const xbox_metrics* m);
/* The same report as text, for the channels that do not use a file. */
void xbox_report_text(const xbox_metrics* m, char* out, size_t cap);

/* The report channel that works on this console: a TCP listener the PC connects
 * to, since the portal cannot read our files and Direct2D is missing there. */
void xbox_net_start(void);
void xbox_net_publish(const char* text, size_t len);

/* ---- probes ------------------------------------------------------------- */
int  xbox_load_probe_dll(xbox_metrics* m);          /* gate 1 */
void xbox_memory_probe(xbox_metrics* m, bool measure_ceiling); /* gate 2 */
void xbox_memory_numbers(unsigned long long *usage, unsigned long long *limit);
xbox_pad_roster xbox_pad_poll(void);                /* valid until the next poll */
int  xbox_pad_poll_diagnostic(xbox_pad* out);        /* gate 4; 1 when a pad was read */
void xbox_identity(xbox_metrics* m);                /* package version and family */
/* Which graphics modules this SystemOS has. Every one of them is delay-loaded,
 * so the app starts and reports even when one is missing. */
void xbox_check_modules(xbox_metrics* m);
/* Runtime code generation, the question Phase 1 turns on. */
void xbox_codegen_probe(xbox_metrics* m);
/* Loads the guest image from the package and exercises the host API contract. */
void xbox_guest_probe(xbox_metrics* m);
void xbox_aot_probe(xbox_metrics* m);
void xbox_exec_probe(xbox_metrics* m);
/* The real guest: its translated image, its memory image, and calls through host stubs. */
void xbox_guest_image_probe(xbox_metrics* m, HMODULE gles, void* context,
                              int (*present)(void*, unsigned, unsigned, const game_frame_timing*),
                              void (*progress)(void*, const char*, unsigned long long),
                              game_input_poll input, int (*web_link)(void*, const char*, int) = nullptr,
                              game_menu_present menu_present = nullptr, unsigned inline_glyphs = 0,
                              game_inline_draw draw_inline = nullptr);

/* ---- rendering ---------------------------------------------------------- */
int  xbox_render_create(void* core_window, xbox_metrics* m);  /* IDXGI core window */
int  xbox_render_create_hwnd(void* hwnd, xbox_metrics* m);    /* full-trust window */
void xbox_render_resize(int w, int h, xbox_metrics* m);
bool xbox_game_packaged();
void xbox_angle_run(void* core_window, xbox_metrics* m, int (*pump_window)(void*), void* window_context,
                      bool diagnostics);
void xbox_render_frame(float seconds, const xbox_metrics* m, const char* footer);
int  xbox_render_present(int vsync);
void xbox_render_destroy(void);

/* monotonic microseconds */
unsigned long long xbox_now_us(void);

/* The full-trust path: a plain Win32 window, used when the process was started
 * as a full-trust app (runFullTrust) instead of a UWP CoreWindow app. */
int  xbox_fulltrust_main(void);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2_XBOX_HOST_H */


