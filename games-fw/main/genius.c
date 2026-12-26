/* Genius - a watch-and-repeat memory game for the round gadget.
 * Native port of the Wasm cartridge (games/genius in this repo):
 * gameplay, geometry, colors and tuning are the cartridge's,
 * including the toy panel with the two-tone center disc.
 *
 * Four colored pads sit on the rim, each with its own tone. The
 * game plays a growing sequence; repeat it by tapping the pads.
 * One wrong pad ends the run. The name is the one this game
 * carries in Brazil.
 *
 * Controls: tap the pads. On the title and game-over screens, a
 * tap anywhere (or the top button) starts. Sound comes through
 * tone.h; the best score (longest sequence completed) is kept
 * in NVS.
 */

#include "genius.h"
#include "gamecv.h"
#include "games.h"
#include "tone.h"
#include "voice.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <math.h>
#include <string.h>

/* Gadget house palette (muted on charcoal), plus the four pad
 * colors in dim and lit form. */
#define COL_BG     0x121214
#define COL_PANEL  0x17171C
#define COL_PALE   0xD8D5CC
#define COL_MUTED  0x8E8CA8
#define COL_INK    0x1D1A16

#define W 466
#define H 466

static const int PAD_DIM[4] = {0x14532D, 0x5B2320, 0x1D4E66, 0x6B5518};
static const int PAD_LIT[4] = {0x22C55E, 0xE5484D, 0x2FA8E0, 0xFFD23D};
static const float PAD_HZ[4] = {330.0f, 415.0f, 554.0f, 494.0f};
/* Pad order: 0 top-left (green), 1 top-right (red), 2 bottom-right
 * (blue), 3 bottom-left (gold). Center angle in LVGL degrees
 * (0 = east, clockwise). */
static const int PAD_CENTER[4] = {225, 315, 45, 135};

#define MAX_SEQ 48

enum { ST_TITLE, ST_INTRO, ST_SHOW, ST_INPUT, ST_CLEAR, ST_OVER };

static lv_obj_t *s_screen;
static lv_obj_t *s_canvas;
static uint16_t *s_buf;
static gcv_t s_cv;
static lv_timer_t *s_timer;
static void (*s_exit_cb)(void);
static int s_active;

static lv_obj_t *s_lbl_brand, *s_lbl_score;
static int s_score_shown = -1;

static int s_cx, s_cy;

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

static int32_t now_ms(void)
{
    return (int32_t)(esp_log_timestamp());
}

static void load_best(void) {
    nvs_handle_t h;
    if (nvs_open("genius", NVS_READONLY, &h) == ESP_OK) {
        uint32_t v = 0;
        if (nvs_get_u32(h, "best", &v) == ESP_OK) s_best = (int)v;
        nvs_close(h);
    }
}

