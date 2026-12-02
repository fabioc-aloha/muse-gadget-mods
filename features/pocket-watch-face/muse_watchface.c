/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * The pocket watch idle face: see muse_watchface.h. Drawn fresh onto
 * an LVGL canvas once a second while it is up (a pocket watch ticks);
 * no image assets. Geometry is computed from the panel size against a
 * 466 px reference, the 1.75C's round panel.
 */

#include "muse_watchface.h"

#if MUSE_POCKET_WATCH

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lvgl.h"
#include "muse_clock.h"
#include "muse_state.h"

#if defined(ESP_PLATFORM)
#include "esp_heap_caps.h"
#include "esp_netif_sntp.h"
#include "muse_wifi.h"
#endif

#ifdef CONFIG_MUSE_POCKET_WATCH_IDLE_S
#define IDLE_MS ((uint32_t)CONFIG_MUSE_POCKET_WATCH_IDLE_S * 1000u)
#else
#define IDLE_MS 30000u   /* the menu idle-close's 30 s, muse_ui.c */
#endif

#define COL_BACKDROP 0x171310
#define COL_CASE_DARK 0x6e5622
#define COL_CASE 0xa87f2f
#define COL_CASE_LIGHT 0xd4af37
#define COL_DIAL 0xf3ead3
#define COL_INK 0x1d1a16
#define COL_SECOND 0xb03a2e

#if LV_FONT_MONTSERRAT_28
#define NUM_FONT (&lv_font_montserrat_28)
#elif LV_FONT_MONTSERRAT_24
#define NUM_FONT (&lv_font_montserrat_24)
#else
#define NUM_FONT (&lv_font_montserrat_20)
#endif
#define SMALL_FONT (&lv_font_montserrat_20)

static lv_obj_t *s_canvas;
static void *s_buf;
static bool s_shown;
static int s_last_sec = -1;
static int s_w, s_h;

static void pt(int cx, int cy, float r, float deg, float *x, float *y)
{
    float a = deg * (float)M_PI / 180.0f;
    *x = cx + r * sinf(a);
    *y = cy - r * cosf(a);
}

static void disc(lv_layer_t *layer, int cx, int cy, int r, uint32_t color)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = LV_OPA_COVER;
    d.radius = LV_RADIUS_CIRCLE;
    lv_area_t a = { cx - r, cy - r, cx + r - 1, cy + r - 1 };
    lv_draw_rect(layer, &d, &a);
}

static void seg(lv_layer_t *layer, float x1, float y1, float x2, float y2,
                uint32_t color, int width)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    d.color = lv_color_hex(color);
    d.width = width;
    d.round_start = 1;
    d.round_end = 1;
    d.opa = LV_OPA_COVER;
    lv_draw_line(layer, &d);
}

static void text_at(lv_layer_t *layer, int cx, int cy, int w,
                    const lv_font_t *font, uint32_t color, int letter_space,
                    const char *text)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = font;
    d.text = text;
    d.color = lv_color_hex(color);
    d.opa = LV_OPA_COVER;
    d.align = LV_TEXT_ALIGN_CENTER;
    d.letter_space = letter_space;
    int h = lv_font_get_line_height(font);
    lv_area_t a = { cx - w / 2, cy - h / 2, cx + w / 2 - 1, cy + h / 2 - 1 };
    lv_draw_label(layer, &d, &a);
}

