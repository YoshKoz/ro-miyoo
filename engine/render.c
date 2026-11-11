/* GLES2 renderer: procedural atlas quads, Y-sorted entities, SDL2_ttf HUD. */
#include "render.h"
#include "atlas.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_QUADS 1024
#define TEXT_TEX_W 512
#define TEXT_TEX_H 64

struct RoRenderer {
    GLuint prog;
    GLint aPos, aUV, aColor, uCam, uScale, uTex;
    GLuint vbo;
    float *verts;
    int n_verts;
    GLuint atlas_tex;
    uint8_t *atlas_px;
    TTF_Font *font;
    GLuint text_tex;
    int text_w, text_h;
    int text_cur_w, text_cur_h;
    char text_cached[160];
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
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    return s;
}

RoRenderer *ro_render_alloc(void) {
    RoRenderer *r = (RoRenderer *)calloc(1, sizeof *r);
    return r;
}

int ro_render_init(RoRenderer *r, const char *font_path) {
    memset(r, 0, sizeof *r);
    if (TTF_Init() != 0) return 0;
    r->font = TTF_OpenFont(font_path, 16);
    if (!r->font) { TTF_Quit(); return 0; }

    GLuint vs = compile(GL_VERTEX_SHADER, VS_SRC);
    GLuint fs = compile(GL_FRAGMENT_SHADER, FS_SRC);
    r->prog = glCreateProgram();
    glAttachShader(r->prog, vs);
    glAttachShader(r->prog, fs);
    glLinkProgram(r->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    r->aPos = glGetAttribLocation(r->prog, "aPos");
    r->aUV = glGetAttribLocation(r->prog, "aUV");
    r->aColor = glGetAttribLocation(r->prog, "aColor");
    r->uCam = glGetUniformLocation(r->prog, "uCam");
    r->uScale = glGetUniformLocation(r->prog, "uScale");
    r->uTex = glGetUniformLocation(r->prog, "uTex");

    glGenBuffers(1, &r->vbo);
    r->verts = (float *)malloc((size_t)MAX_QUADS * 6 * 8 * sizeof(float));
    if (!r->verts) return 0;

    r->atlas_px = (uint8_t *)malloc((size_t)RO_ATLAS_SIZE * RO_ATLAS_SIZE * 4);
    if (!r->atlas_px) return 0;
    ro_atlas_build(r->atlas_px, RO_ATLAS_SIZE, RO_ATLAS_SIZE);
    glGenTextures(1, &r->atlas_tex);
    glBindTexture(GL_TEXTURE_2D, r->atlas_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RO_ATLAS_SIZE, RO_ATLAS_SIZE, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, r->atlas_px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &r->text_tex);
    glBindTexture(GL_TEXTURE_2D, r->text_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, TEXT_TEX_W, TEXT_TEX_H, 0,
                 GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MAX_QUADS * 6 * 8 * sizeof(float)),
                 NULL, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(r->aPos, 2, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)0);
    glVertexAttribPointer(r->aUV, 2, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)8);
    glVertexAttribPointer(r->aColor, 4, GL_FLOAT, GL_FALSE, 32, (const GLvoid *)16);
    glEnableVertexAttribArray(r->aPos);
    glEnableVertexAttribArray(r->aUV);
    glEnableVertexAttribArray(r->aColor);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return 1;
}

void ro_render_free(RoRenderer *r) {
    if (r->prog) glDeleteProgram(r->prog);
    if (r->vbo) glDeleteBuffers(1, &r->vbo);
    if (r->atlas_tex) glDeleteTextures(1, &r->atlas_tex);
    if (r->text_tex) glDeleteTextures(1, &r->text_tex);
    if (r->font) TTF_CloseFont(r->font);
    TTF_Quit();
    free(r->verts);
    free(r->atlas_px);
    free(r);
}

