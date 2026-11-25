/* Software 2D rasteriser, RGB565. See soft_gfx.h. */
#include "soft_gfx.h"

#include <math.h>
#include <string.h>

#if defined(__ARM_NEON)
#include <arm_neon.h>
/* NEON paths (ARM build: -mfpu=neon-vfpv4) handle 8 pixels per step and give exactly the scalar result;
 * test_soft.c checks them against a per-pixel reference under qemu-arm (build.sh armtest). */

/* 8 pixels of blend565: per channel (s*a + d*(32-a)) >> 5, the same integer formula as the spread version. */
static inline uint16x8_t blend565_x8(uint16x8_t d, uint16x8_t sr, uint16x8_t sg, uint16x8_t sb,
                                     uint16x8_t a, uint16x8_t ia)
{
    uint16x8_t dr = vshrq_n_u16(d, 11);
    uint16x8_t dg = vandq_u16(vshrq_n_u16(d, 5), vdupq_n_u16(63));
    uint16x8_t db = vandq_u16(d, vdupq_n_u16(31));
    uint16x8_t r = vshrq_n_u16(vmlaq_u16(vmulq_u16(sr, a), dr, ia), 5);
    uint16x8_t g = vshrq_n_u16(vmlaq_u16(vmulq_u16(sg, a), dg, ia), 5);
    uint16x8_t b = vshrq_n_u16(vmlaq_u16(vmulq_u16(sb, a), db, ia), 5);
    return vorrq_u16(vorrq_u16(vshlq_n_u16(r, 11), vshlq_n_u16(g, 5)), b);
}
#endif

/* 565 blend with a 0..32 weight: spread the pixel to 0x07E0F81F so the three
 * channels can be multiplied in one 32-bit operation without overlapping. */
static inline uint16_t blend565(uint16_t d, uint32_t s_spread, uint32_t a)
{
    uint32_t dd = ((uint32_t)d | ((uint32_t)d << 16)) & 0x07E0F81Fu;
    uint32_t r = ((s_spread * a + dd * (32u - a)) >> 5) & 0x07E0F81Fu;
    return (uint16_t)(r | (r >> 16));
}

/* dest + src*scale (scale 0..32), per channel, clamped. Used by sg_blit_add_key / sg_quad_add_key. */
static inline uint16_t add565(uint16_t d, uint16_t c, uint32_t scale)
{
    uint32_t r = (uint32_t)((d >> 11) & 31) + ((((uint32_t)(c >> 11) & 31) * scale) >> 5);
    uint32_t g = (uint32_t)((d >> 5) & 63) + ((((uint32_t)(c >> 5) & 63) * scale) >> 5);
    uint32_t b = (uint32_t)(d & 31) + ((((uint32_t)c & 31) * scale) >> 5);
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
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
        int i = 0;
#if defined(__ARM_NEON)
        uint16x8_t cv = vdupq_n_u16(c);
        for (; i + 8 <= w; i += 8) vst1q_u16(p + i, cv);
#endif
        for (; i < w; i++) p[i] = c;
    }
}

