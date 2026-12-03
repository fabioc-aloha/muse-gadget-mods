/* Genius - a watch-and-repeat memory game for the round gadget.
 *
 * Four colored pads sit on the rim, each with its own tone. The game
 * plays a growing sequence; repeat it by tapping the pads. One wrong
 * pad ends the run. The name is the one this game carries in Brazil.
 *
 * Controls: tap the pads. On the title and game-over screens, a tap
 * anywhere (or the top button) starts. Hold the top button about two
 * seconds to leave the game (the gadget's own app exit).
 *
 * Sound comes from the speaker capability (firmware feature 003);
 * without it the game plays silent. Best score (longest sequence
 * completed) is kept with state_save.
 */

#include "../gadget.h"

GADGET_MANIFEST("{\"api\":\"1.2\",\"name\":\"genius\",\"title\":\"Genius\","
                "\"icon\":\"spark\",\"color\":\"purple\","
                "\"requires\":[\"touch\",\"round\"],\"uses\":[\"speaker\"]}");

#include <math.h>
#include <string.h>

/* Gadget house palette (muted on charcoal), plus the four pad colors
 * in dim and lit form. */
#define COL_BG     0x121214
#define COL_PANEL  0x17171C
#define COL_PALE   0xD8D5CC
#define COL_MUTED  0x8E8CA8
#define COL_INK    0x1D1A16

static const int PAD_DIM[4] = {0x14532D, 0x5B2320, 0x1D4E66, 0x6B5518};
static const int PAD_LIT[4] = {0x22C55E, 0xE5484D, 0x2FA8E0, 0xFFD23D};
static const float PAD_HZ[4] = {330.0f, 415.0f, 554.0f, 494.0f};
/* Pad order: 0 top-left (green), 1 top-right (red), 2 bottom-right
 * (blue), 3 bottom-left (gold). Center angle in LVGL degrees
 * (0 = east, clockwise). */
static const int PAD_CENTER[4] = {225, 315, 45, 135};

#define MAX_SEQ 48

enum { ST_TITLE, ST_SHOW, ST_INPUT, ST_CLEAR, ST_OVER };

static int32_t s_canvas;
static int32_t s_speaker = -1;
static int32_t s_tone_action = 0;
static int s_w, s_h, s_cx, s_cy;

static int s_state = ST_TITLE;
static uint8_t s_seq[MAX_SEQ];
static int s_len;        /* current sequence length */
static int s_show_idx;   /* playback position */
static int s_in_idx;     /* player position */
static int s_lit = -1;   /* pad lit right now, -1 none */
static int32_t s_lit_until; /* a touched pad stays lit at least this long */
static int s_held = -1;  /* pad under the finger during input */
static int32_t s_phase_t0; /* when the current show step phase began */
static int s_phase_on;   /* show step: 1 lit phase, 0 gap phase */
static int32_t s_state_t0; /* when the state began (clear/over timing) */
static int s_best;
static uint32_t s_rng = 12345;

static uint32_t rnd(void) {
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 16) & 0x7FFF;
}

static void tone(float hz, float ms, float vol) {
    if (s_speaker < 0) return;
    float p[3] = {hz, ms, vol};
    dev_call(s_speaker, s_tone_action, p, 12, NULL);
}

static void put_int(char *out, int v) {
    char tmp[12];
    int n = 0;
    if (v == 0) {
        out[0] = '0';
        out[1] = 0;
        return;
    }
    while (v > 0 && n < 11) {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    }
    int i = 0;
    while (n > 0) out[i++] = tmp[--n];
    out[i] = 0;
}

static void save_best(void) {
    int32_t b = s_best;
    state_save("best", &b, 4);
}

static int show_on_ms(void) {
    int ms = 430 - (s_len - 1) * 12;
    return ms < 230 ? 230 : ms;
}

static void start_round(int32_t now) {
    /* Append one new step and play the whole sequence. */
    if (s_len < MAX_SEQ) s_seq[s_len++] = (uint8_t)(rnd() % 4);
    s_show_idx = 0;
    s_phase_on = 1;
    s_phase_t0 = now;
    s_lit = s_seq[0];
    tone(PAD_HZ[s_lit], (float)show_on_ms(), 55.0f);
    s_state = ST_SHOW;
}

