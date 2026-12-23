/* Shared canvas rasterizer: see gamecv.h. The arc test rejects
 * by squared distance first; wedge membership for spans up to
 * 180 degrees uses two cross products (equivalent to the angle
 * test, no atan2f per pixel), and atan2f only serves the rare
 * 180..360 degree spans. */

#include "gamecv.h"
#include <math.h>
#include <stdlib.h>

/* Buffer storage is byte-swapped RGB565, matching the display's
 * RGB565_SWAPPED format; every write goes through rgb565(). */
static uint16_t sw565(uint16_t v)
{
    return (uint16_t)((v >> 8) | (v << 8));
}

static uint16_t rgb565(uint32_t rgb)
{
    return sw565((uint16_t)(((rgb >> 19) & 0x1F) << 11 | ((rgb >> 10) & 0x3F) << 5 | ((rgb >> 3) & 0x1F)));
}

void gcv_init(gcv_t *cv, uint16_t *buf, int w, int h)
{
    cv->buf = buf;
    cv->w = w;
    cv->h = h;
    cv->alpha = 255;
}

void gcv_set_alpha(gcv_t *cv, uint8_t alpha)
{
    cv->alpha = alpha;
}

/* One pixel, honoring the context alpha (blended over the stored
 * pixel). Used by the sparse primitive (arcs) and the alpha
 * paths of the dense ones. */
static void put_px(gcv_t *cv, int x, int y, uint32_t rgb)
{
    if (x < 0 || y < 0 || x >= cv->w || y >= cv->h) return;
    uint16_t *p = cv->buf + y * cv->w + x;
    if (cv->alpha >= 255) {
        *p = rgb565(rgb);
        return;
    }
    uint16_t d = sw565(*p);
    int dr = (d >> 11) & 0x1F, dg = (d >> 5) & 0x3F, db = d & 0x1F;
    dr = (dr << 3) | (dr >> 2);
    dg = (dg << 2) | (dg >> 4);
    db = (db << 3) | (db >> 2);
    int a = cv->alpha, ia = 255 - a;
    int r = (((int)(rgb >> 16) & 0xFF) * a + dr * ia) / 255;
    int g = (((int)(rgb >> 8) & 0xFF) * a + dg * ia) / 255;
    int b = (((int)rgb & 0xFF) * a + db * ia) / 255;
    *p = sw565((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}

/* Horizontal run, clipped; direct writes when opaque. */
static void hline(gcv_t *cv, int x0, int x1, int y, uint32_t rgb)
{
    if (y < 0 || y >= cv->h) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x1 < 0 || x0 >= cv->w) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= cv->w) x1 = cv->w - 1;
    if (cv->alpha >= 255) {
        uint16_t c = rgb565(rgb);
        uint16_t *row = cv->buf + y * cv->w;
        for (int x = x0; x <= x1; x++) row[x] = c;
    } else {
        for (int x = x0; x <= x1; x++) put_px(cv, x, y, rgb);
    }
}

static void circle_raw(gcv_t *cv, int cx, int cy, int r, uint32_t rgb)
{
    if (r <= 0) return;
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        hline(cv, cx - dx, cx + dx, cy + dy, rgb);
    }
}

void gcv_fill(gcv_t *cv, uint32_t rgb)
{
    if (cv->alpha >= 255) {
        uint16_t c = rgb565(rgb);
        int n = cv->w * cv->h;
        for (int i = 0; i < n; i++) cv->buf[i] = c;
    } else {
        for (int y = 0; y < cv->h; y++)
            for (int x = 0; x < cv->w; x++) put_px(cv, x, y, rgb);
    }
}

void gcv_rect(gcv_t *cv, int x, int y, int w, int h, int radius, uint32_t rgb)
{
    if (w <= 0 || h <= 0) return;
    if (radius <= 0) {
        for (int yy = y; yy < y + h; yy++) hline(cv, x, x + w - 1, yy, rgb);
        return;
    }
    int r = radius;
    int maxr = (w < h ? w : h) / 2;
    if (r > maxr) r = maxr;
    /* Middle band full width, top and bottom bands between the
     * corners, one disc per corner; the pieces share the color,
     * so their overlaps are invisible. */
    for (int yy = y + r; yy < y + h - r; yy++) hline(cv, x, x + w - 1, yy, rgb);
    for (int yy = y; yy < y + r; yy++) hline(cv, x + r, x + w - r - 1, yy, rgb);
    for (int yy = y + h - r; yy < y + h; yy++) hline(cv, x + r, x + w - r - 1, yy, rgb);
    circle_raw(cv, x + r, y + r, r, rgb);
    circle_raw(cv, x + w - r - 1, y + r, r, rgb);
    circle_raw(cv, x + r, y + h - r - 1, r, rgb);
    circle_raw(cv, x + w - r - 1, y + h - r - 1, r, rgb);
}

