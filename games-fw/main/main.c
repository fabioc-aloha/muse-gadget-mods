/* Games firmware spike: a launcher and the native games (Snow
 * Globe, GYRE, Genius, Freddy Slots) on the Waveshare ESP32-S3-Touch-AMOLED-1.75C,
 * with no Muse stack. Boots the board through its BSP (panel,
 * touch, codecs), runs LVGL with two full-frame PSRAM buffers, and
 * polls the QMI8658 through the game's own task. Holding the top
 * button inside a game returns to the launcher. Power is ours too
 * (pmu.c): the screen sleeps after 2 idle minutes or on a short
 * press of the bottom button, wakes on a tap or button, and a
 * 1.5 s hold of the bottom button powers off. */

#include "snowglobe.h"
#include "gyre.h"
#include "genius.h"
#include "slots.h"
#include "games.h"
#include "qmi8658.h"
#include "tone.h"
#include "voice.h"
#include "watchface.h"
#include "pmu.h"
#include "driver/gpio.h"
#include "bsp/esp32_s3_touch_amoled_1_75c.h"
#include "bsp/touch.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "bsp/display.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "games";

#define FW_VERSION "1.5.1"

#define LCD_W BSP_LCD_H_RES
#define LCD_H BSP_LCD_V_RES
#define DRAW_LINES 60

static esp_lcd_panel_handle_t s_panel;
static esp_lcd_touch_handle_t s_touch;
static lv_display_t *s_disp;
static lv_obj_t *s_launcher;
static volatile int32_t s_last_activity_ms;
static volatile bool s_asleep;

static int32_t now_ms(void)
{
    return (int32_t)(esp_timer_get_time() / 1000);
}

static void show_launcher(void);
static void show_snowglobe(void);
static void show_gyre(void);
static void show_genius(void);
static void show_slots(void);
static void show_settings(void);
static void screen_on(void);
static void screen_off(void);

/* The running game's stop function, its primary-button handler
 * (games.h), and whether a game is on screen at all. */
static void (*s_stop_current)(void);
static void (*s_primary_cb)(void);
static bool s_in_game;

/* Button work queued by the power task, consumed by the LVGL
 * task. The power task never calls game code or LVGL directly:
 * both are single-threaded with the LVGL task, and calling them
 * from the power task wedged the whole device on .12 (GYRE's
 * title-screen reset touching labels from the wrong task). */
static volatile bool s_primary_pending;
static volatile bool s_exit_pending;
static volatile bool s_sleep_pending;
static volatile bool s_wake_pending;

/* Set by every screen the top-button hold should leave (games
 * and Settings); cleared on the launcher itself. */
static bool s_exit_armed;

/* Screens the pocket watch may cover: the launcher and Snow
 * Globe. Everything else (active games, Settings, the time-set
 * screen) sets this false. */
static bool s_cover_ok = true;

/* ---------- settings (NVS namespace "launcher") ---------- */

static int32_t s_idle_off_ms = 120000;
static int s_sound_on = 1;
static int s_bright = 100;
static int s_voice_q = VOICE_QUALITY_NANO;   /* VOICE_QUALITY_*: Nano default */
static int s_volume = 80;
static int32_t s_watch_idle_ms = 30000;  /* pocket watch delay; 0 = off */
static lv_obj_t *s_settings_screen;

static int nvs_u32_or(const char *ns, const char *key, int dflt)
{
    nvs_handle_t h;
    int v = dflt;
    if (nvs_open(ns, NVS_READONLY, &h) == ESP_OK) {
        uint32_t u;
        if (nvs_get_u32(h, key, &u) == ESP_OK) v = (int)u;
        nvs_close(h);
    }
    return v;
}