void sg_blend(SgSurf *d, int x, int y, int w, int h, uint16_t c, int alpha)
{
    if (alpha <= 0) return;
    if (alpha >= 32) { sg_fill(d, x, y, w, h, c); return; }
    if (!clip_dst(d, &x, &y, &w, &h)) return;
    uint32_t s = spread565(c);
#if defined(__ARM_NEON)
    uint16x8_t sr = vdupq_n_u16((uint16_t)(c >> 11)), sg = vdupq_n_u16((uint16_t)((c >> 5) & 63));
    uint16x8_t sb = vdupq_n_u16((uint16_t)(c & 31));
    uint16x8_t av = vdupq_n_u16((uint16_t)alpha), iav = vdupq_n_u16((uint16_t)(32 - alpha));
#endif
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(y + j) * d->stride + x;
        int i = 0;
#if defined(__ARM_NEON)
        for (; i + 8 <= w; i += 8) vst1q_u16(p + i, blend565_x8(vld1q_u16(p + i), sr, sg, sb, av, iav));
#endif
        for (; i < w; i++) p[i] = blend565(p[i], s, (uint32_t)alpha);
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
                      const int32_t uv_in[8], uint8_t tr, uint8_t tg, uint8_t tb, int key, int dither)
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
        /* Dither keeps only destination pixels whose x and y are both even (the sg_blit_key_dither rule), so the
         * source shows at quarter density and the player underneath stays visible. */
        if (dither && ((cy + j) & 1)) { lu += dlu; lv += dlv; ru += dru; rv += drv; continue; }
        int32_t du = (int32_t)((ru - lu) / W), dv = (int32_t)((rv - lv) / W);
        int32_t u = (int32_t)(lu + du / 2 + du * col0), v = (int32_t)(lv + dv / 2 + dv * col0);
        uint16_t *p = d->px + (long)(cy + j) * d->stride + cx;
        const uint16_t *t = tex->px;
        int ts = tex->stride;
        if (dither) {
            for (int i = 0; i < cw; i++, u += du, v += dv) {
                if ((cx + i) & 1) continue;
                uint16_t c = t[(v >> 16) * ts + (u >> 16)];
                if (key < 0 || c != key) p[i] = c;
            }
        } else if (key >= 0) {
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

/* sg_quad_add_key's body: the same nearest-sampled mapping as quad_impl, but each texel brightens the destination
 * (add565) instead of replacing it. Kept separate so the hot opaque/keyed path keeps its tight loops. */
static void quad_impl_add(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                          const int32_t uv_in[8], int key, int scale)
{
    if (!tex || !tex->px || tex->w <= 0 || tex->h <= 0 || !uv_in || scale <= 0) return;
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
    int64_t dlu = ((int64_t)uv[4] - uv[0]) / H, dlv = ((int64_t)uv[5] - uv[1]) / H;
    int64_t dru = ((int64_t)uv[6] - uv[2]) / H, drv = ((int64_t)uv[7] - uv[3]) / H;
    int64_t row0 = cy - y0;
    int64_t lu = uv[0] + dlu / 2 + dlu * row0, lv = uv[1] + dlv / 2 + dlv * row0;
    int64_t ru = uv[2] + dru / 2 + dru * row0, rv = uv[3] + drv / 2 + drv * row0;
    int64_t col0 = cx - x0;
    const uint32_t sc = (uint32_t)scale;
    for (int j = 0; j < ch; j++) {
        int32_t du = (int32_t)((ru - lu) / W), dv = (int32_t)((rv - lv) / W);
        int32_t u = (int32_t)(lu + du / 2 + du * col0), v = (int32_t)(lv + dv / 2 + dv * col0);
        uint16_t *p = d->px + (long)(cy + j) * d->stride + cx;
        const uint16_t *t = tex->px;
        int ts = tex->stride;
        for (int i = 0; i < cw; i++, u += du, v += dv) {
            uint16_t c = t[(v >> 16) * ts + (u >> 16)];
            if (c != (uint16_t)key) p[i] = add565(p[i], c, sc);
        }
        lu += dlu; lv += dlv; ru += dru; rv += drv;
    }
}

void sg_quad_tex(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint8_t tr, uint8_t tg, uint8_t tb)
{
    quad_impl(d, x0, y0, x1, y1, tex, uv, tr, tg, tb, -1, 0);
}

void sg_quad_key(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint16_t key)
{
    quad_impl(d, x0, y0, x1, y1, tex, uv, 255, 255, 255, key, 0);
}

void sg_blit_add_key(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                     int dx, int dy, uint16_t key, int scale)
{
    if (!s || !s->px || scale <= 0) return;
    if (scale > 32) scale = 32;
    if (!clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint16_t *q = s->px + (long)(sy + j) * s->stride + sx;
        for (int i = 0; i < w; i++) {
            uint16_t c = q[i];
            if (c != key) p[i] = add565(p[i], c, (uint32_t)scale);
        }
    }
}

void sg_quad_add_key(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                     const int32_t uv[8], uint16_t key, int scale)
{
    if (scale <= 0) return;
    quad_impl_add(d, x0, y0, x1, y1, tex, uv, key, scale > 32 ? 32 : scale);
}

/* sg_quad_key on the same 2x2 grid as sg_blit_key_dither: for scaled decor in front of the player. */
void sg_quad_key_dither(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                       const int32_t uv[8], uint16_t key)
{
    quad_impl(d, x0, y0, x1, y1, tex, uv, 255, 255, 255, key, 1);
}

/* x where the segment (ax,ay)-(bx,by) crosses the horizontal line y = sy. */
static inline float edge_cross(float ax, float ay, float bx, float by, float sy)
{
    return ax + (sy - ay) * (bx - ax) / (by - ay);
}

/* texel value -> 16.16 fixed point, clamped to +-lim texels. The clamp also maps NaN to 0, so no float->int conversion
 * is ever out of range (undefined in C; x86 and ARM disagree on the result). */
static inline int32_t fx16(float v, float lim)
{
    if (!(v > -lim && v < lim)) v = v >= lim ? lim : v <= -lim ? -lim : 0.0f;
    return (int32_t)(v * 65536.0f);
}

void sg_affine_quad(SgSurf *d, float px, float py,
                    float exx, float exy, float eyx, float eyy,
                    const SgSurf *tex,
                    float u0, float v0, float ux, float vx, float uy, float vy,
                    uint8_t tr, uint8_t tg, uint8_t tb, int key)
{
    if (!d || !d->px || !d->w || !d->h || !tex || !tex->px || tex->w <= 0 || tex->h <= 0) return;
    if (tex->w > 16000 || tex->h > 16000 || d->w > 1024) return;   /* 16.16 range of the inner loop, see dui below */
    float det = exx * eyy - exy * eyx;
    if (!(det > 1e-6f || det < -1e-6f)) return;   /* also rejects NaN */

    const float c1x = px + exx, c1y = py + exy;
    const float c2x = c1x + eyx, c2y = c1y + eyy;
    const float c3x = px + eyx, c3y = py + eyy;
    const float cx[4] = { px, c1x, c2x, c3x }, cy[4] = { py, c1y, c2y, c3y };
    float miny = fminf(fminf(cy[0], cy[1]), fminf(cy[2], cy[3]));
    float maxy = fmaxf(fmaxf(cy[0], cy[1]), fmaxf(cy[2], cy[3]));
    /* Clamp in float before converting: a quad far off screen would otherwise overflow the int conversion (undefined;
     * x86 and ARM disagree on the result). The negated test also rejects NaN. */
    const float fys = ceilf(miny - 0.5f), fye = floorf(maxy - 0.5f);
    if (!(fye >= 0.0f && fys <= (float)(d->h - 1))) return;
    int ys = fys < 0.0f ? 0 : (int)fys;
    int ye = fye > (float)(d->h - 1) ? d->h - 1 : (int)fye;

    /* per-pixel steps of the inverse transform i(x,y), j(x,y) */
    const float di = eyy / det, dj = -exy / det;
    const float duf = di * ux + dj * uy, dvf = di * vx + dj * vy;
    const int tw = tex->w, th = tex->h, ts = tex->stride;
    const uint16_t *tp = tex->px;
    const int plain = tr == 255 && tg == 255 && tb == 255;
    const uint32_t mr = (uint32_t)tr + 1, mg = (uint32_t)tg + 1, mb = (uint32_t)tb + 1;
    const int32_t umaxf = (tw - 1) << 16, vmaxf = (th - 1) << 16;
    /* Start +-16000 texels, step +-16 texels per pixel, row <= 1024 px: |uf| <= 16000 + 16 * 1024 = 32384 texels < 2^15,
     * so uf += dui never overflows int32 (signed overflow is undefined). */
    const int32_t dui = fx16(duf, 16.0f), dvi = fx16(dvf, 16.0f);

    for (int y = ys; y <= ye; y++) {
        const float sy = (float)y + 0.5f;
        float xmin = 1e30f, xmax = -1e30f;
        for (int k = 0; k < 4; k++) {
            int n = (k + 1) & 3;
            if ((cy[k] <= sy && cy[n] > sy) || (cy[n] <= sy && cy[k] > sy)) {
                float x = edge_cross(cx[k], cy[k], cx[n], cy[n], sy);
                if (x < xmin) xmin = x;
                if (x > xmax) xmax = x;
            }
        }
        if (xmin > xmax) continue;   /* no edge crosses this scanline: skip it before converting 1e30 to int (undefined) */
        const float fxa = ceilf(xmin - 0.5f), fxb = floorf(xmax - 0.5f);
        if (!(fxb >= 0.0f && fxa <= (float)(d->w - 1))) continue;   /* clamp in float; also rejects NaN */
        int xa = fxa < 0.0f ? 0 : (int)fxa;
        int xb = fxb > (float)(d->w - 1) ? d->w - 1 : (int)fxb;
        if (xa > xb) continue;

        const float fx = (float)xa + 0.5f - px, fy = sy - py;
        const float i0 = (eyy * fx - eyx * fy) / det;
        const float j0 = (exx * fy - exy * fx) / det;
        /* 16.16 fixed point from here: the inner loop is the device bottleneck (ground cells at a turned view) */
        int32_t uf = fx16(u0 + i0 * ux + j0 * uy, 16000.0f);
        int32_t vf = fx16(v0 + i0 * vx + j0 * vy, 16000.0f);
        uint16_t *out = d->px + (long)y * d->stride + xa;
        if (key >= 0) {
            for (int x = xa; x <= xb; x++, uf += dui, vf += dvi, out++) {
                int32_t cu = uf < 0 ? 0 : uf > umaxf ? umaxf : uf;
                int32_t cv = vf < 0 ? 0 : vf > vmaxf ? vmaxf : vf;
                uint16_t c = tp[(cv >> 16) * ts + (cu >> 16)];
                if (c != (uint16_t)key) *out = c;
            }
        } else if (plain) {
            for (int x = xa; x <= xb; x++, uf += dui, vf += dvi, out++) {
                int32_t cu = uf < 0 ? 0 : uf > umaxf ? umaxf : uf;
                int32_t cv = vf < 0 ? 0 : vf > vmaxf ? vmaxf : vf;
                *out = tp[(cv >> 16) * ts + (cu >> 16)];
            }
        } else {
            for (int x = xa; x <= xb; x++, uf += dui, vf += dvi, out++) {
                int32_t cu = uf < 0 ? 0 : uf > umaxf ? umaxf : uf;
                int32_t cv = vf < 0 ? 0 : vf > vmaxf ? vmaxf : vf;
                uint16_t c = tp[(cv >> 16) * ts + (cu >> 16)];
                uint32_t r = (((c >> 11) & 31) * mr) >> 8;
                uint32_t g = (((c >> 5) & 63) * mg) >> 8;
                uint32_t b = ((c & 31) * mb) >> 8;
                *out = (uint16_t)((r << 11) | (g << 5) | b);
            }
        }
    }
}

void sg_blit_key(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                 int dx, int dy, uint16_t key)
{
    if (!s || !s->px || !clip_src(d, s->w, s->h, &sx, &sy, &w, &h, &dx, &dy, 0)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = d->px + (long)(dy + j) * d->stride + dx;
        const uint16_t *q = s->px + (long)(sy + j) * s->stride + sx;
        int i = 0;
#if defined(__ARM_NEON)
        uint16x8_t kv = vdupq_n_u16(key);
        for (; i + 8 <= w; i += 8) {
            uint16x8_t src = vld1q_u16(q + i);
            uint16x8_t keep = vceqq_u16(src, kv);              /* key pixels keep the destination */
            vst1q_u16(p + i, vbslq_u16(keep, vld1q_u16(p + i), src));
        }
#endif
        for (; i < w; i++)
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

void sg_scale2x(SgSurf *d, const SgSurf *s)
{
    if (!d || !d->px || !s || !s->px || s->w <= 0 || s->h <= 0) return;
    if (d->w < 2 * s->w || d->h < 2 * s->h) return;
    for (int y = 0; y < s->h; y++) {
        const uint16_t *src = s->px + (long)y * s->stride;
        uint16_t *o0 = d->px + (long)(2 * y) * d->stride;
        uint16_t *o1 = o0 + d->stride;
        for (int x = 0; x < s->w; x++) {
            uint16_t c = src[x];
            o0[2 * x] = c; o0[2 * x + 1] = c;
            o1[2 * x] = c; o1[2 * x + 1] = c;
        }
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
