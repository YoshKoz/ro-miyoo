/* GLES2 renderer: RO ground mesh, RO sprite atlases, Y-sorted entities, SDL2_ttf HUD.
 * Assets come from tools/ro_convert.py (.rgnd/.rspr + PNG atlases). */
#include "render.h"
#include "atlas.h"
#include "assets.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "third_party/stb_image.h"

#define MAX_QUADS 4096
#define CELL_PX 26.0f                  /* screen px per RO cell */
#define ZOOM (CELL_PX / (float)RO_TILE)
#define TEXT_SLOTS 5

typedef RoSprFrame SprFrame;
typedef RoSprAction SprAction;
typedef struct { GLuint tex; float iw, ih; int n_actions; SprAction *a; RoSprMeta meta; } Spr;

typedef RoGndCell GndCell;
typedef struct { int w, h; GLuint tex; GndCell *c; RoGndMeta meta; } Gnd;

typedef struct { GLuint tex; int w, h; char s[96]; } TextSlot;

enum { SPR_PORING, SPR_LUNATIC, SPR_FABRE, SPR_BODY, SPR_HEAD, SPR_COUNT };
static const char *SPR_FILES[SPR_COUNT] = { "poring", "lunatic", "fabre", "novice_m_body", "novice_m_head" };

struct RoRenderer {
    GLuint prog;
    GLint aPos, aUV, aColor, uCam, uScale, uTex;
    GLuint vbo;
    float *verts;
    int n_verts;
    GLuint bound;
    GLuint atlas_tex, white_tex;
    uint8_t *atlas_px;
    TTF_Font *font;
    TextSlot text[TEXT_SLOTS];
    Spr spr[SPR_COUNT];
    int have_spr;                  /* 1 = real RO sprites loaded, 0 = procedural placeholders */
    Gnd gnd;
    char debug[96];                /* optional perf line, top right */
    RVec2 last_pos[RO_MAX_MONSTERS + 1];
    int moving[RO_MAX_MONSTERS + 1];
};

static const char VS_SRC[] =
    "attribute vec2 aPos;\n"
    "attribute vec2 aUV;\n"
    "attribute vec4 aColor;\n"
    "uniform vec2 uCam;\n"
    "uniform vec2 uScale;\n"
    "varying vec2 vUV;\n"
    "varying vec4 vColor;\n"
    "void main() {\n"
    "    vUV = aUV;\n"
    "    vColor = aColor;\n"
    "    gl_Position = vec4((aPos - uCam) * uScale, 0.0, 1.0);\n"
    "}\n";

