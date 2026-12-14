/* Composite mouse and controller artwork over the guest frame. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_MOUSE_CURSOR_H
#define PVZ2_GAME_MOUSE_CURSOR_H

#include "packaged_png.h"
#include "game_menu.h"
#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {

class GameSurfaceOverlay {
    enum : unsigned {
        vertex_shader = 0x8b31, fragment_shader = 0x8b30, link_status = 0x8b82,
        framebuffer = 0x8d40, framebuffer_binding = 0x8ca6, viewport = 0x0ba2,
        current_program = 0x8b8d, vertex_array_binding = 0x85b5,
        array_buffer = 0x8892, static_draw = 0x88e4,
        texture0 = 0x84c0, active_texture = 0x84e0, texture_2d = 0x0de1, texture_binding = 0x8069,
        rgba = 0x1908, unsigned_byte = 0x1401, float_type = 0x1406, triangle_strip = 0x0005,
        blend = 0x0be2, blend_src_rgb = 0x80c9, blend_dst_rgb = 0x80c8,
        blend_src_alpha = 0x80cb, blend_dst_alpha = 0x80ca, equation_rgb = 0x8009, equation_alpha = 0x883d,
        func_add = 0x8006, src_alpha = 0x0302, one_minus_src_alpha = 0x0303, color_writemask = 0x0c23,
        cull_face = 0x0b44, depth_test = 0x0b71, scissor_test = 0x0c11, stencil_test = 0x0b90,
        alpha_to_coverage = 0x809e, sample_coverage = 0x80a0, extensions = 0x1f03,
    };

#define MOUSE_GL_FUNCTIONS(F) \
    F(const char *, glGetString, unsigned) \
    F(unsigned, glGetError) \
    F(unsigned, glCreateShader, unsigned) \
    F(void, glShaderSource, unsigned, int, const char *const *, const int *) \
    F(void, glCompileShader, unsigned) \
    F(void, glDeleteShader, unsigned) \
    F(unsigned, glCreateProgram) \
    F(void, glAttachShader, unsigned, unsigned) \
    F(void, glBindAttribLocation, unsigned, unsigned, const char *) \
    F(void, glLinkProgram, unsigned) \
    F(void, glGetProgramiv, unsigned, unsigned, int *) \
    F(int, glGetUniformLocation, unsigned, const char *) \
    F(void, glUseProgram, unsigned) \
    F(void, glUniform4f, int, float, float, float, float) \
    F(void, glGenVertexArraysOES, int, unsigned *) \
    F(void, glBindVertexArrayOES, unsigned) \
    F(void, glGenBuffers, int, unsigned *) \
    F(void, glBindBuffer, unsigned, unsigned) \
    F(void, glBufferData, unsigned, std::ptrdiff_t, const void *, unsigned) \
    F(void, glVertexAttribPointer, unsigned, int, unsigned, unsigned char, int, const void *) \
    F(void, glEnableVertexAttribArray, unsigned) \
    F(void, glGenTextures, int, unsigned *) \
    F(void, glActiveTexture, unsigned) \
    F(void, glBindTexture, unsigned, unsigned) \
    F(void, glTexParameteri, unsigned, unsigned, int) \
    F(void, glTexImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *) \
    F(void, glGetIntegerv, unsigned, int *) \
    F(void, glGetBooleanv, unsigned, unsigned char *) \
    F(unsigned char, glIsEnabled, unsigned) \
    F(void, glEnable, unsigned) \
    F(void, glDisable, unsigned) \
    F(void, glBlendEquationSeparate, unsigned, unsigned) \
    F(void, glBlendFuncSeparate, unsigned, unsigned, unsigned, unsigned) \
    F(void, glColorMask, unsigned char, unsigned char, unsigned char, unsigned char) \
    F(void, glBindFramebuffer, unsigned, unsigned) \
    F(void, glViewport, int, int, int, int) \
    F(void, glDrawArrays, unsigned, int, int)
#define MOUSE_GL_DECLARE(result, name, ...) result (WINAPI *name)(__VA_ARGS__) = nullptr;
    MOUSE_GL_FUNCTIONS(MOUSE_GL_DECLARE)
#undef MOUSE_GL_DECLARE

    struct Image { unsigned texture, width, height; };
    Image mouse_{}, buttons_[GAME_MENU_BUTTONS]{};
    unsigned program_ = 0, vertices_ = 0;
    int rect_ = -1, shape_ = -1, clip_ = -1, cutouts_[GAME_MENU_FOREGROUND]{};
    bool ready_ = false;

    Image load(const wchar_t *path) const
    {
        Image image{};
        std::vector<BYTE> pixels;
        if (!load_packaged_png(path, 256, 256, pixels, image.width, image.height)) return {};
        glGenTextures(1, &image.texture);
        glBindTexture(texture_2d, image.texture);
        glTexParameteri(texture_2d, 0x2801, 0x2601); // GL_TEXTURE_MIN_FILTER, GL_LINEAR
        glTexParameteri(texture_2d, 0x2800, 0x2601); // GL_TEXTURE_MAG_FILTER, GL_LINEAR
        glTexParameteri(texture_2d, 0x2802, 0x812f); // GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE
        glTexParameteri(texture_2d, 0x2803, 0x812f); // GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE
        glTexImage2D(texture_2d, 0, rgba, image.width, image.height, 0, rgba, unsigned_byte, pixels.data());
        glBindTexture(texture_2d, 0);
        return glGetError() == 0 ? image : Image{};
    }

    void quad(game_menu_rect r, int width, int height) const
    {
        glUniform4f(rect_, 2 * r.x / width - 1, 1 - 2 * r.y / height,
                    2 * r.w / width, -2 * r.h / height);
        glDrawArrays(triangle_strip, 0, 4);
    }

    void clip_rect(int uniform, game_menu_rect r, int height) const
    {
        glUniform4f(uniform, r.x, height - r.y - r.h, r.x + r.w, height - r.y);
    }

    void prompt(const game_menu_view &view, const game_menu_target &target, int width, int height) const
    {
        if (!target.enabled || target.button >= GAME_MENU_BUTTONS) return;
        const auto &image = buttons_[target.button];
        if (!image.texture) return;
        // Each supplied PNG has two transparent pixels above and below its glyph.
        const float size = 57 * view.scale / (image.height - 4);
        const auto &bounds = target.anchor_bounds.w > 0 ? target.anchor_bounds : target.bounds;
        const float w = image.width * size, h = image.height * size;
        float x = bounds.x - w * 0.40f, y = bounds.y - h * 0.52f;
        if (target.anchor == GAME_MENU_CENTER) {
            x = bounds.x + (bounds.w - w) / 2;
            y = bounds.y + (bounds.h - h) / 2;
        } else if (target.anchor == GAME_MENU_TAB_LEFT || target.anchor == GAME_MENU_TAB_RIGHT) {
            x = target.anchor == GAME_MENU_TAB_LEFT ? bounds.x - w : bounds.x + bounds.w;
            y = bounds.y + (bounds.h - h) / 2;
        }
        x = std::clamp(x, view.surface.x, std::max(view.surface.x, view.surface.x + view.surface.w - w));
        y = std::clamp(y, view.surface.y, std::max(view.surface.y, view.surface.y + view.surface.h - h));
        glBindTexture(texture_2d, image.texture);
        quad({x, y, w, h}, width, height);
    }

public:
    bool open(HMODULE gles)
    {
#define MOUSE_GL_LOAD(result, name, ...) \
        name = reinterpret_cast<decltype(name)>(GetProcAddress(gles, #name)); \
        if (!name) return false;
        MOUSE_GL_FUNCTIONS(MOUSE_GL_LOAD)
#undef MOUSE_GL_LOAD
        const char *supported = glGetString(extensions);
        if (!supported || !strstr(supported, "GL_OES_vertex_array_object")) return false;

        const char *vertex = "attribute vec2 corner; uniform vec4 rect; varying vec2 uv;"
                             "void main() { uv = corner; gl_Position = vec4(rect.xy + corner * rect.zw, 0., 1.); }";
        const char *fragment =
            "precision highp float; varying vec2 uv; uniform sampler2D image;"
            "uniform vec4 shape, clip, cutout0, cutout1;"
            "bool inside(vec2 p, vec4 r) { return all(greaterThanEqual(p,r.xy)) && all(lessThan(p,r.zw)); }"
            "void main() {"
            " if (shape.w == 0.) { gl_FragColor = texture2D(image, uv); return; }"
            " vec2 p = gl_FragCoord.xy;"
            " if (!inside(p,clip) || inside(p,cutout0) || inside(p,cutout1)) discard;"
            " vec2 q = abs((uv - .5) * shape.xy) - (shape.xy * .5 - vec2(shape.z + 1.));"
            " float d = length(max(q,0.)) + min(max(q.x,q.y),0.) - shape.z;"
            " float alpha = clamp(min(.5-d, d+shape.w+.5),0.,1.);"
            " gl_FragColor = vec4(.15,.63,1.,alpha);"
            "}";
        const unsigned vs = glCreateShader(vertex_shader), fs = glCreateShader(fragment_shader);
        glShaderSource(vs, 1, &vertex, nullptr);
        glShaderSource(fs, 1, &fragment, nullptr);
        glCompileShader(vs);
        glCompileShader(fs);
        program_ = glCreateProgram();
        glAttachShader(program_, vs);
        glAttachShader(program_, fs);
        glBindAttribLocation(program_, 0, "corner");
        glLinkProgram(program_);
        glDeleteShader(vs);
        glDeleteShader(fs);
        int linked = 0;
        glGetProgramiv(program_, link_status, &linked);
        if (!linked) return false;
        rect_ = glGetUniformLocation(program_, "rect");
        shape_ = glGetUniformLocation(program_, "shape");
        clip_ = glGetUniformLocation(program_, "clip");
        cutouts_[0] = glGetUniformLocation(program_, "cutout0");
        cutouts_[1] = glGetUniformLocation(program_, "cutout1");

        /* Initialized before the guest creates its GL objects. The EGL context owns these resources. */
        unsigned corners_buffer = 0;
        const float corners[] = {0, 0, 1, 0, 0, 1, 1, 1};
        glGenVertexArraysOES(1, &vertices_);
        glBindVertexArrayOES(vertices_);
        glGenBuffers(1, &corners_buffer);
        glBindBuffer(array_buffer, corners_buffer);
        glBufferData(array_buffer, sizeof corners, corners, static_draw);
        glVertexAttribPointer(0, 2, float_type, 0, 0, nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArrayOES(0);
        glBindBuffer(array_buffer, 0);

        ready_ = glGetError() == 0 && rect_ >= 0 && shape_ >= 0 && clip_ >= 0 &&
                 cutouts_[0] >= 0 && cutouts_[1] >= 0;
        if (!ready_) return false;
        mouse_ = load(L"Assets\\MouseCursor.png");
        constexpr const wchar_t *paths[] = {
            L"Assets\\Buttons\\00 A.png", L"Assets\\Buttons\\01 B.png",
            L"Assets\\Buttons\\02 X.png", L"Assets\\Buttons\\03 Y.png",
            L"Assets\\Buttons\\23 LB.png", L"Assets\\Buttons\\24 RB.png",
            L"Assets\\Buttons\\25 View.png", L"Assets\\Buttons\\26 Menu.png",
        };
        static_assert(_countof(paths) == GAME_MENU_BUTTONS);
        for (unsigned i = 0; i < GAME_MENU_BUTTONS; ++i) {
            buttons_[i] = load(paths[i]);
            if (!buttons_[i].texture) xbox_log("game controller prompt %u: PNG unavailable", i);
        }
        return ready_;
    }

    bool cursor_ready() const { return ready_ && mouse_.texture; }

    void draw(const game_menu_view &view, uint64_t selected, bool cursor, int x, int y,
              int width, int height) const
    {
        if (!ready_ || (!cursor && !view.target_count && !selected)) return;
        int previous_framebuffer, previous_viewport[4], previous_program, previous_vertices;
        int previous_active_texture, previous_texture, factors[4], equations[2];
        unsigned char mask[4];
        glGetIntegerv(framebuffer_binding, &previous_framebuffer);
        glGetIntegerv(viewport, previous_viewport);
        glGetIntegerv(current_program, &previous_program);
        glGetIntegerv(vertex_array_binding, &previous_vertices);
        glGetIntegerv(active_texture, &previous_active_texture);
        glActiveTexture(texture0);
        glGetIntegerv(texture_binding, &previous_texture);
        glGetIntegerv(blend_src_rgb, &factors[0]);
        glGetIntegerv(blend_dst_rgb, &factors[1]);
        glGetIntegerv(blend_src_alpha, &factors[2]);
        glGetIntegerv(blend_dst_alpha, &factors[3]);
        glGetIntegerv(equation_rgb, &equations[0]);
        glGetIntegerv(equation_alpha, &equations[1]);
        glGetBooleanv(color_writemask, mask);
        const bool was_blending = glIsEnabled(blend) != 0;
        constexpr unsigned disabled[] = {cull_face, depth_test, scissor_test, stencil_test,
                                         alpha_to_coverage, sample_coverage};
        bool was_enabled[_countof(disabled)];
        for (unsigned i = 0; i < _countof(disabled); ++i) {
            was_enabled[i] = glIsEnabled(disabled[i]) != 0;
            if (was_enabled[i]) glDisable(disabled[i]);
        }

        glBindFramebuffer(framebuffer, 0);
        glViewport(0, 0, width, height);
        glColorMask(1, 1, 1, 1);
        glEnable(blend);
        glBlendEquationSeparate(func_add, func_add);
        glBlendFuncSeparate(src_alpha, one_minus_src_alpha, 1, one_minus_src_alpha);
        glUseProgram(program_);
        glBindVertexArrayOES(vertices_);
        glUniform4f(shape_, 0, 0, 0, 0);
        const unsigned row = game_menu_row_index(&view, selected);
        if (row < view.row_count) {
            const auto bounds = view.rows[row].bounds;
            const auto clip = game_menu_clip(bounds, view.viewport);
            if (clip.w > 0 && clip.h > 0) {
                glUniform4f(shape_, bounds.w, bounds.h, 9 * view.scale, 3 * view.scale);
                clip_rect(clip_, clip, height);
                for (unsigned i = 0; i < GAME_MENU_FOREGROUND; ++i)
                    clip_rect(cutouts_[i], view.foreground[i], height);
                if (view.rows[row].foreground.w > 0)
                    clip_rect(cutouts_[1], view.rows[row].foreground, height);
                glBindTexture(texture_2d, mouse_.texture ? mouse_.texture : buttons_[GAME_MENU_B].texture);
                quad(bounds, width, height);
                glUniform4f(shape_, 0, 0, 0, 0);
                const auto &action = view.rows[row].action;
                if (game_menu_contains(view.viewport, action.bounds))
                    prompt(view, action, width, height);
            }
        }
        for (unsigned i = 0; i < view.target_count; ++i) prompt(view, view.targets[i], width, height);
        if (cursor) {
            const float size = 40.0f * height / 1080.0f;
            // The visible tip of the supplied 128x128 artwork is at (5, 6).
            glBindTexture(texture_2d, mouse_.texture);
            quad({x - size * (5.0f / 128), y - size * (6.0f / 128), size, size}, width, height);
        }

        glBindVertexArrayOES(previous_vertices);
        glBindTexture(texture_2d, previous_texture);
        glActiveTexture(previous_active_texture);
        glUseProgram(previous_program);
        glBlendEquationSeparate(equations[0], equations[1]);
        glBlendFuncSeparate(factors[0], factors[1], factors[2], factors[3]);
        if (!was_blending) glDisable(blend);
        for (unsigned i = 0; i < _countof(disabled); ++i)
            if (was_enabled[i]) glEnable(disabled[i]);
        glColorMask(mask[0], mask[1], mask[2], mask[3]);
        glViewport(previous_viewport[0], previous_viewport[1], previous_viewport[2], previous_viewport[3]);
        glBindFramebuffer(framebuffer, previous_framebuffer);
    }
};

#undef MOUSE_GL_FUNCTIONS

}
#endif
