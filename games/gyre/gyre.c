/*
 * GYRE: a circular shooter for a round screen.
 *
 * The ship rides a ring near the rim. Drag a finger around the circle
 * and the ship follows the finger's angle; shots travel inward. Aliens
 * spawn at the centre and spiral outward: shoot them before they cross
 * the ring. A crossing costs one hull pip (three carried).
 *
 * Fire: a quick tap, or the primary (talk) button while dragging.
 * Written against the gadget apps API 1.2 (gadget.h). No WASI, no
 * stdio: numbers are formatted by hand, time comes from sys_millis().
 */

#include "../gadget.h"

#include <math.h>
#include <string.h>

GADGET_MANIFEST("{\"api\":\"1.2\",\"name\":\"gyre\",\"title\":\"GYRE\","
                "\"icon\":\"target\",\"color\":\"red\","
                "\"requires\":[\"touch\",\"round\"],\"uses\":[\"speaker\"]}");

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

static int32_t s_canvas;
static int32_t s_speaker = -1;   /* dev handle, -1: no speaker, play silent */
static int32_t s_tone_action = 0;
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

/* Small hand-rolled integer formatting (no stdio in the sandbox). */
static char *put_int(char *p, int v) {
    char tmp[12];
    int n = 0;
    if (v < 0) { *p++ = '-'; v = -v; }
    if (v == 0) tmp[n++] = '0';
    while (v > 0) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    while (n > 0) *p++ = tmp[--n];
    *p = 0;
    return p;
}
static void fmt_score(char *buf, const char *label, int v) {
    char *p = buf;
    while (*label) *p++ = *label++;
    put_int(p, v);
}

static void save_best(void) {
    int32_t b = s_best;
    state_save("best", &b, 4);
}

static void tone(float hz, float ms, float vol) {
    if (s_speaker < 0) return;
    float p[3] = {hz, ms, vol};
    dev_call(s_speaker, s_tone_action, p, 12, NULL);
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
    s_over_at = sys_millis();
    if (s_score > s_best) { s_best = s_score; save_best(); }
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
                if (++s_kills_wave >= 10) { s_kills_wave = 0; s_wave++; tone(660.0f, 70.0f, 50.0f); tone(990.0f, 90.0f, 50.0f); }
                break;
            }
        }
    }
}

static void draw(void) {
    int32_t cv = s_canvas;
    cv_fill(cv, COL_BG);

    /* Starfield: fixed polar dots, drifting very slowly. */
    for (int i = 0; i < MAX_STARS; i++) {
        float a = s_star_ang[i] + s_spin * 0.05f;
        int x = s_cx + (int)(cosf(a) * s_star_rad[i]);
        int y = s_cy + (int)(sinf(a) * s_star_rad[i]);
        cv_rect(cv, x, y, 2, 2, 0, COL_SLATE);
    }

    /* The vortex at the centre. */
    cv_arc(cv, s_cx, s_cy, 26, 3, 0, 360, COL_RING);
    cv_arc(cv, s_cx, s_cy, 17, 3, 0, 360, COL_RING);
    int sweep = (int)(s_spin * 57.29578f) % 360;
    cv_arc(cv, s_cx, s_cy, 21, 3, sweep, sweep + 110, COL_VIOLET);
    cv_arc(cv, s_cx, s_cy, 21, 3, sweep + 180, sweep + 290, COL_VIOLET);
    cv_rect(cv, s_cx - 3, s_cy - 3, 6, 6, 3, COL_VIOLET);

    /* The ship's ring. */
    cv_arc(cv, s_cx, s_cy, s_ring, 1, 0, 360, COL_RING);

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
            cv_line(cv, px[k], py[k], px[k2], py[k2], 3, col);
        }
        float ca = cosf(a->rot + 0.7f), sa = sinf(a->rot + 0.7f);
        cv_arc(cv, x + (int)(ca * r * 0.35f), y + (int)(sa * r * 0.35f), 3, 2, 0, 360, COL_LAV);
        ca = cosf(a->rot + 2.6f); sa = sinf(a->rot + 2.6f);
        cv_arc(cv, x + (int)(ca * r * 0.45f), y + (int)(sa * r * 0.45f), 2, 2, 0, 360, COL_LAV);
    }

    /* Bullets. */
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!s_bullets[i].alive) continue;
        cv_rect(cv, (int)s_bullets[i].x - 4, (int)s_bullets[i].y - 4, 8, 8, 4, COL_GOLD);
    }

    /* The ship: a triangle on the ring, nose to the centre. */
    {
        float ca = cosf(s_ship_ang), sa = sinf(s_ship_ang);
        float px = -sa, py = ca; /* tangent */
        int nx = s_cx + (int)(ca * (s_ring - 21)), ny = s_cy + (int)(sa * (s_ring - 21));
        int bx = s_cx + (int)(ca * (s_ring + 9)), by = s_cy + (int)(sa * (s_ring + 9));
        cv_triangle(cv,
                    nx, ny,
                    bx + (int)(px * 16), by + (int)(py * 16),
                    bx - (int)(px * 16), by - (int)(py * 16),
                    COL_SAGE);
        cv_rect(cv, s_cx + (int)(ca * s_ring) - 3, s_cy + (int)(sa * s_ring) - 3, 6, 6, 3, COL_PALE);
    }

    /* Breach flash. */
    if (s_flash > 0) {
        cv_opa(cv, 60);
        cv_rect(cv, 0, 0, s_w, s_h, 0, COL_CORAL);
        cv_opa(cv, 255);
    }

    /* Hull pips on the rim, top-left arc. */
    for (int i = 0; i < HULL_MAX; i++) {
        int start = 150 + i * 22;
        cv_arc(cv, s_cx, s_cy, s_R - 4, 5, start, start + 14,
               i < s_hull ? COL_SAGE : COL_RING);
    }

    /* HUD and state text. */
    char buf[32];
    if (s_state == ST_TITLE) {
        cv_text(cv, 0, s_cy - 90, s_w, FONT_28, COL_PALE, TEXT_ALIGN_CENTER, "GYRE");
        cv_text(cv, 0, s_cy - 40, s_w, FONT_16, COL_LAV, TEXT_ALIGN_CENTER,
                "Drag to steer. Tap or press to fire.");
        cv_text(cv, 0, s_cy + 30, s_w, FONT_20, COL_SAGE, TEXT_ALIGN_CENTER, "Tap to start");
        if (s_best > 0) {
            fmt_score(buf, "Best ", s_best);
            cv_text(cv, 0, s_cy + 66, s_w, FONT_16, COL_LAV, TEXT_ALIGN_CENTER, buf);
        }
    } else {
        fmt_score(buf, "", s_score);
        cv_text(cv, 0, 30, s_w, FONT_28, COL_SAGE, TEXT_ALIGN_CENTER, buf);
        fmt_score(buf, "Wave ", s_wave);
        cv_text(cv, 0, s_h - 58, s_w, FONT_16, COL_LAV, TEXT_ALIGN_CENTER, buf);
        if (s_state == ST_OVER) {
            cv_text(cv, 0, s_cy - 70, s_w, FONT_28, COL_CORAL, TEXT_ALIGN_CENTER, "GAME OVER");
            fmt_score(buf, "Score ", s_score);
            cv_text(cv, 0, s_cy - 20, s_w, FONT_20, COL_PALE, TEXT_ALIGN_CENTER, buf);
            fmt_score(buf, "Best ", s_best);
            cv_text(cv, 0, s_cy + 12, s_w, FONT_16, COL_LAV, TEXT_ALIGN_CENTER, buf);
            cv_text(cv, 0, s_cy + 56, s_w, FONT_20, COL_SAGE, TEXT_ALIGN_CENTER, "Tap to play again");
        }
    }
}

