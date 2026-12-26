/* GLES presentation of the controller selector, prompts, and settings. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_OVERLAY_H
#define PVZ2_GAME_OVERLAY_H

#include <vector>

namespace game_overlay {

class Overlay {
    using GetInt = void (WINAPI *)(unsigned, int *);
    using GetBool = void (WINAPI *)(unsigned, unsigned char *);
    using GetFloat = void (WINAPI *)(unsigned, float *);
    using Toggle = void (WINAPI *)(unsigned);
    using Bind = void (WINAPI *)(unsigned, unsigned);
    using Box = void (WINAPI *)(int, int, int, int);
    using Color = void (WINAPI *)(float, float, float, float);
    using Mask = void (WINAPI *)(unsigned char, unsigned char, unsigned char, unsigned char);
    using ReadPixels = void (WINAPI *)(int, int, int, int, unsigned, unsigned, void *);

    GetInt get_int;
    GetBool get_bool;
    GetFloat get_float;
    Toggle enable, disable, clear;
    Bind bind;
    Box scissor;
    Color color;
    Mask mask;
    ReadPixels read_pixels;
    std::vector<unsigned char> pixels_;
    unsigned long long next_probe_ = 0;
    int width_ = 0, height_ = 0;

public:
    explicit Overlay(HMODULE gles)
        : get_int(reinterpret_cast<GetInt>(GetProcAddress(gles, "glGetIntegerv"))),
          get_bool(reinterpret_cast<GetBool>(GetProcAddress(gles, "glGetBooleanv"))),
          get_float(reinterpret_cast<GetFloat>(GetProcAddress(gles, "glGetFloatv"))),
          enable(reinterpret_cast<Toggle>(GetProcAddress(gles, "glEnable"))),
          disable(reinterpret_cast<Toggle>(GetProcAddress(gles, "glDisable"))),
          clear(reinterpret_cast<Toggle>(GetProcAddress(gles, "glClear"))),
          bind(reinterpret_cast<Bind>(GetProcAddress(gles, "glBindFramebuffer"))),
          scissor(reinterpret_cast<Box>(GetProcAddress(gles, "glScissor"))),
          color(reinterpret_cast<Color>(GetProcAddress(gles, "glClearColor"))),
          mask(reinterpret_cast<Mask>(GetProcAddress(gles, "glColorMask"))),
          read_pixels(reinterpret_cast<ReadPixels>(GetProcAddress(gles, "glReadPixels"))) {}

    void draw(int width, int height, game_controller::Controller &controls)
    {
        if (!controls.visible || !get_int || !get_bool || !get_float || !enable || !disable || !clear ||
            !bind || !scissor || !color || !mask) return;
        width_ = width;
        height_ = height;
        constexpr unsigned framebuffer = 0x8d40, scissor_test = 0x0c11;
        int fb = 0, box[4] = {};
        unsigned char scissor_was_enabled = 0, old_mask[4] = {};
        float old_color[4] = {};
        get_int(0x8ca6, &fb);  // GL_FRAMEBUFFER_BINDING
        get_int(0x0c10, box);  // GL_SCISSOR_BOX
        get_bool(scissor_test, &scissor_was_enabled);
        get_bool(0x0c23, old_mask);  // GL_COLOR_WRITEMASK
        get_float(0x0c22, old_color);  // GL_COLOR_CLEAR_VALUE
        bind(framebuffer, 0);
        if (!controls.settings_open) probe_controls(controls);
        enable(scissor_test);
        mask(1, 1, 1, 1);
        if (controls.settings_open) draw_settings(controls);
        else draw_controls(controls);
        color(old_color[0], old_color[1], old_color[2], old_color[3]);
        mask(old_mask[0], old_mask[1], old_mask[2], old_mask[3]);
        scissor(box[0], box[1], box[2], box[3]);
        if (!scissor_was_enabled) disable(scissor_test);
        bind(framebuffer, static_cast<unsigned>(fb));
    }

private:
    void read(int x, int y, int w, int h, void *pixels) const
    {
        read_pixels(x, height_ - y - h, w, h, 0x1908, 0x1401, pixels);  // GL_RGBA, GL_UNSIGNED_BYTE
    }

    bool probe_continue() const
    {
        // Objectives and similar single-button dialogs use a cream panel and a green centered button.
        constexpr game_controller::Point panel[] = {{0.30f, 0.52f}, {0.40f, 0.66f}, {0.50f, 0.52f},
                                                    {0.60f, 0.66f}, {0.70f, 0.52f}, {0.65f, 0.70f}};
        int cream = 0;
        for (auto p : panel) {
            unsigned char pixel[4] = {};
            read(static_cast<int>(p.x * width_), static_cast<int>(p.y * height_), 1, 1, pixel);
            cream += pixel[0] > 215 && pixel[1] > 205 && pixel[2] > 160 && pixel[2] < 225 && pixel[0] - pixel[2] > 15;
        }
        if (cream < 5) return false;
        int green = 0;
        for (float x : {-0.07f, 0.0f, 0.07f}) for (float y : {0.776f, 0.805f}) {
            unsigned char pixel[4] = {};
            read(width_ / 2 + static_cast<int>(x * height_), static_cast<int>(y * height_), 1, 1, pixel);
            green += pixel[1] > 70 && pixel[1] > pixel[0] + 15 && pixel[1] > pixel[2] + 15;
        }
        return green >= 2;
    }

    void probe_cards(game_controller::ScreenLayout &layout)
    {
        // The chooser uses height-relative columns. Dark gutters separate the visible rows.
        const int left = static_cast<int>(0.204f * height_);
        const int top = static_cast<int>(0.44f * height_);
        // An even number of RGBA pixels needs no padding at any GLES pack alignment.
        const int w = (std::min(width_, height_) - left) & ~1;
        const int h = static_cast<int>(0.975f * height_) - top;
        if (w < 32 || h < 32) return;
        pixels_.resize(static_cast<size_t>(w) * h * 4);
        read(left, top, w, h, pixels_.data());
        const int stride = std::max(1, height_ / 360);
        auto bright = [&](int x, int y) {
            const auto *pixel = &pixels_[4 * (static_cast<size_t>(h - 1 - y) * w + x)];
            return pixel[0] + pixel[1] + pixel[2] >= 225;
        };
        int start = -1;
        for (int y = 0; y <= h; y += stride) {
            int lit = 0;
            if (y < h) for (int x = 0; x < w; x += w / 32) lit += bright(x, y);
            if (lit >= 4) {
                if (start < 0) start = y;
                continue;
            }
            const int row_height = y - start;
            if (start > 0 && row_height > 0.080f * height_ && row_height < 0.125f * height_) {
                int cards = 0;
                for (int col = 0; col < 5; ++col) {
                    const int cx = static_cast<int>((0.270f + col * 0.165f) * height_) - left;
                    if (cx >= w) break;
                    int samples = 0;
                    for (int dy : {-1, 0, 1}) for (int dx : {-1, 0, 1})
                        samples += bright(std::clamp(cx + dx * w / 30, 0, w - 1),
                                          start + row_height / 2 + dy * row_height / 4);
                    if (samples >= 2) cards = col + 1;
                }
                if (cards) layout.rows[layout.row_count++] = {(top + start + row_height * 0.5f) / height_, cards};
                if (layout.row_count == static_cast<int>(layout.rows.size())) break;
            }
            start = -1;
        }
    }

    void probe_controls(game_controller::Controller &controls)
    {
        const bool tutorial = controls.can_probe_tutorial_sun();
        if (!read_pixels || (!controls.can_probe_dialog() && !controls.can_probe_chooser() && !tutorial)) return;
        const auto now = xbox_now_us();
        if (controls.layout.sampled && now < next_probe_) return;
        next_probe_ = now + 120000;
        game_controller::ScreenLayout layout;
        layout.sampled = true;
        if (controls.can_probe_dialog()) layout.continue_button = probe_continue();
        else if (tutorial) layout.sun = probe_sun(controls.cursor.x, controls.marker_width());
        else probe_cards(layout);
        controls.layout = layout;
    }

    game_controller::Point probe_sun(float column, float tile_width)
    {
        // The first sun can land outside the grass lane. Search the column under the selector.
        const int top = height_ / 5;
        const int h = static_cast<int>(height_ * 0.67f);
        const int radius = std::max(1, height_ / 85);
        const int center = static_cast<int>(column * width_);
        const int half_tile = static_cast<int>(tile_width * width_ * 0.5f);
        const int left = std::max(0, center - half_tile - radius);
        const int right = std::min(width_, center + half_tile + radius);
        const int w = (right - left) & ~1;
        if (w <= 2 * radius || h <= 2 * radius) return {-1, -1};
        pixels_.resize(static_cast<size_t>(w) * h * 4);
        read(left, top, w, h, pixels_.data());
        auto gold = [&](int x, int y) {
            const auto *rgb = &pixels_[4 * (static_cast<size_t>(h - 1 - y) * w + x)];
            return rgb[0] >= 245 && rgb[1] >= 190 && rgb[2] <= 90;
        };
        int strongest = 0;
        game_controller::Point result{-1, -1};
        const int step = std::max(1, height_ / 300);
        for (int y = radius; y < h - radius; y += step) {
            for (int x = radius; x < w - radius; x += step) {
                if (std::abs(left + x - center) > half_tile || !gold(x, y)) continue;
                int score = 0;
                for (int dy : {-radius, 0, radius}) for (int dx : {-radius, 0, radius})
                    score += gold(x + dx, y + dy);
                if (score < 6 || score <= strongest) continue;
                strongest = score;
                result = {static_cast<float>(left + x) / width_, static_cast<float>(top + y) / height_};
            }
        }
        return result;
    }

    void fill(int x, int y, int w, int h) const
    {
        if (w <= 0 || h <= 0) return;
        scissor(x, height_ - y - h, w, h);
        clear(0x4000);  // GL_COLOR_BUFFER_BIT
    }

    void outline(int x, int y, int w, int h, int thickness) const
    {
        fill(x, y, w, thickness);
        fill(x, y + h - thickness, w, thickness);
        fill(x, y + thickness, thickness, h - 2 * thickness);
        fill(x + w - thickness, y + thickness, thickness, h - 2 * thickness);
    }

    static const char *glyph(char chr)
    {
        static constexpr const char *letters[] = {
            "010101111101101", "110101110101110", "011100100100011", "110101101101110",
            "111100110100111", "111100110100100", "011100101101011", "101101111101101",
            "111010010010111", "001001001101010", "101101110101101", "100100100100111",
            "101111111101101", "101111111111101", "010101101101010", "110101110100100",
            "010101101111011", "110101110101101", "011100010001110", "111010010010010",
            "101101101101111", "101101101101010", "101101111111101", "101101010101101",
            "101101010010010", "111001010100111"
        };
        static constexpr const char *digits[] = {
            "111101101101111", "010110010010111", "110001010100111", "110001010001110",
            "101101111001001", "111100110001110", "011100110101010", "111001010010010",
            "010101010101010", "010101011001110"
        };
        if (chr >= 'A' && chr <= 'Z') return letters[chr - 'A'];
        if (chr >= '0' && chr <= '9') return digits[chr - '0'];
        if (chr == '/') return "001001010100100";
        if (chr == '-') return "000000111000000";
        return "000000000000000";
    }

    void text(int x, int y, int size, const char *label) const
    {
        for (; *label; ++label, x += 4 * size) {
            const char *bits = glyph(*label);
            for (int row = 0; row < 5; ++row) {
                for (int first = 0; first < 3;) {
                    if (bits[row * 3 + first] == '0') { ++first; continue; }
                    int end = first + 1;
                    while (end < 3 && bits[row * 3 + end] == '1') ++end;
                    fill(x + first * size, y + row * size, (end - first) * size, size);
                    first = end;
                }
            }
        }
    }

    void badge(int x, int y, int size, const char *label) const
    {
        const int w = static_cast<int>(strlen(label)) * 4 * size + size;
        x = std::clamp(x, 0, std::max(0, width_ - w));
        y = std::clamp(y, 0, std::max(0, height_ - size * 7));
        if (!strcmp(label, "A")) color(0.12f, 0.36f, 0.14f, 1);
        else if (!strcmp(label, "B")) color(0.50f, 0.12f, 0.12f, 1);
        else if (!strcmp(label, "X")) color(0.10f, 0.27f, 0.53f, 1);
        else if (!strcmp(label, "Y")) color(0.44f, 0.31f, 0.08f, 1);
        else color(0.07f, 0.12f, 0.17f, 1);
        fill(x, y, w, size * 7);
        color(0.92f, 1.0f, 1.0f, 1);
        text(x + size, y + size, size, label);
    }

    void draw_controls(const game_controller::Controller &controls) const
    {
        const int x = static_cast<int>(controls.cursor.x * (width_ - 1));
        const int y = static_cast<int>(controls.cursor.y * (height_ - 1));
        const int t = std::max(2, height_ / 340), s = std::max(2, height_ / 250);
        if (controls.lawn || controls.chooser || controls.tutorial_choice || controls.continue_focus ||
            controls.menu_focus) {
            const int w = static_cast<int>(controls.marker_width() * width_ * 0.86f);
            const int h = static_cast<int>(controls.marker_height() * height_ * 0.86f);
            color(0, 0, 0, 1);
            outline(x - w / 2 - t, y - h / 2 - t, w + 2 * t, h + 2 * t, 3 * t);
            color(0.71f, 1, 0.25f, 1);
            outline(x - w / 2, y - h / 2, w, h, t);
        } else {
            const int r = std::max(7, height_ / 75);
            color(0, 0, 0, 1);
            fill(x - r, y - t, 2 * r + 1, 2 * t + 1);
            fill(x - t, y - r, 2 * t + 1, 2 * r + 1);
            color(1, 1, 1, 1);
            fill(x - r + 1, y - t + 1, 2 * r - 1, 2 * t - 1);
            fill(x - t + 1, y - r + 1, 2 * t - 1, 2 * r - 1);
        }
        if (controls.seed_selected()) {
            auto p = controls.seed_focus();
            const int w = static_cast<int>(height_ * 0.15f), h = static_cast<int>(height_ * 0.09f);
            color(0.29f, 0.86f, 1, 1);
            outline(static_cast<int>(p.x * width_) - w / 2, static_cast<int>(p.y * height_) - h / 2, w, h, t);
        }
        if (controls.power > 0) {
            const auto p = controls.power_button(controls.power - 1);
            const int size = height_ / 15;
            color(1, 0.75f, 0.28f, 1);
            outline(static_cast<int>(p.x * width_) - size / 2, static_cast<int>(p.y * height_) - size / 2,
                    size, size, t);
        }
        for (const auto &prompt : controls.prompts()) {
            if (!prompt.button) continue;
            badge(static_cast<int>(prompt.point.x * width_) - s * 4,
                  static_cast<int>(prompt.point.y * height_) + s * 4, s, prompt.button);
        }
    }

    void draw_settings(const game_controller::Controller &controls) const
    {
        using namespace game_controller;
        const int w = width_ * 3 / 5, h = height_ * 83 / 100;
        const int x = (width_ - w) / 2, y = (height_ - h) / 2;
        const int s = std::max(2, height_ / 150), line = h / 13;
        color(0.035f, 0.075f, 0.12f, 1);
        fill(x, y, w, h);
        color(0.32f, 0.77f, 0.90f, 1);
        outline(x, y, w, h, std::max(2, s / 2));
        text(x + s * 4, y + s * 3, s + 1, "CONTROLLER SETTINGS");
        const auto &cfg = controls.settings;
        for (int i = 0; i < SettingCount; ++i) {
            int at = y + line * (i + 2);
            if (controls.settings_row == i) {
                color(0.12f, 0.32f, 0.42f, 1);
                fill(x + s * 3, at - s, w - s * 6, s * 7);
            }
            color(0.92f, 1, 1, 1);
            text(x + s * 5, at, s, setting_labels[i]);
            if (i == Speed || i == Deadzone) {
                const float fraction = i == Speed ? (cfg.speed - 20) / 180.0f : (cfg.deadzone - 5) / 70.0f;
                const int slider = width_ / 5;
                color(0.22f, 0.33f, 0.40f, 1);
                fill(width_ / 2, at + s * 2, slider, s);
                color(0.32f, 0.77f, 0.90f, 1);
                fill(width_ / 2, at + s * 2, static_cast<int>(slider * fraction), s);
                color(0.92f, 1, 1, 1);
            }
            char value[24] = {};
            if (i == Device && cfg.device >= 0) snprintf(value, sizeof value, "PAD %d", cfg.device + 1);
            else if (i == Device) strcpy_s(value, sizeof value, "OFF");
            else if (i == Speed || i == Deadzone) snprintf(value, sizeof value, "%d", i == Speed ? cfg.speed : cfg.deadzone);
            else if (i == Rumble) strcpy_s(value, sizeof value, cfg.rumble ? "ON" : "OFF");
            else strcpy_s(value, sizeof value, action_labels[cfg.bind[i - BindB]]);
            text(x + w - s * 5 - static_cast<int>(strlen(value)) * s * 4, at, s, value);
        }
        color(0.72f, 0.88f, 0.96f, 1);
        text(x + s * 5, y + h - line, std::max(2, s - 2), "DPAD SELECT  A CHANGE  B BACK");
    }
};

}
#endif
