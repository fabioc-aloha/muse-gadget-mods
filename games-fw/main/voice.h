/* On-the-fly phrase voice for Freddy's Arcade (Games 1.1.0).
 *
 * sanoTTS voices synthesizing baked phoneme-ID phrases on the chip
 * at 24 kHz. No text-to-phoneme on device: phrases are baked at
 * build time (see arcade_voice_phrases*.h) and numbers are composed
 * at runtime from word fragments, so the gadget can announce any
 * wave or score.
 *
 * Three quality tiers (Settings row, persisted by main.c in NVS):
 *   Nano  - en_us_e12nano (E12-nano runtime, 294,642 params, own
 *           62-symbol ID space, baked by voice/bake_nano.py). The
 *           default on fresh installs: the tier Fabio can understand
 *           through the gadget speaker.
 *   Clear - en-hfc-26k tiny voice (53,254 B blob, Piper ID space).
 *   Small - the 9k QR tiny voice (18,342 B blob, same Piper IDs,
 *           rougher sound, demo grade).
 * A saved Clear or Small choice is respected; Nano is only the
 * default when no choice was ever saved.
 *
 * All calls are fire-and-forget: requests queue to a voice task
 * (depth 4, drops when full) and never block game code. Phrases are
 * resolved against the ACTIVE tier inside the voice task, so a
 * quality switch queued ahead of a phrase can never feed one
 * tier's IDs to another tier's runtime. Playback goes through
 * tone.c's speaker path and obeys the Settings sound switch.
 */
#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t voice_init(void);

/* Voice quality values. The numeric values are also the NVS
 * voice_q encoding and are load-bearing for saved settings:
 * 0 and 1 are the 1.2.0-era values (Clear, Small) and keep their
 * meaning; 2 (Nano) is new in 1.4.0. */
#define VOICE_QUALITY_CLEAR 0
#define VOICE_QUALITY_SMALL 1
#define VOICE_QUALITY_NANO  2
void voice_set_quality(int quality);
int voice_quality(void);

/* 1 while any phrase is queued, synthesizing, or playing; 0 when
 * the voice has gone quiet. Games that must not overlap the voice
 * (Genius's first pad flash) poll this. */
int voice_busy(void);

/* Speak a baked phrase by game/event key, e.g. voice_say("gyre", "damage"). */
void voice_say(const char *game, const char *event);

/* Speak raw phoneme IDs in the TINY (Piper) ID space, BOS 1 ... EOS 2.
 * Valid only while a tiny tier (Clear/Small) is active; dropped with
 * a log line under Nano, whose ID space differs. No game code uses
 * this today; it stays for host-side experiments. */
void voice_say_ids(const int32_t *ids, int n_ids);

/* Composed announcements: "Wave <n> incoming." / "Your score is <n>." */
void voice_say_wave(int n);
void voice_say_score(int n);

#ifdef __cplusplus
}
#endif
