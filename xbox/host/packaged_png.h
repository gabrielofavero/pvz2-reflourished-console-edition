/* Decode RGBA artwork from the host package. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_PACKAGED_PNG_H
#define PVZ2_PACKAGED_PNG_H

#include <wincodec.h>
#include <wrl/client.h>
#include <vector>

static bool decode_rgba(IWICImagingFactory *factory, IWICBitmapDecoder *decoder, UINT max_width, UINT max_height,
                        std::vector<BYTE> &pixels, UINT &width, UINT &height)
{
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICFormatConverter> image;
    if (FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
        FAILED(factory->CreateFormatConverter(image.GetAddressOf())) ||
        FAILED(image->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                 nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(image->GetSize(&width, &height)) || !width || !height || width > max_width || height > max_height)
        return false;
    pixels.resize(width * height * 4);
    return SUCCEEDED(image->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()));
}

static bool load_packaged_png(const wchar_t *asset, UINT max_width, UINT max_height,
                              std::vector<BYTE> &pixels, UINT &width, UINT &height)
{
    using Microsoft::WRL::ComPtr;
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, _countof(path));
    wchar_t *separator = length && length < _countof(path) ? wcsrchr(path, L'\\') : nullptr;
    if (!separator || wcscpy_s(separator + 1, _countof(path) - (separator + 1 - path), asset)) return false;

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())))
        return false;
    return decode_rgba(factory.Get(), decoder.Get(), max_width, max_height, pixels, width, height);
}

#endif
