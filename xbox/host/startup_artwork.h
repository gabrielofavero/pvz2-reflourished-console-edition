/* First CoreWindow frame using the packaged startup artwork. SPDX-License-Identifier: MIT */
#ifndef PVZ2_STARTUP_ARTWORK_H
#define PVZ2_STARTUP_ARTWORK_H

#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <vector>

static bool draw_startup_artwork(HMODULE gles, const angle_surface &surface)
{
    using Microsoft::WRL::ComPtr;
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, _countof(path));
    wchar_t *separator = length && length < _countof(path) ? wcsrchr(path, L'\\') : nullptr;
    if (!separator || wcscpy_s(separator + 1, _countof(path) - (separator + 1 - path),
                                L"Assets\\StartupArtwork.png")) return false;

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> image;
    UINT width = 0, height = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())) ||
        FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
        FAILED(factory->CreateFormatConverter(image.GetAddressOf())) ||
        FAILED(image->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                 nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(image->GetSize(&width, &height)) || !width || !height || width > 1920 || height > 1080)
        return false;
    std::vector<BYTE> pixels(width * height * 4);
    if (FAILED(image->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
        return false;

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
