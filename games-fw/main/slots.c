/* Freddy Slots - a three-reel slot machine for the round gadget.
 *
 * Tap (or press the top button) to spin for 1 credit. The reels
 * scroll downward with a cubic ease-out and stop one by one,
 * left to right, each with a click. Three of a kind pays the
 * table on the screen; any pair pays 2. The bank is kept in NVS,
 * and when it runs dry Freddy refills it for free.
 *
 * Symbols are drawn shapes, not text: bone, star, heart, bell,
 * cherry. Weights make bones rare and cherries common.
 */

#include "slots.h"
#include "gamecv.h"
#include "games.h"
#include "tone.h"
#include "voice.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <string.h>

#define COL_BG    0x121214
#define COL_PANEL 0x17171C
#define COL_RING  0x23232B
#define COL_PALE  0xD8D5CC
#define COL_MUTED 0x8E8CA8
#define COL_GOLD  0xF5C542
#define COL_CREAM 0xEAF2FA
#define COL_RED   0xE5484D
#define COL_DRED  0xC0392B
#define COL_BELL  0xE08A3C
#define COL_LEAF  0x5FA87D

#define W 466
#define H 466
#define CX (W / 2)
#define CY (H / 2)

#define REELS 3
#define SYMS 5
#define WIN_W 96
#define WIN_H 124
#define WIN_Y (CY - 62)
#define WIN_X(i) (77 + (i) * 108)

enum { SYM_BONE, SYM_STAR, SYM_HEART, SYM_BELL, SYM_CHERRY };
static const int SYM_WEIGHT[SYMS] = {1, 3, 4, 4, 5}; /* of 17 */
static const int SYM_PAY[SYMS] = {100, 50, 30, 20, 10};
#define PAIR_PAY 2
#define SPIN_COST 1
#define REFILL 100

enum { ST_IDLE, ST_SPIN, ST_WIN };

static lv_obj_t *s_screen;
static lv_obj_t *s_canvas;
static uint16_t *s_buf;
static gcv_t s_cv;
static lv_timer_t *s_timer;
static void (*s_exit_cb)(void);
static int s_active;

static lv_obj_t *s_lbl_credits, *s_lbl_msg;
static int s_credits_shown = -1;
static char s_msg_shown[40];

static uint32_t s_rng;
static int s_state;
static int s_credits;
static int s_best;

/* Per reel: the symbol resting in the window, and while spinning
 * the ease-out scroll from s_start_idx over s_steps symbol steps
 * to s_final, across s_dur ms from s_t0. */
static int s_idx[REELS];
static int s_start_idx[REELS];
static int s_final[REELS];
static int s_steps[REELS];
static int s_dur[REELS];
static int s_stopped[REELS];
static int32_t s_t0;
static int32_t s_flash_until;
static int32_t s_win_until;

static int32_t now_ms(void)
{
    return (int32_t)esp_log_timestamp();
}

static uint32_t rnd(void)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return s_rng >> 16;
}

static int pick_symbol(void)
{
    int r = (int)(rnd() % 17u);
    for (int s = 0; s < SYMS; s++) {
        if (r < SYM_WEIGHT[s]) return s;
        r -= SYM_WEIGHT[s];
    }
    return SYM_CHERRY;
}

/* ---------- NVS: the bank ---------- */

static void load_bank(void)
{
    s_credits = REFILL;
    s_best = REFILL;
    nvs_handle_t h;
    if (nvs_open("slots", NVS_READONLY, &h) == ESP_OK) {
        uint32_t v;
        if (nvs_get_u32(h, "credits", &v) == ESP_OK) s_credits = (int)v;
        if (nvs_get_u32(h, "best", &v) == ESP_OK) s_best = (int)v;
        nvs_close(h);
    }
}

static void save_bank(void)
{
    if (s_credits > s_best) s_best = s_credits;
    nvs_handle_t h;
    if (nvs_open("slots", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "credits", (uint32_t)s_credits);
        nvs_set_u32(h, "best", (uint32_t)s_best);
        nvs_commit(h);
        nvs_close(h);
    }
}

/* ---------- symbols (drawn shapes, centered on cx, cy) ---------- */

static void disc(int cx, int cy, int r, uint32_t col)
{
    gcv_arc(&s_cv, cx, cy, r, r, 0, 360, col);
}

