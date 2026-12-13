/* GLES presentation of the controller selector, prompts, and settings. SPDX-License-Identifier: MIT */
#ifndef PVZ2_GAME_OVERLAY_H
#define PVZ2_GAME_OVERLAY_H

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

    GetInt get_int;
    GetBool get_bool;
    GetFloat get_float;
    Toggle enable, disable, clear;
    Bind bind;
    Box scissor;
    Color color;
    Mask mask;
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
          mask(reinterpret_cast<Mask>(GetProcAddress(gles, "glColorMask"))) {}

    void draw(int width, int height, const game_controller::Controller &controls)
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
        color(0.07f, 0.12f, 0.17f, 1);
        fill(x, y, w, size * 7);
        color(0.92f, 1.0f, 1.0f, 1);
        text(x + size, y + size, size, label);
    }

    void draw_controls(const game_controller::Controller &controls) const
    {
        const int x = static_cast<int>(controls.cursor.x * (width_ - 1));
        const int y = static_cast<int>(controls.cursor.y * (height_ - 1));
        const int t = std::max(2, height_ / 340), s = std::max(2, height_ / 250);
        if (controls.lawn || controls.chooser || controls.tutorial_choice || controls.menu_focus) {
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