static void start_game(int32_t now) {
    s_len = 0;
    s_in_idx = 0;
    start_round(now);
}

static void game_over(int32_t now) {
    if (s_len - 1 > s_best) {
        s_best = s_len - 1;
        save_best();
    }
    tone(120.0f, 900.0f, 70.0f);
    s_lit = -1;
    s_state = ST_OVER;
    s_state_t0 = now;
}

/* Which pad a point hits, or -1 (dead zones near the axes and
 * outside the pad band are not pads). */
static int pad_at(int x, int y) {
    float dx = (float)(x - s_cx), dy = (float)(y - s_cy);
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 118.0f || dist > 226.0f) return -1;
    float deg = atan2f(dy, dx) * 57.29578f;
    if (deg < 0) deg += 360.0f;
    float m = deg - 90.0f * (float)(int)(deg / 90.0f);
    if (m < 7.0f || m > 83.0f) return -1;
    if (deg < 90.0f) return 2;
    if (deg < 180.0f) return 3;
    if (deg < 270.0f) return 0;
    return 1;
}

static void draw(int32_t now) {
    int32_t cv = s_canvas;
    cv_fill(cv, COL_BG);

    /* Pads: big filled wedges, like the toy - from the center disc
     * almost to the bezel, with a black cross of gaps between them. */
    int attract = (int)(now / 500) % 4;
    int over_flash = s_state == ST_OVER && now - s_state_t0 < 900;
    for (int i = 0; i < 4; i++) {
        int lit = (s_lit == i);
        if (s_state == ST_TITLE && attract == i) lit = 1;
        int col = over_flash ? PAD_LIT[1] : (lit ? PAD_LIT[i] : PAD_DIM[i]);
        cv_arc(cv, s_cx, s_cy, 218, 96, PAD_CENTER[i] - 39, PAD_CENTER[i] + 39, col);
    }

    /* Center disc: flat dark, no ring seams (the fill arcs overlap
     * fully), with a silver segment across the bottom fifth drawn
     * as chord lines so its top edge stays straight. Black rim. */
    for (int rr = 110; rr > 0; rr -= 30) {
        cv_arc(cv, s_cx, s_cy, rr, 34, 0, 360, 0x1F1F24);
    }
    for (int dy = -22; dy <= 108; dy += 4) {
        int half = (int)sqrtf(12100.0f - (float)(dy * dy));
        cv_line(cv, s_cx - half, s_cy + dy, s_cx + half, s_cy + dy, 4, 0xB9BDC7);
    }
    cv_arc(cv, s_cx, s_cy, 113, 4, 0, 360, 0x0A0A0C);

    /* The middle emulates the toy's own panel: on the dark top,
     * the emblem over the brand; in the silver bottom, the switches
     * (two blue sliders, the yellow-red-yellow buttons, the red
     * power slider), all decorative. No step count while playing;
     * the final score appears under the brand only at the end. */
    cv_arc(cv, s_cx, s_cy - 84, 10, 3, 0, 360, 0xC0392B);
    cv_arc(cv, s_cx, s_cy - 84, 4, 4, 0, 360, 0xC0392B);
    cv_text(cv, s_cx - 100, s_cy - 68, 200, FONT_28, COL_PALE, TEXT_ALIGN_CENTER, "genius");
    if (s_state == ST_OVER) {
        char numbuf[16];
        put_int(numbuf, s_len - 1);
        cv_text(cv, s_cx - 100, s_cy + 15, 200, FONT_48, COL_INK, TEXT_ALIGN_CENTER, numbuf);
    } else {
        /* Slider switches (light blue) with darker knobs. */
        cv_rect(cv, s_cx - 60, s_cy + 0, 54, 16, 8, 0x7FB3D5);
        cv_rect(cv, s_cx - 56, s_cy + 3, 14, 10, 5, 0x4A7CA5);
        cv_rect(cv, s_cx + 6, s_cy + 0, 54, 16, 8, 0x7FB3D5);
        cv_rect(cv, s_cx + 28, s_cy + 3, 14, 10, 5, 0x4A7CA5);
        /* Button row: yellow, red, yellow. */
        cv_arc(cv, s_cx - 32, s_cy + 44, 9, 9, 0, 360, 0xF5C542);
        cv_arc(cv, s_cx, s_cy + 44, 9, 9, 0, 360, 0xC0392B);
        cv_arc(cv, s_cx + 32, s_cy + 44, 9, 9, 0, 360, 0xF5C542);
        /* Power slider (red). */
        cv_rect(cv, s_cx - 18, s_cy + 72, 36, 14, 7, 0xC0392B);
        cv_rect(cv, s_cx + 4, s_cy + 75, 10, 8, 4, 0x7E241C);
    }
}

