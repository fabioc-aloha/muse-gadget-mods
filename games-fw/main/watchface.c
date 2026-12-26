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
 * The pocket watch screensaver: see watchface.h. The drawing code
 * (pt/disc/seg/text_at/draw, watch_show/watch_hide) is ported
 * unchanged from features/pocket-watch-face/muse_watchface.c, the
 * face the Muse editions run; the clock feed and the gating are
 * this edition's own (no Wi-Fi, no phone, no RTC down here).
 */

#include "watchface.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

static const char *TAG = "watchface";

#define COL_BACKDROP 0x171310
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

/* US Eastern, DST rules included; same TZ string the Muse
 * editions use for this gadget. */
#define WATCH_TZ "EST5EDT,M3.2.0/2,M11.1.0/2"

#ifndef BUILD_EPOCH
#define BUILD_EPOCH 0
#endif

/* ---------- clock ---------- */

static int64_t s_epoch_base;     /* UTC seconds at s_base_ms */
static int32_t s_base_ms;        /* uptime (esp_timer ms) then */
static int32_t s_last_save_ms;

static int32_t uptime_ms(void)
{
    return (int32_t)(esp_timer_get_time() / 1000);
}

static int64_t clock_epoch(void)
{
    return s_epoch_base + (uptime_ms() - s_base_ms) / 1000;
}

void watchface_clock_tm(struct tm *out)
{
    time_t t = (time_t)clock_epoch();
    localtime_r(&t, out);
}

