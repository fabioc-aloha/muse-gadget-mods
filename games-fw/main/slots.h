/* Freddy Slots, native: a three-reel slot machine drawn with the
 * gamecv rasterizer over an LVGL canvas, LVGL labels for the
 * title, credits and messages, tone.h for the clicks and win
 * jingles. Written for the games firmware; there is no cartridge
 * version. */
#pragma once
#include "lvgl.h"

/* Build the screen (once), then start/stop the game around showing
 * it. Leaving a game is main.c's top-button hold; the exit_cb slot
 * is kept for interface parity with the other games and stays
 * unused. */
lv_obj_t *slots_screen(void);
void slots_set_exit_cb(void (*cb)(void));
void slots_start(void);
void slots_stop(void);
