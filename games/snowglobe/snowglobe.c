/* Snow Globe - a shakeable Christmas scene for the round gadget.
 *
 * Snow falls around a lit tree and settles on the ground. Shake the
 * board (accelerometer shake event, when the board exposes one) or
 * tap / swipe the screen to stir the snow back into a storm; tilt
 * leans the fall sideways. A soft three-note chime plays on a stir
 * when the speaker capability is present.
 *
 * Hold the top button about two seconds to leave (the gadget's own
 * app exit).
 */

#include "../gadget.h"

GADGET_MANIFEST("{\"api\":\"1.2\",\"name\":\"snowglobe\",\"title\":\"Snow Globe\","
                "\"icon\":\"spark\",\"color\":\"blue\","
                "\"requires\":[\"touch\",\"round\"],\"uses\":[\"accel\",\"speaker\"]}");

#include <math.h>
#include <string.h>

#define COL_SKY    0x0B1D33
#define COL_SKY_HI 0x14304F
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

#define FLAKES 240

typedef struct {
    float x, y, vx, vy, r, rest_y, sway;
    int settled;
} Flake;

static int32_t s_canvas;
static int32_t s_speaker = -1;
static int32_t s_tone_action = 0;
static int32_t s_accel = -1;
static int s_w, s_h, s_cx, s_cy;
static Flake s_flakes[FLAKES];
static uint32_t s_rng = 987654321u;
static int32_t s_last_ms;
static float s_wind;          /* sideways lean from tilt, px/s */
static int32_t s_stir_ms;     /* when the last stir began */
static int s_chime_stage;     /* next chime note to play, 3 = done */
static int s_touch_x, s_touch_y;

static uint32_t rnd(void) {
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 16) & 0x7FFF;
}

static float frnd(float lo, float hi) {
    return lo + (hi - lo) * ((float)rnd() / 32767.0f);
}

static void tone(float hz, float ms, float vol) {
    if (s_speaker < 0) return;
    float p[3] = {hz, ms, vol};
    dev_call(s_speaker, s_tone_action, p, 12, NULL);
}

/* Ground surface height at x: a gentle dome inside the round face. */
static float ground_y(float x) {
    float dx = (x - (float)s_cx) / (float)s_cx;
    return (float)s_cy + 128.0f + 26.0f * dx * dx;
}

static void stir(float kick_x, int32_t now) {
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->settled = 0;
        f->vx = kick_x + frnd(-70.0f, 70.0f);
        f->vy = frnd(-190.0f, -60.0f);
    }
    s_stir_ms = now;
    s_chime_stage = 0;
}

static void init_flakes(void) {
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        f->x = frnd(20.0f, (float)s_w - 20.0f);
        f->y = frnd(10.0f, (float)s_h - 60.0f);
        f->vx = 0.0f;
        f->vy = frnd(18.0f, 46.0f);
        f->r = frnd(1.6f, 3.6f);
        f->rest_y = frnd(0.0f, 20.0f);
        f->sway = frnd(0.0f, 6.28f);
        f->settled = 0;
    }
}

static void step(float dt, int32_t now) {
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        if (f->settled) continue;
        /* Air drag toward a gentle terminal fall, plus tilt wind
         * and a per-flake sway so the fall looks like snow. */
        f->vy += (42.0f - f->vy) * 1.6f * dt;
        f->vx += (s_wind - f->vx) * 1.2f * dt;
        f->x += (f->vx + 14.0f * sinf(now / 700.0f + f->sway)) * dt;
        f->y += f->vy * dt;
        if (f->x < 8.0f) f->x = (float)s_w - 8.0f;
        if (f->x > (float)s_w - 8.0f) f->x = 8.0f;
        float gy = ground_y(f->x) + f->rest_y;
        if (f->y >= gy) {
            f->y = gy;
            f->settled = 1;
        }
    }
    /* Chime: three soft notes spaced after a stir. */
    static const float NOTES[3] = {1318.0f, 1568.0f, 2093.0f};
    if (s_chime_stage < 3 && now - s_stir_ms >= s_chime_stage * 130) {
        tone(NOTES[s_chime_stage], 180.0f, 32.0f);
        s_chime_stage++;
    }
}

