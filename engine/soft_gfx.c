/* Software 2D rasteriser, RGB565. See soft_gfx.h. */
#include "soft_gfx.h"

#include <math.h>
#include <string.h>

/* 565 blend with a 0..32 weight: spread the pixel to 0x07E0F81F so the three
 * channels can be multiplied in one 32-bit operation without overlapping. */
static inline uint16_t blend565(uint16_t d, uint32_t s_spread, uint32_t a)
{
    uint32_t dd = ((uint32_t)d | ((uint32_t)d << 16)) & 0x07E0F81Fu;
    uint32_t r = ((s_spread * a + dd * (32u - a)) >> 5) & 0x07E0F81Fu;
    return (uint16_t)(r | (r >> 16));
}

static inline uint32_t spread565(uint16_t c)
{
    return ((uint32_t)c | ((uint32_t)c << 16)) & 0x07E0F81Fu;
}

/* Clip a destination rect to the surface. 64-bit so huge inputs cannot
 * overflow. Returns 0 when nothing is left. */
static int clip_dst(const SgSurf *d, int *x, int *y, int *w, int *h)
{
    long long x0 = *x, y0 = *y, x1 = x0 + *w, y1 = y0 + *h;
    if (!d || !d->px || *w <= 0 || *h <= 0) return 0;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > d->w) x1 = d->w;
    if (y1 > d->h) y1 = d->h;
    if (x0 >= x1 || y0 >= y1) return 0;
    *x = (int)x0; *y = (int)y0; *w = (int)(x1 - x0); *h = (int)(y1 - y0);
    return 1;
}

/* Clip a source rect (sx,sy,w,h) of a sw x sh image drawn at (dx,dy),
 * optionally mirrored horizontally, against both images. */
static int clip_src(const SgSurf *d, int sw, int sh, int *sx, int *sy, int *w, int *h,
                    int *dx, int *dy, int flip)
{
    long long x = *sx, y = *sy, ww = *w, hh = *h, ox = *dx, oy = *dy, k;
    if (!d || !d->px || ww <= 0 || hh <= 0 || sw <= 0 || sh <= 0) return 0;
    /* source bounds */
    if (x < 0) { k = -x; ww -= k; x = 0; if (!flip) ox += k; }
    if (y < 0) { k = -y; hh -= k; y = 0; oy += k; }
    if (x + ww > sw) { k = x + ww - sw; ww -= k; if (flip) ox += k; }
    if (y + hh > sh) hh = sh - y;
    if (ww <= 0 || hh <= 0) return 0;
    /* destination bounds */
    if (ox < 0) { k = -ox; ww -= k; ox = 0; if (!flip) x += k; }
    if (oy < 0) { k = -oy; hh -= k; oy = 0; y += k; }
    if (ox + ww > d->w) { k = ox + ww - d->w; ww -= k; if (flip) x += k; }
    if (oy + hh > d->h) hh = d->h - oy;
    if (ww <= 0 || hh <= 0) return 0;
    *sx = (int)x; *sy = (int)y; *w = (int)ww; *h = (int)hh; *dx = (int)ox; *dy = (int)oy;
    return 1;
}

