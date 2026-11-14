/* M1b device benchmark — software 2D path (no GL, no SwiftShader).
 *
 * Build note: this file includes "soft_gfx.h" by bare name, so it needs
 * -Iengine (build.sh's bench() passes it, and tools/gen_compile_commands.sh
 * emits the same flags for editors). Without that include path the file looks
 * like a wall of unknown-type errors.
 *
 * Frames are drawn on the CPU into a 640x480 RGB565 buffer (engine/soft_gfx.c)
 * and presented through SDL_Renderer. On the device we pick the steward-fu
 * "Miyoo Mini" render driver: SDL_UpdateTexture hands it our buffer,
 * SDL_RenderCopy copies it to DMA memory and the MI_GFX 2D blitter converts
 * and rotates it onto /dev/fb0, SDL_RenderPresent pans the double buffer.
 * (SDL's own "software" driver comes first in SDL's list but draws to the
 * window framebuffer, which this video driver never shows, so it is skipped.)
 *
 *   bench_soft_sprites: the GL sprites workload (clear + 50 opaque 64x64
 *                       sprites), for a direct comparison.
 *   bench_soft_scene:   one RO-like game frame: textured + tinted ground cells
 *                       as the engine draws them, 32 palettised monsters with
 *                       transparency and mirroring, player body + head,
 *                       shadows, HP bars, a translucent HUD and text glyphs,
 *                       with a walking camera.
 *
 * Per frame we time drawing and presenting separately, so the result says
 * where the budget goes (33.3 ms per frame for 30 fps). */
#include "bench.h"
#include "soft_gfx.h"

#include <SDL2/SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    uint16_t *fb;
    SgSurf s;
    char driver[64];
} SoftOut;

static SoftOut g_out;

static int pick_driver(void)
{
    int n = SDL_GetNumRenderDrivers();
    for (int i = 0; i < n; i++) {
        SDL_RendererInfo info;
        if (SDL_GetRenderDriverInfo(i, &info) == 0 && info.name && strcmp(info.name, "Miyoo Mini") == 0)
            return i;
    }
    return -1; /* host: let SDL choose */
}

int bench_soft_open(FILE *out)
{
    SoftOut *o = &g_out;
    memset(o, 0, sizeof *o);
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(out, "[soft] SDL_Init failed: %s\n", SDL_GetError());
        return -1;
    }
    o->win = SDL_CreateWindow("ROBench", 0, 0, WIN_W, WIN_H, 0);
    if (o->win) o->ren = SDL_CreateRenderer(o->win, pick_driver(), 0);
    if (o->ren) o->tex = SDL_CreateTexture(o->ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, WIN_W, WIN_H);
    o->fb = calloc((size_t)WIN_W * WIN_H, sizeof *o->fb);
    if (!o->win || !o->ren || !o->tex || !o->fb) {
        fprintf(out, "[soft] setup failed: %s\n", SDL_GetError());
        bench_soft_close();
        return -1;
    }
    SDL_RendererInfo info;
    snprintf(o->driver, sizeof o->driver, "%s", SDL_GetRendererInfo(o->ren, &info) == 0 && info.name ? info.name : "?");
    o->s = (SgSurf){ o->fb, WIN_W, WIN_H, WIN_W };
    fprintf(out, "[soft] SDL render driver: %s\n\n", o->driver);
    fprintf(stdout, "[soft] render driver %s\n", o->driver);
    return 0;
}

void bench_soft_close(void)
{
    SoftOut *o = &g_out;
    if (o->tex) SDL_DestroyTexture(o->tex);
    if (o->ren) SDL_DestroyRenderer(o->ren);
    if (o->win) SDL_DestroyWindow(o->win);
    free(o->fb);
    memset(o, 0, sizeof *o);
    SDL_Quit();
}

static void present(void)
{
    SoftOut *o = &g_out;
    SDL_UpdateTexture(o->tex, NULL, o->fb, WIN_W * 2);
    SDL_RenderCopy(o->ren, o->tex, NULL, NULL);
    SDL_RenderPresent(o->ren);
}

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {}
}

/* Timing helpers -------------------------------------------------------- */
typedef struct {
    long frames;
    double draw_ms, present_ms, worst_ms;
    long peak_rss;
} Stats;

