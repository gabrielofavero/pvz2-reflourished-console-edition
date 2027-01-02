/* Decode Android ETC1 textures for ANGLE's D3D11 backend. SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_ETC1_H
#define GUEST_ETC1_H

static unsigned char etc1_clamp(int value)
{
    if (value < 0) return 0;
    if (value > 255) return 255;
    return (unsigned char)value;
}

static void etc1_decode_rgba(const unsigned char *blocks, unsigned char *pixels, int width, int height)
{
    static const int modifiers[8][4] = {
        {2, 8, -2, -8}, {5, 17, -5, -17}, {9, 29, -9, -29}, {13, 42, -13, -42},
        {18, 60, -18, -60}, {24, 80, -24, -80}, {33, 106, -33, -106}, {47, 183, -47, -183},
    };
    for (int top = 0; top < height; top += 4) {
        for (int left = 0; left < width; left += 4, blocks += 8) {
            int color[2][3];
            for (int channel = 0; channel < 3; ++channel) {
                const unsigned packed = blocks[channel];
                if (blocks[3] & 2) {
                    const int base = (int)(packed >> 3);
                    const int delta = (int)(packed & 3) - (int)(packed & 4);
                    const int second = base + delta;
                    color[0][channel] = base * 8 + base / 4;
                    color[1][channel] = second * 8 + second / 4;
                } else {
                    color[0][channel] = (int)(packed >> 4) * 17;
                    color[1][channel] = (int)(packed & 15) * 17;
                }
            }
            const int tables[] = {blocks[3] >> 5, (blocks[3] >> 2) & 7};
            const unsigned upper = (unsigned)blocks[4] << 8 | blocks[5];
            const unsigned lower = (unsigned)blocks[6] << 8 | blocks[7];
            for (int y = 0; y < 4 && top + y < height; ++y) {
                for (int x = 0; x < 4 && left + x < width; ++x) {
                    const int half = ((blocks[3] & 1) ? y : x) / 2;
                    const int bit = 4 * x + y;
                    const unsigned selector = ((upper >> bit) & 1) * 2 + ((lower >> bit) & 1);
                    const int modifier = modifiers[tables[half]][selector];
                    unsigned char *pixel = pixels + 4 * ((size_t)(top + y) * width + left + x);
                    for (int channel = 0; channel < 3; ++channel)
                        pixel[channel] = etc1_clamp(color[half][channel] + modifier);
                    pixel[3] = 255;
                }
            }
        }
    }
}

#endif /* GUEST_ETC1_H */
