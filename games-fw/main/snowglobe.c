/* Snow Globe, native port. Scene and physics from the Wasm cartridge
 * (games/snowglobe in this repo); rendering is direct RGB565 writes
 * into the canvas buffer, so a frame costs memory bandwidth, not
 * draw-call overhead.
 *
 * Gravity is real: the QMI8658's smoothed reading gives the fall
 * direction in screen coordinates. The only ground is the painted
 * dome, fixed to the screen: snow settles where gravity presses
 * it into that dome, and everywhere else the glass is the floor:
 * snow accumulates on the rim all the way around the
 * circumference, like a real globe (Fabio's model, 2026-12-23).
 * The tree and the painted snowfield stay glued to the screen;
 * only the loose snow obeys gravity.
 *
 * The scene rendering is a faithful port of the cartridge's
 * draw(): flat sky, hard-edged shapes, the cartridge palette and
 * geometry exactly (Fabio's call, 2026-12-23: the cartridge looked
 * great; the .3 renderer's gradient sky, dithering, halos and
 * two-tone pines are gone). */

#include "snowglobe.h"
#include "qmi8658.h"
#include "imu_events.h"
#include "tone.h"
#include "voice.h"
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
#define COL_INK    0x33506B
#define COL_MOON   0xF2E8C9

#define FLAKES 180
#define W 466
#define H 466
#define CX 233
#define CY 233

typedef struct {
    float x, y;      /* screen position */
    float vd, vp;    /* velocity along gravity, and perpendicular */
    float r, rest, sway;
    int settled;
    int on_glass;    /* settled on the glass rim instead of the dome */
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
static int32_t s_stir_ms;
static int s_chime_stage;
static int s_stirred;
static int s_touch_x;
static volatile int s_shake_pending;
static TaskHandle_t s_imu_task;

/* Fall direction in screen coordinates (unit vector, y down).
 * Default: straight down. Updated by the IMU task. */
static float s_gx = 0.0f, s_gy = 1.0f;

/* ---------- rasterizer (RGB565, direct buffer writes) ---------- */

/* Buffer storage is byte-swapped RGB565, matching the display's
 * RGB565_SWAPPED format; every write goes through rgb565(). */
static uint16_t sw565(uint16_t v)
{
    return (uint16_t)((v >> 8) | (v << 8));
}

static uint16_t rgb565(uint32_t rgb)
{
    return sw565((uint16_t)(((rgb >> 19) & 0x1F) << 11 | ((rgb >> 10) & 0x3F) << 5 | ((rgb >> 3) & 0x1F)));
}

/* Flat cartridge-style helpers: hard-edged filled shapes, no
 * blending, matching the Wasm cartridge's canvas look. */
static void fill_flat(void)
{
    uint16_t c = rgb565(COL_SKY);
    for (int i = 0; i < W * H; i++) s_buf[i] = c;
}

static void rect_fill(int x, int y, int w, int h, uint32_t rgb)
{
    uint16_t c = rgb565(rgb);
    for (int yy = y; yy < y + h; yy++) {
        if (yy < 0 || yy >= H) continue;
        int x0 = x < 0 ? 0 : x;
        int x1 = x + w - 1;
        if (x1 >= W) x1 = W - 1;
        if (x1 < x0) continue;
        uint16_t *row = s_buf + yy * W;
        for (int xx = x0; xx <= x1; xx++) row[xx] = c;
    }
}

static void circle_fill(int cx, int cy, int r, uint32_t rgb)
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

/* Thick line: square stamps along the segment, like the
 * cartridge's canvas lines. */
static void line_fill(int x1, int y1, int x2, int y2, int wdt, uint32_t rgb)
{
    int dx = x2 - x1, dy = y2 - y1;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (steps == 0) { rect_fill(x1 - wdt / 2, y1 - wdt / 2, wdt, wdt, rgb); return; }
    for (int i = 0; i <= steps; i++) {
        int x = x1 + dx * i / steps, y = y1 + dy * i / steps;
        rect_fill(x - wdt / 2, y - wdt / 2, wdt, wdt, rgb);
    }
}

static void triangle(int x1, int y1, int x2, int y2, int x3, int y3, uint32_t rgb)
{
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

/* ---------- scene ---------- */

static uint32_t rnd(void)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 16) & 0x7FFF;
}

