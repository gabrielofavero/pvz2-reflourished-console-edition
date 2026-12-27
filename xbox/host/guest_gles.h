/* GLES host calls for the translated Android guest. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_GLES_H
#define GUEST_GLES_H

#include "guest_etc1.h"

#define STARTUP_GL_CALLS(GL, GL_RET) \
    GL(glActiveTexture, (U), ((U)x[0])) \
    GL(glAttachShader, (U, U), ((U)x[0], (U)x[1])) \
    GL(glBindAttribLocation, (U, U, const char *), ((U)x[0], (U)x[1], (const char *)P(2))) \
    GL(glBindFramebuffer, (U, U), ((U)x[0], (U)x[1])) \
    GL(glBindTexture, (U, U), ((U)x[0], (U)x[1])) \
    GL(glBlendFunc, (U, U), ((U)x[0], (U)x[1])) \
    GL_RET(U, glCheckFramebufferStatus, (U), ((U)x[0])) \
    GL(glClear, (U), ((U)x[0])) \
    GL(glClearColor, (float, float, float, float), (F(0), F(1), F(2), F(3))) \
    GL(glClearDepthf, (float), (F(0))) \
    GL(glColorMask, (B, B, B, B), ((B)x[0], (B)x[1], (B)x[2], (B)x[3])) \
    GL(glCompileShader, (U), ((U)x[0])) \
    GL_RET(U, glCreateProgram, (void), ()) \
    GL_RET(U, glCreateShader, (U), ((U)x[0])) \
    GL(glCullFace, (U), ((U)x[0])) \
    GL(glDeleteFramebuffers, (int, const U *), ((int)x[0], (const U *)P(1))) \
    GL(glDeleteProgram, (U), ((U)x[0])) \
    GL(glDeleteShader, (U), ((U)x[0])) \
    GL(glDeleteTextures, (int, const U *), ((int)x[0], (const U *)P(1))) \
    GL(glDepthFunc, (U), ((U)x[0])) \
    GL(glDepthMask, (B), ((B)x[0])) \
    GL(glDepthRangef, (float, float), (F(0), F(1))) \
    GL(glDisable, (U), ((U)x[0])) \
    GL(glDisableVertexAttribArray, (U), ((U)x[0])) \
    GL(glDrawArrays, (U, int, int), ((U)x[0], (int)x[1], (int)x[2])) \
    GL(glEnable, (U), ((U)x[0])) \
    GL(glEnableVertexAttribArray, (U), ((U)x[0])) \
    GL(glFramebufferTexture2D, (U, U, U, U, int), ((U)x[0], (U)x[1], (U)x[2], (U)x[3], (int)x[4])) \
    GL(glFrontFace, (U), ((U)x[0])) \
    GL(glGenFramebuffers, (int, U *), ((int)x[0], (U *)P(1))) \
    GL(glGenTextures, (int, U *), ((int)x[0], (U *)P(1))) \
    GL_RET(U, glGetError, (void), ()) \
    GL(glGetIntegerv, (U, int *), ((U)x[0], (int *)P(1))) \
    GL(glGetProgramInfoLog, (U, int, int *, char *), ((U)x[0], (int)x[1], (int *)P(2), (char *)P(3))) \
    GL(glGetProgramiv, (U, U, int *), ((U)x[0], (U)x[1], (int *)P(2))) \
    GL(glGetShaderInfoLog, (U, int, int *, char *), ((U)x[0], (int)x[1], (int *)P(2), (char *)P(3))) \
    GL(glGetShaderiv, (U, U, int *), ((U)x[0], (U)x[1], (int *)P(2))) \
    GL_RET(int, glGetUniformLocation, (U, const char *), ((U)x[0], (const char *)P(1))) \
    GL_RET(B, glIsProgram, (U), ((U)x[0])) \
    GL_RET(B, glIsShader, (U), ((U)x[0])) \
    GL_RET(B, glIsTexture, (U), ((U)x[0])) \
    GL(glLineWidth, (float), (F(0))) \
    GL(glLinkProgram, (U), ((U)x[0])) \
    GL(glPixelStorei, (U, int), ((U)x[0], (int)x[1])) \
    GL(glScissor, (int, int, int, int), ((int)x[0], (int)x[1], (int)x[2], (int)x[3])) \
    GL(glTexParameteri, (U, U, int), ((U)x[0], (U)x[1], (int)x[2])) \
    GL(glUniform1i, (int, int), ((int)x[0], (int)x[1])) \
    GL(glUniform4fv, (int, int, const float *), ((int)x[0], (int)x[1], (const float *)P(2))) \
    GL(glUniformMatrix4fv, (int, int, B, const float *), ((int)x[0], (int)x[1], (B)x[2], (const float *)P(3))) \
    GL(glUseProgram, (U), ((U)x[0])) \
    GL(glVertexAttribPointer, (U, int, U, B, int, Data), \
       ((U)x[0], (int)x[1], (U)x[2], (B)x[3], (int)x[4], P(5))) \
    GL(glViewport, (int, int, int, int), ((int)x[0], (int)x[1], (int)x[2], (int)x[3]))

#define STARTUP_GL_SPECIAL_CALLS(GL) \
    GL(glCompressedTexImage2D) \
    GL(glGetString) \
    GL(glShaderSource) \
    GL(glTexImage2D) \
    GL(glTexSubImage2D)

enum class startup_gl_call : uint8_t {
    none,
#define GL(name, types, args) name,
#define GL_RET(result, name, ...) name,
#define SPECIAL_GL(name) name,
    STARTUP_GL_CALLS(GL, GL_RET)
    STARTUP_GL_SPECIAL_CALLS(SPECIAL_GL)
#undef SPECIAL_GL
#undef GL_RET
#undef GL
};

struct startup_gl_import {
    FARPROC proc;
    startup_gl_call call;
};

static startup_gl_import startup_gl_imports[SNX_GUEST_STUB_COUNT];

static void startup_gles_bind_imports(HMODULE gles)
{
    static constexpr struct { const char *name; startup_gl_call call; } functions[] = {
#define GL(name, types, args) {#name, startup_gl_call::name},
#define GL_RET(result, name, ...) {#name, startup_gl_call::name},
#define SPECIAL_GL(name) {#name, startup_gl_call::name},
        STARTUP_GL_CALLS(GL, GL_RET)
        STARTUP_GL_SPECIAL_CALLS(SPECIAL_GL)
#undef SPECIAL_GL
#undef GL_RET
#undef GL
    };
    // The numbered Android imports and the ANGLE exports are fixed for this launch.
    // Resolve them here so each draw call goes straight to its ABI adapter.
    for (unsigned i = 0; i < _countof(startup_gl_imports); ++i) {
        startup_gl_imports[i] = {};
        const char *name = kStubSymbols[i];
        if (!gles || !name || strncmp(name, "gl", 2)) continue;
        for (const auto &function : functions) {
            if (strcmp(name, function.name)) continue;
            startup_gl_imports[i] = {GetProcAddress(gles, name), function.call};
            break;
        }
    }
}

static int startup_etc1_upload(HMODULE gles, unsigned target, int level, int width, int height,
                               int border, int bytes, const void *data)
{
    enum { GL_EXTENSIONS = 0x1f03, GL_UNPACK_ALIGNMENT = 0x0cf5,
           GL_RGBA = 0x1908, GL_UNSIGNED_BYTE = 0x1401 };
    if (!data || border || width <= 0 || height <= 0 || bytes < 0 ||
        (size_t)width > SIZE_MAX / (size_t)height / 4) return 0;
    const uint64_t block_count = ((uint64_t)width + 3) / 4 * (((uint64_t)height + 3) / 4);
    if (block_count * 8 != (uint64_t)bytes) return 0;

    const char *(WINAPI *get_string)(unsigned) =
        (const char *(WINAPI *)(unsigned))GetProcAddress(gles, "glGetString");
    const char *extensions = get_string ? get_string(GL_EXTENSIONS) : NULL;
    if (!extensions || strstr(extensions, "GL_OES_compressed_ETC1_RGB8_texture")) return 0;

    void (WINAPI *image)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *) =
        (void (WINAPI *)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *))
        GetProcAddress(gles, "glTexImage2D");
    void (WINAPI *get_integer)(unsigned, int *) =
        (void (WINAPI *)(unsigned, int *))GetProcAddress(gles, "glGetIntegerv");
    void (WINAPI *pixel_store)(unsigned, int) =
        (void (WINAPI *)(unsigned, int))GetProcAddress(gles, "glPixelStorei");
    if (!image || !get_integer || !pixel_store) return 0;
    unsigned char *pixels = (unsigned char *)HeapAlloc(startup.heap, 0, (size_t)width * height * 4);
    if (!pixels) return 0;
    etc1_decode_rgba((const unsigned char *)data, pixels, width, height);
    int alignment = 4;
    get_integer(GL_UNPACK_ALIGNMENT, &alignment);
    pixel_store(GL_UNPACK_ALIGNMENT, 1);
    image(target, level, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    pixel_store(GL_UNPACK_ALIGNMENT, alignment);
    HeapFree(startup.heap, 0, pixels);
    return 1;
}

static float startup_gl_float(const void *cpu, unsigned index)
{
    float value;
    memcpy(&value, (const char *)cpu + SNX_CPU_V + 16 * index, sizeof value);
    return value;
}

static void startup_gl_apply_rect(FARPROC proc, const int32_t logical[4])
{
    int32_t rect[4];
    memcpy(rect, logical, sizeof rect);
    if (!startup.gl_framebuffer && rect[2] >= 0 && rect[3] >= 0)
        game_surface_drawable_rect(startup.surface, rect);
    ((void (WINAPI *)(int, int, int, int))proc)(rect[0], rect[1], rect[2], rect[3]);
}

static void startup_gl_sync_framebuffer(HMODULE gles)
{
    enum { GL_FRAMEBUFFER_BINDING = 0x8ca6 };
    auto get_integer = (void (WINAPI *)(unsigned, int *))GetProcAddress(gles, "glGetIntegerv");
    int framebuffer = 0;
    get_integer(GL_FRAMEBUFFER_BINDING, &framebuffer);
    const bool switched_surface = (framebuffer == 0) != (startup.gl_framebuffer == 0);
    startup.gl_framebuffer = (uint32_t)framebuffer;
    if (switched_surface) {
        // Viewport and scissor are context state, not framebuffer state. Restore
        // their logical geometry for textures and scale only the window target.
        startup_gl_apply_rect(GetProcAddress(gles, "glViewport"), startup.gl_viewport);
        startup_gl_apply_rect(GetProcAddress(gles, "glScissor"), startup.gl_scissor);
    }
}

static bool startup_gles_scaled(void *cpu, startup_gl_call call, FARPROC proc, unsigned long long *x)
{
    if (call == startup_gl_call::glViewport || call == startup_gl_call::glScissor) {
        int32_t rect[4] = {(int32_t)x[0], (int32_t)x[1], (int32_t)x[2], (int32_t)x[3]};
        if (rect[2] >= 0 && rect[3] >= 0) {
            int32_t *logical = call == startup_gl_call::glViewport ? startup.gl_viewport : startup.gl_scissor;
            memcpy(logical, rect, sizeof rect);
        }
        startup_gl_apply_rect(proc, rect);
        return true;
    }
    if (call == startup_gl_call::glBindFramebuffer) {
        ((void (WINAPI *)(unsigned, unsigned))proc)((unsigned)x[0], (unsigned)x[1]);
        startup_gl_sync_framebuffer(startup.video->gles);
        return true;
    }
    if (call == startup_gl_call::glDeleteFramebuffers) {
        ((void (WINAPI *)(int, const unsigned *))proc)((int)x[0],
            x[1] ? (const unsigned *)startup_host_ptr(cpu, x[1]) : NULL);
        startup_gl_sync_framebuffer(startup.video->gles);
        return true;
    }
    enum { GL_VIEWPORT = 0x0ba2, GL_SCISSOR_BOX = 0x0c10 };
    if (call == startup_gl_call::glGetIntegerv && x[1] && (x[0] == GL_VIEWPORT || x[0] == GL_SCISSOR_BOX)) {
        memcpy(startup_host_ptr(cpu, x[1]), x[0] == GL_VIEWPORT ? startup.gl_viewport : startup.gl_scissor,
            sizeof startup.gl_viewport);
        return true;
    }
    return false;
}

static bool startup_gles(void *cpu, unsigned service, unsigned long long *x)
{
    const auto [proc, call] = startup_gl_imports[service];
    if (!proc) return false;
    if (game_surface_scaled(startup.surface) && startup_gles_scaled(cpu, call, proc, x)) return true;

    typedef unsigned int U;
    typedef unsigned char B;
    typedef const void *Data;
    #define P(i) (x[i] ? startup_host_ptr(cpu, x[i]) : NULL)
    #define F(i) startup_gl_float(cpu, i)
    #define GL(name_, types, args) \
        case startup_gl_call::name_: ((void (WINAPI *) types)proc) args; return true;
    #define GL_RET(type, name_, types, args) \
        case startup_gl_call::name_: x[0] = ((type (WINAPI *) types)proc) args; return true;

    switch (call) {
        STARTUP_GL_CALLS(GL, GL_RET)
    case startup_gl_call::glCompressedTexImage2D:
        if ((U)x[2] != 0x8d64 /* GL_ETC1_RGB8_OES */ ||
            !startup_etc1_upload(startup.video->gles, (U)x[0], (int)x[1],
                                 (int)x[3], (int)x[4], (int)x[5], (int)x[6], P(7)))
            ((void (WINAPI *)(U, int, U, int, int, int, int, Data))proc)(
                (U)x[0], (int)x[1], (U)x[2], (int)x[3], (int)x[4], (int)x[5], (int)x[6], P(7));
        return true;
    case startup_gl_call::glGetString: {
        const B *value = ((const B *(WINAPI *)(U))proc)((U)x[0]);
        x[0] = value ? startup_guest_ptr(cpu, value) : 0;
        return true;
    }
    case startup_gl_call::glShaderSource: {
        const int count = (int)x[1];
        const uint64_t *guest_strings = (const uint64_t *)P(2);
        const char **strings = NULL;
        if (count > 0) {
            if (!guest_strings) return false;
            strings = (const char **)HeapAlloc(startup.heap, 0, (size_t)count * sizeof *strings);
            if (!strings) return false;
            for (int i = 0; i < count; ++i)
                strings[i] = (const char *)startup_host_ptr(cpu, guest_strings[i]);
        }
        ((void (WINAPI *)(U, int, const char *const *, const int *))proc)(
            (U)x[0], count, strings, (const int *)P(3));
        if (strings) HeapFree(startup.heap, 0, strings);
        return true;
    }
    case startup_gl_call::glTexImage2D:
    case startup_gl_call::glTexSubImage2D: {
        const uint64_t rgba4_row_return = kGuestModules[2].base + 0x168db44;
        if (x[30] == rgba4_row_return && (U)x[7] == 0x8033 /* GL_UNSIGNED_SHORT_4_4_4_4 */ &&
            (int32_t)x[27] < 0 && call == startup_gl_call::glTexSubImage2D) {
            /* This row loop subtracts a full stride after each upload. A partial
             * chunk can wrap its remaining-byte counter, leaving the next row
             * outside the decoded buffer. Finish the exhausted chunk here. */
            x[27] = (uint32_t)x[28];
            x[22] = (uint32_t)x[19] + 1;
            return true;
        }
        /* The ninth AArch64 argument is the pixel pointer at SP. Both calls
         * have the same Microsoft x64 ABI for the eight scalar arguments. */
        const uint64_t pixels = *(const uint64_t *)startup_host_ptr(cpu, x[31]);
        ((void (WINAPI *)(U, int, int, int, int, int, U, U, Data))proc)(
            (U)x[0], (int)x[1], (int)x[2], (int)x[3], (int)x[4], (int)x[5], (U)x[6], (U)x[7],
            pixels ? startup_host_ptr(cpu, pixels) : NULL);
        return true;
    }
    default:
        return false;
    }
    #undef GL_RET
    #undef GL
    #undef F
    #undef P
}

#undef STARTUP_GL_SPECIAL_CALLS
#undef STARTUP_GL_CALLS

#endif
