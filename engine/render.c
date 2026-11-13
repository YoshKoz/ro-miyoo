/* Software renderer: RO ground cells, RO sprite atlases, Y-sorted entities, SDL2_ttf HUD.
 * Draws into a 640x480 RGB565 framebuffer with engine/soft_gfx.c; main.c presents it.
 * Assets come from tools/ro_convert.py (.rgnd/.rspr + PNG atlases). */
#include "render.h"
#include "atlas.h"
#include "assets.h"
#include "soft_gfx.h"

#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "third_party/stb_image.h"

#define CELL_PX 26.0f                  /* screen px per RO cell */
#define ZOOM (CELL_PX / (float)RO_TILE)
#define TEXT_CACHE 64               /* rendered strings kept (HUD + menu lines), least recently used is replaced */
#define ICON_CACHE 96
#define NPC_SPR_CACHE 16
#define KEY 0xF81Fu                    /* colour key = transparent (RGBA alpha < 128 in the source PNG) */

typedef RoSprFrame SprFrame;
typedef RoSprAction SprAction;
typedef struct { SgSurf tex; int n_actions; SprAction *a; RoSprMeta meta; } Spr;

typedef RoGndCell GndCell;
typedef struct { int w, h; SgSurf tex; GndCell *c; RoGndMeta meta; } Gnd;

typedef struct { uint8_t *m; int w, h; char s[96]; long used; } TextSlot;   /* m = 8-bit glyph coverage */
typedef struct { int id; SgSurf s; } IconSlot;                            /* id 0 = free, s.px NULL = no icon file */
typedef struct { char name[RO_NAME_LEN]; Spr spr; int ok; } NpcSpr;

/* Ground chunk cache. A gnd cell is 2x2 gat cells = 96 world units = exactly 52 screen px, so the ground can be
 * rasterised once per chunk in screen space and then only copied: rasterising 140 tinted cells every frame cost
 * 9.8 ms on the device (prof line, 2026-11-12). 16 chunks of 260x260 cover the at most 4x3 visible ones. */
#define GND_CELL_PX 52
#define CHUNK_CELLS 5
#define CHUNK_PX (CHUNK_CELLS * GND_CELL_PX)
#define CHUNK_SLOTS 16
typedef struct { SgSurf s; int cx, cy; long used; int valid; } Chunk;

/* Map decor (trees, bushes, props) from tools/ro_decor.py: billboards at screen scale, Y-sorted with entities. */
#define MAX_VIS_DECOR 160
typedef struct { RoDecMeta meta; SgSurf *tex; } Decor;

enum { SPR_BODY, SPR_HEAD, SPR_COUNT };
static const char *SPR_FILES[SPR_COUNT] = { "novice_m_body", "novice_m_head" };

struct RoRenderer {
    uint16_t *fb;                  /* RO_SCREEN_W x RO_SCREEN_H RGB565 */
    SgSurf scr;
    SgSurf atlas;                  /* procedural placeholder atlas, colour-keyed */
    TTF_Font *font;
    TextSlot text[TEXT_CACHE];
    long text_clock;
    IconSlot icon[ICON_CACHE];
    NpcSpr npc[NPC_SPR_CACHE];
    Spr spr[SPR_COUNT];
    int have_spr;                  /* 1 = real player sprites loaded, 0 = procedural placeholder */
    Spr mspr[RO_MAX_MOB_DEFS];     /* per monster definition (ro_mon_def(i)->sprite); tex.px NULL = placeholder */
    char asset_dir[256];
    char map_name[RO_NAME_LEN];    /* map whose ground and decor are loaded */
    int map_gen;
    Gnd gnd;
    Chunk chunk[CHUNK_SLOTS];
    Decor dec;
    long chunk_clock;
    char debug[96];                /* optional perf line, top right */
    RoRenderProf prof;
    RVec2 last_pos[RO_MAX_MONSTERS + 1];      /* monsters, then the player */
    int last_pos_ok;                          /* 0 until last_pos holds this map's positions (first frame, map change) */
    int moving[RO_MAX_MONSTERS + 1];
};

/* RGBA8 -> RGB565 surface. Alpha < 128 becomes KEY; a real pixel that happens to
 * equal KEY is nudged one blue step so it stays visible. Returns 0 on OOM. */
static int surf_from_rgba(SgSurf *s, const uint8_t *rgba, int w, int h) {
    uint16_t *px = (uint16_t *)malloc((size_t)w * h * sizeof *px);
    if (!px) return 0;
    for (long i = 0; i < (long)w * h; i++, rgba += 4) {
        uint16_t c = rgba[3] < 128 ? (uint16_t)KEY : sg_rgb(rgba[0], rgba[1], rgba[2]);
        if (c == KEY && rgba[3] >= 128) c ^= 1;
        px[i] = c;
    }
    *s = (SgSurf){ px, w, h, w };
    return 1;
}

static int load_png(SgSurf *s, const char *path) {
    int w, h, n;
    unsigned char *px = stbi_load(path, &w, &h, &n, 4);
    if (!px) { fprintf(stderr, "png %s: %s\n", path, stbi_failure_reason()); return 0; }
    int ok = surf_from_rgba(s, px, w, h);
    stbi_image_free(px);
    return ok;
}