static float frnd(float lo, float hi)
{
    return lo + (hi - lo) * ((float)rnd() / 32767.0f);
}

static void draw_stars(int32_t now)
{
    uint32_t sr = 424242u;
    for (int i = 0; i < 44; i++) {
        sr = sr * 1103515245u + 12345u;
        int sx = 30 + (int)((sr >> 16) % (uint32_t)(W - 60));
        sr = sr * 1103515245u + 12345u;
        int sy = 24 + (int)((sr >> 16) % 210u);
        int tw = ((now / 600) + i) % 5 == 0 ? 3 : 2;
        rect_fill(sx, sy, tw, tw, COL_PALE);
    }
}

static void draw_dome(void)
{
    for (int y = CY + 126; y < H; y += 6) {
        float dy = (float)(y - CY);
        float half2 = (float)(CX * CX) - dy * dy;
        if (half2 < 0) continue;
        int half = (int)sqrtf(half2);
        rect_fill(CX - half, y - 3, 2 * half + 1, 6, COL_GROUND);
    }
}

/* The cartridge's pine(), verbatim: three single-color tiers. */
static void pine(int x, int base_y, int scale_pct, uint32_t col)
{
    int h1 = 90 * scale_pct / 100, h2 = 80 * scale_pct / 100;
    int h3 = 70 * scale_pct / 100;
    int w1 = 62 * scale_pct / 100, w2 = 84 * scale_pct / 100;
    int w3 = 104 * scale_pct / 100;
    triangle(x, base_y - h1 - h2 - h3, x - w1, base_y - h2 - h3,
             x + w1, base_y - h2 - h3, col);
    triangle(x, base_y - h2 - h3 - 26 * scale_pct / 100,
             x - w2, base_y - h3, x + w2, base_y - h3, col);
    triangle(x, base_y - h3 - 30 * scale_pct / 100,
             x - w3, base_y, x + w3, base_y, col);
}

static void draw_scene(int32_t now)
{
    draw_stars(now);

    /* Moon with a bite taken out, flat sky in the bite. */
    circle_fill(CX + 118, 104, 27, COL_MOON);
    circle_fill(CX + 132, 94, 23, COL_SKY);

    draw_dome();

    /* Side pines, then the main tree. */
    pine(CX - 142, CY + 138, 55, COL_PINE_D);
    pine(CX + 146, CY + 140, 62, COL_PINE_D);
    rect_fill(CX - 11, CY + 118, 22, 34, COL_TRUNK);
    pine(CX, CY + 128, 100, COL_PINE);

    /* Ornaments on the main tree. */
    static const int ORN[14][3] = {
        {-28, -86, 0}, {24, -72, 1}, {-52, -38, 1}, {8, -48, 0},
        {54, -30, 0}, {-70, 8, 0}, {-18, -2, 1}, {38, 12, 1},
        {74, 34, 0}, {-84, 52, 1}, {-36, 44, 0}, {16, 58, 0},
        {58, 74, 1}, {-8, 88, 1},
    };
    for (int i = 0; i < 14; i++) {
        int tw = ((now / 450) + i * 2) % 7 == 0;
        circle_fill(CX + ORN[i][0], CY + ORN[i][1], tw ? 7 : 5,
                    ORN[i][2] ? COL_RED : COL_GOLD);
    }
    /* Star on top. */
    int top_y = CY + 128 - 90 - 80 - 70;
    line_fill(CX, top_y - 16, CX, top_y + 8, 5, COL_GOLD);
    line_fill(CX - 12, top_y - 4, CX + 12, top_y - 4, 5, COL_GOLD);
    line_fill(CX - 9, top_y - 13, CX + 9, top_y + 5, 4, COL_GOLD);
    line_fill(CX + 9, top_y - 13, CX - 9, top_y + 5, 4, COL_GOLD);
}