static void settings_save(void)
{
    nvs_handle_t h;
    if (nvs_open("launcher", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "sound", (uint32_t)s_sound_on);
        nvs_set_u32(h, "sleep_ms", (uint32_t)s_idle_off_ms);
        nvs_set_u32(h, "bright", (uint32_t)s_bright);
        nvs_set_u32(h, "voice_q", (uint32_t)s_voice_q);
        nvs_set_u32(h, "volume", (uint32_t)s_volume);
        nvs_set_u32(h, "watch_ms", (uint32_t)s_watch_idle_ms);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void settings_load(void)
{
    s_sound_on = nvs_u32_or("launcher", "sound", 1);
    s_idle_off_ms = nvs_u32_or("launcher", "sleep_ms", 120000);
    s_bright = nvs_u32_or("launcher", "bright", 100);
    s_watch_idle_ms = nvs_u32_or("launcher", "watch_ms", 30000);
    /* voice_q encoding is the VOICE_QUALITY_* value itself. Saves
     * from 1.2.0-1.3.x hold 0 (Clear) or 1 (Small) and keep their
     * meaning; 2 is Nano. A missing key means no choice was ever
     * saved, so the fresh-install default (Nano) applies instead of
     * the stored-value default. */
    s_voice_q = VOICE_QUALITY_NANO;
    {
        nvs_handle_t h;
        if (nvs_open("launcher", NVS_READONLY, &h) == ESP_OK) {
            uint32_t u;
            if (nvs_get_u32(h, "voice_q", &u) == ESP_OK) {
                s_voice_q = (u <= 2) ? (int)u : VOICE_QUALITY_CLEAR;
            }
            nvs_close(h);
        }
    }
    s_volume = nvs_u32_or("launcher", "volume", 80);
    if (s_volume < 0) s_volume = 0;
    if (s_volume > 100) s_volume = 100;
    if (s_bright < 25) s_bright = 25;
    if (s_bright > 100) s_bright = 100;
}

void games_set_primary_cb(void (*cb)(void))
{
    s_primary_cb = cb;
}

/* ---------- LVGL port ---------- */

static uint32_t tick_cb(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static bool on_trans_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    (void)io;
    (void)edata;
    lv_display_flush_ready((lv_display_t *)user_ctx);
    return false;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *color_p)
{
    esp_lcd_panel_draw_bitmap(s_panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, color_p);
}

static void touch_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    uint16_t x[1], y[1];
    uint8_t count = 0;
    esp_lcd_touch_read_data(s_touch);
    if (esp_lcd_touch_get_coordinates(s_touch, x, y, NULL, &count, 1) && count > 0) {
        data->point.x = x[0];
        data->point.y = y[0];
        data->state = LV_INDEV_STATE_PRESSED;
        s_last_activity_ms = now_ms();
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

/* Pocket watch tick (LVGL context): feed the screensaver the
 * cover state and the idle time, and compose the brightness:
 * while the watch is up the panel runs at 30% of the user's
 * brightness, restored the tick it dismisses. */
static bool s_watch_dimmed;
static void watch_timer_cb(lv_timer_t *t)
{
    (void)t;
    watchface_tick(s_cover_ok && !s_asleep,
                   now_ms() - s_last_activity_ms, s_watch_idle_ms);
    bool sh = watchface_shown();
    if (sh != s_watch_dimmed) {
        s_watch_dimmed = sh;
        int target = sh ? s_bright * 30 / 100 : s_bright;
        if (target < 10) target = 10;
        bsp_display_brightness_set(target);
    }
}

static void lvgl_task(void *arg)
{
    (void)arg;
    for (;;) {
        /* Queued screen work runs here too: the panel on/off
         * command shares the QSPI bus with the flush path, so
         * the power task only queues it (the .16 freeze fix).
         * Wake wins over sleep. */
        if (s_wake_pending) {
            s_wake_pending = false;
            s_sleep_pending = false;
            screen_on();
        } else if (s_sleep_pending) {
            s_sleep_pending = false;
            screen_off();
        }
        if (!s_asleep) {
            /* Queued button work runs here, in LVGL context.
             * Exit first: it clears the primary handler, so a
             * fire queued by the same press is dropped. */
            if (s_exit_pending) {
                s_exit_pending = false;
                show_launcher();
            }
            if (s_primary_pending) {
                s_primary_pending = false;
                if (s_in_game && s_primary_cb) s_primary_cb();
            }
            lv_timer_handler();
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

/* ---------- power: screen sleep, wake, and off ---------- */

#define IDLE_OFF_MS 120000 /* matches the Muse firmware's sleep default */
#define BOOT_GPIO GPIO_NUM_0 /* bottom button, low while held */
#define PWR_GPIO GPIO_NUM_3  /* top button, high while held (inverted) */

/* screen_on/screen_off run only in the LVGL task (see the
 * flag consumption there); the power task queues them. */
static void screen_off(void)
{
    if (s_asleep) return;
    s_asleep = true;
    esp_lcd_panel_disp_on_off(s_panel, false);
    ESP_LOGI(TAG, "screen off");
}

static void screen_on(void)
{
    if (!s_asleep) return;
    esp_lcd_panel_disp_on_off(s_panel, true);
    s_asleep = false;
    s_last_activity_ms = now_ms();
    ESP_LOGI(TAG, "screen on");
}

/* Poll the buttons and the idle timer. BOOT (bottom): a short
 * press toggles the screen (suppressed while a game is active);
 * a 1.5 s hold powers the device off in software. PWR (top):
 * its down edge queues the running game's primary button, a
 * short press wakes, a 1.5 s hold inside a game queues a return
 * to the launcher, and the PMU's own 10 s hardware cutoff waits
 * behind all of it, armed in pmu_init. This task only sets
 * flags; the LVGL task does the actual game and screen work.
 * While the screen is off, LVGL is paused and this task polls
 * the touch controller directly for a wake tap. */
static void power_task(void *arg)
{
    (void)arg;
    int32_t boot_since = -1, pwr_since = -1;
    bool pwr_exit_latched = false;
    for (;;) {
        int32_t now = now_ms();
        bool boot = gpio_get_level(BOOT_GPIO) == 0;
        bool pwr = gpio_get_level(PWR_GPIO) == 1;
        if (boot) {
            if (boot_since < 0) {
                boot_since = now;
                s_last_activity_ms = now;
            }
            if (now - boot_since >= 1500) {
                watchface_clock_save();
                pmu_power_off(); /* does not return on success */
                boot_since = now; /* write failed: retry in 1.5 s */
            }
        } else {
            if (boot_since >= 0 && now - boot_since < 500) {
                if (s_asleep) s_wake_pending = true; else if (!s_in_game && !watchface_shown()) s_sleep_pending = true;
            }
            boot_since = -1;
        }
        if (pwr) {
            if (pwr_since < 0) {
                pwr_since = now;
                s_last_activity_ms = now;
                /* Down edge: queue the running game's primary
                 * button (GYRE fire, Genius start). */
                if (!s_asleep && s_in_game) s_primary_pending = true;
            }
            /* Held 1.5 s inside a game: queue the return to
             * the launcher, once per press. */
            if (s_exit_armed && !s_asleep && !pwr_exit_latched && now - pwr_since >= 1500) {
                pwr_exit_latched = true;
                s_exit_pending = true;
            }
        } else {
            if (pwr_since >= 0 && now - pwr_since < 500 && s_asleep) s_wake_pending = true;
            pwr_since = -1;
            pwr_exit_latched = false;
        }
        if (s_asleep) {
            uint16_t x[1], y[1];
            uint8_t count = 0;
            esp_lcd_touch_read_data(s_touch);
            if (esp_lcd_touch_get_coordinates(s_touch, x, y, NULL, &count, 1) && count > 0) {
                s_wake_pending = true;
            }
        } else if (s_idle_off_ms > 0 && !watchface_shown() &&
                   now - s_last_activity_ms >= s_idle_off_ms) {
            /* While the watch is up, sleep is vetoed (it is a
             * screen saver; the Muse editions behave the same). */
            s_sleep_pending = true;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* ---------- launcher ---------- */

static void game_btn_event(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    void (*show)(void) = (void (*)(void))lv_event_get_user_data(e);
    if (show) show();
}

/* The launcher is a paged 2x2 tile grid (swipe for more pages),
 * so it scales past the four games that fit the old button
 * stack. Each tile carries the game's best or bank as a
 * sublabel, read fresh from NVS on every visit. */
static void sub_best(const char *ns, char *buf, size_t n)
{
    int v = nvs_u32_or(ns, "best", -1);
    if (v >= 0) snprintf(buf, n, "best %d", v);
    else snprintf(buf, n, "not played yet");
}
static void sub_gyre(char *buf, size_t n) { sub_best("gyre", buf, n); }
static void sub_genius(char *buf, size_t n) { sub_best("genius", buf, n); }
static void sub_slots(char *buf, size_t n)
{
    snprintf(buf, n, "bank %d", nvs_u32_or("slots", "credits", 100));
}
static void sub_globe(char *buf, size_t n) { snprintf(buf, n, "shake the snow"); }

typedef struct {
    const char *name;
    uint32_t color;
    void (*show)(void);
    void (*sub)(char *buf, size_t n);
} game_entry_t;

static const game_entry_t GAMES[] = {
    { "Snow Globe", 0x14304F, show_snowglobe, sub_globe },
    { "GYRE", 0x4A2320, show_gyre, sub_gyre },
    { "Genius", 0x2E2145, show_genius, sub_genius },
    { "Freddy Slots", 0x4A3608, show_slots, sub_slots },
};
#define GAME_COUNT ((int)(sizeof(GAMES) / sizeof(GAMES[0])))
#define PER_PAGE 4

static lv_obj_t *s_page_box;
static lv_obj_t *s_dots_box;
static int s_page;

static void launcher_build_page(void)
{
    if (!s_page_box) return;
    lv_obj_clean(s_page_box);
    if (s_dots_box) lv_obj_clean(s_dots_box);
    int pages = (GAME_COUNT + PER_PAGE - 1) / PER_PAGE;
    if (s_page >= pages) s_page = pages - 1;
    if (s_page < 0) s_page = 0;
    int base = s_page * PER_PAGE;
    for (int i = 0; i < PER_PAGE && base + i < GAME_COUNT; i++) {
        const game_entry_t *g = &GAMES[base + i];
        lv_obj_t *tile = lv_button_create(s_page_box);
        /* The grid block (326x262) is centered on the circle's
         * center, and at 156x124 the tiles' corners stay at
         * r <= ~210 of 233: on .15/1.0.0 the 168x132 tiles put
         * the bottom-right corner at r ~229 and the Slots tile
         * read as clipped by the rim. */
        lv_obj_set_pos(tile, 70 + (i % 2) * 170, 102 + (i / 2) * 138);
        lv_obj_set_size(tile, 156, 124);
        lv_obj_set_style_bg_color(tile, lv_color_hex(g->color), 0);
        lv_obj_set_style_radius(tile, 18, 0);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(tile, game_btn_event, LV_EVENT_CLICKED, (void *)g->show);
        lv_obj_t *nm = lv_label_create(tile);
        lv_label_set_text(nm, g->name);
        lv_obj_set_width(nm, 148);
        lv_obj_set_style_text_align(nm, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(nm, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(nm, lv_color_hex(0xEAF2FA), 0);
        lv_obj_align(nm, LV_ALIGN_CENTER, 0, -14);
        char buf[32];
        g->sub(buf, sizeof(buf));
        lv_obj_t *sb = lv_label_create(tile);
        lv_label_set_text(sb, buf);
        lv_obj_set_width(sb, 148);
        lv_obj_set_style_text_align(sb, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(sb, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(sb, lv_color_hex(0x8E8CA8), 0);
        lv_obj_align(sb, LV_ALIGN_CENTER, 0, 14);
    }
    if (s_dots_box && pages > 1) {
        int total_w = pages * 18 - 8;
        for (int p = 0; p < pages; p++) {
            lv_obj_t *d = lv_obj_create(s_dots_box);
            lv_obj_set_pos(d, (LCD_W - total_w) / 2 + p * 18, 0);
            lv_obj_set_size(d, 10, 10);
            lv_obj_set_style_radius(d, 5, 0);
            lv_obj_set_style_border_width(d, 0, 0);
            lv_obj_set_style_bg_color(d, lv_color_hex(p == s_page ? 0xD8D5CC : 0x23232B), 0);
            lv_obj_remove_flag(d, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        }
    }
}

static void launcher_gesture(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_GESTURE) return;
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
    int pages = (GAME_COUNT + PER_PAGE - 1) / PER_PAGE;
    if (dir == LV_DIR_LEFT && s_page < pages - 1) { s_page++; launcher_build_page(); }
    else if (dir == LV_DIR_RIGHT && s_page > 0) { s_page--; launcher_build_page(); }
}

static void settings_btn_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_settings();
}

static lv_obj_t *launcher_screen(void)
{
    if (s_launcher) return s_launcher;
    s_launcher = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_launcher, lv_color_hex(0x0B1D33), 0);
    lv_obj_remove_flag(s_launcher, LV_OBJ_FLAG_SCROLLABLE);
    arcade_backdrop(s_launcher);
    lv_obj_add_event_cb(s_launcher, launcher_gesture, LV_EVENT_GESTURE, NULL);

    lv_obj_t *title = lv_label_create(s_launcher);
    lv_label_set_text(title, "Freddy's Arcade");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xD8D5CC), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 44);

    s_page_box = lv_obj_create(s_launcher);
    lv_obj_set_pos(s_page_box, 0, 0);
    lv_obj_set_size(s_page_box, LCD_W, LCD_H);
    lv_obj_set_style_bg_opa(s_page_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_page_box, 0, 0);
    lv_obj_remove_flag(s_page_box, LV_OBJ_FLAG_SCROLLABLE);

    s_dots_box = lv_obj_create(s_launcher);
    lv_obj_set_pos(s_dots_box, 0, 390);
    lv_obj_set_size(s_dots_box, LCD_W, 12);
    lv_obj_set_style_bg_opa(s_dots_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_dots_box, 0, 0);
    lv_obj_remove_flag(s_dots_box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *setbtn = lv_button_create(s_launcher);
    lv_obj_set_size(setbtn, 130, 34);
    lv_obj_align(setbtn, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_set_style_bg_color(setbtn, lv_color_hex(0x23232B), 0);
    lv_obj_set_style_radius(setbtn, 17, 0);
    lv_obj_add_event_cb(setbtn, settings_btn_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sl = lv_label_create(setbtn);
    lv_label_set_text(sl, "Settings");
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(sl, lv_color_hex(0xD8D5CC), 0);
    lv_obj_center(sl);

    launcher_build_page();
    return s_launcher;
}

static void show_launcher(void)
{
    if (s_stop_current) s_stop_current();
    s_stop_current = NULL;
    games_set_primary_cb(NULL);
    s_in_game = false;
    s_exit_armed = false;
    s_cover_ok = true;
    launcher_build_page();
    lv_screen_load(launcher_screen());
}

static void show_snowglobe(void)
{
    lv_screen_load(snowglobe_screen());
    snowglobe_start();
    s_stop_current = snowglobe_stop;
    s_cover_ok = true;
    s_in_game = true;
    s_exit_armed = true;
}

static void show_gyre(void)
{
    lv_screen_load(gyre_screen());
    gyre_start();
    s_stop_current = gyre_stop;
    s_cover_ok = false;
    s_in_game = true;
    s_exit_armed = true;
}

static void show_genius(void)
{
    lv_screen_load(genius_screen());
    genius_start();
    s_stop_current = genius_stop;
    s_cover_ok = false;
    s_in_game = true;
    s_exit_armed = true;
}

static void show_slots(void)
{
    lv_screen_load(slots_screen());
    slots_start();
    s_stop_current = slots_stop;
    s_cover_ok = false;
    s_in_game = true;
    s_exit_armed = true;
}

/* ---------- settings screen ---------- */

static lv_obj_t *s_set_sleep_label;
static lv_obj_t *s_set_reset_label;
static lv_obj_t *s_set_voice_label;
static lv_obj_t *s_set_watch_label;
static lv_obj_t *s_set_time_label;
static lv_obj_t *settings_screen(void);
static lv_obj_t *s_timeset_screen;
static lv_obj_t *s_ts_time_label;
static lv_obj_t *s_ts_date_label;

static const int32_t WATCH_STEPS[] = {0, 30000, 60000, 120000, 300000};
static const char *WATCH_LABELS[] = {"Off", "30 sec", "1 min", "2 min", "5 min"};
#define WATCH_COUNT ((int)(sizeof(WATCH_STEPS) / sizeof(WATCH_STEPS[0])))

static void watch_label_update(void)
{
    const char *txt = "30 sec";
    for (int i = 0; i < WATCH_COUNT; i++)
        if (WATCH_STEPS[i] == s_watch_idle_ms) txt = WATCH_LABELS[i];
    if (s_set_watch_label) lv_label_set_text(s_set_watch_label, txt);
}

static void watch_event(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int cur = 1;
    for (int i = 0; i < WATCH_COUNT; i++)
        if (WATCH_STEPS[i] == s_watch_idle_ms) cur = i;
    s_watch_idle_ms = WATCH_STEPS[(cur + 1) % WATCH_COUNT];
    watch_label_update();
    settings_save();
}

static void time_label_update(void)
{
    if (!s_set_time_label) return;
    struct tm tm;
    watchface_clock_tm(&tm);
    lv_label_set_text_fmt(s_set_time_label, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

static void ts_labels_update(void)
{
    struct tm tm;
    watchface_clock_tm(&tm);
    if (s_ts_time_label)
        lv_label_set_text_fmt(s_ts_time_label, "%02d:%02d", tm.tm_hour, tm.tm_min);
    if (s_ts_date_label) {
        char buf[32];
        strftime(buf, sizeof(buf), "%a, %b %d %Y", &tm);
        lv_label_set_text(s_ts_date_label, buf);
    }
}

static void ts_step_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
    watchface_clock_add((int32_t)(intptr_t)lv_event_get_user_data(e));
    ts_labels_update();
    time_label_update();
}

static void ts_back_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        s_exit_armed = true;
        s_cover_ok = false;
        lv_screen_load(settings_screen());
    }
}

static lv_obj_t *ts_button(lv_obj_t *scr, int x, int y, const char *text, int32_t delta)
{
    lv_obj_t *b = lv_button_create(scr);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, 96, 46);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x23232B), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_add_event_cb(b, ts_step_event, LV_EVENT_ALL, (void *)(intptr_t)delta);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xD8D5CC), 0);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *timeset_screen(void)
{
    if (s_timeset_screen) return s_timeset_screen;
    lv_obj_t *scr = lv_obj_create(NULL);
    s_timeset_screen = scr;
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x121214), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Set time and date");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xD8D5CC), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    /* Fixed-width, center-aligned labels: a widthless label
     * re-anchors on every text change, and the 1.5.0 first-open
     * order left them blank entirely (see show_timeset). The
     * time is montserrat 48 now: 28 was hard to read at a
     * glance, which is the whole point of this screen. */
    s_ts_time_label = lv_label_create(scr);
    lv_obj_set_width(s_ts_time_label, LCD_W);
    lv_obj_set_style_text_align(s_ts_time_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_ts_time_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_ts_time_label, lv_color_hex(0xD8D5CC), 0);
    lv_obj_set_pos(s_ts_time_label, 0, 82);

    s_ts_date_label = lv_label_create(scr);
    lv_obj_set_width(s_ts_date_label, LCD_W);
    lv_obj_set_style_text_align(s_ts_date_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_ts_date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_ts_date_label, lv_color_hex(0xD8D5CC), 0);
    lv_obj_set_pos(s_ts_date_label, 0, 150);

    ts_button(scr, 13, 196, "H -", -3600);
    ts_button(scr, 128, 196, "H +", 3600);
    ts_button(scr, 243, 196, "M -", -60);
    ts_button(scr, 358, 196, "M +", 60);
    ts_button(scr, 128, 262, "Day -", -86400);
    ts_button(scr, 243, 262, "Day +", 86400);

    lv_obj_t *hint = lv_label_create(scr);
    lv_label_set_text(hint, "The watch face shows this time. It is set\n"
                            "at flashing and kept while powered.");
    lv_obj_set_width(hint, 380);
    lv_obj_set_pos(hint, (LCD_W - 380) / 2, 330);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x8E8CA8), 0);

    lv_obj_t *back = lv_button_create(scr);
    lv_obj_set_size(back, 130, 34);
    lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x23232B), 0);
    lv_obj_set_style_radius(back, 17, 0);
    lv_obj_add_event_cb(back, ts_back_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bl = lv_label_create(back);
    lv_label_set_text(bl, "Back");
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(0xD8D5CC), 0);
    lv_obj_center(bl);
    return scr;
}

static void show_timeset(void)
{
    s_exit_armed = true;
    s_cover_ok = false;
    /* Build first, then fill the labels, then load: in 1.5.0 the
     * update ran before the screen existed, so the labels stayed
     * blank on the first open. */
    lv_obj_t *scr = timeset_screen();
    ts_labels_update();
    lv_screen_load(scr);
}

static void time_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_timeset();
}
static int32_t s_reset_armed_until;

static void voice_label_update(void)
{
    if (s_set_voice_label) {
        lv_label_set_text(s_set_voice_label,
                          s_voice_q == VOICE_QUALITY_NANO ? "Nano" :
                          s_voice_q == VOICE_QUALITY_SMALL ? "Small" : "Clear");
    }
}

static void volume_event(lv_event_t *e)
{
    lv_obj_t *sl = lv_event_get_target_obj(e);
    s_volume = (int)lv_slider_get_value(sl);
    tone_set_volume(s_volume);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) settings_save();
}

static void voice_event(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    /* Cycle Nano -> Clear -> Small -> Nano (values 2 -> 0 -> 1). */
    s_voice_q = (s_voice_q == VOICE_QUALITY_NANO) ? VOICE_QUALITY_CLEAR :
                (s_voice_q == VOICE_QUALITY_CLEAR) ? VOICE_QUALITY_SMALL :
                VOICE_QUALITY_NANO;
    voice_label_update();
    settings_save();
    voice_set_quality(s_voice_q);
    /* Audible sample in the newly chosen voice. Queued after the
     * switch request, so it is spoken by the new voice. */
    voice_say("arcade", "welcome");
}

static const int32_t SLEEP_STEPS[] = {30000, 60000, 120000, 300000, 0};
static const char *SLEEP_LABELS[] = {"30 sec", "1 min", "2 min", "5 min", "Off"};
#define SLEEP_COUNT ((int)(sizeof(SLEEP_STEPS) / sizeof(SLEEP_STEPS[0])))

static void sleep_label_update(void)
{
    const char *txt = "2 min";
    for (int i = 0; i < SLEEP_COUNT; i++)
        if (SLEEP_STEPS[i] == s_idle_off_ms) txt = SLEEP_LABELS[i];
    if (s_set_sleep_label) lv_label_set_text(s_set_sleep_label, txt);
}

static void sound_event(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target_obj(e);
    s_sound_on = lv_obj_has_state(sw, LV_STATE_CHECKED) ? 1 : 0;
    tone_set_enabled(s_sound_on);
    settings_save();
}

static void sleep_event(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int cur = 2;
    for (int i = 0; i < SLEEP_COUNT; i++)
        if (SLEEP_STEPS[i] == s_idle_off_ms) cur = i;
    s_idle_off_ms = SLEEP_STEPS[(cur + 1) % SLEEP_COUNT];
    sleep_label_update();
    settings_save();
}

static void bright_event(lv_event_t *e)
{
    lv_obj_t *sl = lv_event_get_target_obj(e);
    s_bright = (int)lv_slider_get_value(sl);
    bsp_display_brightness_set(s_bright);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) settings_save();
}