static void surf_free(SgSurf *s) {
    free(s->px);
    memset(s, 0, sizeof *s);
}

static void spr_free(Spr *s) {
    surf_free(&s->tex);
    ro_rspr_free(&s->meta);
    memset(s, 0, sizeof *s);
}

static int load_spr(Spr *s, const char *dir, const char *name) {
    char path[512];
    long len;
    memset(s, 0, sizeof *s);
    snprintf(path, sizeof path, "%s/sprites/%s.rspr", dir, name);
    uint8_t *b = (uint8_t *)ro_slurp(path, &len);
    int ok = ro_rspr_parse(b, len, &s->meta);
    free(b);
    if (!ok) { fprintf(stderr, "missing or corrupt %s\n", path); return 0; }
    s->n_actions = s->meta.n_actions;
    s->a = s->meta.a;
    snprintf(path, sizeof path, "%s/sprites/%s.png", dir, name);
    if (!load_png(&s->tex, path) || s->tex.w != s->meta.atlas_w || s->tex.h != s->meta.atlas_h) {
        fprintf(stderr, "atlas %s missing or size mismatch\n", path);
        spr_free(s);
        return 0;
    }
    return 1;
}

static int load_gnd(Gnd *g, const char *map_path) {
    char base[480], path[512];
    memset(g, 0, sizeof *g);
    snprintf(base, sizeof base, "%s", map_path);
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    long len;
    snprintf(path, sizeof path, "%s.rgnd", base);
    uint8_t *b = (uint8_t *)ro_slurp(path, &len);
    int ok = ro_rgnd_parse(b, len, RO_MAX_MAP_W, RO_MAX_MAP_H, &g->meta);
    free(b);
    if (!ok) return 0;
    g->w = g->meta.w; g->h = g->meta.h; g->c = g->meta.c;
    snprintf(path, sizeof path, "%s_ground.png", base);
    if (!load_png(&g->tex, path)) { ro_rgnd_free(&g->meta); memset(g, 0, sizeof *g); return 0; }
    return 1;
}

static void decor_free(Decor *d) {
    if (d->tex)
        for (int i = 0; i < d->meta.n_types; i++) surf_free(&d->tex[i]);
    free(d->tex);
    ro_rdec_free(&d->meta);
    memset(d, 0, sizeof *d);
}

/* <asset_dir>/maps/<map>.rdec + <asset_dir>/decor/<map>/<i>.png; optional (0 = no decor). */
static int load_decor(Decor *d, const char *asset_dir, const char *map_path, int map_w, int map_h) {
    char name[128], path[512];
    memset(d, 0, sizeof *d);
    const char *b = strrchr(map_path, '/');
    snprintf(name, sizeof name, "%s", b ? b + 1 : map_path);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    long len;
    snprintf(path, sizeof path, "%s/maps/%s.rdec", asset_dir, name);
    uint8_t *buf = (uint8_t *)ro_slurp(path, &len);
    int ok = ro_rdec_parse(buf, len, map_w, map_h, &d->meta);
    free(buf);
    if (!ok) return 0;
    d->tex = (SgSurf *)calloc((size_t)d->meta.n_types, sizeof *d->tex);
    if (!d->tex) { decor_free(d); return 0; }
    for (int i = 0; i < d->meta.n_types; i++) {
        snprintf(path, sizeof path, "%s/decor/%s/%d.png", asset_dir, name, i);
        if (!load_png(&d->tex[i], path) || d->tex[i].w != d->meta.t[i].w || d->tex[i].h != d->meta.t[i].h) {
            fprintf(stderr, "decor %s missing or size mismatch, map drawn without decor\n", path);
            decor_free(d);
            return 0;
        }
    }
    return 1;
}

/* Ground, decor and an empty chunk cache for the map at map_path (its folder holds .rgnd / _ground.png;
 * decor comes from <asset_dir>/maps and <asset_dir>/decor). Missing parts fall back to placeholder tiles. */
static void load_map_assets(RoRenderer *r, const char *map_path) {
    surf_free(&r->gnd.tex);
    ro_rgnd_free(&r->gnd.meta);
    memset(&r->gnd, 0, sizeof r->gnd);
    decor_free(&r->dec);
    for (int i = 0; i < CHUNK_SLOTS; i++) r->chunk[i].valid = 0;
    const char *b = strrchr(map_path, '/');
    snprintf(r->map_name, sizeof r->map_name, "%.*s", (int)strcspn(b ? b + 1 : map_path, "."), b ? b + 1 : map_path);
    if (!load_gnd(&r->gnd, map_path))
        fprintf(stderr, "no ground mesh for %s, drawing placeholder tiles\n", map_path);
    else if (load_decor(&r->dec, r->asset_dir, map_path, r->gnd.w * 2, r->gnd.h * 2))
        printf("decor: %d types, %d placements\n", r->dec.meta.n_types, r->dec.meta.n_inst);
}

void ro_render_set_debug(RoRenderer *r, const char *line) {
    snprintf(r->debug, sizeof r->debug, "%s", line ? line : "");
}

const uint16_t *ro_render_pixels(const RoRenderer *r) {
    return r->fb;
}

RoRenderer *ro_render_alloc(void) {
    return (RoRenderer *)calloc(1, sizeof(RoRenderer));
}