static void draw(int32_t now)
{
    fill_flat();
    draw_scene(now);
    /* Flakes over everything, as the cartridge's rounded squares. */
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        int r = (int)(f->r + 0.5f);
        circle_fill((int)f->x, (int)f->y, r, COL_SNOW);
    }
    lv_obj_invalidate(s_canvas);
}

/* Static backdrop for the launcher: sky, stars, dome, no game. */
void arcade_backdrop(lv_obj_t *parent)
{
    static uint16_t *bbuf;
    if (!bbuf) {
        bbuf = heap_caps_malloc(W * H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
        if (!bbuf) return;
        uint16_t *save = s_buf;
        s_buf = bbuf;
        fill_flat();
        draw_stars(0);
        draw_dome();
        s_buf = save;
    }
    lv_obj_t *cv = lv_canvas_create(parent);
    lv_canvas_set_buffer(cv, bbuf, W, H, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_obj_set_pos(cv, 0, 0);
    lv_obj_remove_flag(cv, LV_OBJ_FLAG_CLICKABLE);
}

/* ---------- physics, in the gravity frame ---------- */

/* The only ground is the painted dome, fixed in screen space
 * (same curve as the cartridge's ground_y). A flake settles only
 * where gravity presses it into that dome. Everywhere else the
 * glass is the floor: a flake reaching the rim while gravity
 * presses it outward sticks and layers there, all the way around
 * the circumference, like a real globe (Fabio's model,
 * 2026-12-23). */
static float ground_y(float x)
{
    float t = (x - (float)CX) / (float)CX;
    return (float)CY + 128.0f + 26.0f * t * t;
}

/* How hard gravity presses a flake at screen x into the dome:
 * the dome's outward normal is (m, -1), m the dome slope, so the
 * press is the fall direction dotted against that normal.
 * Upright it is -1 (full support); sideways near 0; upside down
 * +1 (the dome is a ceiling, no support). */
static float dome_press(float x)
{
    float m = 52.0f * (x - (float)CX) / ((float)CX * (float)CX);
    float inv = 1.0f / sqrtf(m * m + 1.0f);
    return (s_gx * m - s_gy) * inv;
}

/* Throw every flake off its rest with a wide random spread:
 * fast up-gravity, generous sideways, so a shake fills the
 * whole globe instead of lifting the snow as one sheet. */
static void kick_flakes(float kick_x)
{
    float px = -s_gy; /* perpendicular axis, screen components */
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->settled = 0;
        f->on_glass = 0;
        f->vd = frnd(-340.0f, -90.0f);
        f->vp = kick_x * px + frnd(-170.0f, 170.0f);
    }
}

static void stir(float kick_x, int32_t now)
{
    kick_flakes(kick_x);
    s_stir_ms = now;
    s_chime_stage = 0;
    s_stirred = 1;
    if (s_hint) lv_obj_add_flag(s_hint, LV_OBJ_FLAG_HIDDEN);
}

static void step(float dt, int32_t now)
{
    float dx = s_gx, dy = s_gy;
    float px = -dy, py = dx;
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        if (f->settled) {
            /* Support depends on where the flake rests: the dome
             * holds it while gravity presses in; the glass holds
             * it while gravity presses it outward into the rim. */
            if (f->on_glass) {
                float rx = f->x - (float)CX, ry = f->y - (float)CY;
                float rl = sqrtf(rx * rx + ry * ry);
                float sup = (rl > 1.0f) ? (s_gx * rx + s_gy * ry) / rl : 0.0f;
                if (sup > 0.15f) continue; /* still pressed to the glass */
            } else if (dome_press(f->x) < -0.20f) {
                continue; /* still resting on the dome */
            }
            f->settled = 0;              /* support gone: fall again */
            f->vd = 0.0f;
            f->vp = 0.0f;
        }
        float rx = f->x - (float)CX, ry = f->y - (float)CY;
        float u = rx * dx + ry * dy;
        float v = rx * px + ry * py;
        f->vd += (42.0f - f->vd) * 1.6f * dt;
        float sway = 14.0f * sinf(now / 700.0f + f->sway);
        f->vp += (sway - f->vp) * 1.2f * dt;
        u += f->vd * dt;
        v += f->vp * dt;
        float nx = (float)CX + dx * u + px * v;
        float ny = (float)CY + dy * u + py * v;
        /* Land on the painted dome when gravity presses the flake
         * into it; the flake snaps onto the dome surface. */
        if (ny >= ground_y(nx) + f->rest && dome_press(nx) < -0.30f) {
            f->x = nx;
            f->y = ground_y(nx) + f->rest;
            f->on_glass = 0;
            f->settled = 1;
            continue;
        }
        /* Otherwise the glass is the floor, all the way around:
         * a flake reaching the rim while gravity presses it
         * outward sticks to the glass, layered by its rest depth,
         * like snow piling inside a real globe. Nothing leaves,
         * so the snowfall never thins out. */
        float wrx = nx - (float)CX, wry = ny - (float)CY;
        float rr = sqrtf(wrx * wrx + wry * wry);
        if (rr >= 230.0f - f->rest && rr > 1.0f &&
            (s_gx * wrx + s_gy * wry) / rr > 0.25f) {
            float target = 230.0f - f->rest;
            f->x = (float)CX + wrx * target / rr;
            f->y = (float)CY + wry * target / rr;
            f->on_glass = 1;
            f->settled = 1;
            continue;
        }
        f->x = nx;
        f->y = ny;
    }
    static const float NOTES[3] = {1318.0f, 1568.0f, 2093.0f};
    if (s_chime_stage < 3 && now - s_stir_ms >= s_chime_stage * 130) {
        tone_play(NOTES[s_chime_stage], 180.0f, 32.0f);
        s_chime_stage++;
    }
}

