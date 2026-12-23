/* Snow Globe, native port. Scene and physics from the Wasm cartridge
 * (games/snowglobe in this repo); rendering is direct RGB565 writes
 * into the canvas buffer, so a frame costs memory bandwidth, not
 * draw-call overhead. */

#include "snowglobe.h"
#include "qmi8658.h"
#include "imu_events.h"
#include "tone.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define COL_SKY    0x0B1D33
#define COL_SNOW   0xF4F8FC
#define COL_GROUND 0xDCE9F5
#define COL_PINE   0x14532D
#define COL_PINE_D 0x0E3D21
#define COL_TRUNK  0x5B3A24
#define COL_GOLD   0xF5C542
#define COL_RED    0xE5484D
#define COL_PALE   0xEAF2FA
#define COL_MOON   0xF2E8C9

#define FLAKES 180
#define W 466
#define H 466
#define CX 233
#define CY 233

typedef struct {
    float x, y, vx, vy, r, rest_y, sway;
    int settled;
} Flake;

static lv_obj_t *s_screen;
static lv_obj_t *s_canvas;
static lv_obj_t *s_hint;
static lv_obj_t *s_fps_label;
static uint16_t *s_buf;
static lv_timer_t *s_timer;
static void (*s_exit_cb)(void);

static Flake s_flakes[FLAKES];
static uint32_t s_rng = 987654321u;
static int32_t s_last_ms;
static float s_wind;
static int32_t s_stir_ms;
static int s_chime_stage;
static int s_stirred;
static int s_touch_x;
static volatile int s_shake_pending;
static TaskHandle_t s_imu_task;

/* ---------- rasterizer (RGB565, direct buffer writes) ---------- */

static uint16_t rgb565(uint32_t rgb)
{
    return (uint16_t)(((rgb >> 19) & 0x1F) << 11 | ((rgb >> 10) & 0x3F) << 5 | ((rgb >> 3) & 0x1F));
}

static void fill_all(uint32_t rgb)
{
    uint16_t c = rgb565(rgb);
    for (int i = 0; i < W * H; i++) s_buf[i] = c;
}

static void circle(int cx, int cy, int r, uint32_t rgb)
{
    if (r <= 0) return;
    uint16_t c = rgb565(rgb);
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= H) continue;
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        int x0 = cx - dx, x1 = cx + dx;
        if (x1 < 0 || x0 >= W) continue;
        if (x0 < 0) x0 = 0;
        if (x1 >= W) x1 = W - 1;
        uint16_t *row = s_buf + y * W;
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

static void rect(int x, int y, int w, int h, uint32_t rgb)
{
    uint16_t c = rgb565(rgb);
    for (int yy = y; yy < y + h; yy++) {
        if (yy < 0 || yy >= H) continue;
        uint16_t *row = s_buf + yy * W;
        for (int xx = x; xx < x + w; xx++) {
            if (xx >= 0 && xx < W) row[xx] = c;
        }
    }
}

static void line(int x1, int y1, int x2, int y2, int wdt, uint32_t rgb)
{
    int dx = x2 - x1, dy = y2 - y1;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (steps == 0) { circle(x1, y1, wdt / 2, rgb); return; }
    for (int i = 0; i <= steps; i++) {
        circle(x1 + dx * i / steps, y1 + dy * i / steps, wdt / 2, rgb);
    }
}

static void triangle(int x1, int y1, int x2, int y2, int x3, int y3, uint32_t rgb)
{
    /* Sort by y, then scanline-fill the two halves. */
    if (y1 > y2) { int t; t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y1 > y3) { int t; t = x1; x1 = x3; x3 = t; t = y1; y1 = y3; y3 = t; }
    if (y2 > y3) { int t; t = x2; x2 = x3; x3 = t; t = y2; y2 = y3; y3 = t; }
    if (y3 == y1) return;
    uint16_t c = rgb565(rgb);
    for (int y = y1; y <= y3; y++) {
        if (y < 0 || y >= H) continue;
        float t_long = (float)(y - y1) / (float)(y3 - y1);
        int xa = x1 + (int)((x3 - x1) * t_long);
        int xb;
        if (y <= y2) {
            float t = y2 == y1 ? 0.0f : (float)(y - y1) / (float)(y2 - y1);
            xb = x1 + (int)((x2 - x1) * t);
        } else {
            float t = y3 == y2 ? 0.0f : (float)(y - y2) / (float)(y3 - y2);
            xb = x2 + (int)((x3 - x2) * t);
        }
        if (xa > xb) { int t = xa; xa = xb; xb = t; }
        if (xb < 0 || xa >= W) continue;
        if (xa < 0) xa = 0;
        if (xb >= W) xb = W - 1;
        uint16_t *row = s_buf + y * W;
        for (int x = xa; x <= xb; x++) row[x] = c;
    }
}

/* ---------- the scene (same layout as the Wasm cartridge) ---------- */

static uint32_t rnd(void)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 16) & 0x7FFF;
}