static void draw(const struct tm *tm)
{
    lv_layer_t layer;
    lv_canvas_init_layer(s_canvas, &layer);

    int cx = s_w / 2, cy = s_h / 2;
    float k = (s_w < s_h ? s_w : s_h) / 466.0f;
    int r_case = (int)(228 * k), r_dial = (int)(196 * k);

    /* Backdrop, then the case as concentric brass rings. */
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_hex(COL_BACKDROP);
    bg.bg_opa = LV_OPA_COVER;
    lv_area_t full = { 0, 0, s_w - 1, s_h - 1 };
    lv_draw_rect(&layer, &bg, &full);
    disc(&layer, cx, cy, r_case, COL_CASE_DARK);
    disc(&layer, cx, cy, (int)(220 * k), COL_CASE_LIGHT);
    disc(&layer, cx, cy, (int)(206 * k), COL_CASE);

    /* The bow (the ring a chain would hang from) and the crown,
     * breaking the top of the case. */
    disc(&layer, cx, (int)(15 * k), (int)(14 * k), COL_CASE_LIGHT);
    disc(&layer, cx, (int)(15 * k), (int)(7 * k), COL_BACKDROP);
    lv_draw_rect_dsc_t crown;
    lv_draw_rect_dsc_init(&crown);
    crown.bg_color = lv_color_hex(COL_CASE_DARK);
    crown.bg_opa = LV_OPA_COVER;
    crown.radius = (int)(5 * k);
    lv_area_t ca = { cx - (int)(17 * k), (int)(20 * k),
                     cx + (int)(17 * k) - 1, (int)(44 * k) - 1 };
    lv_draw_rect(&layer, &crown, &ca);

    /* The dial. */
    disc(&layer, cx, cy, r_dial, COL_DIAL);
    disc(&layer, cx, cy, (int)(188 * k), COL_DIAL);

    /* Minute track; the hours longer and heavier. */
    for (int i = 0; i < 60; i++) {
        bool hour = i % 5 == 0;
        float x1, y1, x2, y2;
        pt(cx, cy, 186 * k, i * 6.0f, &x1, &y1);
        pt(cx, cy, (hour ? 168 : 177) * k, i * 6.0f, &x2, &y2);
        seg(&layer, x1, y1, x2, y2, COL_INK, hour ? 4 : 2);
    }

    /* Roman numerals, IIII at the 4 as watchmakers keep it. */
    static const char *const NUM[12] = {
        "XII", "I", "II", "III", "IIII", "V",
        "VI", "VII", "VIII", "IX", "X", "XI",
    };
    const lv_font_t *num_font = k < 0.95f ? &lv_font_montserrat_20 : NUM_FONT;
    for (int i = 0; i < 12; i++) {
        float x, y;
        pt(cx, cy, 143 * k, i * 30.0f, &x, &y);
        text_at(&layer, (int)x, (int)y, (int)(76 * k), num_font, COL_INK, 0,
                NUM[i]);
    }

    text_at(&layer, cx, cy - (int)(80 * k), (int)(200 * k), SMALL_FONT,
            COL_INK, 8, "MUSE");
    char date[24];
    strftime(date, sizeof(date), "%a %d", tm);
    text_at(&layer, cx, cy + (int)(62 * k), (int)(200 * k), SMALL_FONT,
            COL_INK, 2, date);

    /* Hands: hour, minute, then the red second hand with its tail. */
    float sec_a = tm->tm_sec * 6.0f;
    float min_a = tm->tm_min * 6.0f + tm->tm_sec * 0.1f;
    float hour_a = (tm->tm_hour % 12) * 30.0f + tm->tm_min * 0.5f;
    float x, y, tx, ty;
    pt(cx, cy, 102 * k, hour_a, &x, &y);
    seg(&layer, cx, cy, x, y, COL_INK, (int)(13 * k) + 1);
    pt(cx, cy, 150 * k, min_a, &x, &y);
    seg(&layer, cx, cy, x, y, COL_INK, (int)(9 * k) + 1);
    pt(cx, cy, 168 * k, sec_a, &x, &y);
    pt(cx, cy, -42 * k, sec_a, &tx, &ty);
    seg(&layer, tx, ty, x, y, COL_SECOND, 3);
    disc(&layer, (int)tx, (int)ty, (int)(8 * k) + 1, COL_SECOND);
    disc(&layer, cx, cy, (int)(11 * k) + 1, COL_INK);
    disc(&layer, cx, cy, (int)(5 * k) + 1, COL_CASE_LIGHT);

    lv_canvas_finish_layer(s_canvas, &layer);
    lv_obj_invalidate(s_canvas);
}