int ro_render_init(RoRenderer *r, const char *font_path, const char *asset_dir, const char *map_path) {
    /* Text is optional: without a font the game still runs, only the HUD text is missing. */
    if (TTF_Init() == 0) {
        r->font = TTF_OpenFont(font_path, 16);
        if (!r->font) fprintf(stderr, "font %s: %s (HUD text disabled)\n", font_path, TTF_GetError());
    } else {
        fprintf(stderr, "TTF_Init: %s (HUD text disabled)\n", TTF_GetError());
    }

    r->fb = (uint16_t *)calloc((size_t)RO_SCREEN_W * RO_SCREEN_H, sizeof *r->fb);
    uint8_t *atlas_px = (uint8_t *)malloc((size_t)RO_ATLAS_SIZE * RO_ATLAS_SIZE * 4);
    if (!r->fb || !atlas_px) { free(atlas_px); return 0; }
    r->scr = (SgSurf){ r->fb, RO_SCREEN_W, RO_SCREEN_H, RO_SCREEN_W };
    ro_atlas_build(atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    int ok = surf_from_rgba(&r->atlas, atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    free(atlas_px);
    if (!ok) return 0;

    /* Real RO sprites when present; otherwise the procedural placeholder atlas. */
    snprintf(r->asset_dir, sizeof r->asset_dir, "%s", asset_dir);
    r->have_spr = 1;
    for (int i = 0; i < SPR_COUNT && r->have_spr; i++)
        if (!load_spr(&r->spr[i], asset_dir, SPR_FILES[i])) r->have_spr = 0;
    if (!r->have_spr) {
        for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
        fprintf(stderr, "player sprites not found in %s, using the placeholder\n", asset_dir);
    }
    int nspr = 0;
    for (int i = 0; i < ro_mon_count() && i < RO_MAX_MOB_DEFS; i++) nspr += load_spr(&r->mspr[i], asset_dir, ro_mon_def(i)->sprite);
    if (nspr < ro_mon_count()) fprintf(stderr, "%d of %d monster sprites found, the rest use placeholders\n", nspr, ro_mon_count());
    load_map_assets(r, map_path);
    return 1;
}

void ro_render_free(RoRenderer *r) {
    if (!r) return;
    surf_free(&r->atlas);
    for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
    for (int i = 0; i < RO_MAX_MOB_DEFS; i++) spr_free(&r->mspr[i]);
    surf_free(&r->gnd.tex);
    ro_rgnd_free(&r->gnd.meta);
    for (int i = 0; i < CHUNK_SLOTS; i++) surf_free(&r->chunk[i].s);
    decor_free(&r->dec);
    for (int i = 0; i < TEXT_CACHE; i++) free(r->text[i].m);
    for (int i = 0; i < ICON_CACHE; i++) surf_free(&r->icon[i].s);
    for (int i = 0; i < NPC_SPR_CACHE; i++) spr_free(&r->npc[i].spr);
    if (r->font) TTF_CloseFont(r->font);
    if (TTF_WasInit()) TTF_Quit();
    free(r->fb);
    free(r);
}

static uint16_t col(float cr, float cg, float cb) {
    return sg_rgb((int)(cr * 255.0f + 0.5f), (int)(cg * 255.0f + 0.5f), (int)(cb * 255.0f + 0.5f));
}

/* Float rect, alpha 0..1: a pixel is covered when its centre is inside. */
static void rect(RoRenderer *r, float x0, float y0, float x1, float y1, float cr, float cg, float cb, float ca) {
    int ix0 = (int)floorf(x0 + 0.5f), iy0 = (int)floorf(y0 + 0.5f);
    int ix1 = (int)floorf(x1 + 0.5f), iy1 = (int)floorf(y1 + 0.5f);
    sg_blend(&r->scr, ix0, iy0, ix1 - ix0, iy1 - iy0, col(cr, cg, cb), (int)(ca * 32.0f + 0.5f));
}

/* texel coordinate (0..1 of a w-px image) -> 16.16 */
static int32_t fx16(float u, int size) {
    return (int32_t)(u * (float)size * 65536.0f);
}

/* Placeholder-atlas rect (u0,v0)-(u1,v1) scaled onto the screen rect. */
static void atlas_quad(RoRenderer *r, int x0, int y0, int x1, int y1, float u0, float v0, float u1, float v1) {
    const int32_t uv[8] = { fx16(u0, RO_ATLAS_SIZE), fx16(v0, RO_ATLAS_SIZE), fx16(u1, RO_ATLAS_SIZE), fx16(v0, RO_ATLAS_SIZE),
                            fx16(u0, RO_ATLAS_SIZE), fx16(v1, RO_ATLAS_SIZE), fx16(u1, RO_ATLAS_SIZE), fx16(v1, RO_ATLAS_SIZE) };
    sg_quad_key(&r->scr, x0, y0, x1, y1, &r->atlas, uv, (uint16_t)KEY);
}

/* engine facing (0 down,1 right,2 up,3 left,4 dr,5 ur,6 ul,7 dl) -> RO dir (0 S,1 SW,2 W,3 NW,4 N,5 NE,6 E,7 SE) */
static const int RO_DIR[8] = { 0, 6, 4, 2, 7, 5, 3, 1 };

static const SprFrame *spr_frame(const Spr *s, int group, int facing, int t_ms) {
    int ai = group * 8 + RO_DIR[facing & 7];
    if (ai >= s->n_actions) ai = RO_DIR[facing & 7];
    const SprAction *a = &s->a[ai];
    if (!a->n) return NULL;
    int d = a->delay ? a->delay : 150;
    return &a->f[(t_ms / d) % a->n];
}

static void draw_frame(RoRenderer *r, const Spr *s, const SprFrame *f, float fx, float fy) {
    if (!f || !f->w) return;
    sg_blit_key(&r->scr, &s->tex, f->x, f->y, f->w, f->h,
                (int)floorf(fx - f->ox), (int)floorf(fy - f->oy), (uint16_t)KEY);
}

static double prof_now(void) {
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/* Close the running section: add the time since *t to section s. */
static void prof_mark(RoRenderer *r, int s, double *t) {
    double n = prof_now();
    r->prof.ms[s] += n - *t;
    *t = n;
}

void ro_render_prof_take(RoRenderer *r, RoRenderProf *out) {
    *out = r->prof;
    memset(&r->prof, 0, sizeof r->prof);
}

/* Cached glyph mask for s (rendered once with SDL_ttf, then reused until it is the least recently used). */
static const TextSlot *text_get(RoRenderer *r, const char *s) {
    if (!r->font || !s || !*s) return NULL;
    TextSlot *lru = &r->text[0];
    for (int i = 0; i < TEXT_CACHE; i++) {
        TextSlot *t = &r->text[i];
        if (t->m && strcmp(t->s, s) == 0) { t->used = ++r->text_clock; return t; }
        if (!t->m || t->used < lru->used) lru = t;
    }
    double t0 = prof_now();
    r->prof.text_renders++;
    SDL_Surface *src = TTF_RenderUTF8_Blended(r->font, s, (SDL_Color){ 255, 255, 255, 255 });
    if (!src) return NULL;
    SDL_Surface *surf = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(src);
    if (!surf) return NULL;
    uint8_t *m = (uint8_t *)realloc(lru->m, (size_t)surf->w * surf->h);
    if (!m) { SDL_FreeSurface(surf); return NULL; }
    lru->m = m;
    for (int yy = 0; yy < surf->h; yy++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)surf->pixels + (size_t)yy * surf->pitch);
        for (int xx = 0; xx < surf->w; xx++) m[(size_t)yy * surf->w + xx] = (uint8_t)(row[xx] >> 24);
    }
    lru->w = surf->w;
    lru->h = surf->h;
    snprintf(lru->s, sizeof lru->s, "%s", s);
    lru->used = ++r->text_clock;
    SDL_FreeSurface(surf);
    double d = prof_now() - t0; /* SDL_ttf time: book it on RP_TEXT, not RP_HUD */
    r->prof.ms[RP_TEXT] += d;
    r->prof.ms[RP_HUD] -= d;
    return lru;
}

static void text_line(RoRenderer *r, const char *s, float x, float y, float cr, float cg, float cb) {
    const TextSlot *t = text_get(r, s);
    if (!t) return;
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x + 1, (int)y + 1, sg_rgb(0, 0, 0), 26);
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x, (int)y, col(cr, cg, cb), 32);
}

