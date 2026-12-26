/* Host PCM output used by the OpenSL bridge. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GUEST_AUDIO_H
#define PVZ2_GUEST_AUDIO_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct guest_audio_output guest_audio_output;
typedef struct guest_audio_voice guest_audio_voice;

guest_audio_output *guest_audio_open(HRESULT *status);
void guest_audio_close(guest_audio_output *output);
guest_audio_voice *guest_audio_create_voice(guest_audio_output *output, HANDLE ready,
                                          unsigned channels, unsigned rate, unsigned bits);
void guest_audio_destroy_voice(guest_audio_voice *voice);
HRESULT guest_audio_play(guest_audio_voice *voice, int playing);
HRESULT guest_audio_enqueue(guest_audio_voice *voice, const void *data, unsigned size);
unsigned guest_audio_collect(guest_audio_voice *voice);
void guest_audio_progress(unsigned *buffers_played, unsigned *non_silent_played);

#ifdef __cplusplus
}
#endif
#endif