void gcv_line(gcv_t *cv, int x1, int y1, int x2, int y2, int width, uint32_t rgb)
{
    int dx = x2 - x1, dy = y2 - y1;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    int r = width / 2;
    if (steps == 0) {
        if (r > 0) circle_raw(cv, x1, y1, r, rgb);
        else put_px(cv, x1, y1, rgb);
        return;
    }
    for (int i = 0; i <= steps; i++) {
        int x = x1 + dx * i / steps, y = y1 + dy * i / steps;
        if (r > 0) circle_raw(cv, x, y, r, rgb);
        else put_px(cv, x, y, rgb);
    }
}

void gcv_triangle(gcv_t *cv, int x1, int y1, int x2, int y2, int x3, int y3, uint32_t rgb)
{
    if (y1 > y2) { int t; t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y1 > y3) { int t; t = x1; x1 = x3; x3 = t; t = y1; y1 = y3; y3 = t; }
    if (y2 > y3) { int t; t = x2; x2 = x3; x3 = t; t = y2; y2 = y3; y3 = t; }
    if (y3 == y1) return;
    for (int y = y1; y <= y3; y++) {
        float t_long = (float)(y - y1) / (float)(y3 - y1);
        int xa = x1 + (int)((x3 - x1) * t_long);
        int xb;
        if (y <= y2) {
            float t = y2 == y1 ? 0.0f : (float)(y - y1) / (float)(y2 - y1);
            xb = x1 + (int)((x2 - x1) * t);
        } else {
            float t = y3 == y2 ? 0.0f : (float)(y - y2) / (float)(y3 - y2);
            xb = x2 + (int)((x3 - x2) * t);
        }
        hline(cv, xa, xb, y, rgb);
    }
}

void gcv_arc(gcv_t *cv, int cx, int cy, int r, int width, int start_deg, int end_deg, uint32_t rgb)
{
    if (r <= 0 || width <= 0) return;
    int span = end_deg - start_deg;
    if (span < 0) span = 0;
    int ri = r - width;
    float outer2 = (float)(r + 0.5f) * (r + 0.5f);
    float inner2 = ri > 0 ? (ri - 0.5f) * (ri - 0.5f) : -1.0f;

    /* Clip the scan to the sector's bounding box: the two end
     * points plus any cardinal point the sweep passes. */
    int x0, x1, y0, y1;
    if (span >= 360) {
        x0 = cx - r - 1; x1 = cx + r + 1;
        y0 = cy - r - 1; y1 = cy + r + 1;
    } else {
        float srad = (float)start_deg * 0.017453293f;
        float erad = (float)end_deg * 0.017453293f;
        float xs[6], ys[6];
        int np = 0;
        xs[np] = cx + r * cosf(srad); ys[np] = cy + r * sinf(srad); np++;
        xs[np] = cx + r * cosf(erad); ys[np] = cy + r * sinf(erad); np++;
        static const int CARD[4] = {0, 90, 180, 270};
        for (int i = 0; i < 4; i++) {
            float rel = (float)CARD[i] - (float)start_deg;
            rel -= 360.0f * floorf(rel / 360.0f);
            if (rel <= (float)span) {
                xs[np] = cx + r * (i == 0 ? 1.0f : i == 2 ? -1.0f : 0.0f);
                ys[np] = cy + r * (i == 1 ? 1.0f : i == 3 ? -1.0f : 0.0f);
                np++;
            }
        }
        float fx0 = xs[0], fx1 = xs[0], fy0 = ys[0], fy1 = ys[0];
        for (int i = 1; i < np; i++) {
            if (xs[i] < fx0) fx0 = xs[i];
            if (xs[i] > fx1) fx1 = xs[i];
            if (ys[i] < fy0) fy0 = ys[i];
            if (ys[i] > fy1) fy1 = ys[i];
        }
        x0 = (int)floorf(fx0) - 1; x1 = (int)ceilf(fx1) + 1;
        y0 = (int)floorf(fy0) - 1; y1 = (int)ceilf(fy1) + 1;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= cv->w) x1 = cv->w - 1;
    if (y1 >= cv->h) y1 = cv->h - 1;

    float cs = cosf((float)start_deg * 0.017453293f), sn = sinf((float)start_deg * 0.017453293f);
    float ce = cosf((float)end_deg * 0.017453293f), se = sinf((float)end_deg * 0.017453293f);
    for (int y = y0; y <= y1; y++) {
        int dy = y - cy;
        for (int x = x0; x <= x1; x++) {
            int dx = x - cx;
            float d2 = (float)(dx * dx + dy * dy);
            if (d2 > outer2 || d2 < inner2) continue;
            if (span < 360) {
                if (span <= 180) {
                    /* Wedge test: the point is inside when it is
                     * clockwise of the start edge and counter-
                     * clockwise of the end edge (screen angles
                     * grow clockwise, y down). */
                    float c1 = cs * (float)dy - sn * (float)dx;
                    float c2 = (float)dx * se - (float)dy * ce;
                    if (c1 < 0.0f || c2 < 0.0f) continue;
                } else {
                    float deg = atan2f((float)dy, (float)dx) * 57.29578f;
                    if (deg < 0) deg += 360.0f;
                    float rel = deg - (float)start_deg;
                    rel -= 360.0f * floorf(rel / 360.0f);
                    if (rel > (float)span) continue;
                }
            }
            put_px(cv, x, y, rgb);
        }
    }
}
