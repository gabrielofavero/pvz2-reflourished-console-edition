/* Shared EGL context setup for CoreWindow and the desktop AOT probe. SPDX-License-Identifier: GPL-2.0-only */
#ifndef ANGLE_SURFACE_H
#define ANGLE_SURFACE_H

typedef void *angle_handle;
typedef unsigned int angle_bool;
typedef int angle_int;

typedef struct {
    angle_handle display, surface, context;
    angle_bool (WINAPI *make_current)(angle_handle, angle_handle, angle_handle, angle_handle);
    angle_bool (WINAPI *destroy_surface)(angle_handle, angle_handle);
    angle_bool (WINAPI *destroy_context)(angle_handle, angle_handle);
    angle_bool (WINAPI *terminate)(angle_handle);
    angle_bool (WINAPI *swap)(angle_handle, angle_handle);
    angle_bool (WINAPI *swap_interval)(angle_handle, angle_int);
    angle_int (WINAPI *get_error)(void);
    int width, height;
    const char *step;
    int error;
} angle_surface;

static void angle_surface_close(angle_surface *state)
{
    if (!state->display) return;
    state->make_current(state->display, NULL, NULL, NULL);
    if (state->surface) state->destroy_surface(state->display, state->surface);
    if (state->context) state->destroy_context(state->display, state->context);
    state->terminate(state->display);
    state->display = NULL;
}

static int angle_surface_open(angle_surface *state, HMODULE egl, void *window, int width, int height)
{
    typedef PROC (WINAPI *get_proc_fn)(const char *);
    typedef angle_handle (WINAPI *get_display_fn)(unsigned int, void *, const angle_int *);
    typedef angle_bool (WINAPI *initialize_fn)(angle_handle, angle_int *, angle_int *);
    typedef angle_bool (WINAPI *choose_fn)(angle_handle, const angle_int *, angle_handle *, angle_int, angle_int *);
    typedef angle_handle (WINAPI *create_context_fn)(angle_handle, angle_handle, angle_handle, const angle_int *);
    typedef angle_handle (WINAPI *create_window_fn)(angle_handle, angle_handle, void *, const angle_int *);
    typedef angle_handle (WINAPI *create_pbuffer_fn)(angle_handle, angle_handle, const angle_int *);
    typedef angle_bool (WINAPI *query_fn)(angle_handle, angle_handle, angle_int, angle_int *);

    get_proc_fn get_proc = (get_proc_fn)GetProcAddress(egl, "eglGetProcAddress");
    initialize_fn initialize = (initialize_fn)GetProcAddress(egl, "eglInitialize");
    choose_fn choose = (choose_fn)GetProcAddress(egl, "eglChooseConfig");
    create_context_fn create_context = (create_context_fn)GetProcAddress(egl, "eglCreateContext");
    create_window_fn create_window = (create_window_fn)GetProcAddress(egl, "eglCreateWindowSurface");
    create_pbuffer_fn create_pbuffer = (create_pbuffer_fn)GetProcAddress(egl, "eglCreatePbufferSurface");
    query_fn query = (query_fn)GetProcAddress(egl, "eglQuerySurface");
    state->get_error = (angle_int (WINAPI *)(void))GetProcAddress(egl, "eglGetError");
    state->make_current = (angle_bool (WINAPI *)(angle_handle, angle_handle, angle_handle, angle_handle))
        GetProcAddress(egl, "eglMakeCurrent");
    state->destroy_surface = (angle_bool (WINAPI *)(angle_handle, angle_handle))GetProcAddress(egl, "eglDestroySurface");
    state->destroy_context = (angle_bool (WINAPI *)(angle_handle, angle_handle))GetProcAddress(egl, "eglDestroyContext");
    state->terminate = (angle_bool (WINAPI *)(angle_handle))GetProcAddress(egl, "eglTerminate");
    state->swap = (angle_bool (WINAPI *)(angle_handle, angle_handle))GetProcAddress(egl, "eglSwapBuffers");
    state->swap_interval = (angle_bool (WINAPI *)(angle_handle, angle_int))GetProcAddress(egl, "eglSwapInterval");
    state->step = "resolve EGL exports";
    if (!get_proc || !initialize || !choose || !create_context || !query ||
        !(window ? create_window != NULL : create_pbuffer != NULL) || !state->get_error ||
        !state->make_current || !state->destroy_surface || !state->destroy_context || !state->terminate || !state->swap)
        return 0;

    enum {
        EGL_NONE = 0x3038, EGL_WIDTH = 0x3057, EGL_HEIGHT = 0x3056,
        EGL_RED_SIZE = 0x3024, EGL_GREEN_SIZE = 0x3023, EGL_BLUE_SIZE = 0x3022,
        EGL_DEPTH_SIZE = 0x3025, EGL_STENCIL_SIZE = 0x3026,
        EGL_SURFACE_TYPE = 0x3033, EGL_RENDERABLE_TYPE = 0x3040, EGL_CONTEXT_CLIENT_VERSION = 0x3098,
        EGL_WINDOW_BIT = 4, EGL_PBUFFER_BIT = 1, EGL_OPENGL_ES2_BIT = 4,
        EGL_PLATFORM_ANGLE_ANGLE = 0x3202, EGL_PLATFORM_ANGLE_TYPE_ANGLE = 0x3203,
        EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE = 0x3208,
    };
    get_display_fn get_display = (get_display_fn)get_proc("eglGetPlatformDisplayEXT");
    if (!get_display) return 0;
    state->step = "initialize D3D11 display";
    const angle_int display_args[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE, EGL_NONE};
    angle_handle display = get_display(EGL_PLATFORM_ANGLE_ANGLE, NULL, display_args);
    if (!display || !initialize(display, NULL, NULL)) {
        state->error = state->get_error();
        return 0;
    }
    state->display = display;

    state->step = "choose GLES2 config";
    const angle_int config_args[] = {EGL_SURFACE_TYPE, window ? EGL_WINDOW_BIT : EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE};
    angle_handle config;
    angle_int count;
    if (choose(display, config_args, &config, 1, &count) && count) {
        state->step = "create EGL surface";
        const angle_int surface_args[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
        state->surface = window ? create_window(display, config, window, NULL) :
                                 create_pbuffer(display, config, surface_args);
        if (state->surface && query(display, state->surface, EGL_WIDTH, &state->width) &&
            query(display, state->surface, EGL_HEIGHT, &state->height)) {
            state->step = "make GLES2 context current";
            const angle_int context_args[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
            state->context = create_context(display, config, NULL, context_args);
            if (state->context && state->make_current(display, state->surface, state->surface, state->context))
                return 1;
        }
    }
    state->error = state->get_error();
    angle_surface_close(state);
    return 0;
}

#endif