static void draw_symbol(int sym, int cx, int cy)
{
    switch (sym) {
    case SYM_BONE:
        gcv_rect(&s_cv, cx - 26, cy - 7, 52, 14, 7, COL_CREAM);
        disc(cx - 24, cy - 10, 10, COL_CREAM);
        disc(cx - 24, cy + 10, 10, COL_CREAM);
        disc(cx + 24, cy - 10, 10, COL_CREAM);
        disc(cx + 24, cy + 10, 10, COL_CREAM);
        break;
    case SYM_STAR:
        gcv_triangle(&s_cv, cx, cy - 28, cx - 24, cy + 16, cx + 24, cy + 16, COL_GOLD);
        gcv_triangle(&s_cv, cx, cy + 28, cx - 24, cy - 16, cx + 24, cy - 16, COL_GOLD);
        break;
    case SYM_HEART:
        disc(cx - 11, cy - 8, 12, COL_RED);
        disc(cx + 11, cy - 8, 12, COL_RED);
        gcv_triangle(&s_cv, cx - 22, cy - 2, cx + 22, cy - 2, cx, cy + 26, COL_RED);
        break;
    case SYM_BELL:
        gcv_arc(&s_cv, cx, cy + 2, 22, 22, 180, 360, COL_BELL);
        gcv_rect(&s_cv, cx - 24, cy, 48, 10, 3, COL_BELL);
        disc(cx, cy - 24, 5, COL_GOLD);
        disc(cx, cy + 17, 6, COL_GOLD);
        break;
    default: /* SYM_CHERRY */
        gcv_line(&s_cv, cx - 8, cy + 6, cx + 12, cy - 20, 4, COL_LEAF);
        gcv_line(&s_cv, cx + 14, cy + 4, cx + 12, cy - 20, 4, COL_LEAF);
        gcv_triangle(&s_cv, cx + 12, cy - 24, cx + 28, cy - 17, cx + 10, cy - 12, COL_LEAF);
        disc(cx - 10, cy + 12, 12, COL_DRED);
        disc(cx + 14, cy + 16, 12, COL_DRED);
        disc(cx - 14, cy + 8, 3, COL_CREAM);
        disc(cx + 10, cy + 12, 3, COL_CREAM);
        break;
    }
}

/* ---------- drawing ---------- */

static void draw(int32_t now)
{
    gcv_fill(&s_cv, COL_BG);
    gcv_arc(&s_cv, CX, CY, 226, 3, 0, 360, COL_RING);

    int flash = (now < s_flash_until);
    for (int i = 0; i < REELS; i++) {
        int x = WIN_X(i);
        gcv_rect(&s_cv, x - 3, WIN_Y - 3, WIN_W + 6, WIN_H + 6, 17,
                 flash ? COL_GOLD : COL_RING);
        gcv_rect(&s_cv, x, WIN_Y, WIN_W, WIN_H, 14, COL_PANEL);
    }
    for (int i = 0; i < REELS; i++) {
        int cx = WIN_X(i) + WIN_W / 2;
        if (s_state == ST_SPIN && !s_stopped[i]) {
            float t = (float)(now - s_t0) / (float)s_dur[i];
            if (t > 1.0f) t = 1.0f;
            float e = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            float pos = e * (float)(s_steps[i] * WIN_H);
            int k = (int)(pos / WIN_H);
            int frac = (int)(pos - (float)(k * WIN_H));
            int cur = (s_start_idx[i] + k) % SYMS;
            int nxt = (cur + 1) % SYMS;
            draw_symbol(cur, cx, CY + frac);
            draw_symbol(nxt, cx, CY + frac - WIN_H);
        } else {
            draw_symbol(s_idx[i], cx, CY);
        }
    }
    /* Masks keep scrolled symbols inside their windows. */
    for (int i = 0; i < REELS; i++) {
        int x = WIN_X(i);
        gcv_rect(&s_cv, x - 3, 0, WIN_W + 6, WIN_Y - 3, 0, COL_BG);
        gcv_rect(&s_cv, x - 3, WIN_Y + WIN_H + 3, WIN_W + 6,
                 H - (WIN_Y + WIN_H + 3), 0, COL_BG);
    }
    lv_obj_invalidate(s_canvas);

    if (s_credits != s_credits_shown) {
        s_credits_shown = s_credits;
        lv_label_set_text_fmt(s_lbl_credits, "CREDITS %d", s_credits);
    }
}

static void set_msg(const char *m)
{
    if (strcmp(m, s_msg_shown) == 0) return;
    strncpy(s_msg_shown, m, sizeof(s_msg_shown) - 1);
    s_msg_shown[sizeof(s_msg_shown) - 1] = 0;
    lv_label_set_text(s_lbl_msg, m);
}

/* ---------- game flow ---------- */

static void start_spin(int32_t now)
{
    s_credits -= SPIN_COST;
    s_state = ST_SPIN;
    s_t0 = now;
    for (int i = 0; i < REELS; i++) {
        s_final[i] = pick_symbol();
        int want = (s_final[i] - s_idx[i]) % SYMS;
        if (want < 0) want += SYMS;
        int min_steps = 9 + 4 * i;
        s_steps[i] = min_steps + ((want - min_steps) % SYMS + SYMS) % SYMS;
        s_start_idx[i] = s_idx[i];
        s_dur[i] = 900 + 400 * i;
        s_stopped[i] = 0;
    }
    set_msg("");
    tone_play(660.0f, 60.0f, 40.0f);
    voice_say("slots", "spin");
}

