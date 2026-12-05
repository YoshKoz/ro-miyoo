/* Software renderer: RO ground cells, RO sprite atlases, Y-sorted entities, SDL2_ttf HUD.
 * Draws into a 640x480 RGB565 framebuffer with engine/soft_gfx.c; main.c presents it.
 * Assets come from tools/ro_convert.py (.rgnd/.rspr + PNG atlases). */
#include "render.h"
#include "atlas.h"
#include "assets.h"
#include "soft_gfx.h"
#include "view.h"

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
/* The client draws its UI text at 12 px through GDI with a 1-bit bitmap face (Gulim); the Malgun subset is the
 * closest free face, and one pixel more keeps its stems apart once it is rendered unantialiased. */
#define TEXT_PX 13
#define ICON_CACHE 96
/* Window chrome from the client's own bitmaps (<asset_dir>/ui/<name>.png, tools/ro_ui.py). A handful of pieces
 * (tab and button slices, menu icons) live here for the whole run; loading is lazy and never evicted. */
#define UI_CACHE 32                 /* 9-slice frame (9) + tabs (6) + menu icons (2-4) + buttons (3) + room to spare */
#define NPC_SPR_CACHE 24                 /* map NPC sprites */
/* The client cuts to black on a map change and fades the new map in. Milliseconds measured with prof_now(), so the
 * length is the same on the handheld and on a host that renders a frame in a millisecond. SDL_GetTicks64 is the
 * clock the harness wraps, so the fade is testable there; prof_now() would run on real time. */
#define FADE_MS 280.0
#define KEY 0xF81Fu                    /* colour key = transparent (RGBA alpha < 128 in the source PNG) */

typedef RoSprFrame SprFrame;
typedef RoSprAction SprAction;
typedef struct { SgSurf tex; int n_actions; SprAction *a; RoSprMeta meta; } Spr;

typedef RoGndCell GndCell;
typedef struct { int w, h; SgSurf tex; GndCell *c; RoGndMeta meta; } Gnd;

typedef struct { uint8_t *m; int w, h; char s[96]; long used; } TextSlot;   /* m = 8-bit glyph coverage */
typedef struct { int id; SgSurf s; long used; } IconSlot;              /* id 0 = free, s.px NULL = no icon file */
/* 40 chars: the longest name in use is menu_icon/bt_achievement_new_press (35), and a truncated name would
 * silently collide with another piece. */
typedef struct { char name[40]; SgSurf s; } UiSlot;                        /* name[0] = free, s.px NULL = missing */
typedef struct { char name[RO_NAME_LEN]; Spr spr; int ok; long used; } NpcSpr;

/* Ground chunk cache. A gnd cell is 2x2 gat cells = 96 world units = exactly 52 screen px, so the ground can be
 * rasterised once per chunk in screen space and then only copied: rasterising 140 tinted cells every frame cost
 * 9.8 ms on the device (prof line, 2026-11-12). 16 chunks of 260x260 cover the at most 4x3 visible ones. */
#define GND_CELL_PX 52
#define CHUNK_CELLS 5
#define CHUNK_PX (CHUNK_CELLS * GND_CELL_PX)
#define CHUNK_SLOTS 16
typedef struct { SgSurf s; int cx, cy; long used; int valid, cells; } Chunk;

/* Map decor (trees, bushes, props) from tools/ro_decor.py: billboards at screen scale, Y-sorted with entities. */
#define MAX_VIS_DECOR 320
/* Warp portals drawn per frame. A map such as prt_in carries 27 warps; each one blits or blends a sprite, so the
 * frame budget caps them at the 8 nearest the player. A city interior rarely shows more than a handful at once, and
 * the cap keeps a warp-heavy map from dropping frames when the player stands in the middle of it. */
#define MAX_VIS_WARPS 8
/* One resident view per type. RDE4 enforces this byte bound, evicting already
 * consumed draws when necessary; legacy RDE3 retains its soft visible-set bound.
 * PNG decode buffers and non-decor allocations are additional memory. */
#define DECOR_BUDGET (6L << 20)
/* Resident RGB565 byte budget for monster sprite atlases on the current map (#160 W2).
 * Dense maps such as prt_maze01 spawn 44 species; loading all 44 eagerly pushed host VmHWM to 55 MB.
 * Monsters are loaded on first on-screen draw and evicted least-recently-used to stay within budget. */
#ifndef MOB_SPR_BUDGET
#define MOB_SPR_BUDGET (8L << 20)
#endif
/* The client's map warp is EF_WARPZONE2: two open cylinders (cones) textured with effect/ring_blue.tga, added to the
 * screen at (0.5, 0.5, 1) x 0.4. Each lives 4 s (animation 3: both radii shrink to nothing, the wall rises to its
 * height at 2 s and sinks again, fading in and out over the first and last second); a new pair starts every second,
 * so the loop is 1 s. The renderer rasterises that loop once at start-up into WARPFX_N frames (warpfx_build).
 * WARPFX_UNIT is screen px per RO cell for the effect: the client's cell is ~2.7 character heights apart, ours ~1.9,
 * so the effect uses 34 px instead of RO_TILE to keep its size next to the character. */
#define WARPFX_UNIT 34.0f
#define WARPFX_W 232
#define WARPFX_H 264
#define WARPFX_CY 152                  /* the warp cell centre inside a frame; the wall rises above it */
#define WARPFX_N 16
typedef struct {
    RoDecMeta meta;
    SgSurf *tex;          /* tex[i].px NULL = not loaded */
    long *used;           /* frame stamp of the last draw, per type */
    uint16_t *bad;        /* bit per view: PNG missing or wrong size, that view is not drawn */
    uint8_t *view;        /* resident direction per type, one bitmap at a time */
    long bytes, frame;
    long loads, evictions, peak; /* white-box evidence; not a device memory claim */
    char dir[320];        /* <asset_dir>/decor/<map> */
} Decor;

enum { SPR_BODY, SPR_HEAD, SPR_COUNT };
static const char *SPR_FILES[SPR_COUNT] = { "novice_m_body", "novice_m_head" };

/* A staged colour variant of one player part (novice_m_body_p3, ...). Loaded on first use and replaced when the
 * player picks another, so eight palettes cost two extra atlases instead of sixteen on a 48 MB device. */
typedef struct { Spr spr; int job, pal; int state; } PalSpr; /* state: 0 untried, 1 loaded, -1 not on the card */

