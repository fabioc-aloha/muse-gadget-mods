/* Snow Globe, native port. Scene and physics from the Wasm cartridge
 * (games/snowglobe in this repo); rendering is direct RGB565 writes
 * into the canvas buffer, so a frame costs memory bandwidth, not
 * draw-call overhead.
 *
 * Gravity is real: the QMI8658's smoothed reading gives the fall
 * direction in screen coordinates, and the snow's ground is a bowl
 * defined in that gravity frame. Flip the board and the snow falls
 * to the new down side and piles along the rim there, like a real
 * globe. The tree and the painted snowfield stay glued to the
 * screen; only the loose snow obeys gravity.
 *
 * Polish: gradient sky with ordered dithering (hides RGB565
 * banding), anti-aliased circles for the moon, ornaments and
 * flakes, a moon halo, two-tone pines with snow lines. */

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

#define SKY_TOP  0x071222
#define SKY_BOT  0x16334F
#define COL_SNOW   0xF4F8FC
#define COL_GROUND 0xDCE9F5
#define COL_PINE   0x1B6A4A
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
    float x, y;      /* screen position */
    float vd, vp;    /* velocity along gravity, and perpendicular */
    float r, rest, sway;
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
 * RGB565_SWAPPED format; every write goes through rgb565() or the
 * inline quantizers below, and px_blend unswaps on read. */
static uint16_t sw565(uint16_t v)
{
    return (uint16_t)((v >> 8) | (v << 8));
}

static uint16_t rgb565(uint32_t rgb)
{
    return sw565((uint16_t)(((rgb >> 19) & 0x1F) << 11 | ((rgb >> 10) & 0x3F) << 5 | ((rgb >> 3) & 0x1F)));
}