static void watch_show(void)
{
    lv_display_t *disp = lv_display_get_default();
    s_w = lv_display_get_horizontal_resolution(disp);
    s_h = lv_display_get_vertical_resolution(disp);
    size_t bytes = (size_t)s_w * s_h * 2;   /* RGB565 */
#if defined(ESP_PLATFORM)
    s_buf = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!s_buf) s_buf = malloc(bytes);
#else
    s_buf = malloc(bytes);
#endif
    if (!s_buf) return;
    s_canvas = lv_canvas_create(lv_layer_top());
    if (!s_canvas) {
        free(s_buf);
        s_buf = NULL;
        return;
    }
    lv_canvas_set_buffer(s_canvas, s_buf, s_w, s_h, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_remove_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE |
                                     LV_OBJ_FLAG_SCROLLABLE);
    s_shown = true;
    s_last_sec = -1;
}

static void watch_hide(void)
{
    if (s_canvas) lv_obj_delete(s_canvas);
    s_canvas = NULL;
    free(s_buf);
    s_buf = NULL;
    s_shown = false;
    s_last_sec = -1;
}

#if defined(ESP_PLATFORM)
/* ---- Clock source (muse-gadget-mods) ----
 * Upstream sets the wall clock only from a phone's set_unix_time
 * device action, and the Wi-Fi build dispatches no handler for that
 * action: on this gadget the clock is never set, muse_clock_local()
 * stays false, and a clock face can never show. The watch therefore
 * feeds the clock itself, by SNTP over the gadget's own Wi-Fi. The
 * UTC offset is computed through libc under a POSIX TZ string, so
 * daylight saving is handled; it is re-checked from the tick and
 * re-applied when it changes. Change WATCH_TZ for another zone. */
#define WATCH_TZ "EST5EDT,M3.2.0/2,M11.1.0/2"   /* US Eastern */

static bool s_sntp_started;
static int16_t s_applied_offset = INT16_MIN;

static void watch_clock_feed(void)
{
    if (!muse_wifi_connected()) return;
    if (!s_sntp_started) {
        esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        if (esp_netif_sntp_init(&cfg) == ESP_OK) s_sntp_started = true;
        return;
    }
    time_t now = time(NULL);
    if (now < 1704067200) return;   /* SNTP has not landed yet */
    setenv("TZ", WATCH_TZ, 1);
    tzset();
    /* No tm_gmtoff in this libc: mktime() reads its argument as local
     * time, so feeding it the UTC wall clock yields a time_t shifted
     * by exactly the local offset (negative west of Greenwich). */
    struct tm utc;
    gmtime_r(&now, &utc);
    int16_t off = (int16_t)(difftime(now, mktime(&utc)) / 60);
    if (off == s_applied_offset) return;
    muse_clock_set((int64_t)now * 1000, true, off, false, 0, false);
    s_applied_offset = off;
}
#endif   /* ESP_PLATFORM */

void muse_watchface_tick(bool face_up, bool locked)
{
#if defined(ESP_PLATFORM)
    watch_clock_feed();
#endif
    /* Idle is the state module's own counter (seconds since the last
     * poke; touch pokes it), the same one auto-sleep trusts. LVGL's
     * inactivity timer did not track real input on the 1.75C panel,
     * so keyed on it the watch never engaged on hardware
     * (muse-gadget-mods fix, 2026-12-02). */
    bool want = face_up && !locked && !muse_state_asleep() &&
                muse_state_idle_secs() * 1000.0f >= (float)IDLE_MS;
    struct tm tm;
    if (want && !muse_clock_local(&tm)) want = false;
    if (!want) {
        if (s_shown) watch_hide();
        return;
    }
    if (!s_shown) watch_show();
    if (s_shown && tm.tm_sec != s_last_sec) {
        s_last_sec = tm.tm_sec;
        draw(&tm);
    }
}

bool muse_watchface_shown(void)
{
    return s_shown;
}

#else   /* !MUSE_POCKET_WATCH */

void muse_watchface_tick(bool face_up, bool locked)
{
    (void)face_up;
    (void)locked;
}

bool muse_watchface_shown(void)
{
    return false;
}

#endif