/* ---- drawing API for the UI layer (engine/ui.c) ---- */

void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb) {
    const TextSlot *t = text_get(r, s);
    if (t) sg_mask(&r->scr, t->m, t->w, t->h, x, y, sg_rgb(cr, cg, cb), 32);
}

int ro_text_width(RoRenderer *r, const char *s) {
    const TextSlot *t = text_get(r, s);
    return t ? t->w : 0;
}

void ro_draw_rect(RoRenderer *r, int x, int y, int w, int h, int cr, int cg, int cb, int alpha32) {
    if (alpha32 >= 32) sg_fill(&r->scr, x, y, w, h, sg_rgb(cr, cg, cb));
    else sg_blend(&r->scr, x, y, w, h, sg_rgb(cr, cg, cb), alpha32);
}

/* RO-style window: light body, blue title strip, thin dark frame. */
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *title) {
    sg_fill(&r->scr, x - 1, y - 1, w + 2, h + 2, sg_rgb(40, 52, 82));
    sg_fill(&r->scr, x, y, w, h, sg_rgb(236, 238, 246));
    sg_fill(&r->scr, x, y, w, 22, sg_rgb(98, 128, 196));
    sg_fill(&r->scr, x, y + 21, w, 1, sg_rgb(60, 80, 140));
    if (title) ro_draw_text(r, title, x + 8, y + 2, 255, 255, 255);
}