struct RoRenderer {
    uint16_t *fb;                  /* RO_SCREEN_W x RO_SCREEN_H RGB565 */
    SgSurf scr;
    uint16_t *half_px;             /* turned ground is rasterised here at half resolution */
    SgSurf half;
    SgSurf atlas;                  /* procedural placeholder atlas, colour-keyed */
    TTF_Font *font;
    TextSlot text[TEXT_CACHE];
    long text_clock;
    long icon_clock;
    IconSlot icon[ICON_CACHE];
    UiSlot ui_img[UI_CACHE];
    NpcSpr npc[NPC_SPR_CACHE];
    long npc_clock;
    long npc_loads;
    SgSurf warpfx;                 /* WARPFX_N frames of WARPFX_W x WARPFX_H, stacked vertically */
    Spr spr[SPR_COUNT];
    PalSpr var[SPR_COUNT];         /* colour variants, one per part, loaded on demand */
    int have_spr;                  /* 1 = real player sprites loaded, 0 = procedural placeholder */
    int hud_on;                    /* 0 = draw the world without the gameplay HUD (select/create screens) */
    Spr mspr[RO_MAX_MOB_DEFS];     /* per monster definition (ro_mon_def(i)->sprite); tex.px NULL = placeholder */
    unsigned char mspr_bad[RO_MAX_MOB_DEFS];
    long mspr_used[RO_MAX_MOB_DEFS];
    long mspr_clock;
    long mspr_bytes, mspr_loads, mspr_evictions, mspr_peak;
    char asset_dir[256];
    char map_name[RO_NAME_LEN];    /* map whose ground and decor are loaded */
    int map_gen;
    double fade_start;             /* prof_now() ms of the last map change; the world fades in from black */
    Gnd gnd;
    Chunk chunk[CHUNK_SLOTS];
    Decor dec;
    long chunk_clock;
    char debug[96];                /* optional perf line, top right */
    RoRenderProf prof;
    int yaw;                       /* camera turning step, 0..RO_VIEW_STEPS-1 x 22.5 degrees */
    RVec2 last_pos[RO_MAX_MONSTERS + RO_MAX_PLAYERS];   /* monsters, then each player */
    int last_pos_ok;                          /* 0 until last_pos holds this map's positions (first frame, map change) */
    int moving[RO_MAX_MONSTERS + RO_MAX_PLAYERS];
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

/* The sprite to draw for one player part: the base sheet, or the staged colour variant the save asks for.
 * The body follows the job: job<id>_m_body (tools/ro_assets.sh stages Swordman and Knight); the head does not.
 * A job body or colour variant that is not staged falls back to the job's base sheet, then to the novice's. */
static const Spr *part_spr(RoRenderer *r, int part, int job, int pal) {
    if (part != SPR_BODY || job < 0) job = 0;
    if (pal < 0 || pal >= RO_MAX_PAL) pal = 0;
    if (job == 0 && pal == 0) return &r->spr[part];
    PalSpr *v = &r->var[part];
    if (v->job == job && v->pal == pal && v->state != 0) return v->state > 0 ? &v->spr : &r->spr[part];
    spr_free(&v->spr);
    v->job = job;
    v->pal = pal;
    v->state = -1;
    char base[32], name[64];
    if (job) snprintf(base, sizeof base, "job%d_m_body", job);
    else snprintf(base, sizeof base, "%s", SPR_FILES[part]);
    if (pal) snprintf(name, sizeof name, "%s_p%d", base, pal);
    else snprintf(name, sizeof name, "%s", base);
    if (load_spr(&v->spr, r->asset_dir, name) || (pal && job && load_spr(&v->spr, r->asset_dir, base)))
        v->state = 1;
    return v->state > 0 ? &v->spr : &r->spr[part];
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
    free(d->used);
    free(d->bad);
    free(d->view);
    ro_rdec_free(&d->meta);
    memset(d, 0, sizeof *d);
}

/* Caller consumes the surface immediately, never retaining it across another
 * decor_tex call. RDE4 may therefore evict any previous draw, including flat quads. */
/* Whether a decor billboard drawn at screen rect (x0,y0)-(x1,y1) really hides the figure in box (bx0,by0)-(bx1,by1):
 * its opaque pixels must cover at least 1/8 of the box. A bounding-box overlap alone made trees and walls turn
 * see-through when only their transparent margin touched the character. Sampled every 2 px; the box is small. */
static int decor_hides(const SgSurf *tex, int tw, int th, int x0, int y0, int x1, int y1,
                       int bx0, int by0, int bx1, int by1) {
    int ix0 = x0 > bx0 ? x0 : bx0, iy0 = y0 > by0 ? y0 : by0;
    int ix1 = x1 < bx1 ? x1 : bx1, iy1 = y1 < by1 ? y1 : by1;
    if (ix0 >= ix1 || iy0 >= iy1 || x1 <= x0 || y1 <= y0) return 0;
    int opaque = 0, box = ((bx1 - bx0 + 1) / 2) * ((by1 - by0 + 1) / 2);
    for (int y = iy0; y < iy1; y += 2)
        for (int x = ix0; x < ix1; x += 2) {
            int u = (int)((long)(x - x0) * tw / (x1 - x0)), v = (int)((long)(y - y0) * th / (y1 - y0));
            if (tex->px[(long)v * tex->stride + u] != (uint16_t)KEY) opaque++;
        }
    return opaque * 8 >= box;
}

/* Decor texture of type t at camera step 0..15 (the view the type has for it, ro_rdec_view_index). */
static const SgSurf *decor_tex(Decor *d, int t, int step) {
    int view = ro_rdec_view_index(&d->meta, t, step);
    const RoDecType *type = ro_rdec_view(&d->meta, t, view);
    if (d->view[t] != view) {
        if (d->tex[t].px) {
            d->bytes -= (long)d->tex[t].w * d->tex[t].h * 2;
            surf_free(&d->tex[t]);
            d->evictions++;
        }
        d->view[t] = (uint8_t)view;
    }
    if (d->bad[t] & (1u << view)) return NULL;
    d->used[t] = d->frame;
    if (d->tex[t].px) return &d->tex[t];
    const long need = (long)type->w * type->h * 2;
    if (d->meta.directional && need > DECOR_BUDGET) {
        fprintf(stderr, "decor type %d view %d exceeds resident budget\n", t, view);
        d->bad[t] |= (uint16_t)(1u << view);
        return NULL;
    }
    while (d->bytes + need > DECOR_BUDGET) {
        int lru = -1;
        for (int i = 0; i < d->meta.n_types; i++)
            if (d->tex[i].px && (d->meta.directional || d->used[i] < d->frame) &&
                (lru < 0 || d->used[i] < d->used[lru])) lru = i;
        if (lru < 0) break;   /* only legacy RDE3 can exceed the soft bound */
        d->bytes -= (long)d->tex[lru].w * d->tex[lru].h * 2;
        surf_free(&d->tex[lru]);
        d->evictions++;
    }
    char path[400];
    if (d->meta.t[t].views > 1) snprintf(path, sizeof path, "%s/%d-%d.png", d->dir, t, view);
    else snprintf(path, sizeof path, "%s/%d.png", d->dir, t);
    int pw = 0, ph = 0, channels = 0;
    /* Refuse bogus RDE4 PNG dimensions before the potentially large decode. */
    int header_ok = !d->meta.directional ||
        (stbi_info(path, &pw, &ph, &channels) && pw == type->w && ph == type->h);
    if (!header_ok || !load_png(&d->tex[t], path) || d->tex[t].w != type->w || d->tex[t].h != type->h) {
        fprintf(stderr, "decor %s missing or size mismatch, type not drawn\n", path);
        surf_free(&d->tex[t]);
        d->bad[t] |= (uint16_t)(1u << view);
        return NULL;
    }
    d->bytes += need;
    d->loads++;
    if (d->bytes > d->peak) d->peak = d->bytes;
    return &d->tex[t];
}

/* <asset_dir>/maps/<map>.rdec; the textures <asset_dir>/decor/<map>/<i>.png load on first sight (decor_tex).
 * Optional (0 = no decor). */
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
    /* A file that is present but unreadable is a staging problem, not "this map has no decor": name it. */
    if (!ok && buf) {
        if (len >= 4 && memcmp(buf, "RDE2", 4) == 0)
            printf("decor %s.rdec: RDE2 is a legacy layout this build cannot read; regenerate it from the GRF "
                   "(the map loads without decor)\n", name);
        else
            printf("decor %s.rdec: rejected (%ld bytes); the map loads without decor\n", name, len);
    }
    free(buf);
    if (!ok) return 0;
    d->tex = (SgSurf *)calloc((size_t)d->meta.n_types, sizeof *d->tex);
    d->used = (long *)calloc((size_t)d->meta.n_types, sizeof *d->used);
    d->bad = (uint16_t *)calloc((size_t)d->meta.n_types, sizeof *d->bad);
    d->view = (uint8_t *)calloc((size_t)d->meta.n_types, 1);
    if (!d->tex || !d->used || !d->bad || !d->view) { decor_free(d); return 0; }
    snprintf(d->dir, sizeof d->dir, "%s/decor/%s", asset_dir, name);
    d->frame = 1;
    return 1;
}

static void npc_spr_clear(RoRenderer *r) {
    for (int i = 0; i < NPC_SPR_CACHE; i++) {
        spr_free(&r->npc[i].spr);
        memset(&r->npc[i], 0, sizeof r->npc[i]);
    }
    r->npc_clock = 0;
}

static void mob_spr_clear(RoRenderer *r) {
    for (int i = 0; i < RO_MAX_MOB_DEFS; i++) spr_free(&r->mspr[i]);
    memset(r->mspr_bad, 0, sizeof r->mspr_bad);
    memset(r->mspr_used, 0, sizeof r->mspr_used);
    r->mspr_clock = 0;
    r->mspr_bytes = 0;
}

/* Ground, decor and an empty chunk cache for the map at map_path (its folder holds .rgnd / _ground.png;
 * decor comes from <asset_dir>/maps and <asset_dir>/decor). Missing parts fall back to placeholder tiles. */
static void load_map_assets(RoRenderer *r, const char *map_path) {
    surf_free(&r->gnd.tex);
    ro_rgnd_free(&r->gnd.meta);
    memset(&r->gnd, 0, sizeof r->gnd);
    decor_free(&r->dec);
    npc_spr_clear(r);
    mob_spr_clear(r);
    for (int i = 0; i < CHUNK_SLOTS; i++) r->chunk[i].valid = 0;
    const char *b = strrchr(map_path, '/');
    snprintf(r->map_name, sizeof r->map_name, "%.*s", (int)strcspn(b ? b + 1 : map_path, "."), b ? b + 1 : map_path);
    if (!load_gnd(&r->gnd, map_path))
        fprintf(stderr, "no ground mesh for %s, drawing placeholder tiles\n", map_path);
    else if (load_decor(&r->dec, r->asset_dir, map_path, r->gnd.w * 2, r->gnd.h * 2))
        printf("decor: %d types, %d placements\n", r->dec.meta.n_types, r->dec.meta.n_inst);
    else
        /* A rejected .rdec draws a bare map with no error of its own, which is how a device build can look
         * finished while every tree, stall and building is missing: say so in the log instead. */
        printf("decor: none for %s (no .rdec, or a format this build cannot read)\n", map_path);
}

void ro_render_set_debug(RoRenderer *r, const char *line) {
    snprintf(r->debug, sizeof r->debug, "%s", line ? line : "");
}

const uint16_t *ro_render_pixels(const RoRenderer *r) {
    return r->fb;
}

/* One EF_WARPZONE2 cylinder at age t (0..1 of its 4 s), added into acc (float RGB per pixel). The wall is sampled
 * finely enough that every sample covers less than a pixel; each adds its share of the surface area, so the result
 * does not depend on the sample count. tex is the 64x64 RGBA ring_blue texture (u around, v = 1 at the bottom). */
enum { WARPFX_NU = 768, WARPFX_NV = 64 };

static void warpfx_cylinder(float *acc, const uint8_t *tex, const float *sn, const float *cs, float t, float bottom,
                            float top, float height) {
    enum { NU = WARPFX_NU, NV = WARPFX_NV };
    float size = 1.0f - t;
    float h = (t < 0.5f ? t * 2.0f : (1.0f - t) * 2.0f) * height * WARPFX_UNIT;
    float alpha = 0.4f * (t < 0.25f ? t * 4.0f : t > 0.75f ? (1.0f - t) * 4.0f : 1.0f);
    float rb = bottom * size * WARPFX_UNIT, rt = top * size * WARPFX_UNIT;
    if (rt < 0.5f && rb < 0.5f) return;
    for (int j = 0; j < NV; j++) {
        float v = ((float)j + 0.5f) / NV;               /* 1 = bottom ring, 0 = top ring */
        float rad = rt + (rb - rt) * v, lift = h * (1.0f - v);
        float slant = sqrtf((rt - rb) * (rt - rb) + h * h) / NV;
        float area = (2.0f * 3.14159265f * rad / NU) * (slant > 0.0f ? slant : 1.0f / NV);
        int ty = (int)(v * 63.999f);
        for (int i = 0; i < NU; i++) {
            float u = ((float)i + 0.5f) / NU;
            int x = (int)floorf(WARPFX_W / 2.0f + sn[i] * rad);
            int y = (int)floorf(WARPFX_CY + cs[i] * rad - lift);
            if (x < 0 || y < 0 || x >= WARPFX_W || y >= WARPFX_H) continue;
            const uint8_t *tp = tex + ((long)ty * 64 + (int)(u * 63.999f)) * 4;
            float k = alpha * (tp[3] / 255.0f) * area / 255.0f;
            float *o = acc + ((long)y * WARPFX_W + x) * 3;
            o[0] += tp[0] * 0.5f * k;
            o[1] += tp[1] * 0.5f * k;
            o[2] += tp[2] * 1.0f * k;
        }
    }
}

/* The 1 s warp loop as WARPFX_N frames, stacked vertically. Without the texture (a build with no converted assets) the
 * same geometry is drawn with a plain bright band, so the warp stays visible. Black stays KEY: the blit skips it. */