static uint32_t rgb_lerp(uint32_t a, uint32_t b, int t256)
{
    int r = (int)(a >> 16 & 0xFF) + (((int)(b >> 16 & 0xFF) - (int)(a >> 16 & 0xFF)) * t256 >> 8);
    int g = (int)(a >> 8 & 0xFF) + (((int)(b >> 8 & 0xFF) - (int)(a >> 8 & 0xFF)) * t256 >> 8);
    int bl = (int)(a & 0xFF) + (((int)(b & 0xFF) - (int)(a & 0xFF)) * t256 >> 8);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

static uint32_t sky_rgb(int y)
{
    return rgb_lerp(SKY_TOP, SKY_BOT, y * 255 / (H - 1));
}

static void px_blend(int x, int y, uint32_t rgb, int alpha)
{
    if (x < 0 || x >= W || y < 0 || y >= H || alpha <= 0) return;
    if (alpha >= 255) { s_buf[y * W + x] = rgb565(rgb); return; }
    uint16_t dst = sw565(s_buf[y * W + x]);
    int dr = (dst >> 11 & 0x1F) * 255 / 31, dg = (dst >> 5 & 0x3F) * 255 / 63, db = (dst & 0x1F) * 255 / 31;
    int ia = 255 - alpha;
    int r = ((int)(rgb >> 16 & 0xFF) * alpha + dr * ia) / 255;
    int g = ((int)(rgb >> 8 & 0xFF) * alpha + dg * ia) / 255;
    int b = ((int)(rgb & 0xFF) * alpha + db * ia) / 255;
    s_buf[y * W + x] = sw565((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}

static void fill_sky(void)
{
    static const int BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int y = 0; y < H; y++) {
        uint32_t base = sky_rgb(y);
        int br = (int)(base >> 16 & 0xFF), bg = (int)(base >> 8 & 0xFF), bb = (int)(base & 0xFF);
        uint16_t *row = s_buf + y * W;
        for (int x = 0; x < W; x++) {
            int off = BAYER[(x & 3) | ((y & 3) << 2)] - 8;
            int r = br + off, g = bg + off / 2, b = bb + off;
            r = r < 0 ? 0 : (r > 255 ? 255 : r);
            g = g < 0 ? 0 : (g > 255 ? 255 : g);
            b = b < 0 ? 0 : (b > 255 ? 255 : b);
            row[x] = sw565((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
        }
    }
}

/* Filled circle with anti-aliased edges; alpha blends over the
 * current buffer content. */
static void circle_aa(int cx, int cy, float rf, uint32_t rgb, int alpha)
{
    int r = (int)(rf + 0.5f);
    if (r <= 0) return;
    uint16_t solid = rgb565(rgb);
    for (int dy = -r - 1; dy <= r + 1; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= H) continue;
        float rem = rf * rf - (float)dy * (float)dy;
        if (rem < 0.0f) continue;
        float dxf = sqrtf(rem);
        float x0f = (float)cx - dxf, x1f = (float)cx + dxf;
        int xi0 = (int)ceilf(x0f), xi1 = (int)floorf(x1f);
        uint16_t *row = s_buf + y * W;
        for (int x = xi0; x <= xi1; x++) {
            if (x < 0 || x >= W) continue;
            if (alpha >= 255) row[x] = solid;
            else px_blend(x, y, rgb, alpha);
        }
        int xl = (int)floorf(x0f);
        int covl = (int)(((float)(xl + 1) - x0f) * (float)alpha);
        if (covl > 0) px_blend(xl, y, rgb, covl);
        int xr = (int)ceilf(x1f);
        int covr = (int)(((float)xr - x1f) * (float)alpha);
        if (covr > 0 && xr != xl) px_blend(xr, y, rgb, covr);
    }
}

/* Circle filled with the sky gradient: the moon's bite, so the
 * crescent matches the sky behind it row by row. */
static void circle_sky(int cx, int cy, int r)
{
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= H) continue;
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        uint16_t c = rgb565(sky_rgb(y));
        uint16_t *row = s_buf + y * W;
        int x0 = cx - dx < 0 ? 0 : cx - dx;
        int x1 = cx + dx >= W ? W - 1 : cx + dx;
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

static void rect_blend(int x, int y, int w, int h, uint32_t rgb, int alpha)
{
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            px_blend(xx, yy, rgb, alpha);
}

static void line_a(int x1, int y1, int x2, int y2, int wdt, uint32_t rgb, int alpha)
{
    int dx = x2 - x1, dy = y2 - y1;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (steps == 0) { circle_aa(x1, y1, wdt / 2.0f, rgb, alpha); return; }
    for (int i = 0; i <= steps; i++) {
        circle_aa(x1 + dx * i / steps, y1 + dy * i / steps, wdt / 2.0f, rgb, alpha);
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
        rect_blend(sx, sy, tw, tw, COL_PALE, ((now / 600) + i) % 5 == 0 ? 235 : 170);
    }
}

static void draw_dome(void)
{
    for (int y = CY + 126; y < H; y += 6) {
        float dy = (float)(y - CY);
        float half2 = (float)(CX * CX) - dy * dy;
        if (half2 < 0) continue;
        int half = (int)sqrtf(half2);
        line_a(CX - half, y, CX + half, y, 6, y == CY + 126 ? COL_SNOW : COL_GROUND, 255);
    }
}

static void pine_tier(int x, int apex, int base, int w)
{
    triangle(x, apex, x - w, base, x + w, base, COL_PINE_D);
    triangle(x, apex, x - w * 72 / 100, base, x + w * 72 / 100, base, COL_PINE);
    int sy = apex + (base - apex) * 2 / 3;
    line_a(x - w * 34 / 100, sy, x + w * 34 / 100, sy, 3, COL_SNOW, 90);
}

static void pine(int x, int base_y, int scale_pct)
{
    int h1 = 90 * scale_pct / 100, h2 = 80 * scale_pct / 100;
    int h3 = 70 * scale_pct / 100;
    int w1 = 62 * scale_pct / 100, w2 = 84 * scale_pct / 100;
    int w3 = 104 * scale_pct / 100;
    pine_tier(x, base_y - h1 - h2 - h3, base_y - h2 - h3, w1);
    pine_tier(x, base_y - h2 - h3 - 26 * scale_pct / 100, base_y - h3, w2);
    pine_tier(x, base_y - h3 - 30 * scale_pct / 100, base_y, w3);
}

static void draw_scene(int32_t now)
{
    draw_stars(now);

    /* Moon: halo, disc, gradient bite. */
    circle_aa(CX + 118, 104, 41.0f, COL_MOON, 26);
    circle_aa(CX + 118, 104, 33.0f, COL_MOON, 42);
    circle_aa(CX + 118, 104, 27.0f, COL_MOON, 255);
    circle_sky(CX + 132, 94, 23);

    draw_dome();

    pine(CX - 142, CY + 138, 55);
    pine(CX + 146, CY + 140, 62);
    rect_blend(CX - 11, CY + 118, 22, 34, COL_TRUNK, 255);
    pine(CX, CY + 128, 100);

    static const int ORN[14][3] = {
        {-28, -86, 0}, {24, -72, 1}, {-52, -38, 1}, {8, -48, 0},
        {54, -30, 0}, {-70, 8, 0}, {-18, -2, 1}, {38, 12, 1},
        {74, 34, 0}, {-84, 52, 1}, {-36, 44, 0}, {16, 58, 0},
        {58, 74, 1}, {-8, 88, 1},
    };
    for (int i = 0; i < 14; i++) {
        int tw = ((now / 450) + i * 2) % 7 == 0;
        int ox = CX + ORN[i][0], oy = CY + ORN[i][1];
        circle_aa(ox, oy, tw ? 7.0f : 5.0f, ORN[i][2] ? COL_RED : COL_GOLD, 255);
        px_blend(ox - 2, oy - 2, 0xFFFFFF, 210);
        px_blend(ox - 1, oy - 2, 0xFFFFFF, 160);
    }
    /* Star on top, with a soft glow under the solid strokes. */
    int top_y = CY + 128 - 90 - 80 - 70;
    line_a(CX, top_y - 16, CX, top_y + 8, 11, COL_GOLD, 46);
    line_a(CX - 12, top_y - 4, CX + 12, top_y - 4, 11, COL_GOLD, 46);
    line_a(CX, top_y - 16, CX, top_y + 8, 5, COL_GOLD, 255);
    line_a(CX - 12, top_y - 4, CX + 12, top_y - 4, 5, COL_GOLD, 255);
    line_a(CX - 9, top_y - 13, CX + 9, top_y + 5, 4, COL_GOLD, 255);
    line_a(CX + 9, top_y - 13, CX - 9, top_y + 5, 4, COL_GOLD, 255);
}

static void draw(int32_t now)
{
    fill_sky();
    draw_scene(now);
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        circle_aa((int)f->x, (int)f->y, f->r, COL_SNOW, 238);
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
        fill_sky();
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

/* The snow's ground: a bowl in gravity coordinates. u is distance
 * along the fall direction from the center, v the sideways offset.
 * Matches the painted dome when the board is upright. */
static float ground_u(float v)
{
    float t = v / (float)CX;
    return 128.0f + 26.0f * t * t;
}

static void stir(float kick_x, int32_t now)
{
    float px = -s_gy; /* perpendicular axis, screen components */
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->settled = 0;
        f->vd = frnd(-190.0f, -60.0f);
        f->vp = kick_x * px + frnd(-70.0f, 70.0f);
    }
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
        float rx = f->x - (float)CX, ry = f->y - (float)CY;
        float u = rx * dx + ry * dy;
        float v = rx * px + ry * py;
        float g = ground_u(v) + f->rest;
        if (f->settled) {
            if (u >= g - 3.0f) continue; /* still resting on the ground */
            f->settled = 0;              /* gravity moved: fall again */
            f->vd = 0.0f;
            f->vp = 0.0f;
        }
        f->vd += (42.0f - f->vd) * 1.6f * dt;
        float sway = 14.0f * sinf(now / 700.0f + f->sway);
        f->vp += (sway - f->vp) * 1.2f * dt;
        u += f->vd * dt;
        v += f->vp * dt;
        if (v > 244.0f) v = -244.0f;
        if (v < -244.0f) v = 244.0f;
        if (u >= g) {
            u = g;
            f->settled = 1;
        }
        float nx = (float)CX + dx * u + px * v;
        float ny = (float)CY + dy * u + py * v;
        float rr = sqrtf((nx - CX) * (nx - CX) + (ny - CY) * (ny - CY));
        if (rr > 230.0f) {
            nx = (float)CX + (nx - CX) * 230.0f / rr;
            ny = (float)CY + (ny - CY) * 230.0f / rr;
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
        /* The support force points up, so the fall direction in
         * screen coordinates is (-a.x, +a.y): upright it reads
         * (0, +1) and snow falls down-screen; upside down it reads
         * (0, -1) and snow falls to the top. Smoothed, and only
         * trusted when the board is tilted enough to read. */
        float tx = -a[0], ty = a[1];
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
    if (s_shake_pending) {
        s_shake_pending = 0;
        stir(0.0f, now);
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
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(SKY_TOP), 0);
    lv_obj_remove_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);

    s_buf = heap_caps_malloc(W * H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    s_canvas = lv_canvas_create(s_screen);
    lv_canvas_set_buffer(s_canvas, s_buf, W, H, LV_COLOR_FORMAT_RGB565_SWAPPED);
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
        f->vd = frnd(18.0f, 46.0f);
        f->vp = 0.0f;
        f->r = frnd(1.6f, 3.6f);
        f->rest = frnd(0.0f, 20.0f);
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
