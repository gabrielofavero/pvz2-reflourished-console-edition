/* Download the Reflourished title announcements independently of guest startup. */
#ifndef PVZ2_GAME_ANNOUNCEMENTS_H
#define PVZ2_GAME_ANNOUNCEMENTS_H

#include "packaged_png.h"
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <winrt/Windows.Web.Http.Headers.h>

namespace {

struct AnnouncementArtwork {
    std::vector<BYTE> pixels;
    UINT width = 0, height = 0;
    std::wstring action;
};

class AnnouncementDownload {
    using HttpClient = winrt::Windows::Web::Http::HttpClient;
    using Uri = winrt::Windows::Foundation::Uri;

    struct Result {
        std::mutex mutex;
        std::vector<AnnouncementArtwork> artwork;
        bool finished = false;
    };
    std::shared_ptr<Result> result_;

    template<class Operation>
    static auto receive(const Operation &operation)
    {
        using namespace winrt::Windows::Foundation;
        if (operation.wait_for(std::chrono::seconds(12)) != AsyncStatus::Completed) {
            operation.Cancel();
            winrt::throw_hresult(E_FAIL);
        }
        return operation.GetResults();
    }

    static std::vector<BYTE> fetch(const HttpClient &client, const Uri &url, size_t limit)
    {
        using namespace winrt::Windows::Storage::Streams;
        using winrt::Windows::Web::Http::HttpCompletionOption;
        using namespace std::chrono;
        const auto deadline = steady_clock::now() + seconds(15);
        const auto response = receive(client.GetAsync(url, HttpCompletionOption::ResponseHeadersRead));
        if (!response.IsSuccessStatusCode()) return {};
        const auto content = response.Content();
        if (const auto length = content.Headers().ContentLength(); length && length.Value() > limit) return {};
        const DataReader reader(receive(content.ReadAsInputStreamAsync()));
        reader.InputStreamOptions(InputStreamOptions::Partial);
        std::vector<BYTE> body;
        while (steady_clock::now() < deadline) {
            const unsigned count = receive(reader.LoadAsync(16 * 1024));
            if (!count) return body;
            const size_t offset = body.size();
            if (count > limit - offset) return {};
            body.resize(offset + count);
            reader.ReadBytes(winrt::array_view<BYTE>(body.data() + offset, body.data() + offset + count));
        }
        return {};
    }

    static bool artwork_url(const Uri &uri)
    {
        const auto path = uri.Path();
        return uri.SchemeName() == L"https" && uri.Host() == L"reflourished.ducnguyen.org" &&
               uri.Port() == 443 && uri.UserName().empty() && uri.Password().empty() &&
               std::wstring_view(path).substr(0, 5) == L"/cdn/";
    }

    static std::vector<AnnouncementArtwork> download()
    {
        using namespace winrt::Windows::Data::Json;
        using winrt::Windows::Web::Http::Filters::HttpBaseProtocolFilter;
        const HttpBaseProtocolFilter filter;
        filter.AllowAutoRedirect(false);
        const HttpClient client(filter);
        const auto feed = fetch(client, Uri(L"https://reflourished.ducnguyen.org/cdn/mc_1.5.0.json"), 64 * 1024);
        JsonObject manifest;
        if (feed.empty() || !JsonObject::TryParse(winrt::to_hstring(
                std::string_view(reinterpret_cast<const char *>(feed.data()), feed.size())), manifest)) return {};
        const auto entries = manifest.GetNamedArray(L"ads", JsonArray());
        Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(factory.GetAddressOf())))) return {};
        std::vector<AnnouncementArtwork> artwork;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        for (uint32_t i = 0; i < entries.Size() && i < 12 && std::chrono::steady_clock::now() < deadline; ++i) {
            try {
                const auto entry = entries.GetObjectAt(i);
                if (entry.GetNamedString(L"provider", L"") != L"draper") continue;
                const auto payload = entry.GetNamedObject(L"payload");
                const Uri url(payload.GetNamedString(L"asset"));
                if (!artwork_url(url)) continue;
                auto bytes = fetch(client, url, 2 * 1024 * 1024);
                if (bytes.empty()) continue;
                Microsoft::WRL::ComPtr<IWICStream> stream;
                Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
                if (FAILED(factory->CreateStream(stream.GetAddressOf())) ||
                    FAILED(stream->InitializeFromMemory(bytes.data(), static_cast<DWORD>(bytes.size()))) ||
                    FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
                                                             decoder.GetAddressOf()))) continue;
                AnnouncementArtwork card;
                if (!decode_rgba(factory.Get(), decoder.Get(), 1024, 512, card.pixels, card.width, card.height))
                    continue;
                const auto action = payload.GetNamedString(L"action", L"");
                if (!action.empty()) {
                    try {
                        const Uri target(action);
                        if (target.SchemeName() == L"https" && !target.Host().empty() &&
                            target.UserName().empty() && target.Password().empty())
                            card.action = action;
                    } catch (const winrt::hresult_error &) {}
                }
                artwork.push_back(std::move(card));
            } catch (const winrt::hresult_error &) {
                continue;
            }
        }
        return artwork;
    }

public:
    void start()
    {
        if (result_) return;
        auto result = std::make_shared<Result>();
        try {
            std::thread([result] {
                std::vector<AnnouncementArtwork> artwork;
                try {
                    winrt::init_apartment(winrt::apartment_type::multi_threaded);
                    try { artwork = download(); } catch (...) {}
                    winrt::uninit_apartment();
                } catch (...) {}
                const std::lock_guard<std::mutex> lock(result->mutex);
                result->artwork = std::move(artwork);
                result->finished = true;
            }).detach();
        } catch (const std::system_error &) {
            result->finished = true;
        }
        result_ = std::move(result);
    }

    bool take(std::vector<AnnouncementArtwork> &artwork)
    {
        if (!result_) return false;
        {
            const std::lock_guard<std::mutex> lock(result_->mutex);
            if (!result_->finished) return false;
            artwork = std::move(result_->artwork);
        }
        result_.reset();
        return true;
    }
};

}
#endif
