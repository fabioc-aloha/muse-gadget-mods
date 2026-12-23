/* GYRE, native: the Wasm cartridge's circular shooter ported to
 * the gamecv rasterizer over an LVGL canvas, with LVGL labels for
 * the HUD text and tone.h for the sound effects. */
#pragma once
#include "lvgl.h"

/* Build the screen (once), then start/stop the game around showing
 * it. Leaving a game is main.c's top-button hold; the exit_cb slot
 * is kept for interface parity with the globe and stays unused. */
lv_obj_t *gyre_screen(void);
void gyre_set_exit_cb(void (*cb)(void));
void gyre_start(void);
void gyre_stop(void);