/* 24x24 item icon from <assets>/icons/<id>.png (tools/ro_assets.sh), the placeholder atlas when there is none. */
void ro_draw_icon(RoRenderer *r, int id, int x, int y) {
    IconSlot *slot = NULL;
    for (int i = 0; i < ICON_CACHE && !slot; i++)
        if (r->icon[i].id == id) slot = &r->icon[i];
    if (!slot) {
        slot = &r->icon[(unsigned)id % ICON_CACHE];
        surf_free(&slot->s);
        slot->id = id;
        char path[512];
        snprintf(path, sizeof path, "%s/icons/%d.png", r->asset_dir, id);
        FILE *f = fopen(path, "rb");
        if (f) { fclose(f); load_png(&slot->s, path); }
    }
    if (slot->s.px) {
        sg_blit_key(&r->scr, &slot->s, 0, 0, slot->s.w, slot->s.h, x, y, (uint16_t)KEY);
    } else {
        float u0, v0, u1, v1;
        ro_atlas_item_uv(id, &u0, &v0, &u1, &v1);
        sg_blit_key(&r->scr, &r->atlas, (int)(u0 * RO_ATLAS_SIZE + 0.5f), (int)(v0 * RO_ATLAS_SIZE + 0.5f), 24, 24, x, y,
                    (uint16_t)KEY);
    }
}

/* NPC sprite sprites/npc_<name>, loaded on first use; NULL when missing (the NPC is drawn as a placeholder). */
static const Spr *npc_sprite(RoRenderer *r, const char *name) {
    for (int i = 0; i < NPC_SPR_CACHE; i++)
        if (r->npc[i].name[0] && strcmp(r->npc[i].name, name) == 0) return r->npc[i].ok ? &r->npc[i].spr : NULL;
    NpcSpr *e = NULL;
    for (int i = 0; i < NPC_SPR_CACHE && !e; i++) if (!r->npc[i].name[0]) e = &r->npc[i];
    if (!e) { e = &r->npc[0]; spr_free(&e->spr); }
    snprintf(e->name, sizeof e->name, "%s", name);
    char file[64];
    snprintf(file, sizeof file, "npc_%s", name);
    e->ok = load_spr(&e->spr, r->asset_dir, file);
    return e->ok ? &e->spr : NULL;
}

/* Rasterise ground chunk (ccx, ccy) into s: gnd cells overlapping it, black where the map has none. */
static void chunk_draw(RoRenderer *r, SgSurf *s, int ccx, int ccy) {
    sg_fill(s, 0, 0, CHUNK_PX, CHUNK_PX, 0);
    const int tw = r->gnd.tex.w, th = r->gnd.tex.h;
    for (int ly = 0; ly < CHUNK_CELLS; ly++)
        for (int lx = 0; lx < CHUNK_CELLS; lx++) {
            int gx = ccx * CHUNK_CELLS + lx, gy = ccy * CHUNK_CELLS + ly;
            if (gx < 0 || gy < 0 || gx >= r->gnd.w || gy >= r->gnd.h) continue;
            const GndCell *c = &r->gnd.c[gy * r->gnd.w + gx];
            if (c->slot == 255) continue;
            int32_t uv[8];
            for (int i = 0; i < 8; i += 2) {
                uv[i] = (int32_t)(((int64_t)c->uv[i] * tw * 65536) / 65535);
                uv[i + 1] = (int32_t)(((int64_t)c->uv[i + 1] * th * 65536) / 65535);
            }
            r->prof.cells++;
            sg_quad_tex(s, lx * GND_CELL_PX, ly * GND_CELL_PX, (lx + 1) * GND_CELL_PX, (ly + 1) * GND_CELL_PX,
                        &r->gnd.tex, uv, c->rgb[0], c->rgb[1], c->rgb[2]);
        }
}

/* Cached chunk surface for (ccx, ccy); renders it into the least recently used slot on a miss.
 * NULL only if a slot buffer cannot be allocated. */
static const SgSurf *chunk_get(RoRenderer *r, int ccx, int ccy) {
    Chunk *lru = &r->chunk[0];
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        Chunk *c = &r->chunk[i];
        if (c->valid && c->cx == ccx && c->cy == ccy) { c->used = ++r->chunk_clock; return &c->s; }
        if (!c->valid || c->used < lru->used) lru = c;
    }
    if (!lru->s.px) {
        uint16_t *px = (uint16_t *)malloc((size_t)CHUNK_PX * CHUNK_PX * sizeof *px);
        if (!px) return NULL;
        lru->s = (SgSurf){ px, CHUNK_PX, CHUNK_PX, CHUNK_PX };
    }
    chunk_draw(r, &lru->s, ccx, ccy);
    lru->cx = ccx; lru->cy = ccy; lru->valid = 1; lru->used = ++r->chunk_clock;
    return &lru->s;
}

void ro_render_frame(RoRenderer *r, const RoWorld *w) {
    if (w->map_gen != r->map_gen || strcmp(w->map.name, r->map_name) != 0) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s.rmap", w->dir, w->map.name);
        load_map_assets(r, path);
        r->map_gen = w->map_gen;
        memset(r->moving, 0, sizeof r->moving);
        r->last_pos_ok = 0;
    }
    double prof_t = prof_now();
    r->prof.frames++;
    SgSurf *scr = &r->scr;
    if (!r->gnd.c) sg_fill(scr, 0, 0, RO_SCREEN_W, RO_SCREEN_H, 0);   /* ground chunks cover the whole screen */
    prof_mark(r, RP_CLEAR, &prof_t);

    const RoPlayer *p = &w->player;
    /* camera in world units, centred on the player's feet */
    float view_w = RO_SCREEN_W / ZOOM, view_h = RO_SCREEN_H / ZOOM;
    float cx = p->pos.x + 24.0f - view_w / 2, cy = p->pos.y + 40.0f - view_h / 2;
    float mw = (float)(w->map.w * RO_TILE), mh = (float)(w->map.h * RO_TILE);
    cx = mw <= view_w ? (mw - view_w) / 2 : fminf(fmaxf(cx, 0), mw - view_w);
    cy = mh <= view_h ? (mh - view_h) / 2 : fminf(fmaxf(cy, 0), mh - view_h);
