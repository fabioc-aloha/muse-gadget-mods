/* Genius, native: the Wasm cartridge's watch-and-repeat memory
 * game ported to the gamecv rasterizer over an LVGL canvas, with
 * LVGL labels for the brand and final score and tone.h for the
 * pad tones. */
#pragma once
#include "lvgl.h"

/* Build the screen (once), then start/stop the game around showing
 * it. Leaving a game is main.c's top-button hold; the exit_cb slot
 * is kept for interface parity with the globe and stays unused. */
lv_obj_t *genius_screen(void);
void genius_set_exit_cb(void (*cb)(void));
void genius_start(void);
void genius_stop(void);
