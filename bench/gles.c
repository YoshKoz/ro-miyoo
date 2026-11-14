/* M1 device benchmark — GLES2 rendering benches (robench_gl).
 *
 * These render through GLES2, which on this device is SwiftShader, a CPU
 * rasterizer (no HW 3D GPU). Kept as the baseline for the software 2D path
 * in soft.c; the 2026-11-12 run measured 3.16 fps here.
 *
 *   bench_sprites: 50 textured 64x64 quads drawn every frame.
 *   bench_map:     a scrolling tiled map (48x48 tiles) with a simulated
 *                  walk (Lissajous camera).
 *
 * Both share one window and GL context (bench_gl_open/close).
 *
 * Each bench warms up ~2 s, then times a fixed window, counting frames and
 * sampling VmRSS for the peak.
 */
#include "bench.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengles2.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    SDL_Window  *win;
    SDL_GLContext ctx;
    GLuint       prog;
} GLState;

/* One window + context for all GL benches. The steward-fu driver cannot
 * create a second GL context after SDL_Quit (the 2026-11-12 run failed the
 * map test with "SDL_GL_CreateContext failed: That operation is not
 * supported"), so the context is opened once and shared. */
static GLState g_gl;

static const char *VS_SRC =
    "attribute vec2 aPos;\n"
    "attribute vec2 aUV;\n"
    "varying vec2 vUV;\n"
    "void main() { vUV = aUV; gl_Position = vec4(aPos, 0.0, 1.0); }\n";

static const char *FS_SRC =
    "precision mediump float;\n"
    "uniform sampler2D uTex;\n"
    "varying vec2 vUV;\n"
    "void main() { gl_FragColor = texture2D(uTex, vUV); }\n";

static GLuint compile_shader(int type, const char *src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, 512, NULL, log);
        fprintf(stderr, "shader compile failed: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint build_program(void)
{
    GLuint vs = compile_shader(GL_VERTEX_SHADER, VS_SRC);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, FS_SRC);
    if (!vs || !fs)
        return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(p, 512, NULL, log);
        fprintf(stderr, "program link failed: %s\n", log);
        return 0;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

static void gl_teardown(GLState *gs)
{
    if (gs->ctx)
        SDL_GL_DeleteContext(gs->ctx);
    if (gs->win)
        SDL_DestroyWindow(gs->win);
    SDL_Quit();
}

static int gl_setup(GLState *gs, FILE *out)
{
    memset(gs, 0, sizeof(*gs));
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(out, "SDL_Init failed: %s\n", SDL_GetError());
        return -1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); /* as the engine */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    gs->win = SDL_CreateWindow("ROBench", 0, 0, WIN_W, WIN_H, SDL_WINDOW_OPENGL);
    if (!gs->win) {
        fprintf(out, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }
    gs->ctx = SDL_GL_CreateContext(gs->win);
    if (!gs->ctx) {
        fprintf(out, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        gl_teardown(gs);
        return -1;
    }
    gs->prog = build_program();
    if (!gs->prog) {
        fprintf(out, "build_program failed\n");
        gl_teardown(gs);
        return -1;
    }
    glViewport(0, 0, WIN_W, WIN_H);
    return 0;
}

/* Deterministic procedural RGBA texture (w x h), one per seed. */
static GLuint make_texture(int w, int h, int seed)
{
    size_t n = (size_t)w * h;
    unsigned char *px = (unsigned char *)malloc(n * 4);
    if (!px)
        return 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int i = (y * w + x) * 4;
            int r = (x * 255 + seed * 40) % 256;
            int g = (y * 255 + seed * 40) % 256;
            int b = (x * 7 + y * 13 + seed * 31) % 256;
            px[i + 0] = (unsigned char)r;
            px[i + 1] = (unsigned char)g;
            px[i + 2] = (unsigned char)b;
            px[i + 3] = 255;
        }
    }
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(px);
    return t;
}

/* Set up the two vertex attribs (aPos at offset 0, aUV at offset 8).
 * Call once after binding any ARRAY_BUFFER; per-draw VBO rebinds use the
 * currently bound buffer. */