static void reset_event(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    int32_t now = now_ms();
    if (now > s_reset_armed_until) {
        s_reset_armed_until = now + 3000;
        lv_label_set_text(s_set_reset_label, "Sure?");
        return;
    }
    s_reset_armed_until = 0;
    static const char *NS[] = {"gyre", "genius", "slots"};
    for (int i = 0; i < 3; i++) {
        nvs_handle_t h;
        if (nvs_open(NS[i], NVS_READWRITE, &h) == ESP_OK) {
            nvs_erase_all(h);
            nvs_commit(h);
            nvs_close(h);
        }
    }
    lv_label_set_text(s_set_reset_label, "Done");
}

static void back_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_launcher();
}

static void settings_label(lv_obj_t *scr, int y, const char *name)
{
    lv_obj_t *l = lv_label_create(scr);
    lv_label_set_text(l, name);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xD8D5CC), 0);
    lv_obj_set_pos(l, 64, y);
}

static lv_obj_t *settings_button(lv_obj_t *scr, int y, lv_obj_t **label_out)
{
    lv_obj_t *b = lv_button_create(scr);
    lv_obj_set_pos(b, 282, y - 6);
    lv_obj_set_size(b, 120, 42);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x23232B), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xD8D5CC), 0);
    lv_obj_center(l);
    *label_out = l;
    return b;
}