static int warpfx_build(SgSurf *out, const char *asset_dir) {
    char path[600];
    snprintf(path, sizeof path, "%s/effects/ring_blue.png", asset_dir);
    int tw = 0, th = 0, n = 0;
    unsigned char *img = stbi_load(path, &tw, &th, &n, 4);
    uint8_t plain[64 * 64 * 4];
    const uint8_t *tex = img;
    if (!img || tw != 64 || th != 64) {
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                uint8_t *p = plain + (y * 64 + x) * 4;
                float d = (y - 48) / 10.0f;
                p[0] = 200; p[1] = 220; p[2] = 255;
                p[3] = (uint8_t)(255.0f * expf(-d * d));
            }
        tex = plain;
    }
    static float sn[WARPFX_NU], cs[WARPFX_NU];
    for (int i = 0; i < WARPFX_NU; i++) {
        float a = ((float)i + 0.5f) / WARPFX_NU * 2.0f * 3.14159265f;
        sn[i] = sinf(a);
        cs[i] = cosf(a);
    }
    float *acc = (float *)malloc(sizeof(float) * 3 * WARPFX_W * WARPFX_H);
    uint16_t *px = (uint16_t *)malloc((size_t)WARPFX_W * WARPFX_H * WARPFX_N * sizeof *px);
    int ok = acc && px;
    for (int f = 0; ok && f < WARPFX_N; f++) {
        memset(acc, 0, sizeof(float) * 3 * WARPFX_W * WARPFX_H);
        for (int copy = 0; copy < 4; copy++) {         /* duplicate: 4, timeBetweenDupli: 1000 of duration 4000 */
            float t = ((float)f / WARPFX_N + (float)copy) / 4.0f;
            warpfx_cylinder(acc, tex, sn, cs, t, 2.0f, 3.3f, 1.1f);
            warpfx_cylinder(acc, tex, sn, cs, t, 1.9f, 3.2f, 1.1f);
        }
        uint16_t *dst = px + (long)f * WARPFX_W * WARPFX_H;
        for (long i = 0; i < (long)WARPFX_W * WARPFX_H; i++) {
            uint8_t o[3];
            for (int c = 0; c < 3; c++) {
                float v = acc[i * 3 + c] * 255.0f;
                o[c] = (uint8_t)(v > 255.0f ? 255.0f : v);
            }
            if ((o[0] | o[1] | o[2]) > 2) {
                uint16_t c = sg_rgb(o[0], o[1], o[2]);
                if (c == KEY) c ^= 1;
                dst[i] = c;
            } else {
                dst[i] = (uint16_t)KEY;
            }
        }
    }
    if (ok) *out = (SgSurf){ px, WARPFX_W, WARPFX_H * WARPFX_N, WARPFX_W };
    else free(px);
    free(acc);
    if (img) stbi_image_free(img);
    return ok;
}

RoRenderer *ro_render_alloc(void) {
    return (RoRenderer *)calloc(1, sizeof(RoRenderer));
}

int ro_render_init(RoRenderer *r, const char *font_path, const char *asset_dir, const char *map_path) {
    /* Text is optional: without a font the game still runs, only the HUD text is missing. */
    if (TTF_Init() == 0) {
        r->font = TTF_OpenFont(font_path, TEXT_PX);   /* the client draws its UI text at 12 px */
        if (!r->font) fprintf(stderr, "font %s: %s (HUD text disabled)\n", font_path, TTF_GetError());
        else {
            /* Bold with mono hinting: the regular face is 1 px wide per stroke, which reads as hairlines on the
             * Miyoo's 2.8" 640x480 panel; hinted bold keeps the hard 1-bit edges at 2 px strokes. */
            TTF_SetFontStyle(r->font, TTF_STYLE_BOLD);
            TTF_SetFontHinting(r->font, TTF_HINTING_MONO);
        }
    } else {
        fprintf(stderr, "TTF_Init: %s (HUD text disabled)\n", TTF_GetError());
    }

    r->fb = (uint16_t *)calloc((size_t)RO_SCREEN_W * RO_SCREEN_H, sizeof *r->fb);
    r->half_px = (uint16_t *)calloc((size_t)(RO_SCREEN_W / 2) * (RO_SCREEN_H / 2), sizeof *r->half_px);
    uint8_t *atlas_px = (uint8_t *)malloc((size_t)RO_ATLAS_SIZE * RO_ATLAS_SIZE * 4);
    if (!r->fb || !r->half_px || !atlas_px) { free(atlas_px); return 0; }
    r->scr = (SgSurf){ r->fb, RO_SCREEN_W, RO_SCREEN_H, RO_SCREEN_W };
    r->half = (SgSurf){ r->half_px, RO_SCREEN_W / 2, RO_SCREEN_H / 2, RO_SCREEN_W / 2 };
    ro_atlas_build(atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    int ok = surf_from_rgba(&r->atlas, atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    free(atlas_px);
    if (!ok) return 0;

    /* Real RO sprites when present; otherwise the procedural placeholder atlas. */
    snprintf(r->asset_dir, sizeof r->asset_dir, "%s", asset_dir);
    if (!warpfx_build(&r->warpfx, asset_dir)) return 0;
    r->hud_on = 1;                 /* the world HUD is on unless a pre-game screen turns it off */
    r->have_spr = 1;
    for (int i = 0; i < SPR_COUNT && r->have_spr; i++)
        if (!load_spr(&r->spr[i], asset_dir, SPR_FILES[i])) r->have_spr = 0;
    if (!r->have_spr) {
        for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
        fprintf(stderr, "player sprites not found in %s, using the placeholder\n", asset_dir);
    }
    load_map_assets(r, map_path);
    return 1;
}

void ro_render_free(RoRenderer *r) {
    if (!r) return;
    surf_free(&r->atlas);
    surf_free(&r->warpfx);
    for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
    for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->var[i].spr);
    mob_spr_clear(r);
    surf_free(&r->gnd.tex);
    ro_rgnd_free(&r->gnd.meta);
    for (int i = 0; i < CHUNK_SLOTS; i++) surf_free(&r->chunk[i].s);
    decor_free(&r->dec);
    for (int i = 0; i < TEXT_CACHE; i++) free(r->text[i].m);
    for (int i = 0; i < ICON_CACHE; i++) surf_free(&r->icon[i].s);
    for (int i = 0; i < UI_CACHE; i++) surf_free(&r->ui_img[i].s);
    for (int i = 0; i < NPC_SPR_CACHE; i++) spr_free(&r->npc[i].spr);
    if (r->font) TTF_CloseFont(r->font);
    if (TTF_WasInit()) TTF_Quit();
    free(r->fb);
    free(r->half_px);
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

/* RO head frames: in the idle action they are head turns (straight, left, right) picked by where the character
 * looks, not an animation, so idle always shows frame 0. Walking and attacking heads follow the body's frame. */
static const SprFrame *head_frame(const Spr *h, const Spr *b, const SprFrame *bf, int group, int facing) {
    const SprFrame *first = spr_frame(h, group, facing, 0);
    if (!first || !bf || group == 0) return first;
    int bi = group * 8 + RO_DIR[facing & 7], hi = bi;
    if (bi >= b->n_actions) bi = RO_DIR[facing & 7];
    if (hi >= h->n_actions) hi = RO_DIR[facing & 7];
    long k = bf - b->a[bi].f;
    if (k < 0 || k >= b->a[bi].n) return first;
    return &h->a[hi].f[k % h->a[hi].n];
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
    /* Solid, not blended: the client's UI face is a 1-bit bitmap (Gulim through GDI), so its glyph edges are hard.
     * Blended text left a grey fringe that read as blur on cobblestone, and the 4-way outline then thickened it. */
    SDL_Surface *src = TTF_RenderUTF8_Solid(r->font, s, (SDL_Color){ 255, 255, 255, 255 });
    if (!src) src = TTF_RenderUTF8_Blended(r->font, s, (SDL_Color){ 255, 255, 255, 255 });
    if (!src) return NULL;
    SDL_Surface *surf = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(src);
    if (!surf) return NULL;
    uint8_t *m = (uint8_t *)realloc(lru->m, (size_t)surf->w * surf->h);
    if (!m) { SDL_FreeSurface(surf); return NULL; }
    lru->m = m;
    for (int yy = 0; yy < surf->h; yy++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)surf->pixels + (size_t)yy * surf->pitch);
        for (int xx = 0; xx < surf->w; xx++) m[(size_t)yy * surf->w + xx] = (row[xx] >> 24) >= 128 ? 255 : 0;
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
    /* The client outlines its text: one black pass in each direction, then the glyphs (a 2-pass shadow is too
     * thin at 12 px and the HUD sits on bright cobblestone). */
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x - 1, (int)y, sg_rgb(0, 0, 0), 24);
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x + 1, (int)y, sg_rgb(0, 0, 0), 24);
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x, (int)y - 1, sg_rgb(0, 0, 0), 24);
    sg_mask(&r->scr, t->m, t->w, t->h, (int)x, (int)y + 1, sg_rgb(0, 0, 0), 24);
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
/* UI chrome image <asset_dir>/ui/<name>.png, loaded on first use; NULL when missing (caller draws its own
 * fallback, so an asset-free build still has a usable menu). */
static const SgSurf *ui_image(RoRenderer *r, const char *name) {
    for (int i = 0; i < UI_CACHE; i++)
        if (r->ui_img[i].name[0] && strcmp(r->ui_img[i].name, name) == 0)
            return r->ui_img[i].s.px ? &r->ui_img[i].s : NULL;
    UiSlot *e = NULL;
    for (int i = 0; i < UI_CACHE && !e; i++) if (!r->ui_img[i].name[0]) e = &r->ui_img[i];
    if (!e) return NULL;   /* the set is small and fixed: never evict */
    snprintf(e->name, sizeof e->name, "%s", name);
    char path[512];
    snprintf(path, sizeof path, "%s/ui/%s.png", r->asset_dir, name);
    if (!load_png(&e->s, path)) return NULL;
    return &e->s;
}

/* The client's window chrome: a left cap, a stretched middle and a right cap (tabs, buttons), h = the middle's
 * height. Rows are drawn only when all three pieces exist. */