static void pine(int32_t cv, int x, int base_y, int scale_pct, int col) {
    int h1 = 90 * scale_pct / 100, h2 = 80 * scale_pct / 100;
    int h3 = 70 * scale_pct / 100;
    int w1 = 62 * scale_pct / 100, w2 = 84 * scale_pct / 100;
    int w3 = 104 * scale_pct / 100;
    cv_triangle(cv, x, base_y - h1 - h2 - h3, x - w1, base_y - h2 - h3,
                x + w1, base_y - h2 - h3, col);
    cv_triangle(cv, x, base_y - h2 - h3 - 26 * scale_pct / 100,
                x - w2, base_y - h3, x + w2, base_y - h3, col);
    cv_triangle(cv, x, base_y - h3 - 30 * scale_pct / 100,
                x - w3, base_y, x + w3, base_y, col);
}

static void draw(int32_t now) {
    int32_t cv = s_canvas;
    cv_fill(cv, COL_SKY);
    /* Soft glow behind the tree. */
    for (int rr = 190; rr > 40; rr -= 50) {
        cv_arc(cv, s_cx, s_cy - 20, rr, 52, 0, 360, 0x102A47);
    }

    /* Stars, fixed pattern. */
    uint32_t sr = 424242u;
    for (int i = 0; i < 70; i++) {
        sr = sr * 1103515245u + 12345u;
        int sx = 30 + (int)((sr >> 16) % (uint32_t)(s_w - 60));
        sr = sr * 1103515245u + 12345u;
        int sy = 24 + (int)((sr >> 16) % 210u);
        int tw = ((now / 600) + i) % 5 == 0 ? 2 : 1;
        cv_arc(cv, sx, sy, tw + 1, tw + 1, 0, 360, COL_PALE);
    }

    /* Moon with a bite taken out. */
    cv_arc(cv, s_cx + 118, 104, 27, 27, 0, 360, COL_MOON);
    cv_arc(cv, s_cx + 132, 94, 23, 23, 0, 360, COL_SKY);

    /* Snow ground: chord lines following the dome. */
    for (int y = s_cy + 126; y < s_h; y += 3) {
        float dy = (float)(y - s_cy);
        float half2 = (float)(s_cx * s_cx) - dy * dy;
        if (half2 < 0) continue;
        int half = (int)sqrtf(half2);
        cv_line(cv, s_cx - half, y, s_cx + half, y, 3, COL_GROUND);
    }

    /* Side pines, then the main tree. */
    pine(cv, s_cx - 142, s_cy + 138, 55, COL_PINE_D);
    pine(cv, s_cx + 146, s_cy + 140, 62, COL_PINE_D);
    cv_rect(cv, s_cx - 11, s_cy + 118, 22, 34, 4, COL_TRUNK);
    pine(cv, s_cx, s_cy + 128, 100, COL_PINE);

    /* Garland swags and ornaments on the main tree. */
    static const int ORN[14][3] = {
        {-28, -86, 0}, {24, -72, 1}, {-52, -38, 1}, {8, -48, 0},
        {54, -30, 0}, {-70, 8, 0}, {-18, -2, 1}, {38, 12, 1},
        {74, 34, 0}, {-84, 52, 1}, {-36, 44, 0}, {16, 58, 0},
        {58, 74, 1}, {-8, 88, 1},
    };
    for (int i = 0; i < 14; i++) {
        int tw = ((now / 450) + i * 2) % 7 == 0;
        cv_arc(cv, s_cx + ORN[i][0], s_cy + ORN[i][1], tw ? 7 : 5,
               tw ? 7 : 5, 0, 360, ORN[i][2] ? COL_RED : COL_GOLD);
    }
    /* Star on top. */
    int top_y = s_cy + 128 - 90 - 80 - 70;
    cv_line(cv, s_cx, top_y - 16, s_cx, top_y + 8, 5, COL_GOLD);
    cv_line(cv, s_cx - 12, top_y - 4, s_cx + 12, top_y - 4, 5, COL_GOLD);
    cv_line(cv, s_cx - 9, top_y - 13, s_cx + 9, top_y + 5, 4, COL_GOLD);
    cv_line(cv, s_cx + 9, top_y - 13, s_cx - 9, top_y + 5, 4, COL_GOLD);

    /* Flakes over everything. */
    for (int i = 0; i < FLAKES; i++) {
        Flake *f = &s_flakes[i];
        int r = (int)(f->r + 0.5f);
        cv_arc(cv, (int)f->x, (int)f->y, r, r, 0, 360, COL_SNOW);
    }

    cv_text(cv, s_cx - 130, 34, 260, FONT_28, COL_PALE,
            TEXT_ALIGN_CENTER, "Merry Christmas");
    cv_text(cv, s_cx - 90, s_h - 52, 180, FONT_20, COL_INK,
            TEXT_ALIGN_CENTER, "shake me");
}