void watchface_clock_save(void)
{
    nvs_handle_t h;
    if (nvs_open("watch", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_i64(h, "epoch", clock_epoch());
        nvs_commit(h);
        nvs_close(h);
        s_last_save_ms = uptime_ms();
    }
}

void watchface_clock_add(int32_t delta_seconds)
{
    s_epoch_base += delta_seconds;
    watchface_clock_save();
}

void watchface_init(void)
{
    setenv("TZ", WATCH_TZ, 1);
    tzset();
    int64_t saved = 0;
    nvs_handle_t h;
    if (nvs_open("watch", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i64(h, "epoch", &saved);
        nvs_close(h);
    }
    /* The later of the saved time and this build's seed wins: a
     * fresh flash starts at build time, a reboot resumes from the
     * last save. */
    s_epoch_base = saved > (int64_t)BUILD_EPOCH ? saved : (int64_t)BUILD_EPOCH;
    s_base_ms = uptime_ms();
    s_last_save_ms = s_base_ms;
    struct tm tm;
    watchface_clock_tm(&tm);
    ESP_LOGI(TAG, "clock seeded: %04d-%02d-%02d %02d:%02d (build %lld, saved %lld)",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min,
             (long long)BUILD_EPOCH, (long long)saved);
}

/* ---------- drawing (ported unchanged from the Muse editions) ---------- */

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
    int r_dial = (int)(233 * k);

    /* No drawn case: the device's own bezel is the case, so the dial
     * fills the whole panel (muse-gadget-mods, 2026-12-02). The dark
     * backdrop only covers the square canvas corners the round panel
     * never shows. */
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_hex(COL_BACKDROP);
    bg.bg_opa = LV_OPA_COVER;
    lv_area_t full = { 0, 0, s_w - 1, s_h - 1 };
    lv_draw_rect(&layer, &bg, &full);
    disc(&layer, cx, cy, r_dial, COL_DIAL);

    /* Minute track; the hours longer and heavier. */
    for (int i = 0; i < 60; i++) {
        bool hour = i % 5 == 0;
        float x1, y1, x2, y2;
        pt(cx, cy, 221 * k, i * 6.0f, &x1, &y1);
        pt(cx, cy, (hour ? 200 : 210) * k, i * 6.0f, &x2, &y2);
        seg(&layer, x1, y1, x2, y2, COL_INK, hour ? 5 : 3);
    }

    /* Roman numerals, IIII at the 4 as watchmakers keep it. */
    static const char *const NUM[12] = {
        "XII", "I", "II", "III", "IIII", "V",
        "VI", "VII", "VIII", "IX", "X", "XI",
    };
    const lv_font_t *num_font = k < 0.95f ? &lv_font_montserrat_20 : NUM_FONT;
    for (int i = 0; i < 12; i++) {
        float x, y;
        pt(cx, cy, 170 * k, i * 30.0f, &x, &y);
        text_at(&layer, (int)x, (int)y, (int)(88 * k), num_font, COL_INK, 0,
                NUM[i]);
    }

    text_at(&layer, cx, cy - (int)(95 * k), (int)(200 * k), SMALL_FONT,
            COL_INK, 8, "MUSE");
    char date[24];
    strftime(date, sizeof(date), "%a %d", tm);
    text_at(&layer, cx, cy + (int)(74 * k), (int)(200 * k), SMALL_FONT,
            COL_INK, 2, date);

    /* Hands: hour, minute, then the red second hand with its tail. */
    float sec_a = tm->tm_sec * 6.0f;
    float min_a = tm->tm_min * 6.0f + tm->tm_sec * 0.1f;
    float hour_a = (tm->tm_hour % 12) * 30.0f + tm->tm_min * 0.5f;
    float x, y, tx, ty;
    pt(cx, cy, 121 * k, hour_a, &x, &y);
    seg(&layer, cx, cy, x, y, COL_INK, (int)(14 * k) + 1);
    pt(cx, cy, 178 * k, min_a, &x, &y);
    seg(&layer, cx, cy, x, y, COL_INK, (int)(10 * k) + 1);
    pt(cx, cy, 200 * k, sec_a, &x, &y);
    pt(cx, cy, -50 * k, sec_a, &tx, &ty);
    seg(&layer, tx, ty, x, y, COL_SECOND, 3);
    disc(&layer, (int)tx, (int)ty, (int)(9 * k) + 1, COL_SECOND);
    disc(&layer, cx, cy, (int)(12 * k) + 1, COL_INK);
    disc(&layer, cx, cy, (int)(6 * k) + 1, COL_SECOND);

    lv_canvas_finish_layer(s_canvas, &layer);
    lv_obj_invalidate(s_canvas);
}

static void watch_show(void)
{
    lv_display_t *disp = lv_display_get_default();
    s_w = lv_display_get_horizontal_resolution(disp);
    s_h = lv_display_get_vertical_resolution(disp);
    size_t bytes = (size_t)s_w * s_h * 2;   /* RGB565 */
    s_buf = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!s_buf) s_buf = malloc(bytes);
    if (!s_buf) return;
    s_canvas = lv_canvas_create(lv_layer_top());
    if (!s_canvas) {
        free(s_buf);
        s_buf = NULL;
        return;
    }
    lv_canvas_set_buffer(s_canvas, s_buf, s_w, s_h, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_canvas, 0, 0);
    /* Games-firmware deviation from the Muse editions: the canvas
     * stays CLICKABLE so the tap that dismisses the watch is
     * swallowed here and cannot land on a launcher tile or a game
     * underneath. Dismissal itself is driven by the activity
     * timestamp touch_read keeps, not by LVGL events. */
    lv_obj_remove_flag(s_canvas, LV_OBJ_FLAG_SCROLLABLE);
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

/* ---------- gating ---------- */

void watchface_tick(bool cover_ok, int32_t idle_ms, int32_t show_after_ms)
{
    /* Periodic save so a battery pull loses at most 10 minutes. */
    if (uptime_ms() - s_last_save_ms >= 600000) watchface_clock_save();

    bool want = cover_ok && show_after_ms > 0 && idle_ms >= show_after_ms;
    if (!want) {
        if (s_shown) watch_hide();
        return;
    }
    struct tm tm;
    watchface_clock_tm(&tm);
    if (!s_shown) watch_show();
    if (s_shown && tm.tm_sec != s_last_sec) {
        s_last_sec = tm.tm_sec;
        draw(&tm);
    }
}

bool watchface_shown(void)
{
    return s_shown;
}