int ro_draw_ui3(RoRenderer *r, const char *l, const char *m, const char *rt, int x, int y, int w) {
    const SgSurf *sl = ui_image(r, l), *sm = ui_image(r, m), *sr = ui_image(r, rt);
    if (!sl || !sm || !sr || w < sl->w + sr->w) return 0;
    sg_blit_key(&r->scr, sl, 0, 0, sl->w, sl->h, x, y, (uint16_t)KEY);
    sg_blit_key(&r->scr, sr, 0, 0, sr->w, sr->h, x + w - sr->w, y, (uint16_t)KEY);
    const int32_t uv[8] = { 0, 0, sm->w << 16, 0, 0, sm->h << 16, sm->w << 16, sm->h << 16 };
    sg_quad_key(&r->scr, x + sl->w, y, x + w - sr->w, y + sm->h, sm, uv, (uint16_t)KEY);
    return sm->h;
}

/* A menu icon (<asset_dir>/ui/menu_icon/<name>.png) scaled into w x h; 0 when the file is missing. */
int ro_draw_ui_icon(RoRenderer *r, const char *name, int x, int y, int w, int h) {
    const SgSurf *s = ui_image(r, name);
    if (!s || w <= 0 || h <= 0) return 0;
    const int32_t uv[8] = { 0, 0, s->w << 16, 0, 0, s->h << 16, s->w << 16, s->h << 16 };
    sg_quad_key(&r->scr, x, y, x + w, y + h, s, uv, (uint16_t)KEY);
    return 1;
}

/* Nine-slice of the client's own flat window (basic_interface\sysbox_comparison_*: 14x14 rounded tiles, white
 * highlight, 1 px black rule, light blue body). Corners go down 1:1, the edges stretch along one axis and the body
 * tile stretches over the middle, so the frame survives any window size. 0 when the pieces are missing, and the
 * caller keeps its drawn fallback. */
#define UI9 14
static void ui9_part(RoRenderer *r, const SgSurf *s, int dx, int dy, int dw, int dh) {
    const int32_t uv[8] = { 0, 0, s->w << 16, 0, 0, s->h << 16, s->w << 16, s->h << 16 };
    sg_quad_key(&r->scr, dx, dy, dx + dw, dy + dh, s, uv, (uint16_t)KEY);
}

static int ui9_window(RoRenderer *r, int x, int y, int w, int h) {
    const SgSurf *lu = ui_image(r, "sysbox_comparison_lu"), *mu = ui_image(r, "sysbox_comparison_mu");
    const SgSurf *ru = ui_image(r, "sysbox_comparison_ru"), *lm = ui_image(r, "sysbox_comparison_lm");
    const SgSurf *bg = ui_image(r, "sysbox_comparison_bg"), *rm = ui_image(r, "sysbox_comparison_rm");
    const SgSurf *ld = ui_image(r, "sysbox_comparison_ld"), *md = ui_image(r, "sysbox_comparison_md");
    const SgSurf *rd = ui_image(r, "sysbox_comparison_rd");
    if (!lu || !mu || !ru || !lm || !bg || !rm || !ld || !md || !rd) return 0;
    if (w < 2 * UI9 + 2 || h < 2 * UI9 + 2) return 0;
    int iw = w - 2 * UI9, ih = h - 2 * UI9;
    ui9_part(r, lu, x, y, UI9, UI9);
    ui9_part(r, ru, x + w - UI9, y, UI9, UI9);
    ui9_part(r, ld, x, y + h - UI9, UI9, UI9);
    ui9_part(r, rd, x + w - UI9, y + h - UI9, UI9, UI9);
    ui9_part(r, mu, x + UI9, y, iw, UI9);
    ui9_part(r, md, x + UI9, y + h - UI9, iw, UI9);
    ui9_part(r, lm, x, y + UI9, UI9, ih);
    ui9_part(r, rm, x + w - UI9, y + UI9, UI9, ih);
    ui9_part(r, bg, x + UI9, y + UI9, iw, ih);
    return 1;
}

/* Window frame: the client's own 9-slice when the UI bitmaps are installed, else the colours sampled from
 * login_interface\win_select.bmp (#C2C2C2 border, white body, glossy blue title bar, black rule under it). */
#define PANEL_BAR 16
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *title) {
    static const int stop[3][3] = { { 0xA8, 0xBE, 0xE0 }, { 0x5A, 0x76, 0xA8 }, { 0x8B, 0xA6, 0xD2 } };
    int framed = ui9_window(r, x, y, w, h);
    if (!framed) {
        sg_fill(&r->scr, x - 1, y - 1, w + 2, h + 2, sg_rgb(0xC2, 0xC2, 0xC2));
        sg_fill(&r->scr, x, y, w, h, sg_rgb(255, 255, 255));
    }
    int bx = x + 3, by = y + 3, bw = w - 6;   /* the title sits inside the frame, the way the client draws it */
    for (int i = 0; i < PANEL_BAR; i++) {   /* gloss: light at the top, deep blue in the middle, light at the foot */
        const int *lo, *hi;
        float t;
        if (i < PANEL_BAR / 2) { lo = stop[0]; hi = stop[1]; t = (float)i / (float)(PANEL_BAR / 2 - 1); }
        else { lo = stop[1]; hi = stop[2]; t = (float)(i - PANEL_BAR / 2) / (float)(PANEL_BAR - 1 - PANEL_BAR / 2); }
        sg_fill(&r->scr, bx, by + i, bw, 1,
                sg_rgb((int)(lo[0] + (hi[0] - lo[0]) * t), (int)(lo[1] + (hi[1] - lo[1]) * t),
                       (int)(lo[2] + (hi[2] - lo[2]) * t)));
    }
    sg_fill(&r->scr, bx, by + PANEL_BAR, bw, 1, sg_rgb(0x3A, 0x46, 0x60));
    if (title) {   /* centred, white with the client's one-pixel dark shadow */
        int tx = x + (w - ro_text_width(r, title)) / 2;
        ro_draw_text(r, title, tx + 1, by + 3, 0x1E, 0x28, 0x3C);
        ro_draw_text(r, title, tx, by + 2, 255, 255, 255);
    }
}

/* 24x24 item icon from <assets>/icons/<id>.png (tools/ro_assets.sh), the placeholder atlas when there is none.
 * Slots are least-recently-used, the same scheme text_get uses: a direct-mapped id % ICON_CACHE slot let two ids
 * that differ by a multiple of ICON_CACHE evict each other every frame, so a shop that lists them both reloaded a
 * PNG per row per frame. */