static float frnd(float lo, float hi)
{
    return lo + (hi - lo) * ((float)rnd() / 32767.0f);
}

static float ground_y(float x)
{
    float dx = (x - (float)CX) / (float)CX;
    return (float)CY + 128.0f + 26.0f * dx * dx;
}

static void pine(int x, int base_y, int scale_pct, uint32_t col)
{
    int h1 = 90 * scale_pct / 100, h2 = 80 * scale_pct / 100;
    int h3 = 70 * scale_pct / 100;
    int w1 = 62 * scale_pct / 100, w2 = 84 * scale_pct / 100;
    int w3 = 104 * scale_pct / 100;
    triangle(x, base_y - h1 - h2 - h3, x - w1, base_y - h2 - h3, x + w1, base_y - h2 - h3, col);
    triangle(x, base_y - h2 - h3 - 26 * scale_pct / 100, x - w2, base_y - h3, x + w2, base_y - h3, col);
    triangle(x, base_y - h3 - 30 * scale_pct / 100, x - w3, base_y, x + w3, base_y, col);
}

static void draw(int32_t now)
{
    fill_all(COL_SKY);

    uint32_t sr = 424242u;
    for (int i = 0; i < 44; i++) {
        sr = sr * 1103515245u + 12345u;
        int sx = 30 + (int)((sr >> 16) % (uint32_t)(W - 60));
        sr = sr * 1103515245u + 12345u;
        int sy = 24 + (int)((sr >> 16) % 210u);
        int tw = ((now / 600) + i) % 5 == 0 ? 3 : 2;
        rect(sx, sy, tw, tw, COL_PALE);
    }

    /* Moon with a bite taken out. */
    circle(CX + 118, 104, 27, COL_MOON);
    circle(CX + 132, 94, 23, COL_SKY);

    /* Snow ground: chord lines following the dome. */
    for (int y = CY + 126; y < H; y += 6) {
        float dy = (float)(y - CY);
        float half2 = (float)(CX * CX) - dy * dy;
        if (half2 < 0) continue;
        int half = (int)sqrtf(half2);
        line(CX - half, y, CX + half, y, 6, COL_GROUND);
    }

    pine(CX - 142, CY + 138, 55, COL_PINE_D);
    pine(CX + 146, CY + 140, 62, COL_PINE_D);
    rect(CX - 11, CY + 118, 22, 34, COL_TRUNK);
    pine(CX, CY + 128, 100, COL_PINE);

    static const int ORN[14][3] = {
        {-28, -86, 0}, {24, -72, 1}, {-52, -38, 1}, {8, -48, 0},
        {54, -30, 0}, {-70, 8, 0}, {-18, -2, 1}, {38, 12, 1},
        {74, 34, 0}, {-84, 52, 1}, {-36, 44, 0}, {16, 58, 0},
        {58, 74, 1}, {-8, 88, 1},
    };
    for (int i = 0; i < 14; i++) {
        int tw = ((now / 450) + i * 2) % 7 == 0;
        circle(CX + ORN[i][0], CY + ORN[i][1], tw ? 7 : 5, ORN[i][2] ? COL_RED : COL_GOLD);
    }
    /* Star on top. */
    int top_y = CY + 128 - 90 - 80 - 70;
    line(CX, top_y - 16, CX, top_y + 8, 5, COL_GOLD);
    line(CX - 12, top_y - 4, CX + 12, top_y - 4, 5, COL_GOLD);
    line(CX - 9, top_y - 13, CX + 9, top_y + 5, 4, COL_GOLD);
    line(CX + 9, top_y - 13, CX - 9, top_y + 5, 4, COL_GOLD);

    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        int r = (int)(f->r + 0.5f);
        rect((int)f->x - r, (int)f->y - r, 2 * r, 2 * r, COL_SNOW);
    }

    lv_obj_invalidate(s_canvas);
}

/* ---------- physics ---------- */

static void stir(float kick_x, int32_t now)
{
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->settled = 0;
        f->vx = kick_x + frnd(-70.0f, 70.0f);
        f->vy = frnd(-190.0f, -60.0f);
    }
    s_stir_ms = now;
    s_chime_stage = 0;
    s_stirred = 1;
    if (s_hint) lv_obj_add_flag(s_hint, LV_OBJ_FLAG_HIDDEN);
}

static void step(float dt, int32_t now)
{
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        if (f->settled) continue;
        f->vy += (42.0f - f->vy) * 1.6f * dt;
        f->vx += (s_wind - f->vx) * 1.2f * dt;
        f->x += (f->vx + 14.0f * sinf(now / 700.0f + f->sway)) * dt;
        f->y += f->vy * dt;
        if (f->x < 8.0f) f->x = (float)W - 8.0f;
        if (f->x > (float)W - 8.0f) f->x = 8.0f;
        float gy = ground_y(f->x) + f->rest_y;
        if (f->y >= gy) {
            f->y = gy;
            f->settled = 1;
        }
    }
    static const float NOTES[3] = {1318.0f, 1568.0f, 2093.0f};
    if (s_chime_stage < 3 && now - s_stir_ms >= s_chime_stage * 130) {
        tone_play(NOTES[s_chime_stage], 180.0f, 32.0f);
        s_chime_stage++;
    }
}

