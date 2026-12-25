/* On-the-fly phrase voice for Freddy's Arcade (Games 1.1.0).
 *
 * sanoTTS tiny runtime + the en-hfc-26k voice (53,254 B blob in flash)
 * synthesizing baked phoneme-ID phrases on the chip at 24 kHz. No
 * text-to-phoneme on device: phrases are baked at build time (see
 * arcade_voice_phrases.h) and numbers are composed at runtime from
 * word fragments, so the gadget can announce any wave or score.
 *
 * All calls are fire-and-forget: requests queue to a voice task
 * (depth 4, drops when full) and never block game code. Playback goes
 * through tone.c's speaker path and obeys the Settings sound switch.
 */
#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t voice_init(void);

/* Voice quality (Settings row, persisted by main.c in NVS):
 * 0 = Clear (en-hfc-26k, 53,254 B blob), 1 = Small (the 9k QR voice,
 * 18,342 B blob, same phoneme IDs, rougher sound). The switch is
 * queued to the voice task and takes effect between phrases. */
#define VOICE_QUALITY_CLEAR 0
#define VOICE_QUALITY_SMALL 1
void voice_set_quality(int quality);
int voice_quality(void);

/* Speak a baked phrase by game/event key, e.g. voice_say("gyre", "damage"). */
void voice_say(const char *game, const char *event);

/* Speak raw phoneme IDs (Piper framing, BOS 1 ... EOS 2). */
void voice_say_ids(const int32_t *ids, int n_ids);

/* Composed announcements: "Wave <n> incoming." / "Your score is <n>." */
void voice_say_wave(int n);
void voice_say_score(int n);

#ifdef __cplusplus
}
#endif
