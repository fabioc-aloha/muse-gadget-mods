/*
 * GYRE: a circular shooter for a round screen. Native port of the
 * Wasm cartridge (games/gyre in this repo): gameplay, geometry,
 * colors and tuning are the cartridge's.
 *
 * The ship rides a ring near the rim. Drag a finger around the
 * circle and the ship follows the finger's angle; shots travel
 * inward. Aliens spawn at the centre and spiral outward: shoot
 * them before they cross the ring. A crossing costs one hull pip
 * (three carried).
 *
 * Fire: a quick tap, or the top (primary) button while dragging.
 * Rendering is direct RGB565 writes through gamecv; the HUD text
 * is LVGL labels over the canvas; tones go through tone.h; the
 * best score lives in NVS.
 */

#include "gyre.h"
#include "gamecv.h"
#include "games.h"
#include "tone.h"
#include "voice.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <math.h>
#include <string.h>

/* House palette (muted traces on charcoal). */
#define COL_BG 0x121214
#define COL_RING 0x23232B
#define COL_SAGE 0x5FA87D
#define COL_CORAL 0xC05A50
#define COL_SLATE 0x5E7FA6
#define COL_LAV 0x8E8CA8
#define COL_PALE 0xD8D5CC
#define COL_VIOLET 0x7E639F
#define COL_GOLD 0xC7A252

#define W 466
#define H 466

#define MAX_ALIENS 22
#define MAX_BULLETS 20
#define MAX_STARS 70
#define HULL_MAX 3

#define ST_TITLE 0
#define ST_PLAY 1
#define ST_OVER 2

typedef struct {
    int alive;
    float ang;   /* radians, screen coords (y down, clockwise) */
    float rad;   /* px from centre */
    float av;    /* angular velocity, rad/s */
    float rv;    /* radial velocity, px/s */
    float rot;   /* tumble angle of the rock outline */
    float rotv;  /* tumble speed, rad/s */
    uint8_t shape[9]; /* jagged outline: radius % at 9 fixed angles */
} alien_t;

typedef struct {
    int alive;
    float x, y, vx, vy;
} bullet_t;

static lv_obj_t *s_screen;
static lv_obj_t *s_canvas;
static uint16_t *s_buf;
static gcv_t s_cv;
static lv_timer_t *s_timer;
static void (*s_exit_cb)(void);
static int s_active;

static lv_obj_t *s_lbl_score, *s_lbl_wave;
static lv_obj_t *s_lbl_t_title, *s_lbl_t_sub, *s_lbl_t_start, *s_lbl_t_best;
static lv_obj_t *s_lbl_o_big, *s_lbl_o_score, *s_lbl_o_best, *s_lbl_o_again;
static int s_hud_state = -1, s_hud_score = -1, s_hud_wave = -1, s_hud_best = -1;

static int s_w, s_h, s_cx, s_cy, s_R;      /* screen, centre, playfield radius */
static int s_ring;                          /* ship ring radius */

static int s_state = ST_TITLE;
static float s_ship_ang = -1.5707963f;      /* start at the top */
static float s_ship_target = -1.5707963f;
static int s_touching = 0;
static int32_t s_touch_t0 = 0;
static int s_touch_x0 = 0, s_touch_y0 = 0;

static alien_t s_aliens[MAX_ALIENS];
static bullet_t s_bullets[MAX_BULLETS];
static float s_star_ang[MAX_STARS];
static float s_star_rad[MAX_STARS];

static int32_t s_last_ms = 0;
static int32_t s_spawn_in = 0;              /* ms until the next alien */
static int32_t s_fire_cool = 0;
static int32_t s_flash = 0;                 /* ms of breach flash left */
static int32_t s_over_at = 0;               /* when the game ended */
static float s_spin = 0;                    /* vortex rotation */

static int s_score = 0, s_best = 0, s_wave = 1, s_kills_wave = 0, s_hull = HULL_MAX;

static uint32_t s_rng = 12345;
static uint32_t rnd(void) {
    s_rng = s_rng * 1664525u + 1013904223u;
    return s_rng >> 8;
}
static float rndf(void) { return (float)(rnd() & 0xFFFFFF) / 16777216.0f; }

static int32_t now_ms(void)
{
    return (int32_t)(esp_log_timestamp());
}