/* ---------- IMU: 125 Hz feed into the shared detector ---------- */

static void imu_task(void *arg)
{
    (void)arg;
    static imu_events_t det;
    imu_events_init(&det);
    for (;;) {
        int32_t mg[3];
        esp_err_t err = qmi8658_read_mg(mg);
        if (err == ESP_ERR_NOT_FINISHED) {
            vTaskDelay(pdMS_TO_TICKS(4));
            continue;
        }
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        float a[3] = {mg[0] / 1000.0f, mg[1] / 1000.0f, mg[2] / 1000.0f};
        unsigned ev = imu_events_feed(&det, a);
        if (ev & IMU_SHAKE) s_shake_pending = 1;
        s_wind = -a[0] * 90.0f;
        if (s_wind > 90.0f) s_wind = 90.0f;
        if (s_wind < -90.0f) s_wind = -90.0f;
    }
}

/* ---------- LVGL wiring ---------- */

static int32_t now_ms(void)
{
    return (int32_t)(esp_log_timestamp());
}

static void game_tick(lv_timer_t *t)
{
    (void)t;
    int32_t now = now_ms();
    float dt = (float)(now - s_last_ms) / 1000.0f;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.1f) dt = 0.1f;
    s_last_ms = now;
    if (s_shake_pending) {
        s_shake_pending = 0;
        stir(0.0f, now);
    }
    step(dt, now);
    draw(now);

    /* FPS readout, refreshed twice a second. */
    static int frames;
    static int32_t window_ms;
    frames++;
    if (now - window_ms >= 500) {
        if (s_fps_label) {
            lv_label_set_text_fmt(s_fps_label, "%d fps", (int)(frames * 1000 / (now - window_ms)));
        }
        frames = 0;
        window_ms = now;
    }
}

static void canvas_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    int32_t now = now_ms();
    if (code == LV_EVENT_PRESSED) {
        s_touch_x = p.x;
        stir(0.0f, now);
    } else if (code == LV_EVENT_PRESSING) {
        int dx = p.x - s_touch_x;
        if (dx > 24 || dx < -24) {
            stir((float)dx * 2.2f, now);
            s_touch_x = p.x;
        }
    } else if (code == LV_EVENT_LONG_PRESSED) {
        if (s_exit_cb) s_exit_cb();
    }
}

lv_obj_t *snowglobe_screen(void)
{
    if (s_screen) return s_screen;
    s_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(COL_SKY), 0);
    lv_obj_remove_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);

    s_buf = heap_caps_malloc(W * H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    s_canvas = lv_canvas_create(s_screen);
    lv_canvas_set_buffer(s_canvas, s_buf, W, H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_add_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_LONG_PRESSED, NULL);

    lv_obj_t *title = lv_label_create(s_screen);
    lv_label_set_text(title, "Merry Christmas");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_PALE), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);

    s_hint = lv_label_create(s_screen);
    lv_label_set_text(s_hint, "shake me");
    lv_obj_set_style_text_font(s_hint, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_hint, lv_color_hex(0x33506B), 0);
    lv_obj_align(s_hint, LV_ALIGN_BOTTOM_MID, 0, -34);

    s_fps_label = lv_label_create(s_screen);
    lv_label_set_text(s_fps_label, "");
    lv_obj_set_style_text_font(s_fps_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_fps_label, lv_color_hex(0x5E7FA6), 0);
    lv_obj_align(s_fps_label, LV_ALIGN_BOTTOM_MID, 0, -12);

    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->x = frnd(20.0f, (float)W - 20.0f);
        f->y = frnd(10.0f, (float)H - 60.0f);
        f->vx = 0.0f;
        f->vy = frnd(18.0f, 46.0f);
        f->r = frnd(1.6f, 3.6f);
        f->rest_y = frnd(0.0f, 20.0f);
        f->sway = frnd(0.0f, 6.28f);
        f->settled = 0;
    }
    return s_screen;
}

void snowglobe_set_exit_cb(void (*cb)(void))
{
    s_exit_cb = cb;
}

void snowglobe_start(void)
{
    s_rng = (uint32_t)now_ms() | 1u;
    s_last_ms = now_ms();
    s_stir_ms = s_last_ms - 10000;
    s_chime_stage = 3;
    if (!s_imu_task) {
        xTaskCreate(imu_task, "imu", 4096, NULL, 6, &s_imu_task);
    }
    if (!s_timer) {
        s_timer = lv_timer_create(game_tick, 33, NULL);
    } else {
        lv_timer_resume(s_timer);
    }
    draw(s_last_ms);
}

void snowglobe_stop(void)
{
    if (s_timer) lv_timer_pause(s_timer);
}
