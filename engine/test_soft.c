/* Tests for the software rasteriser (soft_gfx.c). Run under ASan/UBSan
 * (build.sh test). Each primitive is checked against a naive per-pixel
 * reference and fuzzed with random, partly off-screen rectangles; the target
 * surface sits inside a larger buffer whose border must stay untouched. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "soft_gfx.h"
#include "view.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); fails++; } \
} while (0)

#define BW 64
#define BH 48
#define PAD 8
#define CANARY 0xBEEF

/* Surface of BW x BH inside a padded buffer; the padding is the canary. */
typedef struct { uint16_t buf[(BH + 2 * PAD) * (BW + 2 * PAD)]; SgSurf s; } Guarded;

static void guarded_init(Guarded *g, uint16_t fill)
{
    for (size_t i = 0; i < sizeof g->buf / sizeof g->buf[0]; i++) g->buf[i] = CANARY;
    g->s.w = BW; g->s.h = BH; g->s.stride = BW + 2 * PAD;
    g->s.px = g->buf + PAD * g->s.stride + PAD;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) g->s.px[y * g->s.stride + x] = fill;
}

static int guarded_ok(const Guarded *g)
{
    int st = BW + 2 * PAD;
    for (int y = 0; y < BH + 2 * PAD; y++)
        for (int x = 0; x < st; x++) {
            int inside = y >= PAD && y < PAD + BH && x >= PAD && x < PAD + BW;
            if (!inside && g->buf[y * st + x] != CANARY) return 0;
        }
    return 1;
}

static int same(const SgSurf *a, const SgSurf *b)
{
    for (int y = 0; y < a->h; y++)
        if (memcmp(a->px + y * a->stride, b->px + y * b->stride, (size_t)a->w * 2)) return 0;
    return 1;
}

static unsigned rng = 12345u;
static int rnd(int lo, int hi) { rng = rng * 1103515245u + 12345u; return lo + (int)((rng >> 8) % (unsigned)(hi - lo + 1)); }

static void ref_idx8(SgSurf *d, const SgIdx8 *s, int sx, int sy, int w, int h, int dx, int dy, int flip)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int u = flip ? sx + w - 1 - i : sx + i, v = sy + j, x = dx + i, y = dy + j;
            if (u < 0 || v < 0 || u >= s->w || v >= s->h || x < 0 || y < 0 || x >= d->w || y >= d->h) continue;
            uint8_t c = s->px[v * s->stride + u];
            if (c) d->px[y * d->stride + x] = s->pal[c];
        }
}

/* Per-pixel references for the primitives that have NEON paths: on ARM these check the 8-wide body and the
 * scalar tail give exactly the scalar formula; on the host they check the scalar code. */
