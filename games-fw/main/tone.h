/* Sine-tone playback on the board's ES8311 speaker via esp_codec_dev,
 * the native counterpart of the Muse firmware's speaker capability.
 * tone_init returns ESP_OK when the speaker is usable; tone_play
 * queues a burst (depth 8) and never blocks. Volume 0..100. */
#pragma once
#include "esp_err.h"

esp_err_t tone_init(void);
void tone_play(float hz, float ms, float volume);
/* Master sound switch (the launcher's Settings page owns it). */
void tone_set_enabled(int on);
