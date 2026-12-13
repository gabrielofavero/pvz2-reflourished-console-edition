/* XAudio2 PCM playback. XAudio2 callbacks only wake the guest audio thread.
 * SPDX-License-Identifier: MIT */
#include <windows.h>
#include <xaudio2.h>
#include <new>
#include <string.h>
#include "guest_audio.h"

struct guest_audio_output {
    IXAudio2 *engine = nullptr;
    IXAudio2MasteringVoice *master = nullptr;
};

struct guest_audio_voice : IXAudio2VoiceCallback {
    explicit guest_audio_voice(HANDLE event) : ready(event) {}

    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnBufferStart(void *) override {}
    void STDMETHODCALLTYPE OnBufferEnd(void *) override { SetEvent(ready); }
    void STDMETHODCALLTYPE OnLoopEnd(void *) override {}
    void STDMETHODCALLTYPE OnVoiceError(void *, HRESULT) override { SetEvent(ready); }

    HANDLE ready;
    IXAudio2SourceVoice *source = nullptr;
    BYTE *buffers[XAUDIO2_MAX_QUEUED_BUFFERS] = {};
    unsigned head = 0, count = 0;
};

guest_audio_output *guest_audio_open(HRESULT *status)
{
    auto *output = new (std::nothrow) guest_audio_output;
    if (!output) {
        *status = E_OUTOFMEMORY;
        return nullptr;
    }
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    *status = SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE ?
        XAudio2Create(&output->engine) : apartment;
    if (SUCCEEDED(*status)) {
        *status = output->engine->CreateMasteringVoice(&output->master, XAUDIO2_DEFAULT_CHANNELS,
            XAUDIO2_DEFAULT_SAMPLERATE, 0, nullptr, nullptr, AudioCategory_GameMedia);
    }
    if (FAILED(*status)) {
        guest_audio_close(output);
        output = nullptr;
    }
    if (SUCCEEDED(apartment)) CoUninitialize();
    return output;
}

void guest_audio_close(guest_audio_output *output)
{
    if (!output) return;
    if (output->master) output->master->DestroyVoice();
    if (output->engine) output->engine->Release();
    delete output;
}

guest_audio_voice *guest_audio_create_voice(guest_audio_output *output, HANDLE ready,
                                          unsigned channels, unsigned rate, unsigned bits)
{
    auto *voice = new (std::nothrow) guest_audio_voice(ready);
    if (!voice) return nullptr;
    WAVEFORMATEX format = {};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = static_cast<WORD>(channels);
    format.nSamplesPerSec = rate;
    format.wBitsPerSample = static_cast<WORD>(bits);
    format.nBlockAlign = static_cast<WORD>(channels * (bits / 8));
    format.nAvgBytesPerSec = rate * format.nBlockAlign;
    if (FAILED(output->engine->CreateSourceVoice(&voice->source, &format, XAUDIO2_VOICE_NOPITCH, 1.0f, voice))) {
        delete voice;
        return nullptr;
    }
    return voice;
}

void guest_audio_destroy_voice(guest_audio_voice *voice)
{
    if (!voice) return;
    voice->source->DestroyVoice();
    for (auto *buffer : voice->buffers) delete[] buffer;
    delete voice;
}

HRESULT guest_audio_play(guest_audio_voice *voice, int playing)
{
    return playing ? voice->source->Start() : voice->source->Stop();
}

HRESULT guest_audio_enqueue(guest_audio_voice *voice, const void *data, unsigned size)
{
    if (voice->count == _countof(voice->buffers)) return XAUDIO2_E_INVALID_CALL;
    auto *copy = new (std::nothrow) BYTE[size];
    if (!copy) return E_OUTOFMEMORY;
    memcpy(copy, data, size);
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = size;
    buffer.pAudioData = copy;
    const HRESULT hr = voice->source->SubmitSourceBuffer(&buffer);
    if (FAILED(hr)) {
        delete[] copy;
        return hr;
    }
    voice->buffers[(voice->head + voice->count) % _countof(voice->buffers)] = copy;
    ++voice->count;
    return S_OK;
}

unsigned guest_audio_collect(guest_audio_voice *voice)
{
    XAUDIO2_VOICE_STATE state = {};
    voice->source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
    const unsigned ended = voice->count - state.BuffersQueued;
    while (voice->count > state.BuffersQueued) {
        delete[] voice->buffers[voice->head];
        voice->buffers[voice->head] = nullptr;
        voice->head = (voice->head + 1) % _countof(voice->buffers);
        --voice->count;
    }
    return ended;
}