GADGET_EXPORT(on_start) void on_start(void) {
    s_w = sys_info(INFO_SCREEN_WIDTH);
    s_h = sys_info(INFO_SCREEN_HEIGHT);
    s_cx = s_w / 2;
    s_cy = s_h / 2;
    s_rng = (uint32_t)sys_millis() | 1u;
    s_last_ms = sys_millis();
    s_stir_ms = s_last_ms - 10000;
    s_chime_stage = 3;

    ui_set(UI_ROOT, P_BG_COLOR, COL_SKY);
    s_canvas = ui_create(W_CANVAS, UI_ROOT);
    ui_set(s_canvas, P_X, 0);
    ui_set(s_canvas, P_Y, 0);
    ui_set(s_canvas, P_WIDTH, s_w);
    ui_set(s_canvas, P_HEIGHT, s_h);
    ui_set(s_canvas, P_CLICKABLE, 0);

    init_flakes();

    s_speaker = dev_find(DEV_SPEAKER);
    if (s_speaker >= 0) {
        int32_t a = dev_action(s_speaker, "tone");
        if (a >= 0) s_tone_action = a;
    }
    s_accel = dev_find(DEV_ACCEL);
    if (s_accel >= 0) dev_open(s_accel, 20);

    sys_frame_rate(30);
    sys_keep_awake(1);
    draw(sys_millis());
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    int32_t now = sys_millis();
    if (type == EV_TOUCH_DOWN) {
        s_touch_x = (int)a;
        s_touch_y = (int)b;
        stir(0.0f, now);
    } else if (type == EV_TOUCH_MOVE) {
        /* A swipe throws the snow sideways. */
        int dx = (int)a - s_touch_x;
        if (dx > 24 || dx < -24) {
            stir((float)dx * 2.2f, now);
            s_touch_x = (int)a;
            s_touch_y = (int)b;
        }
    } else if (type == EV_DEV_EVENT && a == s_accel) {
        if (b == DEV_ACCEL_SHAKE) stir(0.0f, now);
    } else if (type == EV_DEV_DATA && a == s_accel) {
        float r[3];
        if (dev_take(s_accel, r, sizeof(r)) >= 12) {
            /* Tilt leans the fall; upright (y near 1g) means no lean. */
            s_wind = -r[DEV_ACCEL_X] * 90.0f;
            if (s_wind > 90.0f) s_wind = 90.0f;
            if (s_wind < -90.0f) s_wind = -90.0f;
        }
    } else if (type == EV_BUTTON && a == BUTTON_PRIMARY && b == BTN_DOWN) {
        stir(0.0f, now);
    }
}

GADGET_EXPORT(on_frame) void on_frame(int32_t now_ms) {
    float dt = (float)(now_ms - s_last_ms) / 1000.0f;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.1f) dt = 0.1f;
    s_last_ms = now_ms;
    step(dt, now_ms);
    draw(now_ms);
}