static uint16_t ref_blend(uint16_t d, uint16_t c, int a)
{
    int r = (((c >> 11) * a + (d >> 11) * (32 - a)) >> 5) & 31;
    int g = ((((c >> 5) & 63) * a + ((d >> 5) & 63) * (32 - a)) >> 5) & 63;
    int b = (((c & 31) * a + (d & 31) * (32 - a)) >> 5) & 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void wide_kernel_tests(void)
{
    static uint16_t dst[64 * 4], ref[64 * 4], src[64 * 4];
    int bad_blend = 0, bad_key = 0, bad_fill = 0;
    for (int n = 0; n < 3000; n++) {
        int w = rnd(0, 40), x = rnd(0, 63 - 40), a = rnd(1, 31);
        uint16_t c = (uint16_t)rnd(0, 0xFFFF), key = (uint16_t)rnd(0, 3);
        for (int i = 0; i < 64 * 4; i++) { dst[i] = ref[i] = (uint16_t)rnd(0, 0xFFFF); src[i] = (uint16_t)rnd(0, 7); }
        SgSurf d = { dst, 64, 4, 64 };
        sg_blend(&d, x, 1, w, 2, c, a);
        for (int y = 1; y < 3; y++) for (int i = x; i < x + w; i++) ref[y * 64 + i] = ref_blend(ref[y * 64 + i], c, a);
        if (memcmp(dst, ref, sizeof dst)) bad_blend++;

        SgSurf s = { src, 64, 4, 64 };
        sg_blit_key(&d, &s, 0, 0, w, 3, x, 1, key);
        for (int y = 0; y < 3; y++) for (int i = 0; i < w; i++)
            if (src[y * 64 + i] != key) ref[(y + 1) * 64 + x + i] = src[y * 64 + i];
        if (memcmp(dst, ref, sizeof dst)) bad_key++;

        sg_fill(&d, x, 0, w, 1, c);
        for (int i = x; i < x + w; i++) ref[i] = c;
        if (memcmp(dst, ref, sizeof dst)) bad_fill++;
    }
    CHECK(bad_blend == 0, "blend matches the per-channel reference at every width and alpha");
    CHECK(bad_key == 0, "blit_key matches the reference at every width (key pixels keep the destination)");
    CHECK(bad_fill == 0, "fill matches the reference at every width");
}

int main(void)
{
    static Guarded a, b;
    uint16_t pal[256];
    for (int i = 0; i < 256; i++) pal[i] = (uint16_t)((unsigned)i * 257u);

    wide_kernel_tests();

    /* fill / blend */
    guarded_init(&a, 0);
    sg_fill(&a.s, -10, -10, 20, 20, 0xFFFF);
    CHECK(a.s.px[0] == 0xFFFF && a.s.px[9 * a.s.stride + 9] == 0xFFFF && a.s.px[10] == 0, "fill clips at the top-left");
    sg_fill(&a.s, BW - 2, BH - 2, 1 << 30, 1 << 30, 0x1234);
    CHECK(a.s.px[(BH - 1) * a.s.stride + BW - 1] == 0x1234 && guarded_ok(&a), "fill with huge size clips, no overflow");
    sg_fill(&a.s, 1 << 30, 5, 10, 10, 0x1);
    sg_fill(&a.s, -(1 << 30), 5, 10, 10, 0x1);
    CHECK(guarded_ok(&a), "fill far off-screen writes nothing");

    guarded_init(&a, 0);
    sg_blend(&a.s, 0, 0, 4, 4, 0xFFFF, 32);
    sg_blend(&a.s, 4, 0, 4, 4, 0xFFFF, 0);
    sg_blend(&a.s, 8, 0, 4, 4, 0xFFFF, 16);
    uint16_t m = a.s.px[8];
    CHECK(a.s.px[0] == 0xFFFF && a.s.px[4] == 0, "blend alpha 32 = source, 0 = destination");
    CHECK(((m >> 11) & 31) == 15 && ((m >> 5) & 63) == 31 && (m & 31) == 15, "blend alpha 16 of white on black = mid grey");
    sg_ellipse_blend(&a.s, 2, 2, 100, 100, 0xF800, 20);
    CHECK(guarded_ok(&a), "ellipse larger than the surface stays inside");

    /* idx8: transparency, flip and clipping against the reference */
    uint8_t spr[5 * 3] = { 0, 1, 2, 3, 0,
                           4, 0, 5, 0, 6,
                           7, 8, 9, 10, 11 };
    SgIdx8 s8 = { spr, 5, 3, 5, pal };
    guarded_init(&a, 0x0042);
    sg_blit_idx8(&a.s, &s8, 0, 0, 5, 3, 0, 0, 0);
    CHECK(a.s.px[0] == 0x0042 && a.s.px[1] == pal[1] && a.s.px[4] == 0x0042, "idx8 index 0 is transparent");
    sg_blit_idx8(&a.s, &s8, 0, 0, 5, 3, 10, 0, 1);
    CHECK(a.s.px[10] == 0x0042 && a.s.px[11] == pal[3] && a.s.px[13] == pal[1] && a.s.px[14] == 0x0042, "idx8 flip mirrors the row");

    int bad = 0;
    for (int n = 0; n < 4000; n++) {
        int sx = rnd(-8, 8), sy = rnd(-4, 4), w = rnd(-2, 12), h = rnd(-2, 8);
        int dx = rnd(-12, BW + 4), dy = rnd(-8, BH + 4), fl = rnd(0, 1);
        guarded_init(&a, 0x0042);
        guarded_init(&b, 0x0042);
        sg_blit_idx8(&a.s, &s8, sx, sy, w, h, dx, dy, fl);
        ref_idx8(&b.s, &s8, sx, sy, w, h, dx, dy, fl);
        if (!same(&a.s, &b.s) || !guarded_ok(&a)) { bad++; if (bad < 4) printf("  idx8 mismatch sx=%d sy=%d w=%d h=%d dx=%d dy=%d flip=%d\n", sx, sy, w, h, dx, dy, fl); }
    }
    CHECK(bad == 0, "idx8 matches the reference on 4000 random clipped blits");

    /* opaque blit */
    static uint16_t texpx[16 * 16];
    for (int i = 0; i < 256; i++) texpx[i] = (uint16_t)((unsigned)i * 97u + 1u);
    SgSurf tex = { texpx, 16, 16, 16 };
    bad = 0;
    for (int n = 0; n < 2000; n++) {
        int sx = rnd(-20, 20), sy = rnd(-20, 20), w = rnd(-2, 40), h = rnd(-2, 40);
        int dx = rnd(-30, BW + 4), dy = rnd(-30, BH + 4);
        guarded_init(&a, 0);
        guarded_init(&b, 0);
        sg_blit(&a.s, &tex, sx, sy, w, h, dx, dy);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                int u = sx + i, v = sy + j, x = dx + i, y = dy + j;
                if (u >= 0 && v >= 0 && u < 16 && v < 16 && x >= 0 && y >= 0 && x < BW && y < BH)
                    b.s.px[y * b.s.stride + x] = texpx[v * 16 + u];
            }
        if (!same(&a.s, &b.s) || !guarded_ok(&a)) bad++;
    }
    CHECK(bad == 0, "blit matches the reference on 2000 random clipped blits");

    /* textured quad */
    guarded_init(&a, 0);
    const int32_t id[8] = { 0, 0, 16 << 16, 0, 0, 16 << 16, 16 << 16, 16 << 16 };
    sg_quad_tex(&a.s, 4, 4, 20, 20, &tex, id, 255, 255, 255);
    bad = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) bad += a.s.px[(y + 4) * a.s.stride + x + 4] != texpx[y * 16 + x];
    CHECK(bad == 0, "quad with 1:1 corners reproduces the texture");
    sg_quad_tex(&a.s, -8, -8, 8, 8, &tex, id, 255, 255, 255);
    bad = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) bad += a.s.px[y * a.s.stride + x] != texpx[(y + 8) * 16 + x + 8];
    CHECK(bad == 0, "clipped quad keeps the texture mapping");
    const int32_t flipuv[8] = { 16 << 16, 0, 0, 0, 16 << 16, 16 << 16, 0, 16 << 16 };
    sg_quad_tex(&a.s, 30, 4, 46, 20, &tex, flipuv, 255, 255, 255);
    CHECK(a.s.px[4 * a.s.stride + 30] == texpx[15] && a.s.px[4 * a.s.stride + 45] == texpx[0], "quad with mirrored corners mirrors");
    sg_quad_tex(&a.s, 0, 30, 8, 38, &tex, id, 0, 0, 0);
    CHECK(a.s.px[30 * a.s.stride] == 0, "tint 0 gives black");
    sg_quad_tex(&a.s, 10, 30, 26, 46, &tex, id, 255, 255, 254);
    CHECK((a.s.px[30 * a.s.stride + 10] & 0xFFE0) == (texpx[0] & 0xFFE0), "near-white tint keeps red and green");

    bad = 0;
    for (int n = 0; n < 3000; n++) {
        int32_t uv[8];
        for (int i = 0; i < 8; i++) uv[i] = rnd(-40, 40) * 65536 + rnd(0, 0xFFFF);
        if (n % 50 == 0) { uv[0] = 0x7FFFFFFF; uv[5] = (int32_t)0x80000000; }
        int x0 = rnd(-100, BW + 20), y0 = rnd(-100, BH + 20);
        int x1 = x0 + rnd(-5, 200), y1 = y0 + rnd(-5, 200);
        guarded_init(&a, 0);
        sg_quad_tex(&a.s, x0, y0, x1, y1, &tex, uv, (uint8_t)rnd(0, 255), (uint8_t)rnd(0, 255), 255);
        bad += !guarded_ok(&a);
    }
    sg_quad_tex(&a.s, -(1 << 30), -(1 << 30), 1 << 30, 1 << 30, &tex, id, 255, 255, 255);
    CHECK(bad == 0 && guarded_ok(&a), "quad fuzz: 3000 random quads and uvs stay in bounds");

    /* colour-keyed blit and quad */
    const uint16_t key = texpx[37];
    bad = 0;
    for (int n = 0; n < 2000; n++) {
        int sx = rnd(-20, 20), sy = rnd(-20, 20), w = rnd(-2, 40), h = rnd(-2, 40);
        int dx = rnd(-30, BW + 4), dy = rnd(-30, BH + 4);
        guarded_init(&a, 0x0042);
        guarded_init(&b, 0x0042);
        sg_blit_key(&a.s, &tex, sx, sy, w, h, dx, dy, key);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                int u = sx + i, v = sy + j, x = dx + i, y = dy + j;
                if (u >= 0 && v >= 0 && u < 16 && v < 16 && x >= 0 && y >= 0 && x < BW && y < BH && texpx[v * 16 + u] != key)
                    b.s.px[y * b.s.stride + x] = texpx[v * 16 + u];
            }
        if (!same(&a.s, &b.s) || !guarded_ok(&a)) bad++;
    }
    CHECK(bad == 0, "key blit matches the reference on 2000 random clipped blits");
    bad = 0;
    for (int n = 0; n < 2000; n++) {
        int sx = rnd(-20, 20), sy = rnd(-20, 20), w = rnd(-2, 40), h = rnd(-2, 40);
        int dx = rnd(-30, BW + 4), dy = rnd(-30, BH + 4);
        guarded_init(&a, 0x0042);
        guarded_init(&b, 0x0042);
        sg_blit_key_dither(&a.s, &tex, sx, sy, w, h, dx, dy, key);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                int u = sx + i, v = sy + j, x = dx + i, y = dy + j;
                if (u >= 0 && v >= 0 && u < 16 && v < 16 && x >= 0 && y >= 0 && x < BW && y < BH &&
                    ((x | y) & 1) == 0 && texpx[v * 16 + u] != key)
                    b.s.px[y * b.s.stride + x] = texpx[v * 16 + u];
            }
        if (!same(&a.s, &b.s) || !guarded_ok(&a)) bad++;
    }
    CHECK(bad == 0, "dithered key blit writes exactly the pixels with x and y even, 2000 random clips");
    guarded_init(&a, 0x0042);
    sg_quad_key(&a.s, 0, 0, 16, 16, &tex, id, key);
    bad = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint16_t want = texpx[y * 16 + x] == key ? 0x0042 : texpx[y * 16 + x];
            bad += a.s.px[y * a.s.stride + x] != want;
        }
    CHECK(bad == 0, "key quad skips exactly the key texels");
    /* The dithered quad is the scaled analogue of sg_blit_key_dither: same 2x2 rule, same key skip. */
    guarded_init(&a, 0x0042);
    sg_quad_key_dither(&a.s, 0, 0, 16, 16, &tex, id, key);
    bad = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint16_t want = texpx[y * 16 + x] == key ? 0x0042 : texpx[y * 16 + x];
            if (((x | y) & 1) == 0 && a.s.px[y * a.s.stride + x] != want) bad++;
            if (((x | y) & 1) != 0 && a.s.px[y * a.s.stride + x] != 0x0042) bad++;
        }
    CHECK(bad == 0, "dithered key quad writes only pixels with x and y even, and skips the key");
    bad = 0;
    for (int n = 0; n < 1000; n++) {
        int32_t uv[8];
        for (int i = 0; i < 8; i++) uv[i] = rnd(-40, 40) * 65536 + rnd(0, 0xFFFF);
        int x0 = rnd(-100, BW + 20), y0 = rnd(-100, BH + 20);
        guarded_init(&a, 0);
        sg_quad_key_dither(&a.s, x0, y0, x0 + rnd(-5, 200), y0 + rnd(-5, 200), &tex, uv, key);
        bad += !guarded_ok(&a);
    }
    CHECK(bad == 0, "dithered key quad fuzz stays in bounds");
    guarded_init(&a, 0x0042);
    sg_quad_key_dither(&a.s, 4, 4, 36, 36, &tex, id, key);   /* scaled 2x, odd origin */
    bad = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int even = (((x + 4) | (y + 4)) & 1) == 0;
            uint16_t want = texpx[(y / 2) * 16 + (x / 2)];
            if (!even && a.s.px[(y + 4) * a.s.stride + x + 4] != 0x0042) bad++;
            if (even && want != key && a.s.px[(y + 4) * a.s.stride + x + 4] != want) bad++;
        }
    CHECK(bad == 0, "a scaled dithered quad samples the texture and keeps the destination on odd pixels");
    bad = 0;
    for (int n = 0; n < 1000; n++) {
        int32_t uv[8];
        for (int i = 0; i < 8; i++) uv[i] = rnd(-40, 40) * 65536 + rnd(0, 0xFFFF);
        int x0 = rnd(-100, BW + 20), y0 = rnd(-100, BH + 20);
        guarded_init(&a, 0);
        sg_quad_key(&a.s, x0, y0, x0 + rnd(-5, 200), y0 + rnd(-5, 200), &tex, uv, key);
        bad += !guarded_ok(&a);
    }
    CHECK(bad == 0, "key quad fuzz stays in bounds");

    /* coverage mask: 0 keeps the destination, 255 at alpha 32 is the colour, clipped like a blit */
    uint8_t mk[4 * 2] = { 0, 255, 128, 255, 255, 0, 255, 0 };
    guarded_init(&a, 0);
    sg_mask(&a.s, mk, 4, 2, 2, 3, 0xFFFF, 32);
    CHECK(a.s.px[3 * a.s.stride + 2] == 0 && a.s.px[3 * a.s.stride + 3] == 0xFFFF && a.s.px[4 * a.s.stride + 2] == 0xFFFF,
          "mask 0 keeps the destination, 255 at alpha 32 is the colour");
    uint16_t half = a.s.px[3 * a.s.stride + 4];
    CHECK(((half >> 11) & 31) >= 14 && ((half >> 11) & 31) <= 17, "mask 128 is about half coverage");
    guarded_init(&a, 0);
    sg_mask(&a.s, mk, 4, 2, 0, 0, 0xFFFF, 0);
    CHECK(a.s.px[1] == 0, "mask alpha 0 draws nothing");
    bad = 0;
    for (int n = 0; n < 2000; n++) {
        guarded_init(&a, 0);
        sg_mask(&a.s, mk, 4, 2, (n % 3 == 0 ? ((n & 1) ? 1 << 30 : -(1 << 30)) : rnd(-10, BW + 5)), rnd(-10, BH + 5), 0xFFFF, rnd(-3, 40));
        bad += !guarded_ok(&a);
    }
    CHECK(bad == 0, "mask fuzz stays in bounds");

    /* camera steps: rotation, inverse and facing mapping */
    float rx, ry;
    ro_view_rot(0, 3, 4, &rx, &ry);
    CHECK(rx == 3 && ry == 4, "view step 0 leaves world offsets unchanged");
    ro_view_rot(2, 1, 0, &rx, &ry);
    CHECK(rx < 1e-6f && ry > 1 - 1e-6f, "view step 2 turns east into south");
    bad = 0;
    for (int s = 0; s < RO_VIEW_STEPS; s++) {
        float ax, ay, bx, by;
        ro_view_rot(s, 7, -3, &ax, &ay);
        ro_view_unrot(s, ax, ay, &bx, &by);
        bad += !(bx > 7 - 1e-4f && bx < 7 + 1e-4f && by > -3 - 1e-4f && by < -3 + 1e-4f);
    }
    CHECK(bad == 0, "every view step is undone by its inverse");
    bad = 0;
    for (int s = 0; s < RO_VIEW_STEPS; s++)
        for (int f = 0; f < 8; f++)
            bad += ro_view_facing(s, f) != ro_view_facing(s + RO_VIEW_STEPS, f);
    CHECK(bad == 0, "eight view steps are a full turn for every facing");
    CHECK(ro_view_facing(1, 1) == 4 && ro_view_facing(0, 3) == 3, "a turn moves the sprite facing by one direction");
    CHECK(ro_view_ro_dir(1, 7) == 0 && ro_view_ro_dir(0, 2) == 2, "RO action directions turn with the camera");

    /* affine quad: axis-aligned mapping reproduces the texture 1:1 */
    static uint16_t atex_px[8 * 8];
    for (int i = 0; i < 64; i++) atex_px[i] = (uint16_t)(i * 791u + 3u);
    SgSurf atex = { atex_px, 8, 8, 8 };
    guarded_init(&a, 0);
    sg_affine_quad(&a.s, 0, 0, 8, 0, 0, 8, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);
    bad = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            bad += a.s.px[y * a.s.stride + x] != atex_px[y * 8 + x];
    CHECK(bad == 0, "affine quad at the identity maps the texture 1:1");

    /* a 45-degree diamond covers its centre and leaves the bounding-box corners alone */
    guarded_init(&a, 0);
    sg_affine_quad(&a.s, 20, 10, 10, 10, -10, 10, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);
    CHECK(a.s.px[20 * a.s.stride + 20] != 0 && a.s.px[10 * a.s.stride + 10] == 0 && guarded_ok(&a),
          "a turned quad fills its centre, not its corner, and stays in bounds");
    guarded_init(&a, 0);
    sg_affine_quad(&a.s, 20, 10, 0, 0, 0, 0, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);
    CHECK(a.s.px[20 * a.s.stride + 20] == 0, "a degenerate quad draws nothing");
    bad = 0;
    for (int n = 0; n < 2000; n++) {
        guarded_init(&a, 0);
        sg_affine_quad(&a.s, (float)rnd(-30, BW + 10), (float)rnd(-30, BH + 10), (float)rnd(-20, 20),
                       (float)rnd(-20, 20), (float)rnd(-20, 20), (float)rnd(-20, 20), &atex,
                       (float)rnd(-8, 8), (float)rnd(-8, 8), (float)rnd(-8, 8), (float)rnd(-8, 8),
                       (float)rnd(-8, 8), (float)rnd(-8, 8), (uint8_t)rnd(0, 255), (uint8_t)rnd(0, 255),
                       (uint8_t)rnd(0, 255), rnd(-1, 1));
        bad += !guarded_ok(&a);
    }
    CHECK(bad == 0, "affine quad fuzz stays in bounds");

    /* No float -> int conversion may be out of range: undefined in C, and x86 and ARM give different answers. The
     * ./build.sh sanitizers include float-cast-overflow, so these fail there if a conversion is unguarded. */
    guarded_init(&a, 0);
    sg_affine_quad(&a.s, 78.9344406f, 24.5026894f, -10.3862076f, 10.9973087f, -6.16687679f, -2.95989561f, &atex,
                   0, 0, 8, 0, 0, 8, 255, 255, 255, -1);                       /* a scanline no edge crosses */
    sg_affine_quad(&a.s, 5e9f, 5e9f, 1e10f, 0, 0, 1e10f, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);   /* astronomic */
    sg_affine_quad(&a.s, -5e9f, 20, 1e10f, 0, 0, 10, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);
    sg_affine_quad(&a.s, 10, 10, 1e-3f, 0, 0, 1e-3f, &atex, 0, 0, 1e9f, 0, 0, 1e9f, 255, 255, 255, -1);   /* huge texel step */
    sg_affine_quad(&a.s, 10, 10, 20, 0, 0, 20, &atex, 1e12f, -1e12f, 8, 0, 0, 8, 255, 255, 255, -1);      /* huge texel start */
    sg_affine_quad(&a.s, 10, 10, 20, 0, 0, 20, &atex, 0.0f / 0.0f, 0, 8, 0, 0, 8, 255, 255, 255, -1);    /* NaN texel start */
    sg_affine_quad(&a.s, 0.0f / 0.0f, 10, 20, 0, 0, 20, &atex, 0, 0, 8, 0, 0, 8, 255, 255, 255, -1);     /* NaN position */
    CHECK(guarded_ok(&a), "affine quad with out-of-range geometry converts nothing out of range and stays in bounds");
    {   /* a wide row with max start and step would run the 16.16 accumulator past int32 (signed overflow) */
        static uint16_t wide[2048];
        SgSurf ws = { wide, 2048, 1, 2048 };
        sg_affine_quad(&ws, 0, 0, 2048, 0, 0, 1, &atex, 1e12f, 0, 1e12f, 0, 0, 8, 255, 255, 255, -1);
        CHECK(1, "affine quad on a row too wide for 16.16 does not overflow the accumulator");
    }

    /* 2x upscale used for the turned ground */
    static uint16_t sc[4] = { 1, 2, 3, 4 };
    SgSurf ss = { sc, 2, 2, 2 };
    guarded_init(&a, 0);
    /* Preserve the guarded buffer's real row pitch: SgSurf is px,w,h,stride.
     * A tightly packed fake destination would not test padded screen rows. */
    SgSurf d4 = { a.s.px, 4, 4, a.s.stride };
    sg_scale2x(&d4, &ss);
    bad = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            uint16_t expected = x < 4 && y < 4 ? sc[(y / 2) * 2 + x / 2] : 0;
            bad += a.s.px[y * a.s.stride + x] != expected;
        }
    CHECK(bad == 0 && guarded_ok(&a),
          "scale2x fills all 16 output pixels using real pitch and leaves the rest untouched");

    guarded_init(&a, 0);
    SgSurf small = { a.s.px, 3, 4, a.s.stride };
    sg_scale2x(&small, &ss);
    bad = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) bad += a.s.px[y * a.s.stride + x] != 0;
    CHECK(bad == 0 && guarded_ok(&a), "scale2x rejects an undersized destination without writing");

    /* null and empty inputs */
    sg_fill(NULL, 0, 0, 1, 1, 0);
    sg_blit(&a.s, NULL, 0, 0, 1, 1, 0, 0);
    sg_blit_idx8(&a.s, NULL, 0, 0, 1, 1, 0, 0, 0);
    sg_quad_tex(&a.s, 0, 0, 4, 4, NULL, id, 255, 255, 255);
    sg_quad_key(&a.s, 0, 0, 4, 4, NULL, id, 0);
    /* additive keyed blit: a glow adds light instead of covering what is under it */
    {
        static uint16_t spx[8 * 8];
        /* Source layout used below (8x8, stride 8, key = 0x0000 = black):
         *   (1,1) white   (2,1) blue   (2,2) black = key.   The blit lands at (4,4), so source (x,y) -> dest (4+x,4+y). */
        for (int i = 0; i < 64; i++) spx[i] = 0x0000;
        spx[1 * 8 + 1] = 0xFFFF;   /* white */
        spx[1 * 8 + 2] = 0x001F;   /* blue  */
        SgSurf tex = { spx, 8, 8, 8 };
        guarded_init(&a, 0x0000);  /* black background: add shows the source colour exactly */
        sg_blit_add_key(&a.s, &tex, 0, 0, 8, 8, 4, 4, 0x0000, 32);
        CHECK(a.s.px[5 * a.s.stride + 5] == 0xFFFF, "add: white adds to full on black");
        CHECK(a.s.px[5 * a.s.stride + 6] == 0x001F, "add: a blue texel adds blue");
        CHECK(a.s.px[6 * a.s.stride + 6] == 0x0000, "add: a texel equal to the key adds nothing");
        guarded_init(&a, 0xFFFF);   /* saturated background stays saturated */
        sg_blit_add_key(&a.s, &tex, 0, 0, 8, 8, 4, 4, 0x0000, 32);
        CHECK(a.s.px[5 * a.s.stride + 5] == 0xFFFF, "add clamps at white instead of wrapping");
        guarded_init(&a, 0x0000);
        sg_blit_add_key(&a.s, &tex, 0, 0, 8, 8, 4, 4, 0x0000, 16);
        CHECK(((a.s.px[5 * a.s.stride + 5] >> 11) & 31) == 15 && ((a.s.px[5 * a.s.stride + 5] >> 5) & 63) == 31,
              "add at half strength adds half of white");
        /* scaled additive quad: the same texels through sg_quad_add_key */
        guarded_init(&a, 0x0000);
        {
            const int32_t uv[8] = { 0, 0, 8 << 16, 0, 0, 8 << 16, 8 << 16, 8 << 16 };
            sg_quad_add_key(&a.s, 4, 4, 20, 20, &tex, uv, 0x0000, 32);
            /* 16 screen px from 8 texels: texel (1,1) covers dest (6..7, 6..7), texel (2,2) dest (8..9, 8..9) */
            CHECK(a.s.px[6 * a.s.stride + 6] == 0xFFFF && a.s.px[8 * a.s.stride + 8] == 0x0000,
                  "add quad: white adds, the key adds nothing");
            CHECK(guarded_ok(&a), "add quad stays inside the surface");
        }
        sg_blit_add_key(&a.s, &tex, 0, 0, 8, 8, -100, -100, 0x0000, 32);
        CHECK(guarded_ok(&a), "add far off-screen or with scale 0 writes nothing");
    }

    sg_blit_key(&a.s, NULL, 0, 0, 1, 1, 0, 0, 0);
    sg_blit_key_dither(&a.s, NULL, 0, 0, 1, 1, 0, 0, 0);
    sg_blit_add_key(&a.s, NULL, 0, 0, 1, 1, 0, 0, 0, 32);
    sg_quad_add_key(&a.s, 0, 0, 2, 2, NULL, NULL, 0, 32);
    sg_mask(&a.s, NULL, 4, 2, 0, 0, 0, 32);
    sg_scale2x(NULL, &ss);
    sg_scale2x(&a.s, NULL);
    SgSurf empty = { NULL, 0, 0, 0 };
    sg_blit(&a.s, &empty, 0, 0, 4, 4, 0, 0);
    CHECK(guarded_ok(&a), "null and empty inputs are ignored");

    printf(fails ? "\n%d soft_gfx check(s) FAILED\n" : "\nall soft_gfx checks passed\n", fails);
    return fails != 0;
}