/* ---------- IMU: 125 Hz; shake detector + gravity ---------- */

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
        /* Quick-shake trigger: a plain turn also makes dynamic
         * acceleration (the gravity estimate lags the rotation),
         * so magnitude alone cannot tell a flip from a shake
         * (Fabio's .11 regression). A shake REVERSES: track the
         * dynamic vector's peak and count direction reversals
         * past 0.5 g. Two reversals inside 600 ms is a shake,
         * and it keeps firing while the shaking lasts; a turn
         * rotates smoothly and never reverses. */
        static float g3[3];
        static float pk[3];
        static int32_t rev_ms[4];
        static int rev_head;
        static int g3_ready;
        if (!g3_ready) {
            g3[0] = a[0]; g3[1] = a[1]; g3[2] = a[2];
            for (int k = 0; k < 4; k++) rev_ms[k] = -100000;
            g3_ready = 1;
        }
        float dv[3] = {a[0] - g3[0], a[1] - g3[1], a[2] - g3[2]};
        g3[0] += (a[0] - g3[0]) * 0.02f;
        g3[1] += (a[1] - g3[1]) * 0.02f;
        g3[2] += (a[2] - g3[2]) * 0.02f;
        float dm = sqrtf(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]);
        float pkm = sqrtf(pk[0] * pk[0] + pk[1] * pk[1] + pk[2] * pk[2]);
        if (dm > 0.5f) {
            float dot = dv[0] * pk[0] + dv[1] * pk[1] + dv[2] * pk[2];
            if (pkm > 0.5f && dot < -0.25f * pkm * pkm) {
                int32_t nowi = (int32_t)esp_log_timestamp();
                rev_ms[rev_head & 3] = nowi;
                rev_head++;
                pk[0] = dv[0]; pk[1] = dv[1]; pk[2] = dv[2];
                int recent = 0;
                for (int k = 0; k < 4; k++) if (nowi - rev_ms[k] < 600) recent++;
                if (recent >= 2) s_shake_pending = 1;
            } else if (dm > pkm) {
                pk[0] = dv[0]; pk[1] = dv[1]; pk[2] = dv[2];
            }
        } else if (dm < 0.2f) {
            pk[0] *= 0.9f; pk[1] *= 0.9f; pk[2] *= 0.9f;
        }
        /* Axis mapping measured on the board (Fabio's test,
         * 2026-12-23): the chip's +x points up-screen and its +y
         * points left-screen (+z is out of the screen). The old
         * (-a.x, +a.y) guess made upright snow fall to the left.
         * The fall direction in screen coordinates (x right,
         * y down) is therefore (a.y, a.x): upright it reads
         * (0, +1), down-screen; upside down (0, -1), to the top.
         * Smoothed, and only trusted when the board is tilted
         * enough to read. */
        float tx = a[1], ty = a[0];
        float pm = sqrtf(tx * tx + ty * ty);
        if (pm > 0.25f) {
            tx /= pm;
            ty /= pm;
            s_gx += (tx - s_gx) * 0.06f;
            s_gy += (ty - s_gy) * 0.06f;
            float m = sqrtf(s_gx * s_gx + s_gy * s_gy);
            if (m > 0.001f) { s_gx /= m; s_gy /= m; }
        }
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
    static int32_t s_last_kick_ms;
    if (s_shake_pending) {
        s_shake_pending = 0;
        if (now - s_last_kick_ms >= 110) {
            /* The first kick of a burst is a full stir (chime,
             * hint); kicks that follow while the shaking lasts
             * just re-spread the flakes, about nine a second. */
            if (now - s_stir_ms > 700) {
                /* Voice: a fresh stir gets "Let it snow."; the third
                 * stir inside nine seconds is a storm. */
                static int32_t s_stir_hist[3];
                static int s_stir_n;
                s_stir_hist[s_stir_n % 3] = now;
                s_stir_n++;
                if (s_stir_n >= 3 && now - s_stir_hist[s_stir_n % 3] < 9000) {
                    voice_say("snowglobe", "storm");
                    s_stir_n = 0;
                } else {
                    voice_say("snowglobe", "shake");
                }
                stir(0.0f, now);
            }
            else kick_flakes(0.0f);
            s_last_kick_ms = now;
        }
    }
    step(dt, now);
    draw(now);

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
    lv_canvas_set_buffer(s_canvas, s_buf, W, H, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_add_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSING, NULL);

    lv_obj_t *title = lv_label_create(s_screen);
    lv_label_set_text(title, "Merry Christmas");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_PALE), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 34);

    s_hint = lv_label_create(s_screen);
    lv_label_set_text(s_hint, "shake me");
    lv_obj_set_style_text_font(s_hint, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_hint, lv_color_hex(COL_INK), 0);
    lv_obj_align(s_hint, LV_ALIGN_TOP_MID, 0, H - 52);

    s_fps_label = lv_label_create(s_screen);
    lv_label_set_text(s_fps_label, "");
    lv_obj_set_style_text_font(s_fps_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_fps_label, lv_color_hex(0x5E7FA6), 0);
    lv_obj_align(s_fps_label, LV_ALIGN_BOTTOM_MID, 0, -12);

    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->x = frnd(20.0f, (float)W - 20.0f);
        f->y = frnd(10.0f, (float)H - 60.0f);
        f->vd = frnd(18.0f, 46.0f);
        f->vp = 0.0f;
        f->r = frnd(1.6f, 3.6f);
        f->rest = frnd(0.0f, 20.0f);
        f->sway = frnd(0.0f, 6.28f);
        f->settled = 0;
        f->on_glass = 0;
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