static void save_best(void) {
    nvs_handle_t h;
    if (nvs_open("genius", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "best", (uint32_t)s_best);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void tone(float hz, float ms, float vol) {
    tone_play(hz, ms, vol);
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
    voice_say("genius", "start");
    /* 1.4.4: the phrase plays first, the sequence starts when the
     * voice goes quiet (frame() ST_INTRO). Fabio: the voice was
     * overlapping the first button flash. */
    s_state = ST_INTRO;
    s_state_t0 = now;
}

static void game_over(int32_t now) {
    int new_best = (s_len - 1 > s_best && s_len - 1 > 0);
    if (s_len - 1 > s_best) {
        s_best = s_len - 1;
        save_best();
    }
    voice_say("genius", "wrong_pad");
    voice_say_score(s_len - 1);
    if (new_best) voice_say("genius", "new_best");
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
    gcv_t *cv = &s_cv;
    gcv_fill(cv, COL_BG);

    /* Pads: big filled wedges, like the toy - from the center disc
     * almost to the bezel, with a black cross of gaps between them. */
    int attract = (int)(now / 500) % 4;
    int over_flash = s_state == ST_OVER && now - s_state_t0 < 900;
    for (int i = 0; i < 4; i++) {
        int lit = (s_lit == i);
        if (s_state == ST_TITLE && attract == i) lit = 1;
        int col = over_flash ? PAD_LIT[1] : (lit ? PAD_LIT[i] : PAD_DIM[i]);
        gcv_arc(cv, s_cx, s_cy, 218, 96, PAD_CENTER[i] - 39, PAD_CENTER[i] + 39, col);
    }

    /* Center disc: flat dark, no ring seams (the fill arcs overlap
     * fully), with a silver segment across the bottom fifth drawn
     * as chord lines so its top edge stays straight. Black rim. */
    for (int rr = 110; rr > 0; rr -= 30) {
        gcv_arc(cv, s_cx, s_cy, rr, 34, 0, 360, 0x1F1F24);
    }
    for (int dy = -22; dy <= 108; dy += 4) {
        int half = (int)sqrtf(12100.0f - (float)(dy * dy));
        gcv_line(cv, s_cx - half, s_cy + dy, s_cx + half, s_cy + dy, 4, 0xB9BDC7);
    }
    gcv_arc(cv, s_cx, s_cy, 113, 4, 0, 360, 0x0A0A0C);

    /* The middle emulates the toy's own panel: on the dark top,
     * the emblem over the brand; in the silver bottom, the switches
     * (two blue sliders, the yellow-red-yellow buttons, the red
     * power slider), all decorative. No step count while playing;
     * the final score appears under the brand only at the end
     * (an LVGL label, below). */
    gcv_arc(cv, s_cx, s_cy - 84, 10, 3, 0, 360, 0xC0392B);
    gcv_arc(cv, s_cx, s_cy - 84, 4, 4, 0, 360, 0xC0392B);
    if (s_state != ST_OVER) {
        /* Slider switches (light blue) with darker knobs. */
        gcv_rect(cv, s_cx - 60, s_cy + 0, 54, 16, 8, 0x7FB3D5);
        gcv_rect(cv, s_cx - 56, s_cy + 3, 14, 10, 5, 0x4A7CA5);
        gcv_rect(cv, s_cx + 6, s_cy + 0, 54, 16, 8, 0x7FB3D5);
        gcv_rect(cv, s_cx + 28, s_cy + 3, 14, 10, 5, 0x4A7CA5);
        /* Button row: yellow, red, yellow. */
        gcv_arc(cv, s_cx - 32, s_cy + 44, 9, 9, 0, 360, 0xF5C542);
        gcv_arc(cv, s_cx, s_cy + 44, 9, 9, 0, 360, 0xC0392B);
        gcv_arc(cv, s_cx + 32, s_cy + 44, 9, 9, 0, 360, 0xF5C542);
        /* Power slider (red). */
        gcv_rect(cv, s_cx - 18, s_cy + 72, 36, 14, 7, 0xC0392B);
        gcv_rect(cv, s_cx + 4, s_cy + 75, 10, 8, 4, 0x7E241C);
    }

    /* Final score label over the silver segment, game over only;
     * the brand label is a permanent overlay. */
    if (s_state == ST_OVER) {
        if (s_score_shown != s_len - 1) {
            s_score_shown = s_len - 1;
            lv_label_set_text_fmt(s_lbl_score, "%d", s_len - 1);
        }
        lv_obj_remove_flag(s_lbl_score, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_lbl_score, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_invalidate(s_canvas);
}

static void frame(int32_t now_ms) {
    if (s_state == ST_INTRO) {
        /* Wait out the start phrase (any game-over phrases queued
         * ahead of it drain first). Failsafe so a dropped phrase
         * can never wedge the game. */
        if ((now_ms - s_state_t0 >= 400 && !voice_busy()) ||
            now_ms - s_state_t0 >= 4000) {
            start_round(now_ms);
        }
    } else if (s_state == ST_SHOW) {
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
                /* No "your turn" call since 1.4.3 (Fabio asked for it out). */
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

/* ---------- LVGL wiring ---------- */

static void game_tick(lv_timer_t *t)
{
    (void)t;
    frame(now_ms());
}

static void primary_cb(void)
{
    if (!s_active) return;
    int32_t now = now_ms();
    if (s_state == ST_TITLE) start_game(now);
    else if (s_state == ST_OVER && now - s_state_t0 > 900) start_game(now);
}

static void canvas_event(lv_event_t *e)
{
    if (!s_active) return;
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    int32_t now = now_ms();
    if (code == LV_EVENT_PRESSED) {
        int pad = pad_at(p.x, p.y);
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
                /* No round-clear blips since 1.4.3: voice + pad tones are enough (Fabio). */
                s_state = ST_CLEAR;
                s_state_t0 = now;
            }
        } else {
            game_over(now);
        }
    } else if (code == LV_EVENT_RELEASED) {
        if (s_held >= 0) {
            s_held = -1;
            if (now >= s_lit_until) s_lit = -1;
        }
    }
}

lv_obj_t *genius_screen(void)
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
    lv_obj_add_event_cb(s_canvas, canvas_event, LV_EVENT_RELEASED, NULL);

    /* The cartridge's cv_text overlays, as labels: the brand on
     * the disc's dark top, the final score in the silver bottom. */
    s_lbl_brand = lv_label_create(s_screen);
    lv_obj_set_width(s_lbl_brand, 200);
    lv_obj_set_pos(s_lbl_brand, W / 2 - 100, H / 2 - 68);
    lv_obj_set_style_text_align(s_lbl_brand, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_lbl_brand, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(s_lbl_brand, lv_color_hex(COL_PALE), 0);
    lv_label_set_text(s_lbl_brand, "genius");

    s_lbl_score = lv_label_create(s_screen);
    lv_obj_set_width(s_lbl_score, 200);
    lv_obj_set_pos(s_lbl_score, W / 2 - 100, H / 2 + 15);
    lv_obj_set_style_text_align(s_lbl_score, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_lbl_score, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_lbl_score, lv_color_hex(COL_INK), 0);
    lv_label_set_text(s_lbl_score, "");
    lv_obj_add_flag(s_lbl_score, LV_OBJ_FLAG_HIDDEN);
    return s_screen;
}

void genius_set_exit_cb(void (*cb)(void))
{
    s_exit_cb = cb;
}

void genius_start(void)
{
    s_cx = W / 2;
    s_cy = H / 2;
    s_rng = (uint32_t)now_ms() | 1u;
    load_best();

    /* Fresh launch, like the cartridge's on_start: title state. */
    s_state = ST_TITLE;
    s_len = 0;
    s_in_idx = 0;
    s_lit = -1;
    s_held = -1;

    s_active = 1;
    games_set_primary_cb(primary_cb);
    if (!s_timer) {
        s_timer = lv_timer_create(game_tick, 33, NULL);
    } else {
        lv_timer_resume(s_timer);
    }
    draw(now_ms());
}

void genius_stop(void)
{
    s_active = 0;
    games_set_primary_cb(NULL);
    if (s_timer) lv_timer_pause(s_timer);
    save_best();
}