static void quad(RoRenderer *r, float x0, float y0, float x1, float y1,
                 float u0, float v0, float u1, float v1,
                 float cr, float cg, float cb, float ca) {
    if (r->n_verts + 6 > MAX_QUADS * 6) return;
    float *v = r->verts + (size_t)r->n_verts * 8;
    float pts[6][2] = { {x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x1, y1}, {x0, y1} };
    float uv[6][2] = { {u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}, {u1, v1}, {u0, v1} };
    for (int i = 0; i < 6; i++) {
        v[i * 8 + 0] = pts[i][0];
        v[i * 8 + 1] = pts[i][1];
        v[i * 8 + 2] = uv[i][0];
        v[i * 8 + 3] = uv[i][1];
        v[i * 8 + 4] = cr;
        v[i * 8 + 5] = cg;
        v[i * 8 + 6] = cb;
        v[i * 8 + 7] = ca;
    }
    r->n_verts += 6;
}

/* 8-dir facing -> 4-dir sprite index (0 down,1 right,2 up,3 left) */
static int facing_to_dir4(int facing) {
    switch (facing) {
    case 0: case 4: case 7: return 0;
    case 1: case 5: return 1;
    case 2: case 6: return 2;
    default: return 3;
    }
}

static void text_quad(RoRenderer *r, const char *s, float x, float y,
                      float cr, float cg, float cb) {
    if (!s || !*s) return;
    if (strcmp(s, r->text_cached) != 0) {
        SDL_Surface *surf = TTF_RenderText_Blended(
            r->font, s, (SDL_Color){ (int)(cr * 255), (int)(cg * 255), (int)(cb * 255), 255 });
        if (!surf) return;
        if (surf->w > TEXT_TEX_W) surf->w = TEXT_TEX_W; /* never: our lines are short */
        uint8_t *tmp = (uint8_t *)malloc((size_t)surf->w * surf->h * 3);
        if (tmp) {
            for (int yy = 0; yy < surf->h; yy++)
                memcpy(tmp + (size_t)yy * surf->w * 3,
                       (const uint8_t *)surf->pixels + (size_t)yy * surf->pitch,
                       (size_t)surf->w * 3);
            glBindTexture(GL_TEXTURE_2D, r->text_tex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, surf->w, surf->h,
                            GL_RGB, GL_UNSIGNED_BYTE, tmp);
            free(tmp);
        }
        SDL_FreeSurface(surf);
        snprintf(r->text_cached, sizeof r->text_cached, "%s", s);
        r->text_cur_w = surf->w;
        r->text_cur_h = surf->h;
    }
    quad(r, x, y, x + (float)r->text_cur_w, y + (float)r->text_cur_h,
         0, 0, 1, 1, 1, 1, 1, 1);
}

