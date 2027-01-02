/* Extract the clean Reflourished title artwork from a local OBB. SPDX-License-Identifier: GPL-2.0-only */
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include "../xbox/host/guest_etc1.h"

extern "C" size_t ZSTD_findFrameCompressedSize(const void *, size_t);
extern "C" size_t ZSTD_decompress(void *, size_t, const void *, size_t);
extern "C" unsigned ZSTD_isError(size_t);

namespace {

using Bytes = std::vector<unsigned char>;
using Color = std::array<int, 3>;
constexpr unsigned atlas_width = 4096, atlas_height = 2048;
constexpr unsigned art_width = 2272, art_height = 1536;
constexpr unsigned splash_height = art_width * 9 / 16;
constexpr unsigned splash_top = (art_height - splash_height) / 2;

uint32_t word(const unsigned char *p)
{
    uint32_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

Bytes read_at(std::ifstream &file, uint64_t offset, size_t size)
{
    Bytes bytes(size);
    if (!file.seekg(offset) || !file.read(reinterpret_cast<char *>(bytes.data()), size))
        throw std::runtime_error("could not read the OBB title artwork");
    return bytes;
}

Bytes read_title_atlas(std::ifstream &file)
{
    const auto header = read_at(file, 0, 0x60);
    if (memcmp(header.data(), "1bsr", 4) || word(&header[4]) != 4 ||
        word(&header[0x30]) != 0xcc || word(&header[0x5c]) != 16)
        throw std::runtime_error("unrecognized OBB layout");

    const auto group_count = word(&header[0x28]);
    constexpr uint32_t group_size = 0xcc;
    if (group_count > 65536) throw std::runtime_error("invalid OBB resource count");
    const auto groups = read_at(file, word(&header[0x2c]), group_count * group_size);
    constexpr char name[] = "MainMenu_Background_1536";
    for (size_t offset = 0; offset < groups.size(); offset += group_size) {
        const auto *group = groups.data() + offset;
        if (memcmp(group, name, sizeof name)) continue;
        const auto index = word(group + 0xc8);
        if (word(group + 0xc4) != 1 || index >= word(&header[0x54]))
            throw std::runtime_error("unrecognized title artwork atlas");
        const auto atlas = read_at(file, word(&header[0x58]) + uint64_t(index) * 16, 16);
        if (word(&atlas[0]) != atlas_width || word(&atlas[4]) != atlas_height || word(&atlas[12]) != 150)
            throw std::runtime_error("unrecognized title artwork texture format");

        const auto start = word(group + 0x80), size = word(group + 0x84);
        const auto packet = read_at(file, start, 0x34);
        const auto data = word(&packet[0x28]), packed = word(&packet[0x2c]);
        constexpr size_t atlas_bytes = atlas_width * atlas_height; // 16 bytes per ETC2 RGBA block
        if (memcmp(packet.data(), "pgsr", 4) || word(&packet[4]) != 4 ||
            data < packet.size() || data > size || packed > size - data || packed > atlas_bytes * 2 ||
            word(&packet[0x30]) != atlas_bytes)
            throw std::runtime_error("invalid title artwork packet");
        const auto compressed = read_at(file, uint64_t(start) + data, packed);
        const auto frame = ZSTD_findFrameCompressedSize(compressed.data(), compressed.size());
        Bytes blocks(atlas_bytes);
        if (ZSTD_isError(frame) ||
            ZSTD_decompress(blocks.data(), blocks.size(), compressed.data(), frame) != blocks.size())
            throw std::runtime_error("could not decompress the title artwork");
        return blocks;
    }
    throw std::runtime_error("title artwork group not found");
}

bool differential_overflows(int value)
{
    const int second = (value >> 3) + (value & 3) - (value & 4);
    return second < 0 || second > 31;
}

/* ETC2 RGB modes for the opaque part of the atlas. The 8-byte EAC alpha block
 * precedes each color block. Individual and differential RGB match ETC1. */
void decode_rgb(const unsigned char *block, unsigned char *pixels)
{
    const int a = block[0], b = block[1], c = block[2], d = block[3];
    const bool mode_t = differential_overflows(a), mode_h = differential_overflows(b);
    if (!(d & 2) || (!mode_t && !mode_h && !differential_overflows(c))) {
        etc1_decode_rgba(block, pixels, 4, 4);
        return;
    }
    if (!mode_t && !mode_h) {
        const int e = block[4], f = block[5], g = block[6], h = block[7];
        const Color origin{(a >> 1) & 63, ((a & 1) << 6) | ((b >> 1) & 63),
                           ((b & 1) << 5) | (c & 24) | ((c & 3) << 1) | (d >> 7)};
        const Color right{((d & 124) >> 1) | (d & 1), e >> 1, ((e & 1) << 5) | (f >> 3)};
        const Color bottom{((f & 7) << 3) | (g >> 5), ((g & 31) << 2) | (h >> 6), h & 63};
        for (int channel = 0; channel < 3; ++channel) {
            const int bits = channel == 1 ? 7 : 6;
            const auto expand = [bits](int value) { return (value << (8 - bits)) | (value >> (2 * bits - 8)); };
            const int base = expand(origin[channel]);
            const int dx = expand(right[channel]) - base, dy = expand(bottom[channel]) - base;
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    pixels[4 * (y * 4 + x) + channel] = etc1_clamp((4 * base + x * dx + y * dy + 2) >> 2);
        }
        return;
    }

    constexpr int distances[] = {3, 6, 11, 16, 23, 32, 41, 64};
    Color first, second;
    int distance;
    if (mode_t) {
        first = {((a & 24) >> 1) | (a & 3), b >> 4, b & 15};
        second = {c >> 4, c & 15, d >> 4};
        distance = distances[((d & 12) >> 1) | (d & 1)];
    } else {
        first = {(a >> 3) & 15, ((a & 7) << 1) | ((b >> 4) & 1),
                 (b & 8) | ((b & 3) << 1) | (c >> 7)};
        second = {(c >> 3) & 15, ((c & 7) << 1) | (d >> 7), (d >> 3) & 15};
        distance = distances[(d & 4) | ((d & 1) << 1) | static_cast<int>(first >= second)];
    }
    unsigned char palette[4][3];
    for (int i = 0; i < 3; ++i) {
        const int left = first[i] * 17, right = second[i] * 17;
        palette[0][i] = etc1_clamp(mode_t ? left : left + distance);
        palette[1][i] = etc1_clamp(mode_t ? right + distance : left - distance);
        palette[2][i] = etc1_clamp(mode_t ? right : right + distance);
        palette[3][i] = etc1_clamp(right - distance);
    }
    const unsigned high = unsigned(block[4]) << 8 | block[5];
    const unsigned low = unsigned(block[6]) << 8 | block[7];
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            const int bit = 4 * x + y;
            const unsigned index = ((high >> bit) & 1) * 2 + ((low >> bit) & 1);
            memcpy(pixels + 4 * (4 * y + x), palette[index], 3);
        }
    }
}