static double now_ms(void)
{
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

static void stats_frame(Stats *st, double t0, double t1, double t2)
{
    st->frames++;
    st->draw_ms += t1 - t0;
    st->present_ms += t2 - t1;
    if (t2 - t0 > st->worst_ms) st->worst_ms = t2 - t0;
    if (st->frames % 30 == 0) {
        long r = bench_rss_kb();
        if (r > st->peak_rss) st->peak_rss = r;
    }
}

static double stats_report(FILE *out, const char *tag, const Stats *st, double elapsed_ms)
{
    long rss = bench_rss_kb();
    long peak = rss > st->peak_rss ? rss : st->peak_rss;
    double fps = st->frames ? (double)st->frames * 1000.0 / elapsed_ms : 0;
    double n = st->frames ? (double)st->frames : 1;
    fprintf(out, "frames:       %ld\n", st->frames);
    fprintf(out, "elapsed_ms:   %.0f\n", elapsed_ms);
    fprintf(out, "fps:          %.2f\n", fps);
    fprintf(out, "draw_ms:      %.2f avg\n", st->draw_ms / n);
    fprintf(out, "present_ms:   %.2f avg\n", st->present_ms / n);
    fprintf(out, "worst_ms:     %.1f\n", st->worst_ms);
    fprintf(out, "VmRSS(peak):  %ld kB\n", peak);
    fprintf(out, "VmRSS(end):   %ld kB\n\n", rss);
    fprintf(stdout, "[%s] DONE: %.2f fps (draw %.2f ms, present %.2f ms), peak RSS %ld kB\n",
            tag, fps, st->draw_ms / n, st->present_ms / n, peak);
    fflush(out);
    return fps;
}

/* Procedural assets ------------------------------------------------------- */
static void make_rgb565(uint16_t *px, int w, int h, int seed)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            px[y * w + x] = sg_rgb((x * 255 / w + seed * 40) & 255, (y * 255 / h + seed * 40) & 255,
                                   (x * 7 + y * 13 + seed * 31) & 255);
}

/* Blob-shaped palettised sprite: transparent outside an ellipse, like a
 * Poring / Lunatic frame. */
static void make_idx8(uint8_t *px, int w, int h, int seed)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float hw = (float)w / 2.0f, hh = (float)h / 2.0f, fx = ((float)x - hw) / hw, fy = ((float)y - hh) / hh;
            px[y * w + x] = fx * fx + fy * fy < 1.0f ? (uint8_t)(1 + ((x + y + seed * 17) % 255)) : 0;
        }
}

/* sprites bench ------------------------------------------------------------ */
#define SPRITES 50
#define SPR_TEX 8
#define SPR_SIZE 64

int bench_soft_sprites(FILE *out, int secs)
{
    SgSurf *fb = &g_out.s;
    static uint16_t texpx[SPR_TEX][SPR_SIZE * SPR_SIZE];
    SgSurf tex[SPR_TEX];
    for (int i = 0; i < SPR_TEX; i++) {
        make_rgb565(texpx[i], SPR_SIZE, SPR_SIZE, i);
        tex[i] = (SgSurf){ texpx[i], SPR_SIZE, SPR_SIZE, SPR_SIZE };
    }
    fprintf(out, "[soft_sprites] clear + 50 opaque 64x64 sprites (same layout as the GL test), %d s\n", secs);
    fprintf(stdout, "[soft_sprites] starting (%d s)...\n", secs);

    Stats st = { 0 };
    double warm = now_ms() + 2000, start = 0, end = 0;
    for (int timed = 0; timed < 2; timed++) {
        if (timed) { start = now_ms(); end = start + secs * 1000.0; }
        for (;;) {
            double t0 = now_ms();
            if (timed ? t0 >= end : t0 >= warm) break;
            sg_fill(fb, 0, 0, WIN_W, WIN_H, 0);
            for (int i = 0; i < SPRITES; i++) {
                int cx = (i * 37) % WIN_W, cy = (i * 53) % WIN_H;
                sg_blit(fb, &tex[i % SPR_TEX], 0, 0, SPR_SIZE, SPR_SIZE, cx - SPR_SIZE / 2, cy - SPR_SIZE / 2);
            }
            double t1 = now_ms();
            present();
            pump();
            if (timed) stats_frame(&st, t0, t1, now_ms());
        }
    }
    return stats_report(out, "soft_sprites", &st, now_ms() - start) > 0 ? 0 : -1;
}

/* scene bench --------------------------------------------------------------- */
#define CELL 52            /* screen px per ground cell: 2 RO cells x 26 px */
#define GND_W 40
#define GND_H 40
#define GND_ATLAS 512      /* 4 x 4 ground textures of 128 px */
#define MONS 32
#define MON_W 40
#define MON_H 40
#define MON_FRAMES 4

typedef struct { uint8_t slot, flip; uint8_t rgb[3]; } Cell;

