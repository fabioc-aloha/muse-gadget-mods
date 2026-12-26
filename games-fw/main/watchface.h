/* Pocket watch screensaver for the Games firmware (1.5.0).
 *
 * The dial is the exact pocket watch face from the Muse editions
 * (features/pocket-watch-face/muse_watchface.c, ported with its
 * drawing code unchanged): caseless cream dial filling the panel,
 * Roman numerals with IIII at the 4, letter-spaced MUSE under XII,
 * weekday + day line, black hands, red second hand.
 *
 * What differs is everything around the dial, because this edition
 * has no Wi-Fi, no phone, and no RTC chip:
 * - Clock: seeded at build time (BUILD_EPOCH, baked by CMake when
 *   the firmware is compiled, minutes before it is flashed), kept
 *   with esp_timer while powered, saved to NVS every 10 minutes
 *   and at power-off, and corrected by hand in Settings. US
 *   Eastern rules (POSIX TZ with DST), like the Muse editions.
 * - Gating: main.c calls watchface_tick() from an LVGL timer with
 *   the current screen's cover eligibility (launcher and Snow
 *   Globe only) and the idle time; the caller vetoes screen sleep
 *   and applies the 30% dim while watchface_shown().
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Load the clock state (NVS + build seed) and set the timezone.
 * Call once at boot, after nvs_flash_init. */
void watchface_init(void);

/* Advance the screensaver. LVGL context only. cover_ok: the
 * launcher or Snow Globe is on screen. idle_ms: time since the
 * last touch or button activity. show_after_ms: the Settings
 * watch delay, 0 = off. */
void watchface_tick(bool cover_ok, int32_t idle_ms, int32_t show_after_ms);

bool watchface_shown(void);

/* The current local time (for the Settings rows). */
void watchface_clock_tm(struct tm *out);

/* Nudge the clock (Settings set-time screen); saves at once. */
void watchface_clock_add(int32_t delta_seconds);

/* Persist the current time to NVS (periodic + power-off). */
void watchface_clock_save(void);

#ifdef __cplusplus
}
#endif
