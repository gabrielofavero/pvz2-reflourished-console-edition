/* First CoreWindow frame using the packaged startup artwork. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_STARTUP_ARTWORK_H
#define PVZ2_STARTUP_ARTWORK_H

#include "packaged_png.h"
#include <algorithm>

static bool draw_startup_artwork(HMODULE gles, const angle_surface &surface)
{
    UINT width = 0, height = 0;
    std::vector<BYTE> pixels;
    if (!load_packaged_png(L"Assets\\StartupArtwork.png", 1920, 1080, pixels, width, height)) return false;

#define SPLASH_GL(result, name, ...) \
    const auto name = reinterpret_cast<result (WINAPI *)(__VA_ARGS__)>(GetProcAddress(gles, #name)); \
    if (!name) return false
    SPLASH_GL(unsigned, glCreateShader, unsigned);
    SPLASH_GL(void, glShaderSource, unsigned, int, const char *const *, const int *);
    SPLASH_GL(void, glCompileShader, unsigned);
    SPLASH_GL(void, glDeleteShader, unsigned);
    SPLASH_GL(unsigned, glCreateProgram);
    SPLASH_GL(void, glAttachShader, unsigned, unsigned);
    SPLASH_GL(void, glBindAttribLocation, unsigned, unsigned, const char *);
    SPLASH_GL(void, glLinkProgram, unsigned);
    SPLASH_GL(void, glGetProgramiv, unsigned, unsigned, int *);
    SPLASH_GL(void, glUseProgram, unsigned);
    SPLASH_GL(void, glDeleteProgram, unsigned);
    SPLASH_GL(int, glGetUniformLocation, unsigned, const char *);
    SPLASH_GL(void, glUniform2f, int, float, float);
    SPLASH_GL(void, glGenTextures, int, unsigned *);
    SPLASH_GL(void, glBindTexture, unsigned, unsigned);
    SPLASH_GL(void, glTexParameteri, unsigned, unsigned, int);
    SPLASH_GL(void, glTexImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
    SPLASH_GL(void, glDeleteTextures, int, const unsigned *);
    SPLASH_GL(void, glVertexAttribPointer, unsigned, int, unsigned, unsigned char, int, const void *);
    SPLASH_GL(void, glEnableVertexAttribArray, unsigned);
    SPLASH_GL(void, glDisableVertexAttribArray, unsigned);
    SPLASH_GL(void, glDrawArrays, unsigned, int, int);
    SPLASH_GL(unsigned, glGetError);
#undef SPLASH_GL

    const char *vertex = "attribute vec2 position; uniform vec2 crop; varying vec2 uv;"
                         "void main() { gl_Position = vec4(position, 0., 1.);"
                         "uv = .5 + position * vec2(crop.x, -crop.y) * .5; }";
    const char *fragment = "precision mediump float; uniform sampler2D artwork; varying vec2 uv;"
                           "void main() { gl_FragColor = texture2D(artwork, uv); }";
    const unsigned vs = glCreateShader(0x8b31), fs = glCreateShader(0x8b30);
    glShaderSource(vs, 1, &vertex, nullptr);
    glShaderSource(fs, 1, &fragment, nullptr);
    glCompileShader(vs);
    glCompileShader(fs);
    const unsigned program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "position");
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    int linked = 0;
    glGetProgramiv(program, 0x8b82, &linked); // GL_LINK_STATUS
    if (!linked) {
        glDeleteProgram(program);
        return false;
    }

    constexpr unsigned texture_2d = 0x0de1, rgba = 0x1908;
    unsigned texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(texture_2d, texture);
    glTexParameteri(texture_2d, 0x2801, 0x2601); // GL_TEXTURE_MIN_FILTER, GL_LINEAR
    glTexParameteri(texture_2d, 0x2802, 0x812f); // GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE
    glTexParameteri(texture_2d, 0x2803, 0x812f); // GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE
    glTexImage2D(texture_2d, 0, rgba, width, height, 0, rgba, 0x1401, pixels.data());

    glUseProgram(program);
    const float aspect_ratio = (static_cast<float>(surface.width) * height) / (surface.height * width);
    glUniform2f(glGetUniformLocation(program, "crop"), std::min(1.0f, aspect_ratio),
                std::min(1.0f, 1.0f / aspect_ratio));
    const float corners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glVertexAttribPointer(0, 2, 0x1406, 0, 0, corners); // GL_FLOAT
    glEnableVertexAttribArray(0);
    glDrawArrays(0x0005, 0, 4); // GL_TRIANGLE_STRIP
    glDisableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, 0x1406, 0, 0, nullptr);
    glUseProgram(0);
    glDeleteProgram(program);
    glDeleteTextures(1, &texture);
    return !glGetError() && surface.swap(surface.display, surface.surface);
}

#endif