static void bind_attribs(void)
{
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void *)8);
}

/* ------------------------------------------------------------------ */
/* sprites bench                                                       */
/* ------------------------------------------------------------------ */
#define SPRITES 50
#define SPR_TEX 8
#define SPR_SIZE 64

int bench_sprites(FILE *out, int secs)
{
    if (!g_gl.win) {
        fprintf(out, "[gl_sprites] SKIPPED (no GL context)\n\n");
        return -1;
    }
    GLState gs = g_gl;
    fprintf(out, "[gl_sprites] 50 textured 64x64 quads, 8 procedural textures, %d s\n", secs);
    fprintf(stdout, "[gl_sprites] starting (%d s)...\n", secs);

    GLuint tex[SPR_TEX];
    for (int i = 0; i < SPR_TEX; i++)
        tex[i] = make_texture(SPR_SIZE, SPR_SIZE, i);

    /* One VBO per sprite: 4 verts, 4 floats each (x,y,u,v) in NDC. */
    GLuint vbo[SPRITES];
    for (int i = 0; i < SPRITES; i++) {
        float cx = (float)((i * 37) % WIN_W);
        float cy = (float)((i * 53) % WIN_H);
        float hw = SPR_SIZE / 2.0f;
        float nx = (cx / WIN_W) * 2.0f - 1.0f;
        float ny = 1.0f - (cy / WIN_H) * 2.0f;
        float nw = (hw / WIN_W) * 2.0f;
        float nh = (hw / WIN_H) * 2.0f;
        float verts[4][4] = {
            { nx - nw, ny - nh, 0.0f, 1.0f },
            { nx + nw, ny - nh, 1.0f, 1.0f },
            { nx - nw, ny + nh, 0.0f, 0.0f },
            { nx + nw, ny + nh, 1.0f, 0.0f }
        };
        glGenBuffers(1, &vbo[i]);
        glBindBuffer(GL_ARRAY_BUFFER, vbo[i]);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    }

    glBindBuffer(GL_ARRAY_BUFFER, vbo[0]);
    bind_attribs();
    glUseProgram(gs.prog);

    /* warm up */
    {
        Uint32 t0 = SDL_GetTicks();
        while (SDL_GetTicks() - t0 < 2000) {
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            for (int i = 0; i < SPRITES; i++) {
                glBindTexture(GL_TEXTURE_2D, tex[i % SPR_TEX]);
                glBindBuffer(GL_ARRAY_BUFFER, vbo[i]);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            }
            SDL_GL_SwapWindow(gs.win);
        }
    }

    /* timed run */
    Uint32 start = SDL_GetTicks();
    Uint32 end = start + (Uint32)secs * 1000u;
    long frames = 0;
    long peak_rss = 0;
    while (SDL_GetTicks() < end) {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        for (int i = 0; i < SPRITES; i++) {
            glBindTexture(GL_TEXTURE_2D, tex[i % SPR_TEX]);
            glBindBuffer(GL_ARRAY_BUFFER, vbo[i]);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        SDL_GL_SwapWindow(gs.win);
        frames++;
        if ((frames % 30) == 0) {
            long r = bench_rss_kb();
            if (r > peak_rss)
                peak_rss = r;
            Uint32 elapsed = SDL_GetTicks() - start;
            fprintf(stdout, "[gl_sprites] %lu s, %ld fps so far\n",
                    (unsigned long)(elapsed / 1000),
                    (long)((double)frames * 1000.0 / (double)elapsed));
        }
    }
    Uint32 elapsed = SDL_GetTicks() - start;
    double fps = (double)frames * 1000.0 / (double)elapsed;
    long rss = bench_rss_kb();
    if (rss > peak_rss)
        peak_rss = rss;

    fprintf(out, "frames:       %ld\n", frames);
    fprintf(out, "elapsed_ms:   %u\n", elapsed);
    fprintf(out, "fps:          %.2f\n", fps);
    fprintf(out, "VmRSS(peak):  %ld kB\n", peak_rss);
    fprintf(out, "VmRSS(end):   %ld kB\n", rss);
    fprintf(out, "\n");
    fprintf(stdout, "[gl_sprites] DONE: %.2f fps, peak RSS %ld kB\n", fps, peak_rss);

    for (int i = 0; i < SPR_TEX; i++)
        glDeleteTextures(1, &tex[i]);
    for (int i = 0; i < SPRITES; i++)
        glDeleteBuffers(1, &vbo[i]);
    return 0;
}

/* ------------------------------------------------------------------ */
/* map bench                                                           */
/* ------------------------------------------------------------------ */
#define TILE 48
#define ATLAS_TILES 4           /* 4 distinct 48x48 tiles in one 192x48 atlas */
#define WORLD_TILES_X 20
#define WORLD_TILES_Y 16
#define MAX_QUADS 400           /* max visible tiles per frame */

/* Map-bench scratch vertices, kept at file scope rather than as a static local of bench_map so the two
 * helpers below can be plain file-scope functions. They used to be GCC nested functions, which is a GNU
 * extension: gcc accepts them (so `build.sh bench` never noticed) but Clang rejects the file outright
 * with "function definition is not allowed here", and a nested function cannot be analysed or tested. */
static float verts[MAX_QUADS * 6 * 4];

/* Emit one tile as 2 triangles (6 verts) into the vertex array. Returns number of floats written. */
static int emit_tile(float *v, int tx, int ty, float camx, float camy)
{
    float sx = tx * TILE - camx;
    float sy = ty * TILE - camy;
    /* screen px -> NDC */
    float x0 = (sx / WIN_W) * 2.0f - 1.0f;
    float y0 = 1.0f - (sy / WIN_H) * 2.0f;
    float x1 = ((sx + TILE) / WIN_W) * 2.0f - 1.0f;
    float y1 = 1.0f - ((sy + TILE) / WIN_H) * 2.0f;
    int tile = (tx * 7 + ty * 13) % ATLAS_TILES;
    float u0 = (float)tile / ATLAS_TILES;
    float u1 = (float)(tile + 1) / ATLAS_TILES;
    /* tri 1: (x0,y0)(x1,y0)(x0,y1) */
    v[0] = x0; v[1] = y0; v[2] = u0; v[3] = 0.0f;
    v[4] = x1; v[5] = y0; v[6] = u1; v[7] = 0.0f;
    v[8] = x0; v[9] = y1; v[10] = u0; v[11] = 1.0f;
    /* tri 2: (x1,y0)(x1,y1)(x0,y1) */
    v[12] = x1; v[13] = y0; v[14] = u1; v[15] = 0.0f;
    v[16] = x1; v[17] = y1; v[18] = u1; v[19] = 1.0f;
    v[20] = x0; v[21] = y1; v[22] = u0; v[23] = 1.0f;
    return 24;
}

/* One frame: compute camera, emit visible tiles, upload, draw. vbo is passed in because it belongs to the
 * caller's GL context setup. */
static int draw_frame(GLuint vbo, float camx, float camy)
{
    int tx0 = (int)(camx / TILE);
    int tx1 = (int)((camx + WIN_W) / TILE);
    int ty0 = (int)(camy / TILE);
    int ty1 = (int)((camy + WIN_H) / TILE);
    float *v = verts;
    int quads = 0;
    for (int ty = ty0; ty <= ty1 && quads < MAX_QUADS; ty++) {
        for (int tx = tx0; tx <= tx1 && quads < MAX_QUADS; tx++) {
            if (tx < 0 || ty < 0 || tx >= WORLD_TILES_X || ty >= WORLD_TILES_Y)
                continue;
            v += emit_tile(v, tx, ty, camx, camy);
            quads++;
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (size_t)quads * 24 * sizeof(float), verts);
    glDrawArrays(GL_TRIANGLES, 0, quads * 6);
    return quads;
}


int bench_map(FILE *out, int secs)
{
    if (!g_gl.win) {
        fprintf(out, "[gl_map] SKIPPED (no GL context)\n\n");
        return -1;
    }
    GLState gs = g_gl;
    fprintf(out, "[gl_map] scrolling %dx%d tile grid (48x48 tiles), simulated walk, %d s\n",
            WORLD_TILES_X, WORLD_TILES_Y, secs);
    fprintf(stdout, "[gl_map] starting (%d s)...\n", secs);

    /* One 192x48 atlas of 4 procedural tiles. */
    GLuint tex = make_texture(TILE * ATLAS_TILES, TILE, 3);

    /* Dynamic VBO: up to MAX_QUADS * 6 verts * 4 floats. */
    GLuint vbo;
    glGenBuffers(1, &vbo);
    size_t vbo_bytes = (size_t)MAX_QUADS * 6 * 4 * sizeof(float);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vbo_bytes, NULL, GL_DYNAMIC_DRAW);
    bind_attribs();
    glUseProgram(gs.prog);
    glBindTexture(GL_TEXTURE_2D, tex);

    float world_px_w = (float)WORLD_TILES_X * TILE;
    float world_px_h = (float)WORLD_TILES_Y * TILE;

    /* warm up */
    {
        Uint32 t0 = SDL_GetTicks();
        while (SDL_GetTicks() - t0 < 2000) {
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            draw_frame(vbo, world_px_w / 2.0f - WIN_W / 2.0f,
                       world_px_h / 2.0f - WIN_H / 2.0f);
            SDL_GL_SwapWindow(gs.win);
        }
    }

    /* timed run, camera follows a Lissajous "walk" */
    Uint32 start = SDL_GetTicks();
    Uint32 end = start + (Uint32)secs * 1000u;
    long frames = 0;
    long peak_rss = 0;
    long sum_quads = 0;
    while (SDL_GetTicks() < end) {
        Uint32 now = SDL_GetTicks();
        double t = (now - start) / 1000.0;
        float camx = (world_px_w - WIN_W) / 2.0f
                     + (float)(40.0 * sin(t * 0.7));
        float camy = (world_px_h - WIN_H) / 2.0f
                     + (float)(30.0 * sin(t * 1.1));
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        int quads = draw_frame(vbo, camx, camy);
        SDL_GL_SwapWindow(gs.win);
        frames++;
        sum_quads += quads;
        if ((frames % 30) == 0) {
            long r = bench_rss_kb();
            if (r > peak_rss)
                peak_rss = r;
            Uint32 elapsed = now - start;
            fprintf(stdout, "[gl_map] %lu s, %ld fps so far\n",
                    (unsigned long)(elapsed / 1000),
                    (long)((double)frames * 1000.0 / (double)elapsed));
        }
    }
    Uint32 elapsed = SDL_GetTicks() - start;
    double fps = (double)frames * 1000.0 / (double)elapsed;
    long rss = bench_rss_kb();
    if (rss > peak_rss)
        peak_rss = rss;

    fprintf(out, "frames:       %ld\n", frames);
    fprintf(out, "elapsed_ms:   %u\n", elapsed);
    fprintf(out, "fps:          %.2f\n", fps);
    fprintf(out, "avg_tiles:    %ld\n", (long)((double)sum_quads / (double)frames));
    fprintf(out, "VmRSS(peak):  %ld kB\n", peak_rss);
    fprintf(out, "VmRSS(end):   %ld kB\n", rss);
    fprintf(out, "\n");
    fprintf(stdout, "[gl_map] DONE: %.2f fps, peak RSS %ld kB\n", fps, peak_rss);

    glDeleteTextures(1, &tex);
    glDeleteBuffers(1, &vbo);
    return 0;
}

int bench_gl_open(FILE *out)
{
    if (gl_setup(&g_gl, out) != 0) {
        memset(&g_gl, 0, sizeof g_gl); /* gl_setup frees on failure */
        return -1;
    }
    return 0;
}

void bench_gl_close(void)
{
    if (g_gl.win)
        gl_teardown(&g_gl);
    memset(&g_gl, 0, sizeof g_gl);
}