static lv_obj_t *settings_screen(void)
{
    if (s_settings_screen) return s_settings_screen;
    lv_obj_t *scr = lv_obj_create(NULL);
    s_settings_screen = scr;
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x121214), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Settings");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xD8D5CC), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    settings_label(scr, 84, "Sound");
    lv_obj_t *sw = lv_switch_create(scr);
    lv_obj_set_pos(sw, 322, 80);
    if (s_sound_on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, sound_event, LV_EVENT_VALUE_CHANGED, NULL);

    settings_label(scr, 120, "Screen sleep");
    lv_obj_t *sb = settings_button(scr, 120, &s_set_sleep_label);
    lv_obj_add_event_cb(sb, sleep_event, LV_EVENT_CLICKED, NULL);
    sleep_label_update();

    settings_label(scr, 156, "Brightness");
    lv_obj_t *sl = lv_slider_create(scr);
    lv_obj_set_pos(sl, 216, 164);
    lv_obj_set_size(sl, 186, 12);
    lv_slider_set_range(sl, 25, 100);
    lv_slider_set_value(sl, s_bright, LV_ANIM_OFF);
    lv_obj_add_event_cb(sl, bright_event, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(sl, bright_event, LV_EVENT_RELEASED, NULL);

    settings_label(scr, 192, "Voice");
    lv_obj_t *vb = settings_button(scr, 192, &s_set_voice_label);
    lv_obj_add_event_cb(vb, voice_event, LV_EVENT_CLICKED, NULL);
    voice_label_update();

    settings_label(scr, 228, "Volume");
    lv_obj_t *vl = lv_slider_create(scr);
    lv_obj_set_pos(vl, 216, 236);
    lv_obj_set_size(vl, 186, 12);
    lv_slider_set_range(vl, 0, 100);
    lv_slider_set_value(vl, s_volume, LV_ANIM_OFF);
    lv_obj_add_event_cb(vl, volume_event, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(vl, volume_event, LV_EVENT_RELEASED, NULL);

    settings_label(scr, 264, "Watch");
    lv_obj_t *wb = settings_button(scr, 264, &s_set_watch_label);
    lv_obj_add_event_cb(wb, watch_event, LV_EVENT_CLICKED, NULL);
    watch_label_update();

    settings_label(scr, 300, "Time");
    lv_obj_t *tb = settings_button(scr, 300, &s_set_time_label);
    lv_obj_add_event_cb(tb, time_event, LV_EVENT_CLICKED, NULL);
    time_label_update();

    settings_label(scr, 336, "Scores");
    lv_obj_t *rb = settings_button(scr, 336, &s_set_reset_label);
    lv_label_set_text(s_set_reset_label, "Reset");
    lv_obj_add_event_cb(rb, reset_event, LV_EVENT_CLICKED, NULL);

    lv_obj_t *hint = lv_label_create(scr);
    lv_label_set_text(hint, "In a game, hold the top button to come back.");
    lv_obj_set_width(hint, 360);
    lv_obj_set_pos(hint, (LCD_W - 360) / 2, 370);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x8E8CA8), 0);

    lv_obj_t *ver = lv_label_create(scr);
    lv_label_set_text(ver, "Games " FW_VERSION);
    lv_obj_set_width(ver, 300);
    lv_obj_set_pos(ver, (LCD_W - 300) / 2, 394);
    lv_obj_set_style_text_align(ver, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ver, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ver, lv_color_hex(0x8E8CA8), 0);

    lv_obj_t *back = lv_button_create(scr);
    lv_obj_set_size(back, 130, 34);
    lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x23232B), 0);
    lv_obj_set_style_radius(back, 17, 0);
    lv_obj_add_event_cb(back, back_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *bl = lv_label_create(back);
    lv_label_set_text(bl, "Back");
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(0xD8D5CC), 0);
    lv_obj_center(bl);
    return scr;
}

