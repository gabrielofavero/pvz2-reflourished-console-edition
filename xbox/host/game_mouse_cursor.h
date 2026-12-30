/* Composite mouse and controller artwork over the guest frame. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_MOUSE_CURSOR_H
#define PVZ2_GAME_MOUSE_CURSOR_H

#include "packaged_png.h"
#include "game_menu.h"
#include "game_announcements.h"
#include <algorithm>
#include <cmath>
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
    F(void, glUniform1i, int, int) \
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
    struct Banner { Image image; std::wstring action; };
    enum { sprite, fill, dot, clipped_sprite, focus_sprite, mower_progress, shovel_progress };
    Image mouse_{}, corner_{}, lawn_arrow_{}, corner_p2_{}, lawn_arrow_p2_{}, buttons_[GAME_MENU_BUTTONS]{};
    Image footer_[3]{}, events_label_{}, events_stick_{}, loading_{}, unavailable_{}, rail_label_{};
    Image almanac_scroll_label_{}, right_stick_press_{}, dpad_left_{}, dpad_right_{};
    Image mouse_click_label_{}, mouse_sensitivity_label_{}, mouse_exit_label_{}, mouse_chord_plus_{};
    Image chooser_join_player_{}, chooser_join_press_{}, chooser_join_to_join_{};
    Image reconnect_labels_[2]{};
    Image keyboard_labels_[GAME_KEY_COLLECT]{};
    AnnouncementDownload announcement_download_;
    std::vector<Banner> banners_;
    unsigned banner_ = 0;
    int slide_direction_ = 0;
    double slide_start_ = 0;
    float slide_ = 0;
    bool announcements_open_ = false, announcements_finished_ = false;
    unsigned program_ = 0, vertices_ = 0;
    int rect_ = -1, mode_ = -1, tint_ = -1, clip_ = -1, cutouts_[1 + GAME_MENU_ROW_FOREGROUND]{};
    bool ready_ = false;

    Image upload(UINT width, UINT height, const BYTE *pixels) const
    {
        Image image{0, width, height};
        int previous;
        glGetIntegerv(texture_binding, &previous);
        glGenTextures(1, &image.texture);
        glBindTexture(texture_2d, image.texture);
        glTexParameteri(texture_2d, 0x2801, 0x2601); // GL_TEXTURE_MIN_FILTER, GL_LINEAR
        glTexParameteri(texture_2d, 0x2800, 0x2601); // GL_TEXTURE_MAG_FILTER, GL_LINEAR
        glTexParameteri(texture_2d, 0x2802, 0x812f); // GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE
        glTexParameteri(texture_2d, 0x2803, 0x812f); // GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE
        glTexImage2D(texture_2d, 0, rgba, width, height, 0, rgba, unsigned_byte, pixels);
        glBindTexture(texture_2d, previous);
        return glGetError() == 0 ? image : Image{};
    }

    Image load(const wchar_t *path) const
    {
        UINT width, height;
        std::vector<BYTE> pixels;
        return load_packaged_png(path, 1024, 256, pixels, width, height) ?
            upload(width, height, pixels.data()) : Image{};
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

    void foreground_mask(int uniform, const game_menu_foreground &foreground, int height) const
    {
        const auto &r = foreground.bounds;
        // A negative width tells the shader to use the inscribed ellipse.
        glUniform4f(uniform, r.x, height - r.y - r.h, foreground.ellipse ? -r.w : r.w, r.h);
    }

    static float corner_focus_wave(const game_menu_rect &bounds, double time)
    {
        constexpr double pi = 3.141592653589793;
        return std::min(bounds.w, bounds.h) * 0.018f * static_cast<float>(std::sin(time * pi));
    }

    void draw_corner_focus(const game_menu_view &view, const game_menu_row &row, game_menu_rect clip,
                           int width, int height, float bob = 0, float expansion = 0, unsigned red_corners = 0) const
    {
        const auto &bounds = row.bounds;
        const auto visible = game_menu_clip(bounds, clip);
        if (!corner_.texture || visible.w <= 0 || visible.h <= 0) return;

        const float aspect = static_cast<float>(corner_.width) / corner_.height;
        const float corner_fraction = view.zen.shop || view.almanac.tab == GAME_MENU_ALMANAC_POWERS ||
                                      view.selection_group == GAME_MENU_LIST_STORE ? 0.15f :
                                      view.map == GAME_MENU_MAP_LEVELS && !view.map_events.open ? 0.37f : 0.25f;
        const float h = std::min({bounds.h * corner_fraction, bounds.w * 0.5f / aspect, view.surface.h * 0.08f});
        const float w = h * aspect;
        const float outset = h * 0.06f + expansion;
        const float left = bounds.x - outset, right = bounds.x + bounds.w + outset;
        const float top = bounds.y - outset + bob, bottom = bounds.y + bounds.h + outset + bob;

        clip_rect(clip_, clip, height);
        foreground_mask(cutouts_[0], {view.scrollbar, 0}, height);
        for (unsigned i = 0; i < GAME_MENU_ROW_FOREGROUND; ++i)
            foreground_mask(cutouts_[i + 1], row.foreground[i], height);
        glUniform1i(mode_, focus_sprite);
        const float xs[] = {left, right, left, right};
        const float ys[] = {top, top, bottom, bottom};
        glBindTexture(texture_2d, corner_.texture);
        for (unsigned i = 0; i < 4; ++i) {
            const bool red = (red_corners & (1u << i)) && corner_p2_.texture;
            if (red) glBindTexture(texture_2d, corner_p2_.texture);
            const float corner_h = red ? w * corner_p2_.height / corner_p2_.width : h;
            quad({xs[i], ys[i], i & 1 ? -w : w, i & 2 ? -corner_h : corner_h}, width, height);
            if (red) glBindTexture(texture_2d, corner_.texture);
        }
        glUniform1i(mode_, sprite);
    }

    unsigned banner_index(int offset) const
    {
        const int count = static_cast<int>(banners_.size());
        return (static_cast<int>(banner_) + offset + count) % count;
    }

    bool announcement_selectable() const
    {
        return !banners_.empty() && !slide_direction_ && !banners_[banner_].action.empty();
    }

    void label(const Image &image, float x, float y, float h, int width, int height) const
    {
        if (!image.texture) return;
        glBindTexture(texture_2d, image.texture);
        quad({x, y, h * image.width / image.height, h}, width, height);
    }

    void draw_announcements(const game_menu_rect &surface, bool keyboard, int width, int height) const
    {
        glUniform1i(mode_, fill);
        glUniform4f(tint_, 0, 0, 0, 0.68f);
        quad(surface, width, height);
        glUniform4f(tint_, 1, 1, 1, 1);

        const float center_x = surface.x + surface.w * 0.5f;
        const float center_y = surface.y + surface.h * 0.5f;
        if (!banners_.empty()) {
            const float card_w = surface.w * 0.568f;
            const float card_h = surface.h * 0.35f;
            const float spacing = surface.w * 0.588f;
            clip_rect(clip_, surface, height);
            glUniform1i(mode_, clipped_sprite);
            const int extent = banners_.size() > 1 ? 2 : 0;
            for (int offset = -extent; offset <= extent; ++offset) {
                const auto &image = banners_[banner_index(offset)].image;
                const float x = center_x + (offset + slide_) * spacing;
                const float w = std::min(card_w, card_h * image.width / image.height);
                const float h = w * image.height / image.width;
                if (x + w * 0.5f <= surface.x || x - w * 0.5f >= surface.x + surface.w) continue;
                glBindTexture(texture_2d, image.texture);
                quad({x - w * 0.5f, center_y - h * 0.5f, w, h}, width, height);
            }
            glUniform1i(mode_, dot);
            const float dot = surface.h * 0.029f;
            const float pitch = dot * 1.66f;
            const float first = center_x - (pitch * (banners_.size() - 1) + dot) * 0.5f;
            for (unsigned i = 0; i < banners_.size(); ++i) {
                if (i == banner_) glUniform4f(tint_, 0.82f, 0.96f, 0.32f, 1);
                else glUniform4f(tint_, 0.40f, 0.36f, 0.51f, 1);
                quad({first + pitch * i, surface.y + surface.h * 0.707f, dot, dot}, width, height);
            }
        } else {
            const auto &message = announcements_finished_ ? unavailable_ : loading_;
            const float h = surface.h * 0.044f;
            glUniform1i(mode_, sprite);
            const float w = message.height ? h * message.width / message.height : 0;
            label(message, center_x - w * 0.5f, center_y - h * 0.5f, h, width, height);
        }

        glUniform1i(mode_, sprite);
        glUniform4f(tint_, 1, 1, 1, 1);
        if (keyboard) return;
        const float glyph = surface.h * 0.039f;
        const float y = surface.y + surface.h * 0.938f;
        for (unsigned i = 0; i < _countof(game_announcement_footer); ++i) {
            const auto &item = game_announcement_footer[i];
            if (item.button == GAME_MENU_A && !announcement_selectable()) continue;
            const float x = surface.x + surface.w * item.x;
            label(buttons_[item.button], x, y, glyph, width, height);
            label(footer_[i], x + glyph * 1.08f, y + glyph * 0.14f, glyph * 0.72f, width, height);
        }
    }

    static float bumper_prompt_height(game_menu_rect surface)
    {
        return surface.h * 0.029f;
    }

    void prompt(const game_menu_view &view, const game_menu_target &target, int width, int height) const
    {
        if (view.keyboard_prompts || !target.enabled || target.hide_prompt || target.button >= GAME_MENU_BUTTONS) return;
        const auto &line = view.inline_label;
        if (line.kind && line.kind == target.inline_glyph && line.widget == target.widget &&
            line.button == target.button) return;
        const auto &image = buttons_[target.button];
        if (!image.texture) return;
        const auto &bounds = target.anchor_bounds.h > 0 ? target.anchor_bounds : target.bounds;
        if (bounds.w <= 0 || bounds.h <= 0) return;
        if (target.anchor == GAME_MENU_REPLACE_ICON) {
            draw_glyph_ink(target.button, bounds, target.hit_bounds, width, height);
            return;
        }
        if (target.anchor == GAME_MENU_REPLACE_INFO) {
            const float h = std::min(bounds.w, bounds.h) * 0.94f;
            const float w = h * (image.width - 4) / (image.height - 4);
            draw_glyph_ink(target.button, {bounds.x + (bounds.w - w) / 2, bounds.y + (bounds.h - h) / 2, w, h},
                           target.hit_bounds, width, height);
            return;
        }
        // Each supplied PNG has two transparent pixels above and below its glyph.
        const bool store = view.selection_group == GAME_MENU_LIST_STORE;
        const bool header = target.anchor == GAME_MENU_HEADER;
        const bool dialog_tab = target.anchor == GAME_MENU_DIALOG_TAB_LEFT || target.anchor == GAME_MENU_DIALOG_TAB_RIGHT;
        const bool dialog_close = target.anchor == GAME_MENU_DIALOG_CLOSE;
        constexpr float tab_gap_fraction = 0.15f;
        float glyph_height = 57 * view.scale;
        if (dialog_tab) {
            float room = view.surface.w;
            for (unsigned i = 0; i < view.target_count; ++i) {
                const auto &tab = view.targets[i];
                const auto &edge = tab.anchor_bounds.w > 0 ? tab.anchor_bounds : tab.bounds;
                if (tab.anchor == GAME_MENU_DIALOG_TAB_LEFT)
                    room = std::min(room, edge.x - view.surface.x);
                else if (tab.anchor == GAME_MENU_DIALOG_TAB_RIGHT)
                    room = std::min(room, view.surface.x + view.surface.w - edge.x - edge.w);
            }
            // Use the same size on both sides when a tab is close to the edge of the screen.
            const float width_per_height = float(image.width) / (image.height - 4);
            glyph_height = std::min(view.surface.h * 0.036f, room / (width_per_height + tab_gap_fraction));
            if (glyph_height <= 0) return;
        } else if (dialog_close)
            glyph_height = view.surface.h * 0.036f;
        else if (target.compact_prompt || view.selection_group == GAME_MENU_LIST_ARCADE_HUB ||
                 view.selection_group == GAME_MENU_LIST_ARCADE_LEVELS)
            glyph_height = 28 * view.scale;
        else if (store)
            glyph_height = 31 * view.scale;
        else if (game_menu_event_track(view.selection_group))
            glyph_height = 30 * view.scale;
        // Corner bumpers share the gameplay legend size and keep the wider PNG proportions.
        const bool corner_bumper = (header || target.anchor == GAME_MENU_OVERLAP) &&
            (target.button == GAME_MENU_LB || target.button == GAME_MENU_RB);
        const float size = corner_bumper ? bumper_prompt_height(view.surface) / image.height :
                                           glyph_height / (image.height - 4);
        const float w = image.width * size, h = image.height * size;
        /* Sit the prompt slightly inside the control's upper-left corner. */
        float x = bounds.x - w * 0.35f;
        float y = bounds.y - h * 0.33f;
        if (target.anchor == GAME_MENU_STORE_PROMPT) {
            // The cart extends beyond the green frame. Place View just inside its corner.
            x = bounds.x + bounds.w * 0.12f - w * 0.5f;
            y = bounds.y + bounds.h * 0.19f - h * 0.5f;
        } else if (target.anchor == GAME_MENU_BOARD_CORNER) {
            // Pause and Fast Forward have padding around the visible button frame.
            x = bounds.x - w * 0.14f;
            y = bounds.y - h * 0.19f;
        } else if (dialog_close) {
            // Center B on the upper-left rim of the X button, inside the tab's top edge.
            x = bounds.x + bounds.w * 0.10f - w * 0.5f;
            y = bounds.y + bounds.h * 0.17f - h * 0.5f;
        } else if (dialog_tab) {
            const float gap = glyph_height * tab_gap_fraction;
            x = target.anchor == GAME_MENU_DIALOG_TAB_LEFT ? bounds.x - w - gap : bounds.x + bounds.w + gap;
            y = bounds.y + (bounds.h - h) * 0.5f;
        } else if (header && target.button == GAME_MENU_X) {
            // Center the prompt on the upper-left rim of the circular quest artwork.
            x = bounds.x + bounds.w * 0.1464f - w * 0.5f;
            y = bounds.y + bounds.h * 0.1464f - h * 0.5f;
        } else if (target.anchor == GAME_MENU_CENTER) {
            x = bounds.x + (bounds.w - w) / 2;
            y = bounds.y + (bounds.h - h) / 2;
        } else if (target.anchor == GAME_MENU_SHOVEL_PROMPT) {
            x = bounds.x + bounds.w * 0.14f - w * 0.5f;
            y = bounds.y + bounds.h * 0.21f - h * 0.5f;
        } else if (target.anchor == GAME_MENU_CIRCULAR_INSET) {
            // Keep the hint over the upper-left rim and clear of the X or arrow in the center.
            x += (bounds.x + (bounds.w - w) * 0.5f - x) * 0.11f;
            y += (bounds.y + (bounds.h - h) * 0.5f - y) * 0.20f;
        } else if (target.anchor == GAME_MENU_TAB_LEFT || target.anchor == GAME_MENU_TAB_RIGHT) {
            const bool left = target.anchor == GAME_MENU_TAB_LEFT;
            x = left ? bounds.x - w : bounds.x + bounds.w;
            y = bounds.y + (bounds.h - h) / 2;
        }
        x = std::clamp(x, view.surface.x, std::max(view.surface.x, view.surface.x + view.surface.w - w));
        y = std::clamp(y, view.surface.y, std::max(view.surface.y, view.surface.y + view.surface.h - h));
        glBindTexture(texture_2d, image.texture);
        quad({x, y, w, h}, width, height);
    }

    void draw_glyph_ink(unsigned button, game_menu_rect bounds, game_menu_rect clip, int width, int height) const
    {
        if (bounds.w <= 0 || bounds.h <= 0 || clip.w <= 0 || clip.h <= 0) return;
        const auto art = button == GAME_MENU_LS ? events_stick_ :
                         button == GAME_MENU_RS ? right_stick_press_ :
                         button == GAME_MENU_RS_TILT ? buttons_[GAME_MENU_RS] :
                         button == GAME_MENU_DPAD_LEFT_GLYPH ? dpad_left_ :
                         button == GAME_MENU_DPAD_RIGHT_GLYPH ? dpad_right_ :
                         button < GAME_MENU_BUTTONS ? buttons_[button] : Image{};
        if (!art.texture || art.width <= 4 || art.height <= 4) return;
        // Restore the two pixels of PNG padding on each edge around the visible ink.
        const float sx = bounds.w / (art.width - 4), sy = bounds.h / (art.height - 4);
        clip_rect(clip_, clip, height);
        glUniform1i(mode_, clipped_sprite);
        glBindTexture(texture_2d, art.texture);
        quad({bounds.x - 2 * sx, bounds.y - 2 * sy, art.width * sx, art.height * sy}, width, height);
        glUniform1i(mode_, sprite);
    }

    void draw_map_legend(const game_menu_view &view, int width, int height) const
    {
        const auto &surface = view.surface;
        const float glyph = surface.h * 0.036f;
        const float x = surface.x + glyph * 0.8f;
        const float y = surface.y + surface.h - glyph * 1.27f;
        label(buttons_[GAME_MENU_A], x, y, glyph, width, height);
        label(footer_[0], x + glyph * 1.06f, y + glyph * 0.14f, glyph * 0.72f, width, height);
        if (view.map_events.count) {
            const float events = x + glyph * 3.45f;
            label(events_stick_, events, y, glyph, width, height);
            label(events_label_, events + glyph * 1.12f, y + glyph * 0.14f, glyph * 0.72f, width, height);
        }
    }

    void draw_map_events(const game_menu_view &view, int width, int height) const
    {
        const auto layout = game_map_layout_events(view.surface, view.map_events.count);
        game_menu_row row{};
        row.bounds = layout.cards[view.map_events.selected];
        draw_corner_focus(view, row, layout.content, width, height);
        glUniform1i(mode_, sprite);
        glUniform4f(tint_, 1, 1, 1, 1);
        game_menu_target action{};
        action.enabled = 1;
        action.bounds = layout.close;
        action.anchor = GAME_MENU_DIALOG_CLOSE;
        action.button = GAME_MENU_B;
        prompt(view, action, width, height);
        action.bounds = row.bounds;
        action.anchor = GAME_MENU_OVERLAP;
        action.button = GAME_MENU_A;
        prompt(view, action, width, height);
    }

    void draw_almanac_legend(const game_menu_rect &surface, int width, int height) const
    {
        const float glyph = surface.h * 0.045f;
        const float x = surface.x + surface.w * 0.43f;
        const float y = surface.y + surface.h * 0.032f;
        label(buttons_[GAME_MENU_RS], x, y, glyph, width, height);
        label(almanac_scroll_label_, x + glyph * 1.14f, y + glyph * 0.14f, glyph * 0.72f, width, height);
    }

    void draw_chooser_join_prompt(const game_menu_view &view, int width, int height) const
    {
        const auto &anchor = view.chooser_join_anchor;
        const auto &menu = buttons_[GAME_MENU_MENU];
        if (anchor.w <= 0 || anchor.h <= 0 || !menu.texture ||
            !chooser_join_player_.texture || !chooser_join_press_.texture || !chooser_join_to_join_.texture)
            return;

        // Match the width and spacing of the reference lettering, keeping the Menu art proportional.
        const float line_height = anchor.h * 0.30f;
        const auto text_width = [line_height](const Image &image) {
            return line_height * 1.62f * image.width / image.height;
        };
        const float center = anchor.x + anchor.w * 0.5f;
        const float instruction_y = anchor.y - anchor.h * 0.24f - line_height;
        const float title_y = instruction_y - line_height * 1.18f;
        const float glyph_height = line_height * 0.96f;
        const float glyph_width = glyph_height * menu.width / menu.height;
        const float gap = line_height * 0.56f;
        const float press_width = text_width(chooser_join_press_);
        const float end_width = text_width(chooser_join_to_join_);
        const float instruction_width = press_width + end_width + glyph_width + 2 * gap;
        const float start = center - instruction_width * 0.5f;
        const game_menu_rect title = {center - text_width(chooser_join_player_) * 0.5f, title_y,
                                      text_width(chooser_join_player_), line_height};
        if (!game_menu_contains(view.surface, title) ||
            !game_menu_contains(view.surface, {start, instruction_y, instruction_width, line_height}))
            return;

        const auto draw_text = [&](const Image &image, game_menu_rect bounds) {
            glBindTexture(texture_2d, image.texture);
            quad(bounds, width, height);
        };
        glUniform1i(mode_, sprite);
        glUniform4f(tint_, 1, 1, 1, 1);
        draw_text(chooser_join_player_, title);
        draw_text(chooser_join_press_, {start, instruction_y, press_width, line_height});
        const float glyph_x = start + press_width + gap;
        label(menu, glyph_x, instruction_y + (line_height - glyph_height) * 0.5f,
              glyph_height, width, height);
        draw_text(chooser_join_to_join_, {glyph_x + glyph_width + gap, instruction_y, end_width, line_height});
    }

    void draw_controller_reconnect(const game_menu_view &view, int width, int height) const
    {
        if (!view.reconnect_player || view.surface.w <= 0 || view.surface.h <= 0) return;
        const auto &text = reconnect_labels_[view.reconnect_player - 1];
        const auto &menu = buttons_[GAME_MENU_MENU];
        if (!text.texture || !menu.texture) return;
        const float h = view.surface.h * 0.033f;
        const float text_width = h * text.width / text.height;
        const float icon_width = h * menu.width / menu.height;
        const float gap = h * 0.25f;
        const float line_width = text_width + gap + icon_width;
        const float x = view.surface.x + (view.surface.w - line_width) * 0.5f;
        const float y = view.surface.y + view.surface.h * 0.04f;
        const game_menu_rect panel = {x - h * 0.5f, y - h * 0.25f, line_width + h, h * 1.5f};
        if (!game_menu_contains(view.surface, panel)) return;
        glUniform1i(mode_, fill);
        glUniform4f(tint_, 0, 0, 0, 0.82f);
        quad(panel, width, height);
        glUniform1i(mode_, sprite);
        glUniform4f(tint_, 1, 1, 1, 1);
        label(text, x, y, h, width, height);
        label(menu, x + text_width + gap, y, h, width, height);
    }

    void draw_lawn_arrow(const game_gameplay_view &board, const game_gameplay_cursor_view &cursor,
                         int width, int height, unsigned colors = 0) const
    {
        if (!lawn_arrow_.texture) return;
        const auto &cell = cursor.cell;
        const float w = cell.w * 0.36f;
        const float h = w * lawn_arrow_.height / lawn_arrow_.width;
        constexpr double tau = 6.283185307179586;
        const float bob = board.camel_matching ? 0 : cell.w * 0.023f * (float)std::sin(cursor.animation_time * tau);
        const float tip_y = board.level_won ? cursor.aim_y : cursor.aim_y - cell.h * 0.02f + bob;
        const game_menu_rect bounds{cursor.aim_x - w * 0.5f, tip_y - h, w, h};
        if (colors == 2 && lawn_arrow_p2_.texture) {
            // Both 285×172 PNGs use the same canvas and alpha bounds. Clip each
            // full sprite at the center so the seam preserves the original UVs.
            glUniform1i(mode_, clipped_sprite);
            glBindTexture(texture_2d, lawn_arrow_.texture);
            clip_rect(clip_, {bounds.x, bounds.y, w / 2, h}, height);
            quad(bounds, width, height);
            glBindTexture(texture_2d, lawn_arrow_p2_.texture);
            clip_rect(clip_, {bounds.x + w / 2, bounds.y, w / 2, h}, height);
            quad(bounds, width, height);
            glUniform1i(mode_, sprite);
        } else {
            glBindTexture(texture_2d, colors && lawn_arrow_p2_.texture ? lawn_arrow_p2_.texture : lawn_arrow_.texture);
            quad(bounds, width, height);
        }
    }

    void draw_coop_cursors(const game_menu_view &view, double time, int width, int height) const
    {
        const auto &board = view.gameplay;
        const auto &p2 = board.second;
        const bool both = board.show_cursor && p2.show_cursor;
        const bool same_cell = both && board.cell.x == p2.cell.x && board.cell.y == p2.cell.y;
        const bool same_packet = both && board.packet && board.packet == p2.packet;
        const float tolerance = view.surface.h / 1080.0f;
        const bool same_arrow = both && std::abs(board.aim_x - p2.aim_x) <= tolerance &&
            std::abs(board.aim_y - p2.aim_y) <= tolerance;
        const auto draw = [&](const game_gameplay_cursor_view &cursor, unsigned player) {
            if (!cursor.show_cursor) return;
            game_menu_row focus{};
            const unsigned red = player ? 15 : 0;
            if (!player || !same_packet) {
                focus.bounds = cursor.seed_focus;
                draw_corner_focus(view, focus, view.surface, width, height, 0, 0, same_packet ? 1 : red);
            }
            if (!player || !same_cell) {
                focus.bounds = cursor.cell;
                draw_corner_focus(view, focus, view.surface, width, height, corner_focus_wave(focus.bounds, time),
                                  0, same_cell ? 1 : red);
            }
            if (!player || !same_arrow) draw_lawn_arrow(board, cursor, width, height, same_arrow ? 2 : player);
            const auto progress = [&](float amount, const game_menu_rect &bounds, unsigned mode, unsigned glyph) {
                if (amount <= 0 || bounds.w <= 0 || bounds.h <= 0) return;
                const float d = std::min(bounds.w, bounds.h) * (mode == mower_progress ? 0.75f : 0.45f);
                const float x = bounds.x + bounds.w * (player ? 0.24f : 0.76f) - d / 2;
                const float y = bounds.y + bounds.h * 0.79f - d / 2;
                glUniform1i(mode_, mode);
                glUniform4f(tint_, player ? 0.98f : 0.78f, player ? 0.34f : 0.95f, 0.34f, amount);
                quad({x, y, d, d}, width, height);
                glUniform4f(tint_, 1, 1, 1, 1);
                draw_glyph_ink(glyph, {x + d * 0.22f, y + d * 0.22f, d * 0.56f, d * 0.56f},
                               view.surface, width, height);
                glUniform1i(mode_, sprite);
            };
            progress(cursor.hold_progress, cursor.mower_hold, mower_progress, GAME_MENU_A);
            progress(cursor.shovel_progress, cursor.cell, shovel_progress, GAME_MENU_B);
            progress(cursor.food_progress, board.food_buy, shovel_progress, GAME_MENU_Y);
        };
        draw(board, 0);
        draw(p2, 1);
    }

    void draw_mouse_legend(const game_menu_view &view, int width, int height) const
    {
        const auto &surface = view.surface;
        const auto &board = view.gameplay;
        const auto &a = buttons_[GAME_MENU_A];
        const auto &rt = buttons_[GAME_MENU_RT];
        if (!a.texture || !rt.texture || !dpad_left_.texture || !dpad_right_.texture ||
            !mouse_click_label_.texture || !mouse_sensitivity_label_.texture) return;

        const auto aspect = [](const Image &art) { return static_cast<float>(art.width) / art.height; };
        constexpr float gap = 0.14f, text_height = 0.74f, plus_height = 0.43f;
        const float click_width = aspect(a) + aspect(rt) + 2 * gap + text_height * aspect(mouse_click_label_);
        const float speed_width = aspect(dpad_left_) + aspect(dpad_right_) + 2 * gap +
                                  text_height * aspect(mouse_sensitivity_label_);
        const float glyph = std::min(surface.h * 0.029f, surface.w / (std::max(click_width, speed_width) + 1.16f));
        if (glyph <= 0) return;
        const float x = surface.x + glyph * 0.58f;
        const float y = surface.y + surface.h - glyph * 1.32f;
        const float line_step = glyph * 1.12f;
        const auto draw_row = [&](float row_y, const Image &first, const Image &second, const Image &copy,
                                  const Image *plus = nullptr) {
            float left = x;
            const auto draw = [&](const Image &art, float scale) {
                const float h = glyph * scale;
                label(art, left, row_y + (glyph - h) * 0.5f, h, width, height);
                left += h * aspect(art) + glyph * gap;
            };
            draw(first, 1);
            if (plus) draw(*plus, plus_height);
            draw(second, 1);
            draw(copy, text_height);
        };

        if (events_stick_.texture && right_stick_press_.texture && mouse_chord_plus_.texture && mouse_exit_label_.texture) {
            const float exit_width = glyph * (aspect(events_stick_) + aspect(right_stick_press_) +
                plus_height * aspect(mouse_chord_plus_) + 3 * gap + text_height * aspect(mouse_exit_label_));
            const game_menu_rect exit_row{x, y - 2 * line_step, exit_width, glyph};
            const auto overlaps = [&](game_menu_rect bounds) {
                const auto intersection = game_menu_clip(exit_row, bounds);
                return intersection.w > 0 && intersection.h > 0;
            };
            bool fits = game_menu_contains(surface, exit_row) && !overlaps(board.lawn) && !overlaps(board.food_buy);
            for (const auto &mower : board.mowers) fits = fits && !overlaps(mower);
            for (unsigned i = 0; i < view.target_count && fits; ++i)
                fits = !overlaps(view.targets[i].bounds);
            if (fits)
                draw_row(exit_row.y, events_stick_, right_stick_press_, mouse_exit_label_, &mouse_chord_plus_);
        }
        draw_row(y - line_step, a, rt, mouse_click_label_);
        draw_row(y, dpad_left_, dpad_right_, mouse_sensitivity_label_);
    }

    void draw_gameplay(const game_menu_view &view, double time, int width, int height) const
    {
        const auto &board = view.gameplay;
        if (board.coop && !board.level_won) {
            draw_coop_cursors(view, time, width, height);
            if (board.camel_matching) return;
        } else if (!board.show_cursor && !board.food_holding && !board.shovel_holding) return;
        else if (board.camel_matching) {
            game_menu_row focus{};
            focus.bounds = board.cell;
            draw_corner_focus(view, focus, view.surface, width, height);
            draw_lawn_arrow(board, board, width, height);
            return;
        }
        if (board.level_won) {
            game_menu_row focus{};
            focus.bounds = board.cell;
            draw_corner_focus(view, focus, view.surface, width, height, corner_focus_wave(focus.bounds, time));
            draw_lawn_arrow(board, board, width, height);
            return;
        }
        if (!board.coop && board.hold_progress > 0) {
            const auto &mower = board.mower_hold;
            const float diameter = std::min(mower.w, mower.h) * 0.92f;
            glUniform1i(mode_, mower_progress);
            glUniform4f(tint_, 0.90f, 0.30f, 0.24f, board.hold_progress);
            quad({mower.x + (mower.w - diameter) * 0.5f, mower.y + (mower.h - diameter) * 0.5f,
                  diameter, diameter}, width, height);
            glUniform4f(tint_, 1, 1, 1, 1);
            glUniform1i(mode_, sprite);
        }

        if (!board.coop && board.food_holding && board.food_buy.w > 0 && board.food_buy.h > 0) {
            const auto &buy = board.food_buy;
            const float d = std::min(buy.w, buy.h);
            const float x = buy.x + (buy.w - d) * 0.5f, y = buy.y + (buy.h - d) * 0.5f;
            glUniform1i(mode_, shovel_progress);
            glUniform4f(tint_, 0.78f, 0.95f, 0.34f, board.food_progress);
            quad({x, y, d, d}, width, height);
            const float glyph = d * 0.57f;
            glUniform4f(tint_, 1, 1, 1, 1);
            draw_glyph_ink(GAME_MENU_Y, {x + (d - glyph) * 0.5f, y + (d - glyph) * 0.5f, glyph, glyph},
                           view.surface, width, height);
            glUniform1i(mode_, sprite);
        }

        if (!board.coop && board.show_cursor) {
            game_menu_row focus{};
            focus.bounds = board.seed_focus;
            draw_corner_focus(view, focus, view.surface, width, height);
            focus.bounds = board.cell;
            draw_corner_focus(view, focus, view.surface, width, height, corner_focus_wave(focus.bounds, time));
        }
        if (!board.coop && board.shovel_holding) {
            const auto &cell = board.cell;
            const float d = std::min(cell.w, cell.h) * 0.54f;
            const float x = cell.x + cell.w * 0.92f - d * 0.5f;
            const float y = cell.y + cell.h * 0.83f - d * 0.5f;
            glUniform1i(mode_, shovel_progress);
            glUniform4f(tint_, 0.78f, 0.95f, 0.34f, board.shovel_progress);
            quad({x, y, d, d}, width, height);
            const float glyph = d * 0.57f;
            glUniform4f(tint_, 1, 1, 1, 1);
            if (!view.keyboard_prompts)
                draw_glyph_ink(GAME_MENU_B, {x + (d - glyph) * 0.5f, y + (d - glyph) * 0.5f, glyph, glyph},
                               view.surface, width, height);
            glUniform1i(mode_, sprite);
        } else if (!board.coop && board.show_cursor) {
            draw_lawn_arrow(board, board, width, height);
        }

        if (!board.mouse_legend && !view.keyboard_prompts && (board.rail_hint || board.seed_count)) {
            const auto &surface = view.surface;
            const float glyph = surface.h * 0.029f;
            const float x = surface.x + glyph * 0.58f;
            const float y = surface.y + surface.h - glyph * 1.32f;
            if (board.seed_count) {
                const float bumper_height = bumper_prompt_height(surface);
                label(buttons_[GAME_MENU_LB], x, y, bumper_height, width, height);
                label(buttons_[GAME_MENU_RB], x + glyph * 1.72f, y, bumper_height, width, height);
                label(footer_[0], x + glyph * 3.5f, y + glyph * 0.13f, glyph * 0.74f, width, height);
            }
            if (board.rail_hint && rail_label_.texture && buttons_[GAME_MENU_RS].texture) {
                const float rail_y = board.seed_count ? y - glyph * 1.12f : y;
                label(buttons_[GAME_MENU_RS], x, rail_y, glyph, width, height);
                label(rail_label_, x + glyph * 1.08f, rail_y + glyph * 0.13f, glyph * 0.74f, width, height);
            }
        }
    }

    void draw_keyboard_labels(const game_menu_view &view, int width, int height) const
    {
        for (unsigned key = 0; key < GAME_KEY_COLLECT; ++key) {
            const auto &image = keyboard_labels_[key];
            const auto bounds = game_play_key_bounds(view, key);
            if (!image.texture || bounds.w <= 0 || bounds.h <= 0) continue;
            const float h = std::min(bounds.h * 0.52f, bounds.w * image.height / image.width);
            const float w = h * image.width / image.height;
            const float inset = std::min(bounds.h * 0.08f, bounds.w - w);
            const float x = key == GAME_KEY_PLANT_FOOD ? bounds.x : bounds.x + bounds.w - w - inset;
            const float y = bounds.y + (key == GAME_KEY_SHOVEL || key == GAME_KEY_PLANT_FOOD ? bounds.h - h : 0);
            const float shadow = std::max(1.0f, h * 0.045f);
            glUniform4f(tint_, 0.08f, 0.06f, 0.02f, 1);
            label(image, x + shadow, y + shadow, h, width, height);
            glUniform4f(tint_, 1, 0.89f, 0.20f, 1);
            label(image, x, y, h, width, height);
        }
        glUniform4f(tint_, 1, 1, 1, 1);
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
        static_assert(GAME_MENU_ROW_FOREGROUND == 2);
        const char *fragment =
            "precision highp float; varying vec2 uv; uniform sampler2D image;"
            "uniform int mode; uniform vec4 tint, clip, cutout0, cutout1, cutout2;"
            "bool inside(vec2 p, vec4 r) { return all(greaterThanEqual(p,r.xy)) && all(lessThan(p,r.zw)); }"
            "bool covered(vec2 p, vec4 mask) {"
            " vec2 size = vec2(abs(mask.z), mask.w);"
            " if (!inside(p, vec4(mask.xy, mask.xy + size))) return false;"
            " if (mask.z >= 0.) return true;"
            " vec2 radial = 2. * (p - mask.xy) / size - 1.;"
            " return dot(radial, radial) <= 1.;"
            "}"
            "void main() {"
            " vec2 p = gl_FragCoord.xy;"
            " if ((mode == 3 || mode == 4) && !inside(p,clip)) discard;"
            " if (mode == 4 && (covered(p,cutout0) || covered(p,cutout1) || covered(p,cutout2))) discard;"
            " if (mode == 1) gl_FragColor = tint;"
            " else if (mode == 2) gl_FragColor = vec4(tint.rgb,tint.a*(1.-smoothstep(.46,.5,length(uv-.5))));"
            " else if (mode == 5) {"
            "  vec2 d = uv - .5;"
            "  float angle = fract(atan(d.x, -d.y) / 6.2831853 + 1.);"
            "  float filled = 1. - step(tint.a, angle);"
            "  gl_FragColor = vec4(mix(tint.rgb, vec3(1.), filled),"
            "                      mix(.27, .56, filled) * (1. - smoothstep(.47, .5, length(d))));"
            " }"
            " else if (mode == 6) {"
            "  vec2 d = uv - .5;"
            "  float r = length(d);"
            "  float angle = fract(atan(d.x, -d.y) / 6.2831853 + 1.);"
            "  float track = smoothstep(.31,.34,r) * (1.-smoothstep(.44,.46,r));"
            "  vec3 ring = mix(vec3(.30,.33,.22), tint.rgb, 1.-step(tint.a, angle));"
            "  gl_FragColor = vec4(mix(vec3(.09,.12,.07),ring,track),1.-smoothstep(.47,.5,r));"
            " }"
            " else gl_FragColor = texture2D(image, uv) * tint;"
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
        mode_ = glGetUniformLocation(program_, "mode");
        tint_ = glGetUniformLocation(program_, "tint");
        clip_ = glGetUniformLocation(program_, "clip");
        cutouts_[0] = glGetUniformLocation(program_, "cutout0");
        cutouts_[1] = glGetUniformLocation(program_, "cutout1");
        cutouts_[2] = glGetUniformLocation(program_, "cutout2");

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

        ready_ = glGetError() == 0 && rect_ >= 0 && mode_ >= 0 && tint_ >= 0 && clip_ >= 0 &&
                 cutouts_[0] >= 0 && cutouts_[1] >= 0 && cutouts_[2] >= 0;
        if (!ready_) return false;
        mouse_ = load(L"Assets\\MouseCursor.png");
        corner_ = load(L"Assets\\SelectionCorner.png");
        lawn_arrow_ = load(L"Assets\\LawnArrow.png");
        corner_p2_ = load(L"Assets\\SelectionCornerP2.png");
        lawn_arrow_p2_ = load(L"Assets\\LawnArrowP2.png");
        if (!corner_p2_.texture || !lawn_arrow_p2_.texture)
            xbox_log("game co-op cursor artwork: PNG unavailable");
        if (!corner_.texture) xbox_log("game selection corner: PNG unavailable");
        constexpr const wchar_t *paths[] = {
            L"Assets\\Buttons\\00 A.png", L"Assets\\Buttons\\01 B.png",
            L"Assets\\Buttons\\02 X.png", L"Assets\\Buttons\\03 Y.png",
            L"Assets\\Buttons\\23 LB.png", L"Assets\\Buttons\\24 RB.png",
            L"Assets\\Buttons\\25 View.png", L"Assets\\Buttons\\26 Menu.png",
            L"Assets\\Buttons\\21 LT.png", L"Assets\\Buttons\\22 RT.png",
            L"Assets\\Buttons\\13 Left Stick Down Arrow Above.png",
            L"Assets\\Buttons\\18 Right Stick Down Arrow Above.png",
        };
        static_assert(_countof(paths) == GAME_MENU_BUTTONS);
        for (unsigned i = 0; i < GAME_MENU_BUTTONS; ++i) {
            buttons_[i] = load(paths[i]);
            if (!buttons_[i].texture) xbox_log("game controller prompt %u: PNG unavailable", i);
        }
        footer_[0] = load(L"Assets\\AnnouncementsSelect.png");
        footer_[1] = load(L"Assets\\AnnouncementsBack.png");
        footer_[2] = load(L"Assets\\AnnouncementsNews.png");
        rail_label_ = load(L"Assets\\RailcartMove.png");
        chooser_join_player_ = load(L"Assets\\ChooserJoinPlayer.png");
        chooser_join_press_ = load(L"Assets\\ChooserJoinPress.png");
        chooser_join_to_join_ = load(L"Assets\\ChooserJoinToJoin.png");
        reconnect_labels_[0] = load(L"Assets\\ReconnectPlayer1.png");
        reconnect_labels_[1] = load(L"Assets\\ReconnectPlayer2.png");
        events_stick_ = load(L"Assets\\Buttons\\19 Left Stick Press.png");
        right_stick_press_ = load(L"Assets\\Buttons\\20 Right Stick Press.png");
        dpad_left_ = load(L"Assets\\Buttons\\06 D-pad Left.png");
        dpad_right_ = load(L"Assets\\Buttons\\07 D-pad Right.png");
        mouse_click_label_ = load(L"Assets\\MouseClick.png");
        mouse_sensitivity_label_ = load(L"Assets\\MouseSensitivity.png");
        mouse_exit_label_ = load(L"Assets\\MouseExit.png");
        mouse_chord_plus_ = load(L"Assets\\MouseChordPlus.png");
        for (unsigned key = 0; key < GAME_KEY_COLLECT; ++key) {
            const auto path = std::wstring(L"Assets\\Keys\\") + game_play_key_labels[key] + L".png";
            keyboard_labels_[key] = load(path.c_str());
        }
        events_label_ = load(L"Assets\\MapEvents.png");
        almanac_scroll_label_ = load(L"Assets\\AlmanacScrollDetails.png");
        loading_ = load(L"Assets\\AnnouncementsLoading.png");
        unavailable_ = load(L"Assets\\AnnouncementsUnavailable.png");
        return ready_;
    }

    bool cursor_ready() const { return ready_ && mouse_.texture; }

    unsigned inline_glyphs() const
    {
        unsigned available = 0;
        if (!ready_) return available;
        if (dpad_left_.texture && dpad_left_.width == 169 && dpad_left_.height == 174)
            available |= 1u << GAME_MENU_DPAD_LEFT_GLYPH;
        if (dpad_right_.texture && dpad_right_.width == 169 && dpad_right_.height == 174)
            available |= 1u << GAME_MENU_DPAD_RIGHT_GLYPH;
        if (events_stick_.texture && events_stick_.width == 149 && events_stick_.height == 161)
            available |= 1u << GAME_MENU_LS;
        if (right_stick_press_.texture && right_stick_press_.width == 149 && right_stick_press_.height == 161)
            available |= 1u << GAME_MENU_RS;
        if (buttons_[GAME_MENU_RS].texture && buttons_[GAME_MENU_RS].width == 163 && buttons_[GAME_MENU_RS].height == 171)
            available |= 1u << GAME_MENU_RS_TILT;
        constexpr unsigned widths[] = {150, 150, 105, 105, 151, 152};
        constexpr unsigned heights[] = {102, 102, 112, 112, 160, 160};
        for (unsigned button = GAME_MENU_LB; button <= GAME_MENU_RT; ++button) {
            const auto &art = buttons_[button];
            const unsigned index = button - GAME_MENU_LB;
            if (art.texture && art.width == widths[index] && art.height == heights[index]) available |= 1u << button;
        }
        for (const unsigned button : {GAME_MENU_A, GAME_MENU_B, GAME_MENU_X, GAME_MENU_Y})
            if (buttons_[button].texture && buttons_[button].width == 143 && buttons_[button].height == 151)
                available |= 1u << button;
        return available;
    }

    std::wstring update_announcements(const game_menu_view &view, double now)
    {
        if (!ready_ || !view.announcements) {
            announcements_open_ = false;
            return {};
        }
        if (!announcements_open_) {
            announcements_open_ = true;
            banner_ = 0;
            slide_direction_ = 0;
            if (banners_.empty()) {
                announcements_finished_ = false;
                announcement_download_.start();
            }
        }
        std::vector<AnnouncementArtwork> artwork;
        if (announcement_download_.take(artwork)) {
            for (auto &card : artwork) {
                const auto image = upload(card.width, card.height, card.pixels.data());
                if (image.texture) banners_.push_back({image, std::move(card.action)});
            }
            announcements_finished_ = true;
        }
        if (banners_.empty()) return {};
        float t = static_cast<float>(std::clamp((now - slide_start_) / 0.20, 0.0, 1.0));
        if (t >= 1) slide_direction_ = 0;
        if (!slide_direction_ && view.announcement_step && banners_.size() > 1) {
            slide_direction_ = view.announcement_step < 0 ? -1 : 1;
            banner_ = banner_index(slide_direction_);
            slide_start_ = now;
            t = 0;
        }
        slide_ = slide_direction_ * (1 - t) * (1 - t) * (1 - t);
        return view.announcement_select && announcement_selectable() ? banners_[banner_].action : std::wstring{};
    }

    bool draw_inline_in_scene(const game_menu_inline_glyph *glyphs, unsigned count, int width, int height) const
    {
        if (!ready_ || !count) return false;
        return draw_pass(width, height, true, [&] {
            for (unsigned i = 0; i < count; ++i) {
                const auto &glyph = glyphs[i];
                draw_glyph_ink(glyph.button, glyph.bounds, glyph.clip, width, height);
            }
        });
    }

    void draw(const game_menu_view &view, uint64_t selected, bool cursor, int x, int y,
              double time, int width, int height) const
    {
        if (!ready_ || (!cursor && !view.target_count && !selected && !view.announcements && !view.map &&
                        !view.inline_label.kind && !view.profile_pencil_label.kind &&
                        !view.map_popup_label.kind && !view.narration_glyphs.actor &&
                        !view.gameplay.show_cursor && !view.gameplay.food_holding && !view.gameplay.shovel_holding &&
                        !view.gameplay.mouse_legend &&
                        !view.zen.show_cursor && !view.chooser_header_hint.enabled && !view.chooser_join_anchor.w &&
                        !view.reconnect_player && !(view.keyboard_prompts && view.gameplay.board))) return;
        draw_pass(width, height, false, [&] { draw_menu(view, selected, cursor, x, y, time, width, height); });
    }

