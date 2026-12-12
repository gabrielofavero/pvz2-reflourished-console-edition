/* GLES host calls for the translated Android guest. SPDX-License-Identifier: MIT */
#ifndef GUEST_GLES_H
#define GUEST_GLES_H

static float startup_gl_float(const void *cpu, unsigned index)
{
    float value;
    memcpy(&value, (const char *)cpu + SNX_CPU_V + 16 * index, sizeof value);
    return value;
}

static int startup_gles(void *cpu, const char *name, unsigned long long *x)
{
    if (!startup.video || !startup.video->gles || strncmp(name, "gl", 2)) return 0;
    FARPROC proc = GetProcAddress(startup.video->gles, name);
    if (!proc) return 0;

    typedef unsigned int U;
    typedef unsigned char B;
    typedef const void *Data;
    #define P(i) (x[i] ? startup_host_ptr(cpu, x[i]) : NULL)
    #define F(i) startup_gl_float(cpu, i)
    #define GL(name_, types, args) \
        if (!strcmp(name, #name_)) { ((void (WINAPI *) types)proc) args; return 1; }
    #define GL_RET(type, name_, types, args) \
        if (!strcmp(name, #name_)) { x[0] = ((type (WINAPI *) types)proc) args; return 1; }

    GL(glActiveTexture, (U), ((U)x[0]))
    GL(glAttachShader, (U, U), ((U)x[0], (U)x[1]))
    GL(glBindAttribLocation, (U, U, const char *), ((U)x[0], (U)x[1], (const char *)P(2)))
    GL(glBindFramebuffer, (U, U), ((U)x[0], (U)x[1]))
    GL(glBindTexture, (U, U), ((U)x[0], (U)x[1]))
    GL(glBlendFunc, (U, U), ((U)x[0], (U)x[1]))
    GL_RET(U, glCheckFramebufferStatus, (U), ((U)x[0]))
    GL(glClear, (U), ((U)x[0]))
    GL(glClearColor, (float, float, float, float), (F(0), F(1), F(2), F(3)))
    GL(glClearDepthf, (float), (F(0)))
    GL(glColorMask, (B, B, B, B), ((B)x[0], (B)x[1], (B)x[2], (B)x[3]))
    GL(glCompileShader, (U), ((U)x[0]))
    GL(glCompressedTexImage2D, (U, int, U, int, int, int, int, Data),
       ((U)x[0], (int)x[1], (U)x[2], (int)x[3], (int)x[4], (int)x[5], (int)x[6], P(7)))
    GL_RET(U, glCreateProgram, (void), ())
    GL_RET(U, glCreateShader, (U), ((U)x[0]))
    GL(glCullFace, (U), ((U)x[0]))
    GL(glDeleteFramebuffers, (int, const U *), ((int)x[0], (const U *)P(1)))
    GL(glDeleteProgram, (U), ((U)x[0]))
    GL(glDeleteShader, (U), ((U)x[0]))
    GL(glDeleteTextures, (int, const U *), ((int)x[0], (const U *)P(1)))
    GL(glDepthFunc, (U), ((U)x[0]))
    GL(glDepthMask, (B), ((B)x[0]))
    GL(glDepthRangef, (float, float), (F(0), F(1)))
    GL(glDisable, (U), ((U)x[0]))
    GL(glDisableVertexAttribArray, (U), ((U)x[0]))
    GL(glDrawArrays, (U, int, int), ((U)x[0], (int)x[1], (int)x[2]))
    GL(glEnable, (U), ((U)x[0]))
    GL(glEnableVertexAttribArray, (U), ((U)x[0]))
    GL(glFramebufferTexture2D, (U, U, U, U, int), ((U)x[0], (U)x[1], (U)x[2], (U)x[3], (int)x[4]))
    GL(glFrontFace, (U), ((U)x[0]))
    GL(glGenFramebuffers, (int, U *), ((int)x[0], (U *)P(1)))
    GL(glGenTextures, (int, U *), ((int)x[0], (U *)P(1)))
    GL_RET(U, glGetError, (void), ())
    GL(glGetIntegerv, (U, int *), ((U)x[0], (int *)P(1)))
    GL(glGetProgramInfoLog, (U, int, int *, char *), ((U)x[0], (int)x[1], (int *)P(2), (char *)P(3)))
    GL(glGetProgramiv, (U, U, int *), ((U)x[0], (U)x[1], (int *)P(2)))
    GL(glGetShaderInfoLog, (U, int, int *, char *), ((U)x[0], (int)x[1], (int *)P(2), (char *)P(3)))
    GL(glGetShaderiv, (U, U, int *), ((U)x[0], (U)x[1], (int *)P(2)))
    GL_RET(int, glGetUniformLocation, (U, const char *), ((U)x[0], (const char *)P(1)))
    GL_RET(B, glIsProgram, (U), ((U)x[0]))
    GL_RET(B, glIsShader, (U), ((U)x[0]))
    GL_RET(B, glIsTexture, (U), ((U)x[0]))
    GL(glLineWidth, (float), (F(0)))
    GL(glLinkProgram, (U), ((U)x[0]))
    GL(glPixelStorei, (U, int), ((U)x[0], (int)x[1]))
    GL(glScissor, (int, int, int, int), ((int)x[0], (int)x[1], (int)x[2], (int)x[3]))
    GL(glTexParameteri, (U, U, int), ((U)x[0], (U)x[1], (int)x[2]))
    GL(glUniform1i, (int, int), ((int)x[0], (int)x[1]))
    GL(glUniform4fv, (int, int, const float *), ((int)x[0], (int)x[1], (const float *)P(2)))
    GL(glUniformMatrix4fv, (int, int, B, const float *), ((int)x[0], (int)x[1], (B)x[2], (const float *)P(3)))
    GL(glUseProgram, (U), ((U)x[0]))
    GL(glVertexAttribPointer, (U, int, U, B, int, Data),
       ((U)x[0], (int)x[1], (U)x[2], (B)x[3], (int)x[4], P(5)))
    GL(glViewport, (int, int, int, int), ((int)x[0], (int)x[1], (int)x[2], (int)x[3]))

    if (!strcmp(name, "glGetString")) {
        const B *value = ((const B *(WINAPI *)(U))proc)((U)x[0]);
        x[0] = value ? startup_guest_ptr(cpu, value) : 0;
        return 1;
    }
    if (!strcmp(name, "glShaderSource")) {
        const int count = (int)x[1];
        const uint64_t *guest_strings = (const uint64_t *)P(2);
        const char **strings = NULL;
        if (count > 0) {
            if (!guest_strings) return 0;
            strings = (const char **)HeapAlloc(startup.heap, 0, (size_t)count * sizeof *strings);
            if (!strings) return 0;
            for (int i = 0; i < count; ++i)
                strings[i] = (const char *)startup_host_ptr(cpu, guest_strings[i]);
        }
        ((void (WINAPI *)(U, int, const char *const *, const int *))proc)(
            (U)x[0], count, strings, (const int *)P(3));
        if (strings) HeapFree(startup.heap, 0, strings);
        return 1;
    }
    if (!strcmp(name, "glTexImage2D") || !strcmp(name, "glTexSubImage2D")) {
        /* The ninth AArch64 argument is the pixel pointer at SP. Both calls
         * have the same Microsoft x64 ABI for the eight scalar arguments. */
        const uint64_t pixels = *(const uint64_t *)startup_host_ptr(cpu, x[31]);
        ((void (WINAPI *)(U, int, int, int, int, int, U, U, Data))proc)(
            (U)x[0], (int)x[1], (int)x[2], (int)x[3], (int)x[4], (int)x[5], (U)x[6], (U)x[7],
            pixels ? startup_host_ptr(cpu, pixels) : NULL);
        return 1;
    }
    #undef GL_RET
    #undef GL
    #undef F
    #undef P
    return 0;
}

#endif