void ro_render_frame(RoRenderer *r, const RoWorld *w) {
    glViewport(0, 0, RO_SCREEN_W, RO_SCREEN_H);
    glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(r->prog);
    glUniform1i(r->uTex, 0);

    /* ---- world pass ---- */
    r->n_verts = 0;
    int cam_x, cam_y;
    ro_camera(w, &cam_x, &cam_y);
    glUniform2f(r->uCam, (float)cam_x, (float)cam_y);
    glUniform2f(r->uScale, 1.0f / 320.0f, -1.0f / 240.0f);
    glBindTexture(GL_TEXTURE_2D, r->atlas_tex);

    int tx0 = cam_x / RO_TILE, ty0 = cam_y / RO_TILE;
    int tx1 = (cam_x + RO_SCREEN_W - 1) / RO_TILE;
    int ty1 = (cam_y + RO_SCREEN_H - 1) / RO_TILE;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++) {
            int t = ro_map_tile(w, tx, ty);
            if (t < 0) continue;
            float u0, v0, u1, v1;
            ro_atlas_tile_uv(t, &u0, &v0, &u1, &v1);
            quad(r, tx * 48.0f, ty * 48.0f, tx * 48.0f + 48.0f, ty * 48.0f + 48.0f,
                 u0, v0, u1, v1, 1, 1, 1, 1);
        }

    /* Y-sorted entities */
    typedef struct { float y; int kind; int idx; } Ent;
    Ent ents[RO_MAX_MONSTERS + RO_MAX_GROUND_ITEMS + 1];
    int n = 0;
    for (int i = 0; i < w->n_mons; i++)
        if (w->mons[i].state != RO_MON_DEAD)
            ents[n++] = (Ent){ w->mons[i].pos.y, 0, i };
    for (int i = 0; i < w->n_items; i++)
        ents[n++] = (Ent){ w->items[i].pos.y, 1, i };
    ents[n++] = (Ent){ w->player.pos.y, 2, 0 };
    for (int i = 1; i < n; i++) {
        Ent k = ents[i];
        int j = i - 1;
        while (j >= 0 && ents[j].y > k.y) { ents[j + 1] = ents[j]; j--; }
        ents[j + 1] = k;
    }
    for (int i = 0; i < n; i++) {
        if (ents[i].kind == 0) {
            const RoMonster *m = &w->mons[ents[i].idx];
            float u0, v0, u1, v1;
            ro_atlas_monster_uv(m->type, facing_to_dir4(m->facing), m->anim_frame,
                                &u0, &v0, &u1, &v1);
            quad(r, m->pos.x, m->pos.y, m->pos.x + 48, m->pos.y + 48,
                 u0, v0, u1, v1, 1, 1, 1, 1);
            if (m->hp < m->max_hp) {
                float bw = 48.0f * (float)m->hp / (float)m->max_hp;
                quad(r, m->pos.x, m->pos.y - 6, m->pos.x + 48, m->pos.y - 2,
                     0, 0, 1, 1, 0.2f, 0.2f, 0.2f, 1);
                quad(r, m->pos.x, m->pos.y - 6, m->pos.x + bw, m->pos.y - 2,
                     0, 0, 1, 1, 0.9f, 0.2f, 0.2f, 1);
            }
        } else if (ents[i].kind == 1) {
            const RoGroundItem *it = &w->items[ents[i].idx];
            float u0, v0, u1, v1;
            ro_atlas_item_uv(it->type, &u0, &v0, &u1, &v1);
            float bob = sinf((float)it->bob_t * 0.12f) * 3.0f;
            quad(r, it->pos.x, it->pos.y + 24.0f + bob, it->pos.x + 24, it->pos.y + 48 + bob,
                 u0, v0, u1, v1, 1, 1, 1, 1);
        } else {
            const RoPlayer *p = &w->player;
            float u0, v0, u1, v1;
            ro_atlas_player_uv(p->facing, p->anim_frame, &u0, &v0, &u1, &v1);
            quad(r, p->pos.x, p->pos.y, p->pos.x + 48, p->pos.y + 48,
                 u0, v0, u1, v1, 1, 1, 1, 1);
        }
    }

    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)r->n_verts * 8 * sizeof(float),
                 r->verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, r->n_verts);

    /* ---- HUD pass (screen space) ---- */
    r->n_verts = 0;
    glUniform2f(r->uCam, 0.0f, 0.0f);
    glUniform2f(r->uScale, 1.0f / 320.0f, 1.0f / 240.0f);
    const RoPlayer *p = &w->player;
    int potions = 0, high = 0;
    for (int i = 0; i < RO_MAX_INV; i++) {
        if (p->inv[i] == ITEM_POTION) potions++;
        else if (p->inv[i] == ITEM_POTION_HIGH) high++;
    }
    char line[160];
    snprintf(line, sizeof line, "LV %d  HP %d/%d  EXP %d/%d  %d zeny",
             p->level, p->hp, p->max_hp, p->exp, p->exp_next, p->gold);
    text_quad(r, line, 8, 8, 1, 1, 1);
    snprintf(line, sizeof line, "Potion: %d   High: %d", potions, high);
    text_quad(r, line, 8, 30, 0.8f, 1.0f, 0.8f);
    if (p->msg_t > 0)
        text_quad(r, p->msg, 8, RO_SCREEN_H - 28, 1.0f, 0.95f, 0.7f);
    if (w->paused)
        text_quad(r, "PAUSED  (START to resume)", 150, 220, 1, 1, 1);

    glBindTexture(GL_TEXTURE_2D, r->text_tex);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)r->n_verts * 8 * sizeof(float),
                 r->verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, r->n_verts);
}
