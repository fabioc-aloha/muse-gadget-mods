/* Sine-tone playback on the board's ES8311 speaker via esp_codec_dev,
 * the native counterpart of the Muse firmware's speaker capability.
 * tone_init returns ESP_OK when the speaker is usable; tone_play
 * queues a burst (depth 8) and never blocks. Volume 0..100. */
#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t tone_init(void);
void tone_play(float hz, float ms, float volume);
/* Master sound switch (the launcher's Settings page owns it). */
void tone_set_enabled(int on);
int tone_is_enabled(void);

/* Output volume 0..100 (the ES8311 codec volume). Applies live and
 * is the value tone_init starts from. Settings owns persistence. */
void tone_set_volume(int vol);
int tone_get_volume(void);
/* Play mono float PCM sampled at 24 kHz (resampled to the speaker's
 * 16 kHz here), blocking until written. Used by the phrase voice;
 * shares the codec with tone_play under a write lock. */
esp_err_t tone_pcm_play_24k(const float *mono, int count);

#ifdef __cplusplus
}
#endif