void sg_fill(SgSurf *d, int x, int y, int w, int h, uint16_t c)
{
    if (!clip_dst(d, &x, &y, &w, &h)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(y + j) * d->stride + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

void sg_blend(SgSurf *d, int x, int y, int w, int h, uint16_t c, int alpha)
{
    if (alpha <= 0) return;
    if (alpha >= 32) { sg_fill(d, x, y, w, h, c); return; }
    if (!clip_dst(d, &x, &y, &w, &h)) return;
    uint32_t s = spread565(c);
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(y + j) * d->stride + x;
        for (int i = 0; i < w; i++) p[i] = blend565(p[i], s, (uint32_t)alpha);
    }
}

void sg_ellipse_blend(SgSurf *d, int cx, int cy, int rx, int ry, uint16_t c, int alpha)
{
    if (rx <= 0 || ry <= 0 || alpha <= 0) return;
    if (alpha > 32) alpha = 32;
    if (rx > 4096) rx = 4096;
    if (ry > 4096) ry = 4096;
    for (int j = -ry; j <= ry; j++) {
        float f = 1.0f - (float)(j * j) / (float)(ry * ry);
        int hw = (int)((float)rx * sqrtf(f > 0 ? f : 0) + 0.5f);
        sg_blend(d, cx - hw, cy + j, 2 * hw + 1, 1, c, alpha);
    }
}

void sg_blit(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h, int dx, int dy)
{
    if (!s || !s->px || !clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    for (int j = 0; j < h; j++)
        memcpy(d->px + (long)(dy + j) * d->stride + dx,
               s->px + (long)(sy + j) * s->stride + sx, (size_t)w * 2);
}

void sg_blit_idx8(SgSurf *d, const SgIdx8 *s, int sx, int sy, int w, int h,
                  int dx, int dy, int flip_x)
{
    if (!s || !s->px || !s->pal) return;
    if (!clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, flip_x)) return;
    const uint16_t *pal = s->pal;
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint8_t *q = s->px + (long)(sy + j) * s->stride + sx;
        if (flip_x) {
            for (int i = 0; i < w; i++) {
                uint8_t v = q[w - 1 - i];
                if (v) p[i] = pal[v];
            }
        } else {
            for (int i = 0; i < w; i++) {
                uint8_t v = q[i];
                if (v) p[i] = pal[v];
            }
        }
    }
}

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* key < 0: no colour key. */
static void quad_impl(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                      const int32_t uv_in[8], uint8_t tr, uint8_t tg, uint8_t tb, int key)
{
    if (!tex || !tex->px || tex->w <= 0 || tex->h <= 0 || !uv_in) return;
    long long W = (long long)x1 - x0, H = (long long)y1 - y0;
    if (W <= 0 || H <= 0 || W > 1 << 20 || H > 1 << 20) return;
    int cx = x0, cy = y0, cw = (int)W, ch = (int)H;
    if (!clip_dst(d, &cx, &cy, &cw, &ch)) return;

    int32_t uv[8];
    int32_t umax = (int32_t)(((int64_t)tex->w << 16) - 1), vmax = (int32_t)(((int64_t)tex->h << 16) - 1);
    for (int i = 0; i < 8; i += 2) {
        uv[i] = clampi(uv_in[i], 0, umax);
        uv[i + 1] = clampi(uv_in[i + 1], 0, vmax);
    }
    /* Left edge TL->BL and right edge TR->BR, stepped per row from the
     * sample centre. Truncated steps keep every sample inside the corners'
     * hull, so texel indices stay in range without per-pixel clamping. */
    int64_t dlu = ((int64_t)uv[4] - uv[0]) / H, dlv = ((int64_t)uv[5] - uv[1]) / H;
    int64_t dru = ((int64_t)uv[6] - uv[2]) / H, drv = ((int64_t)uv[7] - uv[3]) / H;
    int64_t row0 = cy - y0;
    int64_t lu = uv[0] + dlu / 2 + dlu * row0, lv = uv[1] + dlv / 2 + dlv * row0;
    int64_t ru = uv[2] + dru / 2 + dru * row0, rv = uv[3] + drv / 2 + drv * row0;
    int64_t col0 = cx - x0;
    int plain = tr == 255 && tg == 255 && tb == 255;
    uint32_t mr = (uint32_t)tr + 1, mg = (uint32_t)tg + 1, mb = (uint32_t)tb + 1;

    for (int j = 0; j < ch; j++) {
        int32_t du = (int32_t)((ru - lu) / W), dv = (int32_t)((rv - lv) / W);
        int32_t u = (int32_t)(lu + du / 2 + du * col0), v = (int32_t)(lv + dv / 2 + dv * col0);
        uint16_t *p = d->px + (long)(cy + j) * d->stride + cx;
        const uint16_t *t = tex->px;
        int ts = tex->stride;
        if (key >= 0) {
            for (int i = 0; i < cw; i++, u += du, v += dv) {
                uint16_t c = t[(v >> 16) * ts + (u >> 16)];
                if (c != key) p[i] = c;
            }
        } else if (plain) {
            for (int i = 0; i < cw; i++, u += du, v += dv)
                p[i] = t[(v >> 16) * ts + (u >> 16)];
        } else {
            for (int i = 0; i < cw; i++, u += du, v += dv) {
                uint32_t c = t[(v >> 16) * ts + (u >> 16)];
                uint32_t r = (((c >> 11) & 31) * mr) >> 8;
                uint32_t g = (((c >> 5) & 63) * mg) >> 8;
                uint32_t b = ((c & 31) * mb) >> 8;
                p[i] = (uint16_t)((r << 11) | (g << 5) | b);
            }
        }
        lu += dlu; lv += dlv; ru += dru; rv += drv;
    }
}

void sg_quad_tex(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint8_t tr, uint8_t tg, uint8_t tb)
{
    quad_impl(d, x0, y0, x1, y1, tex, uv, tr, tg, tb, -1);
}

void sg_quad_key(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint16_t key)
{
    quad_impl(d, x0, y0, x1, y1, tex, uv, 255, 255, 255, key);
}

void sg_blit_key(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                 int dx, int dy, uint16_t key)
{
    if (!s || !s->px || !clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint16_t *q = s->px + (long)(sy + j) * s->stride + sx;
        for (int i = 0; i < w; i++)
            if (q[i] != key) p[i] = q[i];
    }
}

void sg_blit_key_dither(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                        int dx, int dy, uint16_t key)
{
    if (!s || !s->px || !clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    for (int j = 0; j < h; j++) {
        if ((dy + j) & 1) continue;
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint16_t *q = s->px + (long)(sy + j) * s->stride + sx;
        for (int i = dx & 1; i < w; i += 2)
            if (q[i] != key) p[i] = q[i];
    }
}

void sg_mask(SgSurf *d, const uint8_t *m, int mw, int mh, int x, int y, uint16_t c, int alpha)
{
    if (!m || alpha <= 0) return;
    if (alpha > 32) alpha = 32;
    int sx = 0, sy = 0, w = mw, h = mh, dx = x, dy = y;
    if (!clip_src(d, mw, mh, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    uint32_t s = spread565(c);
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint8_t *q = m + (long)(sy + j) * mw + sx;
        for (int i = 0; i < w; i++) {
            uint32_t a = ((uint32_t)q[i] * (uint32_t)alpha + 127u) / 255u;
            if (a) p[i] = blend565(p[i], s, a);
        }
    }
}
