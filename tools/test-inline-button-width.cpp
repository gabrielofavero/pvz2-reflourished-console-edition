/* Silent regression checks for single-action dialog button sizing.
 * Build like test-dialog-choices.cpp. SPDX-License-Identifier: GPL-2.0-only */
#define main aotprobe_main
#include "aotprobe.c"
#undef main

static void require_width(bool condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

int main()
{
    for (int scale : {1, 2, 4}) {
        const int width = 140 * scale, height = 60 * scale;
        int32_t full[] = {0, 0, width, height};
        const int fitted = menu_inline_button_width(108 * scale, 25 * scale, 6 * scale,
                                                     width, height, full, 600 * scale);
        const float group = (108 + 25.f * INLINE_ART_WIDTH / INLINE_ART_HEIGHT + 6) * scale;
        require_width(fitted > width && fitted - group >= 2 * height * 0.16f,
                      "Continue and A must fit inside the face with padding");
        full[2] = fitted;
        require_width(menu_inline_button_width(108 * scale, 25 * scale, 6 * scale,
                       fitted, height, full, 600 * scale) == fitted, "repeated captures must not keep growing");
        int32_t wide[] = {0, 0, 300 * scale, height};
        require_width(menu_inline_button_width(108 * scale, 25 * scale, 6 * scale,
                       300 * scale, height, wide, 600 * scale) == 300 * scale, "wide buttons retain their width");
        int32_t inset[] = {20 * scale, 4 * scale, 100 * scale, 52 * scale};
        const int padded = menu_inline_button_width(108 * scale, 25 * scale, 6 * scale,
                                                    width, height, inset, 600 * scale);
        require_width(padded - group >= 40 * scale, "native content insets must be retained");
        require_width(menu_inline_button_width(108 * scale, 25 * scale, 6 * scale,
                       width, height, full, width) == width, "dialog width limits expansion");
        require_width(menu_inline_button_width(108 * scale, 25 * scale, 0,
                       width, height, full, 600 * scale) == width, "missing metrics leave the native button alone");
    }
    return 0;
}
