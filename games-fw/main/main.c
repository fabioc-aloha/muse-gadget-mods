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
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "games";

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

static void lvgl_task(void *arg)
{
    (void)arg;
    for (;;) {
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
                pmu_power_off(); /* does not return on success */
                boot_since = now; /* write failed: retry in 1.5 s */
            }
        } else {
            if (boot_since >= 0 && now - boot_since < 500) {
                if (s_asleep) screen_on(); else if (!s_in_game) screen_off();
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
            if (s_in_game && !s_asleep && !pwr_exit_latched && now - pwr_since >= 1500) {
                pwr_exit_latched = true;
                s_exit_pending = true;
            }
        } else {
            if (pwr_since >= 0 && now - pwr_since < 500 && s_asleep) screen_on();
            pwr_since = -1;
            pwr_exit_latched = false;
        }
        if (s_asleep) {
            uint16_t x[1], y[1];
            uint8_t count = 0;
            esp_lcd_touch_read_data(s_touch);
            if (esp_lcd_touch_get_coordinates(s_touch, x, y, NULL, &count, 1) && count > 0) {
                screen_on();
            }
        } else if (now - s_last_activity_ms >= IDLE_OFF_MS) {
            screen_off();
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

static void launcher_button(lv_obj_t *parent, const char *text, int y_off, void (*show)(void))
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 250, 56);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, y_off);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x14304F), 0);
    lv_obj_set_style_radius(btn, 16, 0);
    lv_obj_add_event_cb(btn, game_btn_event, LV_EVENT_CLICKED, (void *)show);
    lv_obj_t *bl = lv_label_create(btn);
    lv_label_set_text(bl, text);
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(bl, lv_color_hex(0xEAF2FA), 0);
    lv_obj_center(bl);
}

static lv_obj_t *launcher_screen(void)
{
    if (s_launcher) return s_launcher;
    s_launcher = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_launcher, lv_color_hex(0x0B1D33), 0);
    lv_obj_remove_flag(s_launcher, LV_OBJ_FLAG_SCROLLABLE);
    arcade_backdrop(s_launcher);

    lv_obj_t *title = lv_label_create(s_launcher);
    lv_label_set_text(title, "Freddy's Arcade");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xD8D5CC), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 48);

    launcher_button(s_launcher, "Snow Globe", -117, show_snowglobe);
    launcher_button(s_launcher, "GYRE", -39, show_gyre);
    launcher_button(s_launcher, "Genius", 39, show_genius);
    launcher_button(s_launcher, "Freddy Slots", 117, show_slots);

    lv_obj_t *hint = lv_label_create(s_launcher);
    lv_label_set_text(hint, "hold the top button to come back here");
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x8E8CA8), 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -48);
    return s_launcher;
}

static void show_launcher(void)
{
    if (s_stop_current) s_stop_current();
    s_stop_current = NULL;
    games_set_primary_cb(NULL);
    s_in_game = false;
    lv_screen_load(launcher_screen());
}

static void show_snowglobe(void)
{
    lv_screen_load(snowglobe_screen());
    snowglobe_start();
    s_stop_current = snowglobe_stop;
    s_in_game = true;
}

static void show_gyre(void)
{
    lv_screen_load(gyre_screen());
    gyre_start();
    s_stop_current = gyre_stop;
    s_in_game = true;
}

static void show_genius(void)
{
    lv_screen_load(genius_screen());
    genius_start();
    s_stop_current = genius_stop;
    s_in_game = true;
}

static void show_slots(void)
{
    lv_screen_load(slots_screen());
    slots_start();
    s_stop_current = slots_stop;
    s_in_game = true;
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

    const bsp_display_cfg_t touch_cfg = {
        .touch_flags = { .mirror_x = 1, .mirror_y = 1 },
    };
    ESP_ERROR_CHECK(bsp_touch_new(&touch_cfg, &s_touch));

    err = tone_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "speaker init failed (%s): games stay silent", esp_err_to_name(err));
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
    s_last_activity_ms = now_ms();
    xTaskCreate(lvgl_task, "lvgl", 8192, NULL, 5, NULL);
    xTaskCreate(power_task, "power", 4096, NULL, 4, NULL);
    ESP_LOGI(TAG, "launcher up");
}