#define SX(wx) (((wx) - cx) * ZOOM)
#define SY(wy) (((wy) - cy) * ZOOM)

    if (r->gnd.c) {
        int camx = (int)floorf(cx * ZOOM), camy = (int)floorf(cy * ZOOM);   /* camera in screen px */
        int c0x = (int)floorf((float)camx / CHUNK_PX), c0y = (int)floorf((float)camy / CHUNK_PX);
        int c1x = (camx + RO_SCREEN_W - 1) / CHUNK_PX, c1y = (camy + RO_SCREEN_H - 1) / CHUNK_PX;
        for (int ccy = c0y; ccy <= c1y; ccy++)
            for (int ccx = c0x; ccx <= c1x; ccx++) {
                const SgSurf *cs = chunk_get(r, ccx, ccy);
                if (cs) sg_blit(scr, cs, 0, 0, CHUNK_PX, CHUNK_PX, ccx * CHUNK_PX - camx, ccy * CHUNK_PX - camy);
                else sg_fill(scr, ccx * CHUNK_PX - camx, ccy * CHUNK_PX - camy, CHUNK_PX, CHUNK_PX, 0);
            }
    } else {
        int tx0 = (int)floorf(cx / RO_TILE), ty0 = (int)floorf(cy / RO_TILE);
        for (int ty = ty0; ty <= ty0 + (int)(view_h / RO_TILE) + 1; ty++)
            for (int tx = tx0; tx <= tx0 + (int)(view_w / RO_TILE) + 1; tx++) {
                int t = ro_map_tile(w, tx, ty);
                if (t < 0) continue;
                float u0, v0, u1, v1;
                ro_atlas_tile_uv(t, &u0, &v0, &u1, &v1);
                r->prof.cells++;
                atlas_quad(r, (int)floorf(SX(tx * RO_TILE)), (int)floorf(SY(ty * RO_TILE)),
                           (int)floorf(SX((tx + 1) * RO_TILE)), (int)floorf(SY((ty + 1) * RO_TILE)),
                           u0, v0, u1, v1);
            }
    }

    /* warp portals: a pulsing blue glow on the warp cell */
    for (int i = 0; i < w->map.n_warps; i++) {
        const RoWarp *wp = &w->map.warps[i];
        int fx = (int)floorf(SX(wp->x * RO_TILE + 24)), fy = (int)floorf(SY(wp->y * RO_TILE + 24));
        if (fx < -40 || fx > RO_SCREEN_W + 40 || fy < -40 || fy > RO_SCREEN_H + 40) continue;
        int pulse = (w->tick / 4) % 8;
        sg_ellipse_blend(scr, fx, fy, 16 + pulse / 2, 7 + pulse / 4, sg_rgb(90, 160, 255), 12);
        sg_ellipse_blend(scr, fx, fy, 8, 3, sg_rgb(220, 240, 255), 18);
    }
    prof_mark(r, RP_GROUND, &prof_t);

    /* animation state from movement since last frame */
    for (int i = 0; i <= w->n_mons; i++) {
        RVec2 cur = i < w->n_mons ? w->mons[i].pos : p->pos;
        int jumped = r->last_pos_ok && (cur.x != r->last_pos[i].x || cur.y != r->last_pos[i].y);
        r->moving[i] = jumped ? 6 : (r->moving[i] > 0 ? r->moving[i] - 1 : 0);
        r->last_pos[i] = cur;
    }
    r->last_pos_ok = 1;
    int t_ms = w->tick * RO_TICK_MS;

    typedef struct { float y; int kind; int idx; } Ent;   /* kind 0 monster, 1 item, 2 player, 3 decor, 4 NPC */
    Ent ents[RO_MAX_MONSTERS + RO_MAX_GROUND_ITEMS + 1 + MAX_VIS_DECOR + RO_MAX_NPCS];
    int n = 0;
    for (int i = 0; i < w->map.n_npcs; i++) {
        float fx = SX(w->map.npcs[i].x * RO_TILE + 24), fy = SY(w->map.npcs[i].y * RO_TILE + 40);
        if (fx > -80 && fx < RO_SCREEN_W + 80 && fy > -20 && fy < RO_SCREEN_H + 120)
            ents[n++] = (Ent){ (float)(w->map.npcs[i].y * RO_TILE), 4, i };
    }
    /* visible decor; sort key = foot y - 40 so it compares with the entities' pos.y (feet at pos.y + 40) */
    for (int i = 0, nd = 0; i < r->dec.meta.n_inst && nd < MAX_VIS_DECOR; i++) {
        const RoDecInst *d = &r->dec.meta.i[i];
        const RoDecType *t = &r->dec.meta.t[d->type];
        float s = (float)d->scale / 100.0f;
        float fx = SX(d->x * RO_TILE), fy = SY(d->y * RO_TILE);
        if (fx + (float)(t->w - t->ax) * s < 0 || fx - (float)t->ax * s > RO_SCREEN_W ||
            fy + (float)(t->h - t->ay) * s < 0 || fy - (float)t->ay * s > RO_SCREEN_H) continue;
        ents[n++] = (Ent){ d->y * RO_TILE - 40.0f, 3, i };
        nd++;
    }
    for (int i = 0; i < w->n_mons; i++)
        if (w->mons[i].state != RO_MON_DEAD) ents[n++] = (Ent){ w->mons[i].pos.y, 0, i };
    for (int i = 0; i < w->n_items; i++) ents[n++] = (Ent){ w->items[i].pos.y, 1, i };
    ents[n++] = (Ent){ p->pos.y, 2, 0 };
    for (int i = 1; i < n; i++) {
        Ent k = ents[i];
        int j = i - 1;
        while (j >= 0 && ents[j].y > k.y) { ents[j + 1] = ents[j]; j--; }
        ents[j + 1] = k;
    }

    r->prof.sprites += n;
    prof_mark(r, RP_SPRITE, &prof_t); /* sorting counts as sprite work */

    /* shadows first so no sprite is covered by another's shadow */
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 1 || ents[i].kind == 3) continue;
        RVec2 pos = ents[i].kind == 0 ? w->mons[ents[i].idx].pos : p->pos;
        sg_ellipse_blend(scr, (int)floorf(SX(pos.x + 24)), (int)floorf(SY(pos.y + 40)), 9, 3, sg_rgb(0, 0, 0), 8);
    }

    prof_mark(r, RP_SHADOW, &prof_t);

    int player_drawn = 0;
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 2) player_drawn = 1;
        if (ents[i].kind == 0) {
            const RoMonster *m = &w->mons[ents[i].idx];
            float fx = SX(m->pos.x + 24), fy = SY(m->pos.y + 40);
            const Spr *ms = m->type >= 0 && m->type < RO_MAX_MOB_DEFS ? &r->mspr[m->type] : NULL;
            if (ms && ms->tex.px) {
                const Spr *s = ms;
                /* only monsters that can walk have a walk action: a Pupa's "walk" slot is its split cocoon */
                int walks = (ro_mon_def(m->type)->mode & RO_MD_CANMOVE) != 0;
                int group = m->state == RO_MON_ATTACK ? 2 : (walks && r->moving[ents[i].idx]) ? 1 : 0;
                draw_frame(r, s, spr_frame(s, group, m->facing, t_ms + m->id * 97), fx, fy);
            } else {
                static const int dir4[8] = { 0, 1, 2, 3, 1, 1, 3, 3 };
                float u0, v0, u1, v1;
                ro_atlas_monster_uv(m->type, dir4[m->facing & 7], m->anim_frame, &u0, &v0, &u1, &v1);
                float hs = 24.0f * ZOOM * 1.4f;
                atlas_quad(r, (int)floorf(fx - hs), (int)floorf(fy - 2 * hs + 4), (int)floorf(fx + hs), (int)floorf(fy + 4),
                           u0, v0, u1, v1);
            }
            if (m->hp < m->max_hp) {
                float bw = 30.0f * (float)m->hp / (float)m->max_hp;
                rect(r, fx - 15, fy + 4, fx + 15, fy + 8, 0.1f, 0.1f, 0.1f, 0.9f);
                rect(r, fx - 15, fy + 4, fx - 15 + bw, fy + 8, 0.2f, 0.9f, 0.2f, 1);
            }
        } else if (ents[i].kind == 1) {
            const RoGroundItem *it = &w->items[ents[i].idx];
            float u0, v0, u1, v1;
            ro_atlas_item_uv(it->type, &u0, &v0, &u1, &v1);
            float bob = sinf((float)it->bob_t * 0.12f) * 2.0f;
            float fx = SX(it->pos.x + 24), fy = SY(it->pos.y + 40) + bob;
            sg_blit_key(scr, &r->atlas, (int)(u0 * RO_ATLAS_SIZE + 0.5f), (int)(v0 * RO_ATLAS_SIZE + 0.5f), 24, 24,
                        (int)floorf(fx - 12), (int)floorf(fy - 20), (uint16_t)KEY);
        } else if (ents[i].kind == 4) {
            const RoNpc *np = &w->map.npcs[ents[i].idx];
            float fx = SX(np->x * RO_TILE + 24), fy = SY(np->y * RO_TILE + 40);
            const Spr *ns = npc_sprite(r, np->sprite);
            int ro_dir = (4 - np->dir) & 7;                  /* rAthena 0 N counter-clockwise -> act 0 S clockwise */
            if (ns && ns->n_actions > ro_dir && ns->a[ro_dir].n) {
                const SprAction *a = &ns->a[ro_dir];
                draw_frame(r, ns, &a->f[(t_ms / (a->delay ? a->delay : 150)) % a->n], fx, fy);
            } else {
                float u0, v0, u1, v1;
                ro_atlas_player_uv(0, 0, &u0, &v0, &u1, &v1);
                float hs = 24.0f * ZOOM * 1.6f;
                atlas_quad(r, (int)(fx - hs), (int)(fy - 2 * hs + 4), (int)(fx + hs), (int)(fy + 4), u0, v0, u1, v1);
            }
        } else if (ents[i].kind == 3) {
            const RoDecInst *d = &r->dec.meta.i[ents[i].idx];
            const RoDecType *t = &r->dec.meta.t[d->type];
            const SgSurf *tex = &r->dec.tex[d->type];
            int fx = (int)floorf(SX(d->x * RO_TILE)), fy = (int)floorf(SY(d->y * RO_TILE));
            /* in front of the player (drawn after it) and covering it: see-through so the player stays visible */
            int px0 = (int)SX(p->pos.x + 8), px1 = (int)SX(p->pos.x + 40), py1 = (int)SY(p->pos.y + 40), py0 = py1 - 60;
            int cover = player_drawn && fx - t->ax < px1 && fx - t->ax + t->w > px0 && fy - t->ay < py1 && fy > py0;
            if (d->scale == 100 && cover) {
                sg_blit_key_dither(scr, tex, 0, 0, t->w, t->h, fx - t->ax, fy - t->ay, (uint16_t)KEY);
            } else if (d->scale == 100) {
                sg_blit_key(scr, tex, 0, 0, t->w, t->h, fx - t->ax, fy - t->ay, (uint16_t)KEY);
            } else {
                float s = (float)d->scale / 100.0f;
                const int32_t uv[8] = { 0, 0, t->w << 16, 0, 0, t->h << 16, t->w << 16, t->h << 16 };
                sg_quad_key(scr, fx - (int)((float)t->ax * s), fy - (int)((float)t->ay * s),
                            fx + (int)((float)(t->w - t->ax) * s), fy + (int)((float)(t->h - t->ay) * s), tex, uv, (uint16_t)KEY);
            }
        } else {
            int attacking = p->attack_cd > 28;
            int group = attacking ? 10 : r->moving[w->n_mons] ? 1 : 0;
            int pt = attacking ? (40 - p->attack_cd) * RO_TICK_MS : t_ms;
            float fx = SX(p->pos.x + 24), fy = SY(p->pos.y + 40);
            if (r->have_spr) {
                const SprFrame *bf = spr_frame(&r->spr[SPR_BODY], group, p->facing, pt);
                const SprFrame *hf = spr_frame(&r->spr[SPR_HEAD], group, p->facing, pt);
                draw_frame(r, &r->spr[SPR_BODY], bf, fx, fy);
                if (bf && hf)
                    draw_frame(r, &r->spr[SPR_HEAD], hf, fx + bf->ax - hf->ax, fy + bf->ay - hf->ay);
            } else {
                float u0, v0, u1, v1;
                ro_atlas_player_uv(p->facing, p->anim_frame, &u0, &v0, &u1, &v1);
                float hs = 24.0f * ZOOM * 1.6f;
                float lunge = attacking ? 2.0f : 0.0f;
                atlas_quad(r, (int)floorf(fx - hs), (int)floorf(fy - 2 * hs + 4 - lunge),
                           (int)floorf(fx + hs), (int)floorf(fy + 4 - lunge), u0, v0, u1, v1);
            }
        }
    }

    prof_mark(r, RP_SPRITE, &prof_t); /* sprites + HP bars */

    /* HUD */
    char line[96];
    int potions = ro_inv_count(p, ITEM_POTION), high = ro_inv_count(p, ITEM_POTION_HIGH);
    rect(r, 0, 0, 640, 46, 0, 0, 0, 0.45f);
    rect(r, 8, 30, 168, 36, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 30, 8 + 160.0f * (float)p->hp / (float)(p->max_hp ? p->max_hp : 1), 36, 0.2f, 0.8f, 0.3f, 1);
    rect(r, 8, 38, 168, 42, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 38, 8 + 160.0f * (float)p->exp / (float)(p->exp_next ? p->exp_next : 1), 42, 0.9f, 0.7f, 0.2f, 1);
    snprintf(line, sizeof line, "Novice  Lv %d   HP %d/%d   SP %d/%d   Zeny %d", p->level, p->hp, p->max_hp, p->sp,
             p->max_sp, p->gold);
    text_line(r, line, 8, 6, 1, 1, 1);
    snprintf(line, sizeof line, "Red Potion %d  Yellow Potion %d", potions, high);
    text_line(r, line, 380, 24, 1, 0.85f, 0.85f);
    if (p->status_points > 0) {
        snprintf(line, sizeof line, "%d status points (START)", p->status_points);
        text_line(r, line, 380, 48, 1, 0.9f, 0.4f);
    }
    if (p->msg_t > 0) text_line(r, p->msg, 8, RO_SCREEN_H - 28, 1, 0.95f, 0.7f);
    if (r->debug[0]) text_line(r, r->debug, 470, 6, 0.7f, 1, 0.7f);
    int near = ro_npc_near(w);
    if (near >= 0 && !w->paused) {
        snprintf(line, sizeof line, "B: talk to %s", w->map.npcs[near].name);
        text_line(r, line, 8, RO_SCREEN_H - 52, 0.7f, 0.9f, 1);
    }
    prof_mark(r, RP_HUD, &prof_t); /* minus the SDL_ttf time moved to RP_TEXT in text_line */
#undef SX
#undef SY
}