static const char FS_SRC[] =
    "precision mediump float;\n"
    "uniform sampler2D uTex;\n"
    "varying vec2 vUV;\n"
    "varying vec4 vColor;\n"
    "void main() {\n"
    "    gl_FragColor = vColor * texture2D(uTex, vUV);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    if (!s) return 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, (GLsizei)sizeof log, NULL, log);
        fprintf(stderr, "shader compile failed: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint make_tex(int w, int h, GLenum fmt, const void *px, GLint filter) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

static GLuint load_png(const char *path, int *w, int *h, GLint filter) {
    int n;
    unsigned char *px = stbi_load(path, w, h, &n, 4);
    if (!px) { fprintf(stderr, "png %s: %s\n", path, stbi_failure_reason()); return 0; }
    GLuint t = make_tex(*w, *h, GL_RGBA, px, filter);
    stbi_image_free(px);
    return t;
}

static void spr_free(Spr *s) {
    if (s->tex) glDeleteTextures(1, &s->tex);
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
    int w = 0, h = 0;
    snprintf(path, sizeof path, "%s/sprites/%s.png", dir, name);
    s->tex = load_png(path, &w, &h, GL_NEAREST);
    if (!s->tex || w != s->meta.atlas_w || h != s->meta.atlas_h) {
        fprintf(stderr, "atlas %s missing or size mismatch\n", path);
        spr_free(s);
        return 0;
    }
    s->iw = 1.0f / (float)w;
    s->ih = 1.0f / (float)h;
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
    int tw, th;
    snprintf(path, sizeof path, "%s_ground.png", base);
    g->tex = load_png(path, &tw, &th, GL_LINEAR);
    if (!g->tex) { ro_rgnd_free(&g->meta); memset(g, 0, sizeof *g); return 0; }
    return 1;
}

void ro_render_set_debug(RoRenderer *r, const char *line) {
    snprintf(r->debug, sizeof r->debug, "%s", line ? line : "");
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

    GLuint vs = compile(GL_VERTEX_SHADER, VS_SRC);
    GLuint fs = compile(GL_FRAGMENT_SHADER, FS_SRC);
    if (!vs || !fs) return 0;
    r->prog = glCreateProgram();
    glAttachShader(r->prog, vs);
    glAttachShader(r->prog, fs);
    glLinkProgram(r->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(r->prog, GL_LINK_STATUS, &linked);
    if (!linked) { fprintf(stderr, "shader link failed\n"); return 0; }
    r->aPos = glGetAttribLocation(r->prog, "aPos");
    r->aUV = glGetAttribLocation(r->prog, "aUV");
    r->aColor = glGetAttribLocation(r->prog, "aColor");
    r->uCam = glGetUniformLocation(r->prog, "uCam");
    r->uScale = glGetUniformLocation(r->prog, "uScale");
    r->uTex = glGetUniformLocation(r->prog, "uTex");

    glGenBuffers(1, &r->vbo);
    r->verts = (float *)malloc((size_t)MAX_QUADS * 6 * 8 * sizeof(float));
    r->atlas_px = (uint8_t *)malloc((size_t)RO_ATLAS_SIZE * RO_ATLAS_SIZE * 4);
    if (!r->verts || !r->atlas_px) return 0;
    ro_atlas_build(r->atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    r->atlas_tex = make_tex(RO_ATLAS_SIZE, RO_ATLAS_SIZE, GL_RGBA, r->atlas_px, GL_NEAREST);
    static const uint8_t white[4] = { 255, 255, 255, 255 };
    r->white_tex = make_tex(1, 1, GL_RGBA, white, GL_NEAREST);

    /* Real RO sprites if all are present; otherwise the procedural placeholder atlas. */
    r->have_spr = 1;
    for (int i = 0; i < SPR_COUNT && r->have_spr; i++)
        if (!load_spr(&r->spr[i], asset_dir, SPR_FILES[i])) r->have_spr = 0;
    if (!r->have_spr) {
        for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
        fprintf(stderr, "RO sprites not found in %s, using placeholder sprites\n", asset_dir);
    }
    if (!load_gnd(&r->gnd, map_path))
        fprintf(stderr, "no ground mesh for %s, drawing placeholder tiles\n", map_path);

    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MAX_QUADS * 6 * 8 * sizeof(float)), NULL, GL_DYNAMIC_DRAW);
    glVertexAttribPointer((GLuint)r->aPos, 2, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)0);
    glVertexAttribPointer((GLuint)r->aUV, 2, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)8);
    glVertexAttribPointer((GLuint)r->aColor, 4, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)16);
    glEnableVertexAttribArray((GLuint)r->aPos);
    glEnableVertexAttribArray((GLuint)r->aUV);
    glEnableVertexAttribArray((GLuint)r->aColor);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return 1;
}

void ro_render_free(RoRenderer *r) {
    if (!r) return;
    if (r->prog) glDeleteProgram(r->prog);
    if (r->vbo) glDeleteBuffers(1, &r->vbo);
    if (r->atlas_tex) glDeleteTextures(1, &r->atlas_tex);
    if (r->white_tex) glDeleteTextures(1, &r->white_tex);
    for (int i = 0; i < SPR_COUNT; i++) spr_free(&r->spr[i]);
    if (r->gnd.tex) glDeleteTextures(1, &r->gnd.tex);
    ro_rgnd_free(&r->gnd.meta);
    for (int i = 0; i < TEXT_SLOTS; i++)
        if (r->text[i].tex) glDeleteTextures(1, &r->text[i].tex);
    if (r->font) TTF_CloseFont(r->font);
    if (TTF_WasInit()) TTF_Quit();
    free(r->verts);
    free(r->atlas_px);
    free(r);
}