GADGET_EXPORT(on_start) void on_start(void) {
    s_w = sys_info(INFO_SCREEN_WIDTH);
    s_h = sys_info(INFO_SCREEN_HEIGHT);
    s_cx = s_w / 2;
    s_cy = s_h / 2;
    s_rng = (uint32_t)sys_millis() | 1u;

    ui_set(UI_ROOT, P_BG_COLOR, COL_BG);
    s_canvas = ui_create(W_CANVAS, UI_ROOT);
    ui_set(s_canvas, P_X, 0);
    ui_set(s_canvas, P_Y, 0);
    ui_set(s_canvas, P_WIDTH, s_w);
    ui_set(s_canvas, P_HEIGHT, s_h);
    ui_set(s_canvas, P_CLICKABLE, 0);

    int32_t b = 0;
    if (state_load("best", &b, 4) == 4) s_best = (int)b;

    s_speaker = dev_find(DEV_SPEAKER);
    if (s_speaker >= 0) {
        int32_t a = dev_action(s_speaker, "tone");
        if (a >= 0) s_tone_action = a;
    }

    sys_frame_rate(30);
    sys_keep_awake(1);
    draw(sys_millis());
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    int32_t now = sys_millis();
    if (type == EV_TOUCH_DOWN) {
        int pad = pad_at((int)a, (int)b);
        if (s_state == ST_TITLE || s_state == ST_OVER) {
            if (now - s_state_t0 > 900 || s_state == ST_TITLE) start_game(now);
            return;
        }
        if (s_state != ST_INPUT || pad < 0) return;
        if (pad == s_seq[s_in_idx]) {
            s_lit = pad;
            s_lit_until = now + 200;
            s_held = pad;
            tone(PAD_HZ[pad], 200.0f, 55.0f);
            s_in_idx++;
            if (s_in_idx >= s_len) {
                tone(660.0f, 90.0f, 50.0f);
                tone(880.0f, 120.0f, 50.0f);
                s_state = ST_CLEAR;
                s_state_t0 = now;
            }
        } else {
            game_over(now);
        }
        return;
    }
    if (type == EV_TOUCH_UP) {
        if (s_held >= 0) {
            s_held = -1;
            if (now >= s_lit_until) s_lit = -1;
        }
        return;
    }
    if (type == EV_BUTTON && a == BUTTON_PRIMARY && b == BTN_DOWN) {
        if (s_state == ST_TITLE) start_game(now);
        else if (s_state == ST_OVER && now - s_state_t0 > 900) start_game(now);
    }
}

GADGET_EXPORT(on_frame) void on_frame(int32_t now_ms) {
    if (s_state == ST_SHOW) {
        int on_ms = show_on_ms();
        int gap_ms = on_ms / 3;
        if (s_phase_on && now_ms - s_phase_t0 >= on_ms) {
            s_lit = -1;
            s_phase_on = 0;
            s_phase_t0 = now_ms;
        } else if (!s_phase_on && now_ms - s_phase_t0 >= gap_ms) {
            s_show_idx++;
            if (s_show_idx >= s_len) {
                s_in_idx = 0;
                s_state = ST_INPUT;
            } else {
                s_lit = s_seq[s_show_idx];
                tone(PAD_HZ[s_lit], (float)on_ms, 55.0f);
                s_phase_on = 1;
                s_phase_t0 = now_ms;
            }
        }
    } else if (s_state == ST_INPUT) {
        if (s_lit >= 0 && s_held < 0 && now_ms >= s_lit_until) s_lit = -1;
    } else if (s_state == ST_CLEAR) {
        /* The final pad of the sequence keeps its light until its
         * time runs out, like every other touch. */
        if (s_lit >= 0 && s_held < 0 && now_ms >= s_lit_until) s_lit = -1;
        if (now_ms - s_state_t0 >= 800) start_round(now_ms);
    }
    draw(now_ms);
}