void write_splash(const Bytes &blocks, const std::filesystem::path &path)
{
    // The original sprite occupies the top-left 2272 by 1536 pixels of this atlas.
    // Center the 16:9 crop so neither the atlas gutters nor the other sprites are included.
    static_assert((art_width * 3) % 4 == 0, "BMP rows must be aligned");
    Bytes rgb(art_width * splash_height * 3);
    for (unsigned top = splash_top & ~3u; top < splash_top + splash_height; top += 4) {
        for (unsigned left = 0; left < art_width; left += 4) {
            const auto index = (top / 4) * (atlas_width / 4) + left / 4;
            const auto *block = blocks.data() + index * 16;
            if (block[0] != 255 || (block[1] & 0xf0))
                throw std::runtime_error("title artwork no longer matches the expected atlas crop");
            unsigned char rgba[64];
            decode_rgb(block + 8, rgba);
            for (unsigned y = 0; y < 4; ++y) {
                if (top + y < splash_top || top + y >= splash_top + splash_height) continue;
                auto *row = rgb.data() + ((top + y - splash_top) * art_width + left) * 3;
                for (unsigned x = 0; x < 4; ++x) {
                    const auto *pixel = rgba + 4 * (4 * y + x);
                    row[3 * x] = pixel[2];
                    row[3 * x + 1] = pixel[1];
                    row[3 * x + 2] = pixel[0];
                }
            }
        }
    }
    BITMAPFILEHEADER file_header = {};
    BITMAPINFOHEADER image_header = {};
    file_header.bfType = 0x4d42; // BM
    file_header.bfOffBits = sizeof file_header + sizeof image_header;
    file_header.bfSize = file_header.bfOffBits + static_cast<DWORD>(rgb.size());
    image_header.biSize = sizeof image_header;
    image_header.biWidth = art_width;
    image_header.biHeight = -static_cast<LONG>(splash_height);
    image_header.biPlanes = 1;
    image_header.biBitCount = 24;
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char *>(&file_header), sizeof file_header);
    output.write(reinterpret_cast<const char *>(&image_header), sizeof image_header);
    output.write(reinterpret_cast<const char *>(rgb.data()), rgb.size());
    output.close();
    if (!output) throw std::runtime_error("could not write the extracted artwork");
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: extract-splash.exe <game.obb> <artwork.bmp>\n");
        return 2;
    }
    try {
        std::ifstream obb(std::filesystem::path(argv[1]), std::ios::binary);
        write_splash(read_title_atlas(obb), argv[2]);
    } catch (const std::exception &error) {
        fprintf(stderr, "extract-splash: %s\n", error.what());
        return 1;
    }
    return 0;
}
