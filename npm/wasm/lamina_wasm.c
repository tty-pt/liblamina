#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ttypt/iso.h>

/*───────────────────────────────────────────────*
 *            SURFACE & 2D CANVAS               *
 *───────────────────────────────────────────────*/

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t *pixels;
} lamina_surface_t;

ISO_EXPORT(lamina_surface_t *, lamina_surface_new, uint32_t w, uint32_t h)
{
    lamina_surface_t *s = (lamina_surface_t *)malloc(sizeof(lamina_surface_t));
    if (!s) return NULL;
    s->width = w;
    s->height = h;
    s->pixels = (uint32_t *)calloc(w * h, sizeof(uint32_t));
    if (!s->pixels) {
        free(s);
        return NULL;
    }
    return s;
}

ISO_EXPORT(void, lamina_surface_free, lamina_surface_t *s)
{
    if (!s) return;
    if (s->pixels) free(s->pixels);
    free(s);
}

ISO_EXPORT(uint32_t *, lamina_surface_get_pixels, lamina_surface_t *s)
{
    return s ? s->pixels : NULL;
}

ISO_EXPORT(uint32_t, lamina_surface_get_width, lamina_surface_t *s)
{
    return s ? s->width : 0;
}

ISO_EXPORT(uint32_t, lamina_surface_get_height, lamina_surface_t *s)
{
    return s ? s->height : 0;
}

ISO_EXPORT(void, lamina_surface_clear, lamina_surface_t *s, uint32_t color)
{
    if (!s || !s->pixels) return;
    uint32_t total = s->width * s->height;
    for (uint32_t i = 0; i < total; i++) {
        s->pixels[i] = color;
    }
}

ISO_EXPORT(void, lamina_surface_fill, lamina_surface_t *s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
    if (!s || !s->pixels || w <= 0 || h <= 0) return;
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = (x + w) > (int32_t)s->width ? (int32_t)s->width : (x + w);
    int32_t y1 = (y + h) > (int32_t)s->height ? (int32_t)s->height : (y + h);

    for (int32_t cy = y0; cy < y1; cy++) {
        uint32_t *row = s->pixels + (cy * s->width);
        for (int32_t cx = x0; cx < x1; cx++) {
            row[cx] = color;
        }
    }
}

ISO_EXPORT(void, lamina_surface_rect, lamina_surface_t *s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t thickness)
{
    if (!s || !s->pixels || w <= 0 || h <= 0 || thickness <= 0) return;
    /* Top, bottom, left, right borders */
    lamina_surface_fill(s, x, y, w, thickness, color);
    lamina_surface_fill(s, x, y + h - thickness, w, thickness, color);
    lamina_surface_fill(s, x, y, thickness, h, color);
    lamina_surface_fill(s, x + w - thickness, y, thickness, h, color);
}

ISO_EXPORT(void, lamina_surface_paint, lamina_surface_t *s, int32_t x, int32_t y, uint32_t color)
{
    if (!s || !s->pixels) return;
    if (x >= 0 && x < (int32_t)s->width && y >= 0 && y < (int32_t)s->height) {
        s->pixels[y * s->width + x] = color;
    }
}

ISO_EXPORT(uint32_t, lamina_surface_pick, lamina_surface_t *s, int32_t x, int32_t y)
{
    if (!s || !s->pixels) return 0;
    if (x >= 0 && x < (int32_t)s->width && y >= 0 && y < (int32_t)s->height) {
        return s->pixels[y * s->width + x];
    }
    return 0;
}

ISO_EXPORT(void, lamina_surface_line, lamina_surface_t *s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color, int32_t thickness)
{
    if (!s || !s->pixels) return;
    /* Bresenham's line algorithm with thickness */
    int32_t dx = abs(x1 - x0);
    int32_t dy = -abs(y1 - y0);
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy;

    int32_t ht = thickness / 2;

    while (1) {
        if (thickness <= 1) {
            lamina_surface_paint(s, x0, y0, color);
        } else {
            lamina_surface_fill(s, x0 - ht, y0 - ht, thickness, thickness, color);
        }
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/*───────────────────────────────────────────────*
 *            VIEWPORT & PROJECTIONS            *
 *───────────────────────────────────────────────*/

ISO_EXPORT(void, lamina_wasm_world_to_screen,
    double wx, double wy,
    double cx, double cy,
    double zoom,
    double width, double height,
    double *out)
{
    double half_w = width / 2.0;
    double half_h = height / 2.0;
    out[0] = half_w + (wx - cx) * zoom;
    out[1] = half_h + (wy - cy) * zoom;
}

ISO_EXPORT(void, lamina_wasm_screen_to_world,
    double sx, double sy,
    double cx, double cy,
    double zoom,
    double width, double height,
    double *out)
{
    double half_w = width / 2.0;
    double half_h = height / 2.0;
    out[0] = (sx - half_w) / zoom + cx;
    out[1] = (sy - half_h) / zoom + cy;
}

/*───────────────────────────────────────────────*
 *            VERSION & METADATA                *
 *───────────────────────────────────────────────*/

static const char LAMINA_VERSION_STR[] = "2.0.0";

ISO_EXPORT(const char *, lamina_version, void)
{
    return LAMINA_VERSION_STR;
}