GADGET_EXPORT(on_start) void on_start(void) {
    s_w = sys_info(INFO_SCREEN_WIDTH);
    s_h = sys_info(INFO_SCREEN_HEIGHT);
    if (s_w <= 0) s_w = 466;
    if (s_h <= 0) s_h = 466;
    s_cx = s_w / 2;
    s_cy = s_h / 2;
    int s = s_w < s_h ? s_w : s_h;
    s_R = s / 2 - 8;
    s_ring = s_R - 36;

    s_rng = (uint32_t)sys_millis() | 1u;
    for (int i = 0; i < MAX_STARS; i++) {
        s_star_ang[i] = rndf() * 6.2831853f;
        s_star_rad[i] = 30.0f + rndf() * (float)(s_R - 40);
    }

    int32_t b = 0;
    if (state_load("best", &b, 4) == 4) s_best = (int)b;

    s_speaker = dev_find(DEV_SPEAKER);
    if (s_speaker >= 0) {
        int32_t a = dev_action(s_speaker, "tone");
        if (a >= 0) s_tone_action = a;
    }

    ui_set(UI_ROOT, P_BG_COLOR, COL_BG);
    s_canvas = ui_create(W_CANVAS, UI_ROOT);
    ui_set(s_canvas, P_X, 0);
    ui_set(s_canvas, P_Y, 0);
    ui_set(s_canvas, P_WIDTH, s_w);
    ui_set(s_canvas, P_HEIGHT, s_h);
    ui_set(s_canvas, P_CLICKABLE, 0);

    sys_frame_rate(30);
    sys_keep_awake(1);
    s_last_ms = sys_millis();
    draw();
}

GADGET_EXPORT(on_frame) void on_frame(int32_t now_ms) {
    int32_t dt_ms = now_ms - s_last_ms;
    s_last_ms = now_ms;
    if (dt_ms < 0) dt_ms = 0;
    if (dt_ms > 50) dt_ms = 50;
    update(dt_ms / 1000.0f, dt_ms);
    draw();
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    if (type == EV_TOUCH_DOWN) {
        s_touching = 1;
        s_touch_t0 = sys_millis();
        s_touch_x0 = a;
        s_touch_y0 = b;
        s_ship_target = atan2f((float)(b - s_cy), (float)(a - s_cx));
    } else if (type == EV_TOUCH_MOVE) {
        if (s_touching)
            s_ship_target = atan2f((float)(b - s_cy), (float)(a - s_cx));
    } else if (type == EV_TOUCH_UP) {
        int32_t dt = sys_millis() - s_touch_t0;
        int dx = a - s_touch_x0, dy = b - s_touch_y0;
        s_touching = 0;
        if (s_state == ST_TITLE) { reset_game(); return; }
        if (s_state == ST_OVER) {
            if (sys_millis() - s_over_at > 800) reset_game();
            return;
        }
        if (dt < 200 && dx * dx + dy * dy < 144) fire();
    } else if (type == EV_BUTTON) {
        if (a == BUTTON_PRIMARY && b == BTN_DOWN) {
            if (s_state == ST_PLAY) fire();
            else if (s_state == ST_TITLE) reset_game();
        }
    }
}

GADGET_EXPORT(on_stop) void on_stop(int32_t reason) {
    (void)reason;
    sys_keep_awake(0);
    save_best();
}