void ro_draw_icon(RoRenderer *r, int id, int x, int y) {
    IconSlot *slot = NULL, *lru = &r->icon[0];
    for (int i = 0; i < ICON_CACHE; i++) {
        IconSlot *c = &r->icon[i];
        if (c->id == id) { c->used = ++r->icon_clock; slot = c; break; }
        if (c->id == 0 || c->used < lru->used) lru = c;
    }
    if (!slot) {
        /* lru is either a free slot (id 0) or the least recently drawn one; both are safe to overwrite. */
        slot = lru;
        surf_free(&slot->s);
        slot->id = id;
        char path[512];
        snprintf(path, sizeof path, "%s/icons/%d.png", r->asset_dir, id);
        FILE *f = fopen(path, "rb");
        if (f) { fclose(f); load_png(&slot->s, path); }
        slot->used = ++r->icon_clock;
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

/* NPC sprite sprites/npc_<name>, loaded on first use with LRU eviction; NULL when missing (not drawn). */
static const Spr *npc_sprite(RoRenderer *r, const char *name) {
    NpcSpr *lru = &r->npc[0];
    for (int i = 0; i < NPC_SPR_CACHE; i++) {
        NpcSpr *c = &r->npc[i];
        if (c->name[0] && strcmp(c->name, name) == 0) {
            c->used = ++r->npc_clock;
            return c->ok ? &c->spr : NULL;
        }
        if (!c->name[0] || (lru->name[0] && c->used < lru->used)) lru = c;
    }
    spr_free(&lru->spr);
    snprintf(lru->name, sizeof lru->name, "%s", name);
    char file[64];
    snprintf(file, sizeof file, "npc_%s", name);
    lru->ok = load_spr(&lru->spr, r->asset_dir, file);
    lru->used = ++r->npc_clock;
    r->npc_loads++;
    return lru->ok ? &lru->spr : NULL;
}

/* Rasterise ground chunk (ccx, ccy) into s: gnd cells overlapping it, black where the map has none. */
static int chunk_draw(RoRenderer *r, SgSurf *s, int ccx, int ccy) {
    long before = r->prof.cells;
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
    return (int)(r->prof.cells - before);
}

/* Cached chunk surface for (ccx, ccy); renders it into the least recently used slot on a miss.
 * NULL only if a slot buffer cannot be allocated. */
static const SgSurf *chunk_get(RoRenderer *r, int ccx, int ccy, int *cells) {
    *cells = 0;
    Chunk *lru = &r->chunk[0];
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        Chunk *c = &r->chunk[i];
        if (c->valid && c->cx == ccx && c->cy == ccy) { c->used = ++r->chunk_clock; *cells = c->cells; return &c->s; }
        if (!c->valid || c->used < lru->used) lru = c;
    }
    if (!lru->s.px) {
        uint16_t *px = (uint16_t *)malloc((size_t)CHUNK_PX * CHUNK_PX * sizeof *px);
        if (!px) return NULL;
        lru->s = (SgSurf){ px, CHUNK_PX, CHUNK_PX, CHUNK_PX };
    }
    lru->cells = chunk_draw(r, &lru->s, ccx, ccy);
    lru->cx = ccx; lru->cy = ccy; lru->valid = 1; lru->used = ++r->chunk_clock;
    *cells = lru->cells;
    return &lru->s;
}

/* ---- camera: eight 45-degree steps, the way the RO client turns ---- */

void ro_render_rotate(RoRenderer *r, int dir)
{
    if (r) r->yaw = (r->yaw + dir) & (RO_VIEW_STEPS - 1);
}

int ro_render_yaw(const RoRenderer *r)
{
    return r ? r->yaw : 0;
}

typedef struct { int yaw; float px, py, vx, vy; } Cam;   /* pivot, clamped view-centre offset */

static float cam_x(const Cam *c, float wx, float wy)
{
    float rx, ry;
    ro_view_rot(c->yaw, wx - c->px, wy - c->py, &rx, &ry);
    return (rx - c->vx) * ZOOM + RO_SCREEN_W * 0.5f;
}

static float cam_y(const Cam *c, float wx, float wy)
{
    float rx, ry;
    ro_view_rot(c->yaw, wx - c->px, wy - c->py, &rx, &ry);
    return (ry - c->vy) * ZOOM + RO_SCREEN_H * 0.5f;
}

/* Depth along the view's down axis; smaller is farther, drawn first. */
static float cam_depth(const Cam *c, float wx, float wy)
{
    float rx, ry;
    ro_view_rot(c->yaw, wx - c->px, wy - c->py, &rx, &ry);
    return ry - c->vy;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Pivot on the player; the view centre is clamped so the visible rectangle stays inside the turned map. */
static void cam_init(Cam *c, const RoWorld *w, int yaw)
{
    const RoPlayer *p = RO_PL(w);
    c->yaw = yaw & (RO_VIEW_STEPS - 1);
    c->px = p->pos.x + 24.0f;
    c->py = p->pos.y + 40.0f;
    const float mw = (float)(w->map.w * RO_TILE), mh = (float)(w->map.h * RO_TILE);
    const float hw = RO_SCREEN_W / (2.0f * ZOOM), hh = RO_SCREEN_H / (2.0f * ZOOM);
    const float xs[4] = { 0, mw, 0, mw }, ys[4] = { 0, 0, mh, mh };
    float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    for (int i = 0; i < 4; i++) {
        float rx, ry;
        ro_view_rot(c->yaw, xs[i] - c->px, ys[i] - c->py, &rx, &ry);
        minx = fminf(minx, rx); maxx = fmaxf(maxx, rx);
        miny = fminf(miny, ry); maxy = fmaxf(maxy, ry);
    }
    c->vx = maxx - minx <= 2.0f * hw ? (minx + maxx) * 0.5f : clampf(0, minx + hw, maxx - hw);
    c->vy = maxy - miny <= 2.0f * hh ? (miny + maxy) * 0.5f : clampf(0, miny + hh, maxy - hh);
}

/* World-space bounding box of the visible screen rectangle. */
static void cam_world_box(const Cam *c, float box[4])
{
    const float sx[4] = { 0, RO_SCREEN_W, 0, RO_SCREEN_W }, sy[4] = { 0, 0, RO_SCREEN_H, RO_SCREEN_H };
    float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    for (int i = 0; i < 4; i++) {
        float rx = (sx[i] - RO_SCREEN_W * 0.5f) / ZOOM + c->vx;
        float ry = (sy[i] - RO_SCREEN_H * 0.5f) / ZOOM + c->vy;
        float ux, uy;
        ro_view_unrot(c->yaw, rx, ry, &ux, &uy);
        minx = fminf(minx, c->px + ux); maxx = fmaxf(maxx, c->px + ux);
        miny = fminf(miny, c->py + uy); maxy = fmaxf(maxy, c->py + uy);
    }
    box[0] = minx; box[1] = miny; box[2] = maxx; box[3] = maxy;
}

/* Ground cells as turned textured parallelograms. The screen-space chunk cache only holds for an
 * axis-aligned view, so a turned camera rasterises the cells directly; one cell is 2 GAT cells wide. */
static void ground_rotated(RoRenderer *r, const Cam *c, SgSurf *dst, float scale)
{
    const float C = 2.0f * RO_TILE;
    const int tw = r->gnd.tex.w, th = r->gnd.tex.h;
    float box[4];
    cam_world_box(c, box);
    int gx0 = (int)floorf(box[0] / C), gx1 = (int)floorf(box[2] / C);
    int gy0 = (int)floorf(box[1] / C), gy1 = (int)floorf(box[3] / C);
    if (gx0 < 0) gx0 = 0;
    if (gy0 < 0) gy0 = 0;
    if (gx1 > r->gnd.w - 1) gx1 = r->gnd.w - 1;
    if (gy1 > r->gnd.h - 1) gy1 = r->gnd.h - 1;
    float exx, exy, eyx, eyy;
    ro_view_rot(c->yaw, C * ZOOM * scale, 0, &exx, &exy);
    ro_view_rot(c->yaw, 0, C * ZOOM * scale, &eyx, &eyy);
    const float ox = dst->w * 0.5f, oy = dst->h * 0.5f;
    const float su = (float)tw / 65535.0f, sv = (float)th / 65535.0f;
    for (int gy = gy0; gy <= gy1; gy++)
        for (int gx = gx0; gx <= gx1; gx++) {
            const GndCell *cell = &r->gnd.c[gy * r->gnd.w + gx];
            if (cell->slot == 255) continue;
            float u0 = cell->uv[0] * su, v0 = cell->uv[1] * sv;
            float ux = (cell->uv[2] - cell->uv[0]) * su, vx = (cell->uv[3] - cell->uv[1]) * sv;
            float uy = (cell->uv[4] - cell->uv[0]) * su, vy = (cell->uv[5] - cell->uv[1]) * sv;
            r->prof.cells++;
            sg_affine_quad(dst, (cam_x(c, gx * C, gy * C) - RO_SCREEN_W * 0.5f) * scale + ox,
                           (cam_y(c, gx * C, gy * C) - RO_SCREEN_H * 0.5f) * scale + oy, exx, exy, eyx, eyy,
                           &r->gnd.tex, u0, v0, ux, vx, uy, vy, cell->rgb[0], cell->rgb[1], cell->rgb[2], -1);
        }
}

/* Flat decor (flower beds, floor blocks, tree bases, graves): the client draws these as geometry lying on the
 * ground, so a billboard turns them into a patch of lawn pasted over the pavement. They are plane-projected
 * instead: ro_decor.py renders the model from above and the quad is mapped through the same camera transform as a
 * ground cell, so it lies flat at every camera angle. Drawn with the ground, before any entity, so the player
 * walks over it. */
static void draw_flat_decor(RoRenderer *r, const Cam *c, SgSurf *dst, float scale)
{
    if (!r->dec.meta.n_types || !r->dec.tex) return;
    const float ox = dst->w * 0.5f, oy = dst->h * 0.5f;
    float box[4];
    cam_world_box(c, box);
    for (int i = 0; i < r->dec.meta.n_inst; i++) {
        const RoDecInst *d = &r->dec.meta.i[i];
        const RoDecType *t = ro_rdec_view(&r->dec.meta, d->type, ro_rdec_view_index(&r->dec.meta, d->type, c->yaw));
        if (!(t->flags & RO_DEC_FLAT)) continue;
        float fw = (float)t->fw * 0.01f, fd = (float)t->fd * 0.01f;   /* cells */
        float x0 = (d->x - fw * 0.5f) * RO_TILE, y0 = (d->y - fd * 0.5f) * RO_TILE;
        float x1 = x0 + fw * RO_TILE, y1 = y0 + fd * RO_TILE;
        if (x1 < box[0] || x0 > box[2] || y1 < box[1] || y0 > box[3]) continue;
        const SgSurf *tex = decor_tex(&r->dec, d->type, c->yaw);
        if (!tex) continue;
        float exx, exy, eyx, eyy;
        ro_view_rot(c->yaw, fw * RO_TILE * ZOOM * scale, 0, &exx, &exy);
        ro_view_rot(c->yaw, 0, fd * RO_TILE * ZOOM * scale, &eyx, &eyy);
        float px = (cam_x(c, x0, y0) - RO_SCREEN_W * 0.5f) * scale + ox;
        float py = (cam_y(c, x0, y0) - (float)d->lift - RO_SCREEN_H * 0.5f) * scale + oy;
        sg_affine_quad(dst, px, py, exx, exy, eyx, eyy, tex, 0, 0, (float)tex->w, 0, 0, (float)tex->h,
                       255, 255, 255, (int)KEY);
        r->prof.sprites++;
    }
}

/* Placeholder tiles for a turned camera, from the procedural atlas. */
static void tiles_rotated(RoRenderer *r, const RoWorld *w, const Cam *c, SgSurf *dst, float scale)
{
    float box[4];
    cam_world_box(c, box);
    int tx0 = (int)floorf(box[0] / RO_TILE), tx1 = (int)floorf(box[2] / RO_TILE);
    int ty0 = (int)floorf(box[1] / RO_TILE), ty1 = (int)floorf(box[3] / RO_TILE);
    float exx, exy, eyx, eyy;
    ro_view_rot(c->yaw, (float)RO_TILE * ZOOM * scale, 0, &exx, &exy);
    ro_view_rot(c->yaw, 0, (float)RO_TILE * ZOOM * scale, &eyx, &eyy);
    const float ox = dst->w * 0.5f, oy = dst->h * 0.5f;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++) {
            int t = ro_map_tile(w, tx, ty);
            if (t < 0) continue;
            float u0, v0, u1, v1;
            ro_atlas_tile_uv(t, &u0, &v0, &u1, &v1);
            r->prof.cells++;
            sg_affine_quad(dst, (cam_x(c, tx * RO_TILE, ty * RO_TILE) - RO_SCREEN_W * 0.5f) * scale + ox,
                           (cam_y(c, tx * RO_TILE, ty * RO_TILE) - RO_SCREEN_H * 0.5f) * scale + oy, exx, exy, eyx, eyy,
                           &r->atlas, u0 * RO_ATLAS_SIZE, v0 * RO_ATLAS_SIZE,
                           (u1 - u0) * RO_ATLAS_SIZE, (v1 - v0) * RO_ATLAS_SIZE, 0, 0, 255, 255, 255, (int)KEY);
        }
}

void ro_render_finish_transition(RoRenderer *r) {
    if (r) r->fade_start = (double)SDL_GetTicks64() - FADE_MS;
}

/* On-demand monster sprite lookup with byte-bounded LRU eviction (#160 W2).
 * Caller consumes the returned Spr immediately (never retained across another mob_sprite call). */
static const Spr *mob_sprite(RoRenderer *r, int t) {
    if (t < 0 || t >= RO_MAX_MOB_DEFS || t >= ro_mon_count()) return NULL;
    if (r->mspr_bad[t]) return NULL;
    if (r->mspr[t].tex.px) {
        r->mspr_used[t] = ++r->mspr_clock;
        return &r->mspr[t];
    }
    const char *name = ro_mon_def(t)->sprite;
    char path[512];
    long len;
    Spr s;
    memset(&s, 0, sizeof s);
    snprintf(path, sizeof path, "%s/sprites/%s.rspr", r->asset_dir, name);
    uint8_t *b = (uint8_t *)ro_slurp(path, &len);
    int ok = ro_rspr_parse(b, len, &s.meta);
    free(b);
    if (!ok) {
        r->mspr_bad[t] = 1;
        return NULL;
    }
    s.n_actions = s.meta.n_actions;
    s.a = s.meta.a;
    const long need = (long)s.meta.atlas_w * (long)s.meta.atlas_h * 2L;
    /* Reject sheets that cannot fit within MOB_SPR_BUDGET alone before evicting any resident mob. */
    if (need <= 0 || need > MOB_SPR_BUDGET) {
        spr_free(&s);
        r->mspr_bad[t] = 1;
        return NULL;
    }
    /* Verify the companion PNG exists before evicting valid resident sprites (prevents false evictions). */
    snprintf(path, sizeof path, "%s/sprites/%s.png", r->asset_dir, name);
    FILE *probe = fopen(path, "rb");
    if (!probe) {
        spr_free(&s);
        r->mspr_bad[t] = 1;
        return NULL;
    }
    fclose(probe);
    if (!load_png(&s.tex, path) || s.tex.w != s.meta.atlas_w || s.tex.h != s.meta.atlas_h) {
        spr_free(&s);
        r->mspr_bad[t] = 1;
        return NULL;
    }
    int lim = ro_mon_count();
    if (lim > RO_MAX_MOB_DEFS) lim = RO_MAX_MOB_DEFS;
    while (r->mspr_bytes + need > MOB_SPR_BUDGET) {
        int lru = -1;
        for (int i = 0; i < lim; i++)
            if (r->mspr[i].tex.px && (lru < 0 || r->mspr_used[i] < r->mspr_used[lru])) lru = i;
        if (lru < 0) break;
        r->mspr_bytes -= (long)r->mspr[lru].tex.w * (long)r->mspr[lru].tex.h * 2L;
        spr_free(&r->mspr[lru]);
        r->mspr_evictions++;
    }
    r->mspr[t] = s;
    r->mspr_used[t] = ++r->mspr_clock;
    r->mspr_bytes += need;
    r->mspr_loads++;
    if (r->mspr_bytes > r->mspr_peak) r->mspr_peak = r->mspr_bytes;
    return &r->mspr[t];
}

void ro_render_frame(RoRenderer *r, const RoWorld *w)
{
    if (w->map_gen != r->map_gen || strcmp(w->map.name, r->map_name) != 0) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s.rmap", w->dir, w->map.name);
        double load_t = prof_now();
        load_map_assets(r, path);
        /* Warp cost on the device log: the plan's budget is under ~2 s per map change. */
        printf("mapload %s %.0f ms\n", w->map.name, prof_now() - load_t);
        r->map_gen = w->map_gen;
        r->fade_start = (double)SDL_GetTicks64();   /* black now, the new map fades in over FADE_MS */
        memset(r->moving, 0, sizeof r->moving);
        r->last_pos_ok = 0;
    }
    double prof_t = prof_now();
    r->prof.frames++;
    SgSurf *scr = &r->scr;
    Cam cam;
    cam_init(&cam, w, r->yaw);
    /* The chunk path covers the whole screen. A turned view renders into the half buffer (or the screen when
     * that buffer is missing), and the half buffer is upscaled over the whole frame. */
    if (!r->gnd.c || (cam.yaw != 0 && !r->half.px)) sg_fill(scr, 0, 0, RO_SCREEN_W, RO_SCREEN_H, 0);
    prof_mark(r, RP_CLEAR, &prof_t);

    const RoPlayer *p = RO_PL(w);

    long raster_before = r->prof.cells;
    if (r->gnd.c && cam.yaw == 0) {
        /* camera in screen px: world origin maps to -camx, matching the chunk blit below */
        int camx = (int)floorf((cam.px + cam.vx - RO_SCREEN_W / (2.0f * ZOOM)) * ZOOM);
        int camy = (int)floorf((cam.py + cam.vy - RO_SCREEN_H / (2.0f * ZOOM)) * ZOOM);
        int c0x = (int)floorf((float)camx / CHUNK_PX), c0y = (int)floorf((float)camy / CHUNK_PX);
        int c1x = (camx + RO_SCREEN_W - 1) / CHUNK_PX, c1y = (camy + RO_SCREEN_H - 1) / CHUNK_PX;
        for (int ccy = c0y; ccy <= c1y; ccy++)
            for (int ccx = c0x; ccx <= c1x; ccx++) {
                int cells;
                const SgSurf *cs = chunk_get(r, ccx, ccy, &cells);
                if (cs) {
                    sg_blit(scr, cs, 0, 0, CHUNK_PX, CHUNK_PX, ccx * CHUNK_PX - camx, ccy * CHUNK_PX - camy);
                    r->prof.ground_submits += cells;
                }
                else sg_fill(scr, ccx * CHUNK_PX - camx, ccy * CHUNK_PX - camy, CHUNK_PX, CHUNK_PX, 0);
            }
        draw_flat_decor(r, &cam, scr, 1.0f);
    } else if (r->gnd.c) {
        if (r->half.px) {
            sg_fill(&r->half, 0, 0, r->half.w, r->half.h, 0);
            ground_rotated(r, &cam, &r->half, 0.5f);
            draw_flat_decor(r, &cam, &r->half, 0.5f);
            sg_scale2x(scr, &r->half);
        } else {
            ground_rotated(r, &cam, scr, 1.0f);
            draw_flat_decor(r, &cam, scr, 1.0f);
        }
    } else if (cam.yaw == 0) {
        int tx0 = (int)floorf((cam.px + cam.vx - RO_SCREEN_W / (2 * ZOOM)) / RO_TILE);
        int ty0 = (int)floorf((cam.py + cam.vy - RO_SCREEN_H / (2 * ZOOM)) / RO_TILE);
        for (int ty = ty0; ty <= ty0 + (int)(RO_SCREEN_H / (ZOOM * RO_TILE)) + 1; ty++)
            for (int tx = tx0; tx <= tx0 + (int)(RO_SCREEN_W / (ZOOM * RO_TILE)) + 1; tx++) {
                int t = ro_map_tile(w, tx, ty);
                if (t < 0) continue;
                float u0, v0, u1, v1;
                ro_atlas_tile_uv(t, &u0, &v0, &u1, &v1);
                r->prof.cells++;
                atlas_quad(r, (int)floorf(cam_x(&cam, tx * RO_TILE, ty * RO_TILE)),
                           (int)floorf(cam_y(&cam, tx * RO_TILE, ty * RO_TILE)),
                           (int)floorf(cam_x(&cam, (tx + 1) * RO_TILE, (ty + 1) * RO_TILE)),
                           (int)floorf(cam_y(&cam, (tx + 1) * RO_TILE, (ty + 1) * RO_TILE)), u0, v0, u1, v1);
            }
    } else {
        if (r->half.px) {
            sg_fill(&r->half, 0, 0, r->half.w, r->half.h, 0);
            tiles_rotated(r, w, &cam, &r->half, 0.5f);
            sg_scale2x(scr, &r->half);
        } else {
            tiles_rotated(r, w, &cam, scr, 1.0f);
        }
    }

    if (!(r->gnd.c && cam.yaw == 0)) r->prof.ground_submits += r->prof.cells - raster_before;

    /* warp portals: the generated ring effect (warpfx_build), centred on the warp cell. */
    /* Screen positions of the on-screen warps, nearest to the player first, then only the first MAX_VIS_WARPS are
     * drawn. Selection is by world distance so the cap does not flicker with camera drift, and insertion sort
     * keeps it allocation-free (the game loop never allocates). */
    int warp_i[MAX_VIS_WARPS], warp_n = 0;
    long warp_d2[MAX_VIS_WARPS];
    for (int i = 0; i < w->map.n_warps; i++) {
        const RoWarp *wp = &w->map.warps[i];
        int fx = (int)floorf(cam_x(&cam, wp->x * RO_TILE + 24, wp->y * RO_TILE + 24));
        int fy = (int)floorf(cam_y(&cam, wp->x * RO_TILE + 24, wp->y * RO_TILE + 24));
        if (fx < -40 || fx > RO_SCREEN_W + 40 || fy < -40 || fy > RO_SCREEN_H + 40) continue;
        long dx = (long)wp->x * RO_TILE - (long)p->pos.x, dy = (long)wp->y * RO_TILE - (long)p->pos.y;
        long d2 = dx * dx + dy * dy;
        /* full and this one is farther than the current far end: the cap already holds 8 nearer warps */
        if (warp_n == MAX_VIS_WARPS && d2 >= warp_d2[MAX_VIS_WARPS - 1]) continue;
        /* shift the sorted tail right, dropping the old last entry when the window is full */
        int j = warp_n < MAX_VIS_WARPS ? warp_n++ : MAX_VIS_WARPS - 1;
        while (j > 0 && warp_d2[j - 1] > d2) { warp_d2[j] = warp_d2[j - 1]; warp_i[j] = warp_i[j - 1]; j--; }
        warp_d2[j] = d2;
        warp_i[j] = i;
    }
    /* drawn in the depth-sorted pass below (kind 5): drawn with the ground, a billboard standing behind the warp
     * painted over it (test_content B01 portal) */
    prof_mark(r, RP_GROUND, &prof_t);

    /* animation state from movement since last frame */
    for (int i = 0; i < w->n_mons + w->n_players; i++) {
        RVec2 cur = i < w->n_mons ? w->mons[i].pos : w->players[i - w->n_mons].pos;
        int jumped = r->last_pos_ok && (cur.x != r->last_pos[i].x || cur.y != r->last_pos[i].y);
        r->moving[i] = jumped ? 6 : (r->moving[i] > 0 ? r->moving[i] - 1 : 0);
        r->last_pos[i] = cur;
    }
    r->last_pos_ok = 1;
    int t_ms = w->tick * RO_TICK_MS;

    /* kind 0 monster, 1 item, 2 player (idx = player slot), 3 decor, 4 NPC, 5 warp portal */
    typedef struct { float y; int kind; int idx; } Ent;
    Ent ents[RO_MAX_MONSTERS + RO_MAX_GROUND_ITEMS + RO_MAX_PLAYERS + MAX_VIS_DECOR + RO_MAX_NPCS + MAX_VIS_WARPS];
    int n = 0;
    for (int k = 0; k < warp_n; k++) {
        const RoWarp *wp = &w->map.warps[warp_i[k]];
        ents[n++] = (Ent){ cam_depth(&cam, wp->x * RO_TILE + 24, wp->y * RO_TILE + 24), 5, warp_i[k] };
    }
    for (int i = 0; i < w->map.n_npcs; i++) {
        const RoNpc *np = &w->map.npcs[i];
        if (np->hidden) continue;   /* disablenpc / hideonnpc */
        float wx = np->x * RO_TILE + 24, wy = np->y * RO_TILE + 40;
        float fx = cam_x(&cam, wx, wy), fy = cam_y(&cam, wx, wy);
        if (fx > -80 && fx < RO_SCREEN_W + 80 && fy > -20 && fy < RO_SCREEN_H + 120)
            ents[n++] = (Ent){ cam_depth(&cam, wx, wy), 4, i };
    }
    /* visible decor; the sort key is the billboard's foot in view space */
    for (int i = 0, nd = 0; i < r->dec.meta.n_inst && nd < MAX_VIS_DECOR; i++) {
        const RoDecInst *d = &r->dec.meta.i[i];
        const RoDecType *t = ro_rdec_view(&r->dec.meta, d->type, ro_rdec_view_index(&r->dec.meta, d->type, cam.yaw));
        if (t->flags & RO_DEC_FLAT) continue;   /* drawn with the ground, not as a billboard */
        float s = (float)d->scale / 100.0f;
        float fx = cam_x(&cam, d->x * RO_TILE, d->y * RO_TILE);
        float fy = cam_y(&cam, d->x * RO_TILE, d->y * RO_TILE) - (float)d->lift;
        if (fx + (float)(t->w - t->ax) * s < 0 || fx - (float)t->ax * s > RO_SCREEN_W ||
            fy + (float)(t->h - t->ay) * s < 0 || fy - (float)t->ay * s > RO_SCREEN_H) continue;
        ents[n++] = (Ent){ cam_depth(&cam, d->x * RO_TILE, d->y * RO_TILE), 3, i };
        nd++;
    }
    for (int i = 0; i < w->n_mons; i++)
        if (w->mons[i].state != RO_MON_DEAD)
            ents[n++] = (Ent){ cam_depth(&cam, w->mons[i].pos.x + 24, w->mons[i].pos.y + 40), 0, i };
    for (int i = 0; i < w->n_items; i++)
        ents[n++] = (Ent){ cam_depth(&cam, w->items[i].pos.x + 24, w->items[i].pos.y + 40), 1, i };
    for (int i = 0; i < w->n_players; i++)
        ents[n++] = (Ent){ cam_depth(&cam, w->players[i].pos.x + 24, w->players[i].pos.y + 40), 2, i };
    for (int i = 1; i < n; i++) {
        Ent k = ents[i];
        int j = i - 1;
        while (j >= 0 && ents[j].y > k.y) { ents[j + 1] = ents[j]; j--; }
        ents[j + 1] = k;
    }

    r->dec.frame++;
    r->prof.sprites += n;
    prof_mark(r, RP_SPRITE, &prof_t); /* sorting counts as sprite work */

    /* shadows first so no sprite is covered by another's shadow */
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 1 || ents[i].kind == 3 || ents[i].kind == 5) continue;
        RVec2 pos = ents[i].kind == 0 ? w->mons[ents[i].idx].pos
                  : ents[i].kind == 2 ? w->players[ents[i].idx].pos : p->pos;
        sg_ellipse_blend(scr, (int)floorf(cam_x(&cam, pos.x + 24, pos.y + 40)),
                         (int)floorf(cam_y(&cam, pos.x + 24, pos.y + 40)), 9, 3, sg_rgb(0, 0, 0), 8);
    }

    /* the monster A would hit: a red ring at its feet, so the target is never a guess */
    int tgt = ro_attack_target(w);
    if (tgt >= 0) {
        RVec2 tp = w->mons[tgt].pos;
        int fx = (int)floorf(cam_x(&cam, tp.x + 24, tp.y + 40)), fy = (int)floorf(cam_y(&cam, tp.x + 24, tp.y + 40));
        sg_ellipse_blend(scr, fx, fy, 15, 6, sg_rgb(230, 60, 50), 14);
        sg_ellipse_blend(scr, fx, fy, 11, 4, sg_rgb(0, 0, 0), 10);
    }

    prof_mark(r, RP_SHADOW, &prof_t);

    int player_drawn = 0;
    /* Screen boxes of the NPCs already drawn. A decor billboard that sorts in front of an NPC and covers it is
     * dithered, so the NPC keeps showing through the same way the player does. */
    int npc_drawn = 0;
    int npc_box[RO_MAX_NPCS][4];
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 2) player_drawn = 1;
        if (ents[i].kind == 0) {
            const RoMonster *m = &w->mons[ents[i].idx];
            float fx = cam_x(&cam, m->pos.x + 24, m->pos.y + 40);
            float fy = cam_y(&cam, m->pos.x + 24, m->pos.y + 40);
            if (fx < -160 || fx > RO_SCREEN_W + 160 || fy < -160 || fy > RO_SCREEN_H + 160) continue;
            int vface = ro_view_facing(cam.yaw, m->facing);
            const Spr *ms = mob_sprite(r, m->type);
            if (ms && ms->tex.px) {
                const Spr *s = ms;
                /* only monsters that can walk have a walk action: a Pupa's "walk" slot is its split cocoon */
                int walks = (ro_mon_def(m->type)->mode & RO_MD_CANMOVE) != 0;
                int group = m->state == RO_MON_ATTACK ? 2 : (walks && r->moving[ents[i].idx]) ? 1 : 0;
                draw_frame(r, s, spr_frame(s, group, vface, t_ms + m->id * 97), fx, fy);
            } else {
                static const int dir4[8] = { 0, 1, 2, 3, 1, 1, 3, 3 };
                float u0, v0, u1, v1;
                ro_atlas_monster_uv(m->type, dir4[vface & 7], m->anim_frame, &u0, &v0, &u1, &v1);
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
            float bob = sinf((float)it->bob_t * 0.12f) * 2.0f;
            float fx = cam_x(&cam, it->pos.x + 24, it->pos.y + 40);
            float fy = cam_y(&cam, it->pos.x + 24, it->pos.y + 40) + bob;
            /* Ground items share the same icon cache and atlas fallback as the inventory. */
            ro_draw_icon(r, it->type, (int)floorf(fx - 12), (int)floorf(fy - 20));
            /* Label items within three tiles. */
            float dx = it->pos.x - p->pos.x, dy = it->pos.y - p->pos.y;
            if (dx * dx + dy * dy <= (float)(RO_TILE * 3 * RO_TILE * 3)) {
                const char *iname = ro_item_def(it->type)->name;
                if (iname && iname[0]) {
                    int tw = ro_text_width(r, iname) + 8;
                    int lx = (int)floorf(fx) - tw / 2;
                    int ly = (int)floorf(fy) - 36;
                    if (lx < 2) lx = 2;
                    if (lx + tw > RO_SCREEN_W - 2) lx = RO_SCREEN_W - tw - 2;
                    if (ly < 2) ly = 2;
                    if (ly > RO_SCREEN_H - 18) ly = RO_SCREEN_H - 18;
                    sg_blend(scr, lx, ly, tw, 15, sg_rgb(12, 16, 28), 22);
                    ro_draw_text(r, iname, lx + 4, ly + 1, 255, 240, 170);
                }
            }
        } else if (ents[i].kind == 4) {
            const RoNpc *np = &w->map.npcs[ents[i].idx];
            float fx = cam_x(&cam, np->x * RO_TILE + 24, np->y * RO_TILE + 40);
            float fy = cam_y(&cam, np->x * RO_TILE + 24, np->y * RO_TILE + 40);
            const Spr *ns = npc_sprite(r, np->sprite);
            const SprFrame *nf = NULL;
            int ro_dir = (4 - np->dir) & 7;                  /* rAthena 0 N counter-clockwise -> act 0 S clockwise */
            ro_dir = ro_view_ro_dir(cam.yaw, ro_dir);        /* turn the act direction with the camera */
            if (ns && ns->n_actions > ro_dir && ns->a[ro_dir].n) {
                const SprAction *a = &ns->a[ro_dir];
                nf = &a->f[(t_ms / (a->delay ? a->delay : 150)) % a->n];
                draw_frame(r, ns, nf, fx, fy);
            }   /* no sprite: draw nothing; a stand-in figure reads as a real NPC that is not there */
            /* The .act frame's own feet origin (ox, oy) decides where the sprite stands; record the pixels it
             * actually covered so decor drawn later can dither instead of hiding it. */
            if (nf && npc_drawn < RO_MAX_NPCS) {
                int bx = (int)floorf(fx - nf->ox), by = (int)floorf(fy - nf->oy);
                npc_box[npc_drawn][0] = bx;
                npc_box[npc_drawn][1] = by;
                npc_box[npc_drawn][2] = bx + nf->w;
                npc_box[npc_drawn][3] = by + nf->h;
                npc_drawn++;
            }
        } else if (ents[i].kind == 3) {
            const RoDecInst *d = &r->dec.meta.i[ents[i].idx];
            const RoDecType *t = ro_rdec_view(&r->dec.meta, d->type, ro_rdec_view_index(&r->dec.meta, d->type, cam.yaw));
            const SgSurf *tex = decor_tex(&r->dec, d->type, cam.yaw);
            if (!tex) continue;
            int fx = (int)floorf(cam_x(&cam, d->x * RO_TILE, d->y * RO_TILE));
            int fy = (int)floorf(cam_y(&cam, d->x * RO_TILE, d->y * RO_TILE)) - d->lift;
            /* Scaled decor gets the same see-through rule as 1:1 decor: a building or a tree drawn larger than
             * its bitmap hid the player completely, which is the same bug at a different scale. */
            float s = (float)d->scale / 100.0f;
            int x0 = fx - (int)((float)t->ax * s), y0 = fy - (int)((float)t->ay * s);
            int x1 = x0 + (int)((float)t->w * s + 0.5f), y1 = y0 + (int)((float)t->h * s + 0.5f);
            /* in front of the player or an NPC (drawn after it) and covering it: see-through so it stays visible */
            int pcx = (int)cam_x(&cam, p->pos.x + 24, p->pos.y + 40);
            int pcy = (int)cam_y(&cam, p->pos.x + 24, p->pos.y + 40);
            int px0 = pcx - 16, px1 = pcx + 16, py1 = pcy, py0 = py1 - 60;
            int cover = player_drawn && decor_hides(tex, t->w, t->h, x0, y0, x1, y1, px0, py0, px1, py1);
            for (int k = 0; k < npc_drawn && !cover; k++)
                cover = decor_hides(tex, t->w, t->h, x0, y0, x1, y1, npc_box[k][0], npc_box[k][1], npc_box[k][2],
                                    npc_box[k][3]);
            if (d->scale == 100 && cover) {
                sg_blit_key_dither(scr, tex, 0, 0, t->w, t->h, fx - t->ax, fy - t->ay, (uint16_t)KEY);
            } else if (d->scale == 100) {
                sg_blit_key(scr, tex, 0, 0, t->w, t->h, fx - t->ax, fy - t->ay, (uint16_t)KEY);
            } else {
                const int32_t uv[8] = { 0, 0, t->w << 16, 0, 0, t->h << 16, t->w << 16, t->h << 16 };
                if (cover) sg_quad_key_dither(scr, x0, y0, x1, y1, tex, uv, (uint16_t)KEY);
                else sg_quad_key(scr, x0, y0, x1, y1, tex, uv, (uint16_t)KEY);
            }
        } else if (ents[i].kind == 5) {
            const RoWarp *wp = &w->map.warps[ents[i].idx];
            int fx = (int)floorf(cam_x(&cam, wp->x * RO_TILE + 24, wp->y * RO_TILE + 24));
            int fy = (int)floorf(cam_y(&cam, wp->x * RO_TILE + 24, wp->y * RO_TILE + 24));
            int fr = (w->tick * RO_TICK_MS * WARPFX_N / 1000) % WARPFX_N;
            sg_blit_add_key(scr, &r->warpfx, 0, fr * WARPFX_H, WARPFX_W, WARPFX_H,
                            fx - WARPFX_W / 2, fy - WARPFX_CY, (uint16_t)KEY, 32);
        } else {
            /* Both players are drawn from their own state: the partner is animated by the input
             * received over the network, because ro_tick_players() ticks every player in a session. */
            const RoPlayer *pl = &w->players[ents[i].idx];
            int attacking = pl->attack_cd > 28;
            int group = attacking ? 10 : r->moving[w->n_mons + ents[i].idx] ? 1 : 0;
            /* walk frames advance with the distance covered: the act's 75 ms frames were timed for 6 px a tick */
            int pt = attacking ? (40 - pl->attack_cd) * RO_TICK_MS
                               : (int)((float)t_ms * (pl->running ? RO_RUN_PX : RO_WALK_PX) / 6.0f);
            float fx = cam_x(&cam, pl->pos.x + 24, pl->pos.y + 40);
            float fy = cam_y(&cam, pl->pos.x + 24, pl->pos.y + 40);
            int vface = ro_view_facing(cam.yaw, pl->facing);
            if (r->have_spr) {
                const Spr *bspr = part_spr(r, SPR_BODY, pl->job_id, pl->body_pal);
                const Spr *hspr = part_spr(r, SPR_HEAD, 0, pl->head_pal);
                /* idle frames are head turns, not an animation: the body faces straight ahead like the head */
                const SprFrame *bf = spr_frame(bspr, group, vface, group == 0 ? 0 : pt);
                const SprFrame *hf = head_frame(hspr, bspr, bf, group, vface);
                draw_frame(r, bspr, bf, fx, fy);
                if (bf && hf)
                    draw_frame(r, hspr, hf, fx + bf->ax - hf->ax, fy + bf->ay - hf->ay);
            } else {
                float u0, v0, u1, v1;
                ro_atlas_player_uv(vface, pl->anim_frame, &u0, &v0, &u1, &v1);
                float hs = 24.0f * ZOOM * 1.6f;
                float lunge = attacking ? 2.0f : 0.0f;
                atlas_quad(r, (int)floorf(fx - hs), (int)floorf(fy - 2 * hs + 4 - lunge),
                           (int)floorf(fx + hs), (int)floorf(fy + 4 - lunge), u0, v0, u1, v1);
            }
            if (ents[i].idx != w->pl) text_line(r, "P2", fx - 6, fy - 44, 0.4f, 0.9f, 1.0f);
        }
    }

    if (w->bash_flash_t > 0) {
        RVec2 pos = w->bash_flash_pos;
        int fx = (int)floorf(cam_x(&cam, pos.x + 24, pos.y + 40));
        int fy = (int)floorf(cam_y(&cam, pos.x + 24, pos.y + 40)) - 18;
        int elapsed = RO_BASH_FLASH_TICKS - w->bash_flash_t;
        int alpha = w->bash_flash_t * 28 / RO_BASH_FLASH_TICKS;
        sg_ellipse_blend(scr, fx, fy, 12 + elapsed, 6 + elapsed / 2, sg_rgb(255, 176, 48), alpha);
        sg_ellipse_blend(scr, fx, fy, 6 + elapsed / 2, 3 + elapsed / 3, sg_rgb(255, 250, 210), alpha);
    }
    for (int i = 0; i < RO_MAX_DMG_POPS; i++) {
        const RoDmgPop *dp = &w->pops[i];
        if (dp->t <= 0) continue;
        char num[16];
        if (dp->kind == 2) snprintf(num, sizeof num, "Miss"); else snprintf(num, sizeof num, "%d", dp->value);
        int rise = (RO_DMG_POP_TICKS - dp->t) * 22 / RO_DMG_POP_TICKS;
        int fx = (int)floorf(cam_x(&cam, dp->pos.x + 24, dp->pos.y + 40));
        int fy = (int)floorf(cam_y(&cam, dp->pos.x + 24, dp->pos.y + 40)) - 44 - rise;
        fx -= ro_text_width(r, num) / 2;
        float cr = 1, cg = 1, cb = 1;                       /* hit: white */
        if (dp->kind == 1) { cr = 1; cg = 0.85f; cb = 0.2f; }       /* critical: gold */
        else if (dp->kind == 2) { cr = 0.7f; cg = 0.7f; cb = 0.7f; } /* miss: grey */
        else if (dp->kind == 3) { cr = 1; cg = 0.35f; cb = 0.35f; }  /* player hurt: red */
        text_line(r, num, (float)fx, (float)fy, cr, cg, cb);
    }
    prof_mark(r, RP_SPRITE, &prof_t); /* sprites + HP bars */

    /* HUD: the select/create screens show the world as a backdrop only, so they turn this off. */
    if (r->hud_on) {
    char line[96];
    int potions = ro_inv_count(p, ITEM_POTION), high = ro_inv_count(p, ITEM_POTION_HIGH);
    rect(r, 0, 0, 640, 46, 0, 0, 0, 0.45f);
    rect(r, 8, 30, 168, 36, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 30, 8 + 160.0f * (float)p->hp / (float)(p->max_hp ? p->max_hp : 1), 36, 0.2f, 0.8f, 0.3f, 1);
    rect(r, 8, 38, 168, 42, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 38, 8 + 160.0f * (float)p->exp / (float)(p->exp_next ? p->exp_next : 1), 42, 0.9f, 0.7f, 0.2f, 1);
    snprintf(line, sizeof line, "%s  Lv %d   HP %d/%d   SP %d/%d   Zeny %d",
             ro_job_name((RoJobId)p->job_id), p->level, p->hp, p->max_hp, p->sp, p->max_sp, p->gold);
    text_line(r, line, 8, 6, 1, 1, 1);
    /* Status effects and sitting, next to the HP bar: the player must see Poison/Stun/Blind/Curse without opening a
     * window, and the -25% HIT/ATK they carry explains a run of misses. */
    {
        char tags[32] = "";
        if (p->sitting) strncat(tags, "SIT ", sizeof tags - strlen(tags) - 1);
        if (p->status_poison_t > 0) strncat(tags, "PSN ", sizeof tags - strlen(tags) - 1);
        if (p->status_stun_t > 0) strncat(tags, "STN ", sizeof tags - strlen(tags) - 1);
        if (p->status_blind_t > 0) strncat(tags, "BLD ", sizeof tags - strlen(tags) - 1);
        if (p->status_curse_t > 0) strncat(tags, "CRS ", sizeof tags - strlen(tags) - 1);
        if (tags[0]) text_line(r, tags, 8, 48, 1, 0.55f, 0.55f);
    }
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
    }
    prof_mark(r, RP_HUD, &prof_t); /* minus the SDL_ttf time moved to RP_TEXT in text_line */

    /* The world fades in after a map change, the way the client does it. Drawn last so it also dims the HUD of the
     * new map, but before ro_ui_draw, which paints the menu over the finished frame. */
    double since = (double)SDL_GetTicks64() - r->fade_start;
    if (since < FADE_MS) {
        int a = (int)((1.0 - since / FADE_MS) * 32.0);
        if (a > 0) sg_blend(&r->scr, 0, 0, RO_SCREEN_W, RO_SCREEN_H, sg_rgb(0, 0, 0), a);
    }
}

/* Character-creation preview: the same body/head draw the world uses, but idle, facing south, at a fixed spot. A
 * variant that is not staged resolves to the base sprite in part_spr(), so the screen stays usable without the art. */
void ro_draw_player_preview(RoRenderer *r, int cx, int cy, int body_pal, int head_pal) {
    if (!r || !r->have_spr) return;
    const Spr *bspr = part_spr(r, SPR_BODY, 0, body_pal);
    const Spr *hspr = part_spr(r, SPR_HEAD, 0, head_pal);
    const SprFrame *bf = spr_frame(bspr, 0, 0, 0);   /* group 0 (idle), facing 0 (south), first frame */
    const SprFrame *hf = spr_frame(hspr, 0, 0, 0);
    draw_frame(r, bspr, bf, (float)cx, (float)cy);
    if (bf && hf) draw_frame(r, hspr, hf, (float)(cx + bf->ax - hf->ax), (float)(cy + bf->ay - hf->ay));
}

/* Pre-game screens: the world stays as a backdrop, without the gameplay HUD behind the panel. */
void ro_render_set_hud(RoRenderer *r, int on) {
    if (r) r->hud_on = on != 0;
}