static void load_best(void) {
    nvs_handle_t h;
    if (nvs_open("gyre", NVS_READONLY, &h) == ESP_OK) {
        uint32_t v = 0;
        if (nvs_get_u32(h, "best", &v) == ESP_OK) s_best = (int)v;
        nvs_close(h);
    }
}

static void save_best(void) {
    nvs_handle_t h;
    if (nvs_open("gyre", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "best", (uint32_t)s_best);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void tone(float hz, float ms, float vol) {
    tone_play(hz, ms, vol);
}

static void reset_game(void) {
    memset(s_aliens, 0, sizeof s_aliens);
    memset(s_bullets, 0, sizeof s_bullets);
    s_score = 0;
    s_wave = 1;
    s_kills_wave = 0;
    s_hull = HULL_MAX;
    s_spawn_in = 600;
    s_fire_cool = 0;
    s_flash = 0;
    s_state = ST_PLAY;
    voice_say("gyre", "start");
}

static void fire(void) {
    if (s_state != ST_PLAY || s_fire_cool > 0) return;
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (s_bullets[i].alive) continue;
        float ca = cosf(s_ship_ang), sa = sinf(s_ship_ang);
        bullet_t *b = &s_bullets[i];
        b->alive = 1;
        b->x = s_cx + ca * (s_ring - 16);
        b->y = s_cy + sa * (s_ring - 16);
        b->vx = -ca * 400.0f;
        b->vy = -sa * 400.0f;
        s_fire_cool = 140;
        tone(990.0f, 45.0f, 35.0f);
        return;
    }
}

static void spawn_alien(void) {
    for (int i = 0; i < MAX_ALIENS; i++) {
        if (s_aliens[i].alive) continue;
        alien_t *a = &s_aliens[i];
        a->alive = 1;
        a->ang = rndf() * 6.2831853f;
        a->rad = 6.0f;
        a->av = (0.25f + rndf() * 0.3f) * (rnd() & 1 ? 1.0f : -1.0f);
        a->rv = 22.0f + (float)(s_wave - 1) * 3.0f + rndf() * 10.0f;
        a->rot = rndf() * 6.2831853f;
        a->rotv = (0.4f + rndf() * 0.8f) * (rnd() & 1 ? 1.0f : -1.0f);
        for (int k = 0; k < 9; k++) a->shape[k] = (uint8_t)(72 + rnd() % 47);
        return;
    }
}

static float alien_size(const alien_t *a) { return 10.0f + (a->rad / (float)s_ring) * 20.0f; }

static void game_over(void) {
    tone(392.0f, 120.0f, 55.0f); tone(262.0f, 120.0f, 55.0f); tone(196.0f, 220.0f, 55.0f);
    s_state = ST_OVER;
    s_over_at = now_ms();
    int new_best = (s_score > s_best && s_score > 0);
    if (s_score > s_best) { s_best = s_score; save_best(); }
    voice_say("gyre", "game_over");
    voice_say_score(s_score);
    if (new_best) voice_say("gyre", "new_best");
}

static void update(float dt, int32_t dt_ms) {
    s_spin += dt * 0.15f;
    if (s_flash > 0) s_flash -= dt_ms;
    if (s_fire_cool > 0) s_fire_cool -= dt_ms;
    if (s_state != ST_PLAY) return;

    /* Ship eases toward the target angle by the shortest arc. */
    float d = s_ship_target - s_ship_ang;
    while (d > 3.1415927f) d -= 6.2831853f;
    while (d < -3.1415927f) d += 6.2831853f;
    s_ship_ang += d * (dt * 18.0f > 1.0f ? 1.0f : dt * 18.0f);

    s_spawn_in -= dt_ms;
    int interval = 1300 - (s_wave - 1) * 110;
    if (interval < 450) interval = 450;
    if (s_spawn_in <= 0) { spawn_alien(); s_spawn_in = interval; }

    for (int i = 0; i < MAX_ALIENS; i++) {
        alien_t *a = &s_aliens[i];
        if (!a->alive) continue;
        a->ang += a->av * dt;
        a->rad += a->rv * dt;
        a->rot += a->rotv * dt;
        if (a->rad >= (float)s_ring - 4.0f) {
            a->alive = 0;
            s_flash = 220;
            tone(140.0f, 250.0f, 70.0f);
            if (--s_hull <= 0) { game_over(); return; }
            if (s_hull == 1) voice_say("gyre", "damage");
        }
    }
    for (int i = 0; i < MAX_BULLETS; i++) {
        bullet_t *b = &s_bullets[i];
        if (!b->alive) continue;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        float dx = b->x - s_cx, dy = b->y - s_cy;
        if (dx * dx + dy * dy < 64.0f) { b->alive = 0; continue; }
        for (int j = 0; j < MAX_ALIENS; j++) {
            alien_t *a = &s_aliens[j];
            if (!a->alive) continue;
            float ax = s_cx + cosf(a->ang) * a->rad;
            float ay = s_cy + sinf(a->ang) * a->rad;
            float ddx = b->x - ax, ddy = b->y - ay;
            float rr = alien_size(a) + 5.0f;
            if (ddx * ddx + ddy * ddy <= rr * rr) {
                a->alive = 0;
                b->alive = 0;
                s_score += 10;
                tone(520.0f, 70.0f, 50.0f);
                if (++s_kills_wave >= 10) { s_kills_wave = 0; s_wave++; tone(660.0f, 70.0f, 50.0f); tone(990.0f, 90.0f, 50.0f); voice_say_wave(s_wave); }
                break;
            }
        }
    }
}

/* ---------- HUD labels (the cartridge's cv_text, as labels) --- */

static void lbl_show(lv_obj_t *o, int vis) {
    if (vis) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void hud(void) {
    if (s_hud_state == s_state && s_hud_score == s_score &&
        s_hud_wave == s_wave && s_hud_best == s_best) return;
    s_hud_state = s_state; s_hud_score = s_score;
    s_hud_wave = s_wave; s_hud_best = s_best;
    int title = s_state == ST_TITLE;
    int over = s_state == ST_OVER;
    lbl_show(s_lbl_t_title, title);
    lbl_show(s_lbl_t_sub, title);
    lbl_show(s_lbl_t_start, title);
    lbl_show(s_lbl_t_best, title && s_best > 0);
    if (title && s_best > 0) lv_label_set_text_fmt(s_lbl_t_best, "Best %d", s_best);
    lbl_show(s_lbl_score, !title);
    lbl_show(s_lbl_wave, !title);
    if (!title) {
        lv_label_set_text_fmt(s_lbl_score, "%d", s_score);
        lv_label_set_text_fmt(s_lbl_wave, "Wave %d", s_wave);
    }
    lbl_show(s_lbl_o_big, over);
    lbl_show(s_lbl_o_score, over);
    lbl_show(s_lbl_o_best, over);
    lbl_show(s_lbl_o_again, over);
    if (over) {
        lv_label_set_text_fmt(s_lbl_o_score, "Score %d", s_score);
        lv_label_set_text_fmt(s_lbl_o_best, "Best %d", s_best);
    }
}

static void draw(void) {
    gcv_t *cv = &s_cv;
    gcv_fill(cv, COL_BG);

    /* Starfield: fixed polar dots, drifting very slowly. */
    for (int i = 0; i < MAX_STARS; i++) {
        float a = s_star_ang[i] + s_spin * 0.05f;
        int x = s_cx + (int)(cosf(a) * s_star_rad[i]);
        int y = s_cy + (int)(sinf(a) * s_star_rad[i]);
        gcv_rect(cv, x, y, 2, 2, 0, COL_SLATE);
    }

    /* The vortex at the centre. */
    gcv_arc(cv, s_cx, s_cy, 26, 3, 0, 360, COL_RING);
    gcv_arc(cv, s_cx, s_cy, 17, 3, 0, 360, COL_RING);
    int sweep = (int)(s_spin * 57.29578f) % 360;
    gcv_arc(cv, s_cx, s_cy, 21, 3, sweep, sweep + 110, COL_VIOLET);
    gcv_arc(cv, s_cx, s_cy, 21, 3, sweep + 180, sweep + 290, COL_VIOLET);
    gcv_rect(cv, s_cx - 3, s_cy - 3, 6, 6, 3, COL_VIOLET);

    /* The ship's ring. */
    gcv_arc(cv, s_cx, s_cy, s_ring, 1, 0, 360, COL_RING);

    /* Asteroids: jagged tumbling rocks. Each carries a fixed
     * 9-point outline from spawn; the tumble advances per frame. */
    for (int i = 0; i < MAX_ALIENS; i++) {
        alien_t *a = &s_aliens[i];
        if (!a->alive) continue;
        int x = s_cx + (int)(cosf(a->ang) * a->rad);
        int y = s_cy + (int)(sinf(a->ang) * a->rad);
        float r = alien_size(a);
        int col = (i & 1) ? COL_CORAL : COL_SLATE;
        int px[9], py[9];
        for (int k = 0; k < 9; k++) {
            float aa = a->rot + (float)k * 0.698132f;
            float rr = r * (float)a->shape[k] / 100.0f;
            px[k] = x + (int)(cosf(aa) * rr);
            py[k] = y + (int)(sinf(aa) * rr);
        }
        for (int k = 0; k < 9; k++) {
            int k2 = (k + 1) % 9;
            gcv_line(cv, px[k], py[k], px[k2], py[k2], 3, col);
        }
        float ca = cosf(a->rot + 0.7f), sa = sinf(a->rot + 0.7f);
        gcv_arc(cv, x + (int)(ca * r * 0.35f), y + (int)(sa * r * 0.35f), 3, 2, 0, 360, COL_LAV);
        ca = cosf(a->rot + 2.6f); sa = sinf(a->rot + 2.6f);
        gcv_arc(cv, x + (int)(ca * r * 0.45f), y + (int)(sa * r * 0.45f), 2, 2, 0, 360, COL_LAV);
    }

    /* Bullets. */
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!s_bullets[i].alive) continue;
        gcv_rect(cv, (int)s_bullets[i].x - 4, (int)s_bullets[i].y - 4, 8, 8, 4, COL_GOLD);
    }

    /* The ship: a triangle on the ring, nose to the centre. */
    {
        float ca = cosf(s_ship_ang), sa = sinf(s_ship_ang);
        float px = -sa, py = ca; /* tangent */
        int nx = s_cx + (int)(ca * (s_ring - 21)), ny = s_cy + (int)(sa * (s_ring - 21));
        int bx = s_cx + (int)(ca * (s_ring + 9)), by = s_cy + (int)(sa * (s_ring + 9));
        gcv_triangle(cv,
                    nx, ny,
                    bx + (int)(px * 16), by + (int)(py * 16),
                    bx - (int)(px * 16), by - (int)(py * 16),
                    COL_SAGE);
        gcv_rect(cv, s_cx + (int)(ca * s_ring) - 3, s_cy + (int)(sa * s_ring) - 3, 6, 6, 3, COL_PALE);
    }

    /* Breach flash. */
    if (s_flash > 0) {
        gcv_set_alpha(cv, 60);
        gcv_rect(cv, 0, 0, s_w, s_h, 0, COL_CORAL);
        gcv_set_alpha(cv, 255);
    }

    /* Hull pips on the rim, top-left arc. */
    for (int i = 0; i < HULL_MAX; i++) {
        int start = 150 + i * 22;
        gcv_arc(cv, s_cx, s_cy, s_R - 4, 5, start, start + 14,
               i < s_hull ? COL_SAGE : COL_RING);
    }

    lv_obj_invalidate(s_canvas);
    hud();
}