static void settle(int32_t now)
{
    int a = s_idx[0], b = s_idx[1], c = s_idx[2];
    int pay = 0;
    if (a == b && b == c) pay = SYM_PAY[a];
    else if (a == b || b == c || a == c) pay = PAIR_PAY;

    if (pay > 0) {
        s_credits += pay;
        s_state = ST_WIN;
        s_win_until = now + 1400;
        s_flash_until = now + 900;
        if (pay >= 100) voice_say("slots", "jackpot");
        else if (a == b && b == c) voice_say("slots", "three_kind");
        else voice_say("slots", "pair");
        if (pay >= 100) {
            set_msg("JACKPOT +100");
            tone_play(523.0f, 140.0f, 55.0f);
            tone_play(659.0f, 140.0f, 55.0f);
            tone_play(784.0f, 140.0f, 55.0f);
            tone_play(1046.0f, 300.0f, 60.0f);
        } else if (pay >= 20) {
            char buf[24];
            snprintf(buf, sizeof(buf), "WIN +%d", pay);
            set_msg(buf);
            tone_play(880.0f, 120.0f, 50.0f);
            tone_play(1174.0f, 200.0f, 50.0f);
        } else {
            set_msg("PAIR +2");
            tone_play(990.0f, 110.0f, 45.0f);
        }
    } else {
        s_state = ST_IDLE;
        set_msg(s_credits > 0 ? "Tap to spin" : "Broke! Tap: Freddy refills");
    }
    save_bank();
}

static void tap_action(int32_t now)
{
    if (!s_active || s_state == ST_SPIN) return;
    if (s_credits <= 0) {
        s_credits = REFILL;
        save_bank();
        set_msg("Tap to spin");
        tone_play(784.0f, 90.0f, 45.0f);
        voice_say("slots", "refill");
        return;
    }
    start_spin(now);
}

static void game_tick(lv_timer_t *t)
{
    (void)t;
    if (!s_active) return;
    int32_t now = now_ms();
    if (s_state == ST_SPIN) {
        int all = 1;
        for (int i = 0; i < REELS; i++) {
            if (!s_stopped[i]) {
                if (now - s_t0 >= s_dur[i]) {
                    s_stopped[i] = 1;
                    s_idx[i] = s_final[i];
                    tone_play(1400.0f, 25.0f, 35.0f);
                } else {
                    all = 0;
                }
            }
        }
        if (all) settle(now);
    } else if (s_state == ST_WIN && now >= s_win_until) {
        s_state = ST_IDLE;
        set_msg(s_credits > 0 ? "Tap to spin" : "Broke! Tap: Freddy refills");
    }
    draw(now);
}

static void primary_cb(void)
{
    tap_action(now_ms());
}

static void canvas_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) tap_action(now_ms());
}

/* ---------- screen / lifecycle ---------- */

lv_obj_t *slots_screen(void)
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

    lv_obj_t *title = lv_label_create(s_screen);
    lv_obj_set_width(title, 300);
    lv_obj_set_pos(title, CX - 150, 52);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_GOLD), 0);
    lv_label_set_text(title, "FREDDY SLOTS");

    s_lbl_credits = lv_label_create(s_screen);
    lv_obj_set_width(s_lbl_credits, 300);
    lv_obj_set_pos(s_lbl_credits, CX - 150, CY + 84);
    lv_obj_set_style_text_align(s_lbl_credits, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_lbl_credits, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_lbl_credits, lv_color_hex(COL_PALE), 0);
    lv_label_set_text(s_lbl_credits, "CREDITS");

    s_lbl_msg = lv_label_create(s_screen);
    lv_obj_set_width(s_lbl_msg, 340);
    lv_obj_set_pos(s_lbl_msg, CX - 170, CY + 116);
    lv_obj_set_style_text_align(s_lbl_msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_lbl_msg, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_lbl_msg, lv_color_hex(COL_GOLD), 0);
    lv_label_set_text(s_lbl_msg, "");

    lv_obj_t *pay = lv_label_create(s_screen);
    lv_obj_set_width(pay, 340);
    lv_obj_set_pos(pay, CX - 170, CY + 158);
    lv_obj_set_style_text_align(pay, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(pay, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(pay, lv_color_hex(COL_MUTED), 0);
    lv_label_set_text(pay, "3 bones 100 - 3 stars 50 - pair 2");
    return s_screen;
}

void slots_set_exit_cb(void (*cb)(void))
{
    s_exit_cb = cb;
}

void slots_start(void)
{
    s_rng = (uint32_t)now_ms() | 1u;
    load_bank();
    s_idx[0] = SYM_CHERRY;
    s_idx[1] = SYM_STAR;
    s_idx[2] = SYM_BONE;
    s_state = ST_IDLE;
    s_flash_until = 0;
    s_credits_shown = -1;
    s_msg_shown[0] = 0;
    set_msg(s_credits > 0 ? "Tap to spin" : "Broke! Tap: Freddy refills");

    s_active = 1;
    games_set_primary_cb(primary_cb);
    if (!s_timer) {
        s_timer = lv_timer_create(game_tick, 33, NULL);
    } else {
        lv_timer_resume(s_timer);
    }
    draw(now_ms());
}

void slots_stop(void)
{
    s_active = 0;
    games_set_primary_cb(NULL);
    if (s_timer) lv_timer_pause(s_timer);
    save_bank();
}