static void draw_text(SgSurf *fb, const SgIdx8 *glyphs, int n, int x, int y)
{
    for (int i = 0; i < n; i++)
        sg_blit_idx8(fb, glyphs, (i * 7) % 12 * 8, 0, 7, 12, x + i * 7, y, 0);
}

int bench_soft_scene(FILE *out, int secs)
{
    SgSurf *fb = &g_out.s;
    uint16_t *atlas_px = malloc((size_t)GND_ATLAS * GND_ATLAS * 2);
    uint8_t *mon_px = malloc((size_t)MON_W * MON_FRAMES * MON_H * 3);
    uint8_t *body_px = malloc(40 * 80), *head_px = malloc(30 * 30), *glyph_px = malloc(96 * 12);
    Cell *cells = malloc(sizeof(Cell) * GND_W * GND_H);
    if (!atlas_px || !mon_px || !body_px || !head_px || !glyph_px || !cells) {
        fprintf(out, "[soft_scene] FAILED (out of memory)\n\n");
        free(atlas_px); free(mon_px); free(body_px); free(head_px); free(glyph_px); free(cells);
        return -1;
    }
    for (int t = 0; t < 16; t++) {
        static uint16_t tile[128 * 128];
        make_rgb565(tile, 128, 128, t);
        for (int y = 0; y < 128; y++)
            memcpy(atlas_px + (size_t)(((t / 4) * 128 + y) * GND_ATLAS + (t % 4) * 128), tile + y * 128, 256);
    }
    SgSurf atlas = { atlas_px, GND_ATLAS, GND_ATLAS, GND_ATLAS };
    /* 3 monster kinds x 4 animation frames side by side */
    int mon_stride = MON_W * MON_FRAMES;
    for (int k = 0; k < 3; k++)
        for (int f = 0; f < MON_FRAMES; f++) {
            uint8_t tmp[MON_W * MON_H];
            make_idx8(tmp, MON_W - f * 2, MON_H - (3 - f) * 2, k * 4 + f);
            for (int y = 0; y < MON_H; y++)
                for (int x = 0; x < MON_W; x++) {
                    int w = MON_W - f * 2, h = MON_H - (3 - f) * 2;
                    mon_px[(size_t)((k * MON_H + y) * mon_stride + f * MON_W + x)] = x < w && y < h ? tmp[y * w + x] : 0;
                }
        }
    make_idx8(body_px, 40, 80, 5);
    make_idx8(head_px, 30, 30, 6);
    for (int i = 0; i < 96 * 12; i++) glyph_px[i] = (uint8_t)(((i % 96) % 8 < 6 && (i / 96) % 12 < 10 && ((i * 7) % 5)) ? 255 : 0);
    uint16_t pal[256];
    for (int i = 0; i < 256; i++) pal[i] = sg_rgb(i, 255 - i, (i * 3) & 255);
    pal[255] = 0xFFFF;
    SgIdx8 mons = { mon_px, mon_stride, MON_H * 3, mon_stride, pal };
    SgIdx8 body = { body_px, 40, 80, 40, pal }, head = { head_px, 30, 30, 30, pal };
    SgIdx8 glyphs = { glyph_px, 96, 12, 96, pal };
    unsigned seed = 20261112u;
    for (int i = 0; i < GND_W * GND_H; i++) {
        seed = seed * 1103515245u + 12345u;
        cells[i] = (Cell){ (uint8_t)((seed >> 8) % 16), (uint8_t)((seed >> 12) & 1),
                           { (uint8_t)(170 + (seed >> 16) % 86), (uint8_t)(170 + (seed >> 20) % 86), (uint8_t)(160 + (seed >> 24) % 96) } };
    }
    if (secs > 0) {
        fprintf(out, "[soft_scene] RO-like frame: %dx%d px ground cells (textured + tinted), "
                     "%d monsters, player, shadows, HP bars, HUD, text; walking camera, %d s\n", CELL, CELL, MONS, secs);
        fprintf(stdout, "[soft_scene] starting (%d s)...\n", secs);
    }

    Stats st = { 0 };
    long sum_cells = 0;
    double warm = now_ms() + (secs > 0 ? 2000 : 0), start = 0, end = 0;
    float world_w = (float)(GND_W * CELL), world_h = (float)(GND_H * CELL);
    for (int timed = 0; timed < 2; timed++) {
        if (timed) { start = now_ms(); end = start + (secs > 0 ? secs : 1) * 1000.0; }
        for (;;) {
            double t0 = now_ms();
            if (timed ? t0 >= end : t0 >= warm) break;
            double t = (t0 - start) / 1000.0;
            int camx = (int)((world_w - WIN_W) / 2 + 300 * sin(t * 0.35));
            int camy = (int)((world_h - WIN_H) / 2 + 220 * sin(t * 0.55));
            int ncell = 0;

            /* ground */
            for (int gy = camy / CELL; gy <= (camy + WIN_H) / CELL && gy < GND_H; gy++)
                for (int gx = camx / CELL; gx <= (camx + WIN_W) / CELL && gx < GND_W; gx++) {
                    const Cell *c = &cells[gy * GND_W + gx];
                    int32_t u0 = (c->slot % 4) * 128 * 65536, v0 = (c->slot / 4) * 128 * 65536;
                    int32_t u1 = u0 + 64 * 65536, v1 = v0 + 64 * 65536; /* RO cells map a quarter texture */
                    int32_t uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
                    if (c->flip) { uv[0] = uv[4] = u1; uv[2] = uv[6] = u0; }
                    int x0 = gx * CELL - camx, y0 = gy * CELL - camy;
                    sg_quad_tex(fb, x0, y0, x0 + CELL, y0 + CELL, &atlas, uv, c->rgb[0], c->rgb[1], c->rgb[2]);
                    ncell++;
                }
            sum_cells += ncell;

            /* monsters wander around the screen centre; shadows first */
            int mx[MONS], my[MONS];
            for (int i = 0; i < MONS; i++) {
                mx[i] = WIN_W / 2 + (int)(260 * sin(t * 0.3 + i * 0.7));
                my[i] = WIN_H / 2 + 20 + (int)(190 * sin(t * 0.4 + i * 1.3));
                sg_ellipse_blend(fb, mx[i], my[i], 9, 3, 0, 8);
            }
            sg_ellipse_blend(fb, WIN_W / 2, WIN_H / 2 + 20, 10, 3, 0, 8);
            int fr = (int)(t * 6.0) % MON_FRAMES;
            for (int i = 0; i < MONS; i++) {
                int kind = i % 3, flip = sin(t * 0.3 + i * 0.7) > 0;
                sg_blit_idx8(fb, &mons, ((fr + i) % MON_FRAMES) * MON_W, kind * MON_H, MON_W, MON_H,
                             mx[i] - MON_W / 2, my[i] - MON_H + 4, flip);
                if (i % 4 == 0) {
                    sg_fill(fb, mx[i] - 15, my[i] + 4, 30, 4, sg_rgb(25, 25, 25));
                    sg_fill(fb, mx[i] - 15, my[i] + 4, 10 + i % 20, 4, sg_rgb(50, 230, 50));
                }
            }
            sg_blit_idx8(fb, &body, 0, 0, 40, 80, WIN_W / 2 - 20, WIN_H / 2 - 56, fr & 1);
            sg_blit_idx8(fb, &head, 0, 0, 30, 30, WIN_W / 2 - 15, WIN_H / 2 - 70, fr & 1);

            /* HUD */
            sg_blend(fb, 0, 0, WIN_W, 46, 0, 14);
            sg_fill(fb, 8, 30, 160, 6, sg_rgb(38, 38, 38));
            sg_fill(fb, 8, 30, 120, 6, sg_rgb(50, 200, 75));
            sg_fill(fb, 8, 38, 160, 4, sg_rgb(38, 38, 38));
            sg_fill(fb, 8, 38, 60, 4, sg_rgb(230, 180, 50));
            draw_text(fb, &glyphs, 40, 8, 6);
            draw_text(fb, &glyphs, 32, 380, 24);
            draw_text(fb, &glyphs, 16, 500, 6);
            draw_text(fb, &glyphs, 44, 8, WIN_H - 28);

            double t1 = now_ms();
            present();
            pump();
            if (timed) stats_frame(&st, t0, t1, now_ms());
        }
    }
    int rc = 0;
    if (secs > 0) {
        double fps = stats_report(out, "soft_scene", &st, now_ms() - start);
        fprintf(out, "avg_cells:    %ld\n\n", st.frames ? sum_cells / st.frames : 0);
        rc = fps >= 30.0 ? 1 : 0; /* 1 = passes the 30 fps gate */
    }
    free(atlas_px); free(mon_px); free(body_px); free(head_px); free(glyph_px); free(cells);
    return rc;
}

/* Write the current frame as a binary PPM (host checks only). */
int bench_soft_snapshot(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", WIN_W, WIN_H);
    for (int i = 0; i < WIN_W * WIN_H; i++) {
        uint16_t c = g_out.fb[i];
        unsigned char rgb[3] = { (unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3) };
        fwrite(rgb, 1, 3, f);
    }
    return fclose(f);
}