static void flush(RoRenderer *r) {
    if (!r->n_verts) return;
    glBindTexture(GL_TEXTURE_2D, r->bound);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)r->n_verts * 8 * (GLsizeiptr)sizeof(float), r->verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, r->n_verts);
    r->n_verts = 0;
}

static void use_tex(RoRenderer *r, GLuint t) {
    if (t != r->bound) { flush(r); r->bound = t; }
}

/* corners: TL, TR, BL, BR positions and uvs */
static void quad4(RoRenderer *r, const float xy[8], const float uv[8], const float c[4]) {
    if (r->n_verts + 6 > MAX_QUADS * 6) flush(r);
    static const int idx[6] = { 0, 1, 2, 2, 1, 3 };
    float *v = r->verts + (size_t)r->n_verts * 8;
    for (int i = 0; i < 6; i++) {
        int k = idx[i];
        v[0] = xy[k * 2]; v[1] = xy[k * 2 + 1];
        v[2] = uv[k * 2]; v[3] = uv[k * 2 + 1];
        v[4] = c[0]; v[5] = c[1]; v[6] = c[2]; v[7] = c[3];
        v += 8;
    }
    r->n_verts += 6;
}

static void quad(RoRenderer *r, float x0, float y0, float x1, float y1,
                 float u0, float v0, float u1, float v1, float cr, float cg, float cb, float ca) {
    const float xy[8] = { x0, y0, x1, y0, x0, y1, x1, y1 };
    const float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
    const float c[4] = { cr, cg, cb, ca };
    quad4(r, xy, uv, c);
}

static void rect(RoRenderer *r, float x0, float y0, float x1, float y1, float cr, float cg, float cb, float ca) {
    use_tex(r, r->white_tex);
    quad(r, x0, y0, x1, y1, 0, 0, 1, 1, cr, cg, cb, ca);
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

static void draw_frame(RoRenderer *r, const Spr *s, const SprFrame *f, float fx, float fy, float alpha) {
    if (!f || !f->w) return;
    use_tex(r, s->tex);
    float x0 = floorf(fx - f->ox), y0 = floorf(fy - f->oy);
    quad(r, x0, y0, x0 + f->w, y0 + f->h,
         f->x * s->iw, f->y * s->ih, (f->x + f->w) * s->iw, (f->y + f->h) * s->ih, 1, 1, 1, alpha);
}

static void text_line(RoRenderer *r, int slot, const char *s, float x, float y, float cr, float cg, float cb) {
    TextSlot *t = &r->text[slot];
    if (!r->font || !s || !*s) return;
    if (strcmp(s, t->s) != 0 || !t->tex) {
        SDL_Surface *src = TTF_RenderUTF8_Blended(r->font, s, (SDL_Color){ 255, 255, 255, 255 });
        if (!src) return;
        SDL_Surface *surf = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_ABGR8888, 0);
        SDL_FreeSurface(src);
        if (!surf) return;
        flush(r);
        if (t->tex) glDeleteTextures(1, &t->tex);
        t->tex = make_tex(surf->w, surf->h, GL_RGBA, NULL, GL_NEAREST);
        for (int yy = 0; yy < surf->h; yy++)
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, yy, surf->w, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                            (const uint8_t *)surf->pixels + (size_t)yy * surf->pitch);
        t->w = surf->w;
        t->h = surf->h;
        snprintf(t->s, sizeof t->s, "%s", s);
        SDL_FreeSurface(surf);
        r->bound = 0;
    }
    use_tex(r, t->tex);
    quad(r, x + 1, y + 1, x + 1 + t->w, y + 1 + t->h, 0, 0, 1, 1, 0, 0, 0, 0.8f);
    quad(r, x, y, x + t->w, y + t->h, 0, 0, 1, 1, cr, cg, cb, 1);
}