static void show_settings(void)
{
    s_exit_armed = true;
    s_cover_ok = false;
    time_label_update();
    lv_screen_load(settings_screen());
}

/* ---------- boot ---------- */

void app_main(void)
{
    ESP_LOGI(TAG, "games firmware spike: booting");
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    settings_load();
    watchface_init();

    ESP_ERROR_CHECK(bsp_i2c_init());
    err = qmi8658_init(bsp_i2c_get_handle());
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "IMU init failed (%s): shake and tilt off", esp_err_to_name(err));
    }
    err = pmu_init(bsp_i2c_get_handle());
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "PMU init failed (%s): no software power off", esp_err_to_name(err));
    }
    gpio_set_direction(BOOT_GPIO, GPIO_MODE_INPUT);
    gpio_pullup_en(BOOT_GPIO);
    gpio_pulldown_dis(BOOT_GPIO);
    gpio_set_direction(PWR_GPIO, GPIO_MODE_INPUT);
    gpio_pulldown_en(PWR_GPIO);
    gpio_pullup_dis(PWR_GPIO);

    const bsp_display_config_t panel_cfg = { .max_transfer_sz = LCD_W * DRAW_LINES * 2 };
    esp_lcd_panel_io_handle_t io;
    ESP_ERROR_CHECK(bsp_display_new(&panel_cfg, &s_panel, &io));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));
    bsp_display_brightness_set(s_bright);

    const bsp_display_cfg_t touch_cfg = {
        .touch_flags = { .mirror_x = 1, .mirror_y = 1 },
    };
    ESP_ERROR_CHECK(bsp_touch_new(&touch_cfg, &s_touch));

    err = tone_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "speaker init failed (%s): games stay silent", esp_err_to_name(err));
    }
    tone_set_enabled(s_sound_on);
    tone_set_volume(s_volume);
    if (err == ESP_OK) {
        esp_err_t verr = voice_init();
        if (verr != ESP_OK) {
            ESP_LOGW(TAG, "voice init failed (%s): tones only", esp_err_to_name(verr));
        } else {
            /* Apply the saved choice (voice_init defaults to Nano;
             * voice_set_quality no-ops when it already matches). */
            voice_set_quality(s_voice_q);
        }
    }

    lv_init();
    lv_tick_set_cb(tick_cb);
    s_disp = lv_display_create(LCD_W, LCD_H);
    /* The CO5300 QSPI AMOLED wants byte-swapped RGB565 (the Muse
     * firmware sets RGB565_SWAPPED for its QSPI AMOLED boards).
     * Plain RGB565 renders with channels scrambled: navy buttons
     * come out magenta and gradients go rainbow. */
    lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565_SWAPPED);
    /* Partial draw buffers in internal DMA RAM: a full-frame buffer
     * lives in PSRAM, which the SPI master cannot DMA from directly,
     * and its fallback copy buffer (a whole 434 KB frame) does not
     * fit in internal RAM, so every flush failed. The game's canvas
     * keeps its own full-frame PSRAM buffer; LVGL copies it out in
     * DRAW_LINES-high chunks through these. */
    size_t buf_bytes = (size_t)LCD_W * DRAW_LINES * 2;
    void *buf1 = heap_caps_malloc(buf_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    void *buf2 = heap_caps_malloc(buf_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    ESP_ERROR_CHECK(buf1 && buf2 ? ESP_OK : ESP_ERR_NO_MEM);
    lv_display_set_buffers(s_disp, buf1, buf2, buf_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(s_disp, flush_cb);
    const esp_lcd_panel_io_callbacks_t cbs = { .on_color_trans_done = on_trans_done };
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(io, &cbs, s_disp));

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_read);
    lv_indev_set_display(indev, s_disp);

    snowglobe_set_exit_cb(show_launcher);
    gyre_set_exit_cb(show_launcher);
    genius_set_exit_cb(show_launcher);
    slots_set_exit_cb(show_launcher);
    lv_screen_load(launcher_screen());
    lv_timer_create(watch_timer_cb, 500, NULL);
    voice_say("arcade", "welcome");
    s_last_activity_ms = now_ms();
    xTaskCreate(lvgl_task, "lvgl", 8192, NULL, 5, NULL);
    xTaskCreate(power_task, "power", 4096, NULL, 4, NULL);
    ESP_LOGI(TAG, "launcher up");
}