private:
    template<typename Draw>
    bool draw_pass(int width, int height, bool scene, Draw draw_content) const
    {
        int previous_framebuffer, previous_viewport[4], previous_program, previous_vertices;
        int previous_active_texture, previous_texture, factors[4], equations[2];
        unsigned char mask[4];
        glGetIntegerv(framebuffer_binding, &previous_framebuffer);
        if (scene && previous_framebuffer != 0) return false;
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
        glUniform1i(mode_, sprite);
        glUniform4f(tint_, 1, 1, 1, 1);
        draw_content();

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
        return true;
    }

    void draw_menu(const game_menu_view &view, uint64_t selected, bool cursor, int x, int y,
                   double time, int width, int height) const
    {
        if (view.announcements) draw_announcements(view.surface, view.keyboard_prompts, width, height);
        if (view.map_events.open) draw_map_events(view, width, height);
        else if (view.map && !view.keyboard_prompts) draw_map_legend(view, width, height);
        if (view.almanac.scroll_details && !view.keyboard_prompts) draw_almanac_legend(view.surface, width, height);
        if (view.gameplay.board) draw_gameplay(view, time, width, height);
        if (view.gameplay.mouse_legend) draw_mouse_legend(view, width, height);
        if (view.gameplay.board && view.keyboard_prompts) draw_keyboard_labels(view, width, height);
        if (view.zen.show_cursor) {
            game_menu_row focus{};
            focus.bounds = view.zen.cell;
            draw_corner_focus(view, focus, view.surface, width, height);
        }
        if (view.focus.corners.w > 0 && view.focus.corners.h > 0) {
            game_menu_row focus{};
            focus.bounds = view.focus.corners;
            draw_corner_focus(view, focus, view.surface, width, height, 0, 0, view.coop_red_focus ? 15 : 0);
        }
        const unsigned row = game_menu_row_index(&view, selected);
        if (row < view.row_count) {
            const auto &selected_row = view.rows[row];
            if (view.corner_focus) {
                auto focus = selected_row;
                if (view.chooser_grid_corners.w > 0) focus.bounds = view.chooser_grid_corners;
                const float expansion = selected_row.level ? corner_focus_wave(selected_row.bounds, time) : 0;
                draw_corner_focus(view, focus, view.viewport, width, height, 0, expansion,
                                  view.coop_red_focus ? 15 : 0);
            }
            const auto &action = selected_row.action;
            if (!view.map && view.selection_group != GAME_MENU_LIST_SETTINGS && game_menu_contains(view.viewport, action.bounds))
                prompt(view, action, width, height);
        }
        for (unsigned i = 0; i < view.target_count; ++i) prompt(view, view.targets[i], width, height);
        const auto &inline_label = view.inline_label;
        if (inline_label.kind && !inline_label.drawn_in_scene)
            draw_glyph_ink(inline_label.button, inline_label.bounds, inline_label.clip, width, height);
        const auto &pencil = view.profile_pencil_label;
        if (pencil.kind)
            draw_glyph_ink(pencil.button, pencil.bounds, pencil.clip, width, height);
        for (const auto &glyph : view.inline_label_extra)
            if (glyph.kind && !glyph.drawn_in_scene) draw_glyph_ink(glyph.button, glyph.bounds, glyph.clip, width, height);
        const auto &map_popup_label = view.map_popup_label;
        if (map_popup_label.kind)
            draw_glyph_ink(map_popup_label.button, map_popup_label.bounds, map_popup_label.clip, width, height);
        for (const auto &glyph : view.narration_glyphs.lines)
            if (glyph.kind && !glyph.drawn_in_scene) draw_glyph_ink(glyph.button, glyph.bounds, glyph.clip, width, height);
        const auto &header_hint = view.chooser_header_hint;
        if (header_hint.enabled && !view.keyboard_prompts)
            draw_glyph_ink(header_hint.button, header_hint.bounds, header_hint.hit_bounds, width, height);
        draw_chooser_join_prompt(view, width, height);
        draw_controller_reconnect(view, width, height);
        if (cursor) {
            const float size = 40.0f * height / 1080.0f;
            // The visible tip of the supplied 128x128 artwork is at (5, 6).
            glBindTexture(texture_2d, mouse_.texture);
            quad({x - size * (5.0f / 128), y - size * (6.0f / 128), size, size}, width, height);
        }
    }
};

#undef MOUSE_GL_FUNCTIONS

}
#endif