/* ---------- LVGL wiring ---------- */

static void game_tick(lv_timer_t *t)
{
    (void)t;
    int32_t now = now_ms();
    int32_t dt_ms = now - s_last_ms;
    s_last_ms = now;
    if (dt_ms < 0) dt_ms = 0;
    if (dt_ms > 50) dt_ms = 50;
    update(dt_ms / 1000.0f, dt_ms);
    draw();
}

static void primary_cb(void)
{
    if (!s_active) return;
    if (s_state == ST_PLAY) fire();
    else if (s_state == ST_TITLE) reset_game();
}

static void canvas_event(lv_event_t *e)
{
    if (!s_active) return;
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (code == LV_EVENT_PRESSED) {
        s_touching = 1;
        s_touch_t0 = now_ms();
        s_touch_x0 = p.x;
        s_touch_y0 = p.y;
        s_ship_target = atan2f((float)(p.y - s_cy), (float)(p.x - s_cx));
    } else if (code == LV_EVENT_PRESSING) {
        if (s_touching)
            s_ship_target = atan2f((float)(p.y - s_cy), (float)(p.x - s_cx));
    } else if (code == LV_EVENT_RELEASED) {
        int32_t dt = now_ms() - s_touch_t0;
        int dx = p.x - s_touch_x0, dy = p.y - s_touch_y0;
        s_touching = 0;
        if (s_state == ST_TITLE) { reset_game(); return; }
        if (s_state == ST_OVER) {
            if (now_ms() - s_over_at > 800) reset_game();
            return;
        }
        if (dt < 200 && dx * dx + dy * dy < 144) fire();
    }
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int y, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_width(l, W);
    lv_obj_set_pos(l, 0, y);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t *gyre_screen(void)
{
    if (s_screen) return s_screen;
    s_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(COL_BG), 0);
    lv_obj_remove_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);

    s_buf = heap_caps_malloc(W * H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    gcv_init(&s_cv, s_buf, W, H);
    s_canvas = lv_canvas_create(s_screen);
    lv_canvas_set_buffer(s_canvas, s_buf, W, H, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_add_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_RELEASED, NULL);

    /* The cartridge's text layout, at its positions and fonts. */
    s_lbl_score = mk_label(s_screen, &lv_font_montserrat_28, COL_SAGE, 30, "");
    s_lbl_wave = mk_label(s_screen, &lv_font_montserrat_16, COL_LAV, H - 58, "");
    s_lbl_t_title = mk_label(s_screen, &lv_font_montserrat_28, COL_PALE, H / 2 - 90, "GYRE");
    s_lbl_t_sub = mk_label(s_screen, &lv_font_montserrat_16, COL_LAV, H / 2 - 40,
                           "Drag to steer. Tap or press to fire.");
    s_lbl_t_start = mk_label(s_screen, &lv_font_montserrat_20, COL_SAGE, H / 2 + 30, "Tap to start");
    s_lbl_t_best = mk_label(s_screen, &lv_font_montserrat_16, COL_LAV, H / 2 + 66, "");
    s_lbl_o_big = mk_label(s_screen, &lv_font_montserrat_28, COL_CORAL, H / 2 - 70, "GAME OVER");
    s_lbl_o_score = mk_label(s_screen, &lv_font_montserrat_20, COL_PALE, H / 2 - 20, "");
    s_lbl_o_best = mk_label(s_screen, &lv_font_montserrat_16, COL_LAV, H / 2 + 12, "");
    s_lbl_o_again = mk_label(s_screen, &lv_font_montserrat_20, COL_SAGE, H / 2 + 56, "Tap to play again");
    return s_screen;
}