void ro_render_frame(RoRenderer *r, const RoWorld *w) {
    glViewport(0, 0, RO_SCREEN_W, RO_SCREEN_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(r->prog);
    glUniform1i(r->uTex, 0);
    glUniform2f(r->uCam, RO_SCREEN_W / 2.0f, RO_SCREEN_H / 2.0f);
    glUniform2f(r->uScale, 2.0f / RO_SCREEN_W, -2.0f / RO_SCREEN_H);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    r->bound = 0;
    r->n_verts = 0;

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
        use_tex(r, r->gnd.tex);
        float gs = RO_TILE * 2.0f; /* one gnd cell covers 2x2 gat cells */
        int gx0 = (int)(cx / gs), gy0 = (int)(cy / gs);
        int gx1 = (int)((cx + view_w) / gs), gy1 = (int)((cy + view_h) / gs);
        for (int gy = gy0 < 0 ? 0 : gy0; gy <= gy1 && gy < r->gnd.h; gy++)
            for (int gx = gx0 < 0 ? 0 : gx0; gx <= gx1 && gx < r->gnd.w; gx++) {
                const GndCell *c = &r->gnd.c[gy * r->gnd.w + gx];
                if (c->slot == 255) continue;
                float x0 = floorf(SX(gx * gs)), y0 = floorf(SY(gy * gs));
                float x1 = floorf(SX((gx + 1) * gs)), y1 = floorf(SY((gy + 1) * gs));
                const float xy[8] = { x0, y0, x1, y0, x0, y1, x1, y1 };
                float uv[8];
                for (int i = 0; i < 8; i++) uv[i] = c->uv[i] / 65535.0f;
                const float col[4] = { c->rgb[0] / 255.0f, c->rgb[1] / 255.0f, c->rgb[2] / 255.0f, 1 };
                quad4(r, xy, uv, col);
            }
    } else {
        use_tex(r, r->atlas_tex);
        int tx0 = (int)floorf(cx / RO_TILE), ty0 = (int)floorf(cy / RO_TILE);
        for (int ty = ty0; ty <= ty0 + (int)(view_h / RO_TILE) + 1; ty++)
            for (int tx = tx0; tx <= tx0 + (int)(view_w / RO_TILE) + 1; tx++) {
                int t = ro_map_tile(w, tx, ty);
                if (t < 0) continue;
                float u0, v0, u1, v1;
                ro_atlas_tile_uv(t, &u0, &v0, &u1, &v1);
                quad(r, floorf(SX(tx * RO_TILE)), floorf(SY(ty * RO_TILE)),
                     floorf(SX((tx + 1) * RO_TILE)), floorf(SY((ty + 1) * RO_TILE)),
                     u0, v0, u1, v1, 1, 1, 1, 1);
            }
    }

    /* animation state from movement since last frame */
    for (int i = 0; i <= w->n_mons; i++) {
        RVec2 cur = i < w->n_mons ? w->mons[i].pos : p->pos;
        r->moving[i] = (cur.x != r->last_pos[i].x || cur.y != r->last_pos[i].y) ? 6 : (r->moving[i] > 0 ? r->moving[i] - 1 : 0);
        r->last_pos[i] = cur;
    }
    int t_ms = w->tick * RO_TICK_MS;

    typedef struct { float y; int kind; int idx; } Ent;
    Ent ents[RO_MAX_MONSTERS + RO_MAX_GROUND_ITEMS + 1];
    int n = 0;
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

    /* shadows first so no sprite is covered by another's shadow */
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 1) continue;
        RVec2 pos = ents[i].kind == 0 ? w->mons[ents[i].idx].pos : p->pos;
        float fx = SX(pos.x + 24), fy = SY(pos.y + 40);
        rect(r, fx - 9, fy - 3, fx + 9, fy + 3, 0, 0, 0, 0.25f);
    }

    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 0) {
            const RoMonster *m = &w->mons[ents[i].idx];
            float fx = SX(m->pos.x + 24), fy = SY(m->pos.y + 40);
            if (r->have_spr) {
                const Spr *s = &r->spr[m->type == MON_PORING ? SPR_PORING : m->type == MON_LUNATIC ? SPR_LUNATIC : SPR_FABRE];
                int group = m->state == RO_MON_ATTACK ? 2 : r->moving[ents[i].idx] ? 1 : 0;
                draw_frame(r, s, spr_frame(s, group, m->facing, t_ms + m->id * 97), fx, fy, 1);
            } else {
                static const int dir4[8] = { 0, 1, 2, 3, 1, 1, 3, 3 };
                float u0, v0, u1, v1;
                ro_atlas_monster_uv(m->type, dir4[m->facing & 7], m->anim_frame, &u0, &v0, &u1, &v1);
                use_tex(r, r->atlas_tex);
                float hs = 24.0f * ZOOM * 1.4f;
                quad(r, floorf(fx - hs), floorf(fy - 2 * hs + 4), floorf(fx + hs), floorf(fy + 4), u0, v0, u1, v1, 1, 1, 1, 1);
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
            use_tex(r, r->atlas_tex);
            quad(r, fx - 12, fy - 20, fx + 12, fy + 4, u0, v0, u1, v1, 1, 1, 1, 1);
        } else {
            int attacking = p->attack_cd > 28;
            int group = attacking ? 10 : r->moving[w->n_mons] ? 1 : 0;
            int pt = attacking ? (40 - p->attack_cd) * RO_TICK_MS : t_ms;
            float fx = SX(p->pos.x + 24), fy = SY(p->pos.y + 40);
            if (r->have_spr) {
                const SprFrame *bf = spr_frame(&r->spr[SPR_BODY], group, p->facing, pt);
                const SprFrame *hf = spr_frame(&r->spr[SPR_HEAD], group, p->facing, pt);
                draw_frame(r, &r->spr[SPR_BODY], bf, fx, fy, 1);
                if (bf && hf)
                    draw_frame(r, &r->spr[SPR_HEAD], hf, fx + bf->ax - hf->ax, fy + bf->ay - hf->ay, 1);
            } else {
                float u0, v0, u1, v1;
                ro_atlas_player_uv(p->facing, p->anim_frame, &u0, &v0, &u1, &v1);
                use_tex(r, r->atlas_tex);
                float hs = 24.0f * ZOOM * 1.6f;
                float lunge = attacking ? 2.0f : 0.0f;
                quad(r, floorf(fx - hs), floorf(fy - 2 * hs + 4 - lunge), floorf(fx + hs), floorf(fy + 4 - lunge),
                     u0, v0, u1, v1, 1, 1, 1, 1);
            }
        }
    }

    /* HUD */
    char line[96];
    int potions = ro_inv_count(p, ITEM_POTION), high = ro_inv_count(p, ITEM_POTION_HIGH);
    rect(r, 0, 0, 640, 46, 0, 0, 0, 0.45f);
    rect(r, 8, 30, 168, 36, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 30, 8 + 160.0f * (float)p->hp / (float)(p->max_hp ? p->max_hp : 1), 36, 0.2f, 0.8f, 0.3f, 1);
    rect(r, 8, 38, 168, 42, 0.15f, 0.15f, 0.15f, 1);
    rect(r, 8, 38, 8 + 160.0f * (float)p->exp / (float)(p->exp_next ? p->exp_next : 1), 42, 0.9f, 0.7f, 0.2f, 1);
    snprintf(line, sizeof line, "Novice  Lv %d   HP %d/%d   Zeny %d", p->level, p->hp, p->max_hp, p->gold);
    text_line(r, 0, line, 8, 6, 1, 1, 1);
    snprintf(line, sizeof line, "Red Potion %d  Yellow Potion %d", potions, high);
    text_line(r, 1, line, 380, 24, 1, 0.85f, 0.85f);
    if (p->msg_t > 0) text_line(r, 2, p->msg, 8, RO_SCREEN_H - 28, 1, 0.95f, 0.7f);
    if (r->debug[0]) text_line(r, 4, r->debug, 470, 6, 0.7f, 1, 0.7f);
    if (w->paused) {
        rect(r, 0, 0, 640, 480, 0, 0, 0, 0.5f);
        text_line(r, 3, "PAUSED   START resume   SELECT save + quit", 150, 228, 1, 1, 1);
    }
    flush(r);
#undef SX
#undef SY
}
