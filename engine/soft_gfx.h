/* Software 2D rasteriser for the Miyoo Mini Plus (no 3D GPU).
 *
 * Draws into an RGB565 surface in system memory; the caller presents it once
 * per frame (on the device through the steward-fu "Miyoo Mini" SDL renderer,
 * which hands the frame to the MI_GFX 2D blitter). No GL, no SDL in here, so
 * it is unit- and fuzz-testable on the host.
 *
 * Every entry point clips against the destination surface and, where a
 * source is involved, against the source rectangle, so any input rectangle
 * (off-screen, negative, huge) is safe. Strides are in pixels. */
#ifndef RO_SOFT_GFX_H
#define RO_SOFT_GFX_H

#include <stdint.h>

typedef struct { uint16_t *px; int w, h, stride; } SgSurf;

/* 8-bit indexed image (RO .spr frames are palettised); index 0 is
 * transparent, pal has 256 RGB565 entries. */
typedef struct { const uint8_t *px; int w, h, stride; const uint16_t *pal; } SgIdx8;

static inline uint16_t sg_rgb(int r, int g, int b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3));
}

/* alpha is 0..32 (0 = keep destination, 32 = source colour). */
void sg_fill(SgSurf *d, int x, int y, int w, int h, uint16_t c);
void sg_blend(SgSurf *d, int x, int y, int w, int h, uint16_t c, int alpha);
void sg_ellipse_blend(SgSurf *d, int cx, int cy, int rx, int ry, uint16_t c, int alpha);

/* Opaque copy of src rect (sx,sy,w,h) to (dx,dy). */
void sg_blit(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h, int dx, int dy);

/* Colour-keyed copy of an indexed rect; flip_x mirrors it horizontally
 * (RO reuses left-facing frames for the right-facing directions). */
void sg_blit_idx8(SgSurf *d, const SgIdx8 *s, int sx, int sy, int w, int h,
                  int dx, int dy, int flip_x);

/* Screen-aligned rect [x0,x1) x [y0,y1) textured from tex with per-corner
 * texel coordinates in 16.16 fixed point (TL, TR, BL, BR as u,v pairs),
 * nearest sampling, multiplied by tint (255,255,255 = unchanged). This is
 * the shape of one converted RO ground cell (.rgnd). Coordinates are
 * clamped to the texture. */
void sg_quad_tex(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint8_t tr, uint8_t tg, uint8_t tb);

/* Same as sg_quad_tex, but texels equal to key are skipped (colour-keyed
 * sprites scaled to the screen). tint is not applied. */
void sg_quad_key(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                 const int32_t uv[8], uint16_t key);

/* Colour-keyed copy of an RGB565 rect (texels equal to key are skipped). */
void sg_blit_key(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                 int dx, int dy, uint16_t key);

/* Additive keyed copy: the destination gets brighter by the source colour (texels equal to key are skipped), so a
 * black texel adds nothing and a white one saturates. This is how RO draws its glow effects (warp beams, magic
 * circles, hit sparks, the level-up aura): the .spr carries the shape in its colour, the sum carries the light.
 * scale is 0..32 and multiplies the source (32 = full strength). */
void sg_blit_add_key(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                     int dx, int dy, uint16_t key, int scale);

/* sg_blit_add_key scaled onto a screen rect, nearest sampling from an arbitrary source rect (uv in 16.16, corners
 * TL, TR, BL, BR like sg_quad_key). The effects are drawn at their .act size, not 1:1. */
void sg_quad_add_key(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                     const int32_t uv[8], uint16_t key, int scale);

/* Arbitrary parallelogram: the point (i,j) in [0,1]^2 maps to
 * (px + i*exx + j*eyx, py + i*exy + j*eyy), textured with the affine map
 * u = u0 + i*ux + j*uy, v = v0 + i*vx + j*vy (texels, nearest sampling),
 * multiplied by tint. key >= 0 skips texels of that colour. Used by the
 * rotated camera, where ground cells are diamonds instead of screen rects. */
void sg_affine_quad(SgSurf *d, float px, float py,
                    float exx, float exy, float eyx, float eyy,
                    const SgSurf *tex,
                    float u0, float v0, float ux, float vx, float uy, float vy,
                    uint8_t tr, uint8_t tg, uint8_t tb, int key);

/* sg_blit_key on a 2x2 grid: only destination pixels with x and y both even are written, so the source shows
 * at quarter density (cheap see-through, e.g. a tree in front of the player: three of four pixels stay visible). */
void sg_blit_key_dither(SgSurf *d, const SgSurf *s, int sx, int sy, int w, int h,
                        int dx, int dy, uint16_t key);

/* sg_quad_key on the same 2x2 grid, for decor drawn scaled. */
void sg_quad_key_dither(SgSurf *d, int x0, int y0, int x1, int y1, const SgSurf *tex,
                       const int32_t uv[8], uint16_t key);

/* Nearest-neighbour 2x upscale: d is 2x the size of s. Used for the turned ground, which is rasterised at
 * half resolution on the device because a full-resolution turned view does not fit the frame budget. */
void sg_scale2x(SgSurf *d, const SgSurf *s);

/* Tint a w x h 8-bit coverage mask (e.g. a rendered glyph run) with colour c
 * at the given alpha (0..32) at (x,y). */
void sg_mask(SgSurf *d, const uint8_t *m, int mw, int mh, int x, int y, uint16_t c, int alpha);

#endif
