/* Snow Globe, native: the Wasm cartridge's scene and physics ported
 * to a hand-rolled RGB565 rasterizer over an LVGL canvas. Shake and
 * tilt come from the QMI8658 at 125 Hz through the shared imu_events
 * detector; the chime goes through tone.h. */
#pragma once
#include "lvgl.h"

/* Build the screen (once), then start/stop the game around showing
 * it. exit_cb fires on a long touch: back to the launcher. */
lv_obj_t *snowglobe_screen(void);
void snowglobe_set_exit_cb(void (*cb)(void));
void snowglobe_start(void);
void snowglobe_stop(void);

/* Static sky-and-dome backdrop canvas for the launcher screen,
 * drawn once into its own buffer. */
void arcade_backdrop(lv_obj_t *parent);
