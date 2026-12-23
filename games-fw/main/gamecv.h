/* Shared canvas rasterizer for the native games: direct RGB565
 * writes into a caller-owned PSRAM buffer (466x466, storage
 * byte-swapped like the display's RGB565_SWAPPED format), with
 * the same semantics as the Wasm cartridges' cv_* canvas calls.
 * Hard-edged filled shapes, no anti-aliasing. Text is not drawn
 * here; games put LVGL labels over the canvas instead. */
#pragma once
#include <stdint.h>

typedef struct {
    uint16_t *buf; /* w*h pixels, byte-swapped RGB565 */
    int w, h;
    uint8_t alpha; /* 255 = opaque; lower blends over the buffer */
} gcv_t;

void gcv_init(gcv_t *cv, uint16_t *buf, int w, int h);
void gcv_set_alpha(gcv_t *cv, uint8_t alpha);

/* Fill the whole canvas with one color. */
void gcv_fill(gcv_t *cv, uint32_t rgb);
/* Filled rectangle with rounded corners (radius 0 = square). */
void gcv_rect(gcv_t *cv, int x, int y, int w, int h, int radius, uint32_t rgb);
/* Thick line, round stamps along the segment. */
void gcv_line(gcv_t *cv, int x1, int y1, int x2, int y2, int width, uint32_t rgb);
/* Filled triangle (scanline). */
void gcv_triangle(gcv_t *cv, int x1, int y1, int x2, int y2, int x3, int y3, uint32_t rgb);
/* Arc band: angles in LVGL degrees (0 = east, clockwise, y down),
 * the band runs from radius r-width to r; width >= r fills the
 * disc. Start/end may exceed 360 and spans may reach 360. */
void gcv_arc(gcv_t *cv, int cx, int cy, int r, int width, int start_deg, int end_deg, uint32_t rgb);