void gyre_set_exit_cb(void (*cb)(void))
{
    s_exit_cb = cb;
}

void gyre_start(void)
{
    s_w = W;
    s_h = H;
    s_cx = W / 2;
    s_cy = H / 2;
    int s = W < H ? W : H;
    s_R = s / 2 - 8;
    s_ring = s_R - 36;

    s_rng = (uint32_t)now_ms() | 1u;
    for (int i = 0; i < MAX_STARS; i++) {
        s_star_ang[i] = rndf() * 6.2831853f;
        s_star_rad[i] = 30.0f + rndf() * (float)(s_R - 40);
    }

    load_best();

    /* Fresh launch, like the cartridge's on_start: title state,
     * empty field. */
    memset(s_aliens, 0, sizeof s_aliens);
    memset(s_bullets, 0, sizeof s_bullets);
    s_score = 0;
    s_wave = 1;
    s_kills_wave = 0;
    s_hull = HULL_MAX;
    s_flash = 0;
    s_fire_cool = 0;
    s_spin = 0;
    s_state = ST_TITLE;

    s_active = 1;
    games_set_primary_cb(primary_cb);
    s_last_ms = now_ms();
    if (!s_timer) {
        s_timer = lv_timer_create(game_tick, 33, NULL);
    } else {
        lv_timer_resume(s_timer);
    }
    s_hud_state = -1;
    draw();
}

void gyre_stop(void)
{
    s_active = 0;
    games_set_primary_cb(NULL);
    if (s_timer) lv_timer_pause(s_timer);
    save_best();
}
