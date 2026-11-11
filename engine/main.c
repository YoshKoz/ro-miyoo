/* SDL2 + GLES2 host/device entry point. Fixed 25 ms tick.
 *
 * Miyoo Mini Plus (steward-fu SDL2 key events): D-pad = arrows, A = Space (attack),
 * B = LCtrl (pick up / use potion), START = Return (pause), SELECT = RCtrl (save + quit).
 * PC preview: WASD/arrows, J or Space = attack, K = interact, Esc = pause, Q = save + quit.
 */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "render.h"

#define DEFAULT_ASSETS "assets"
#define DEFAULT_MAP "assets/maps/prt_fild08.rmap"
#define DEFAULT_FONT "assets/fonts/LiberationSans-Regular.ttf"

static int write_shot(const char *path) {
    static uint8_t px[RO_SCREEN_W * RO_SCREEN_H * 4];
    glReadPixels(0, 0, RO_SCREEN_W, RO_SCREEN_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", RO_SCREEN_W, RO_SCREEN_H);
    for (int y = RO_SCREEN_H - 1; y >= 0; y--)
        for (int x = 0; x < RO_SCREEN_W; x++) fwrite(px + (y * RO_SCREEN_W + x) * 4, 1, 3, f);
    fclose(f);
    return 1;
}

/* autoplay for screenshots: walk to the nearest live monster and attack it */
static void demo_input(const RoWorld *w, RoInput *in) {
    memset(in, 0, sizeof *in);
    float best = 1e9f, dx = 0, dy = 0;
    for (int i = 0; i < w->n_mons; i++) {
        if (w->mons[i].state == RO_MON_DEAD) continue;
        float ex = w->mons[i].pos.x - w->player.pos.x, ey = w->mons[i].pos.y - w->player.pos.y;
        if (ex * ex + ey * ey < best) { best = ex * ex + ey * ey; dx = ex; dy = ey; }
    }
    if (best > 40.0f * 40.0f) {
        in->right = dx > 8; in->left = dx < -8;
        in->down = dy > 8; in->up = dy < -8;
    }
    in->attack = best < 60.0f * 60.0f;
}

int main(int argc, char **argv) {
    const char *map_path = DEFAULT_MAP;
    const char *font_path = DEFAULT_FONT;
    const char *asset_dir = DEFAULT_ASSETS;
    const char *save_path = RO_SAVE_PATH;
    const char *shot_path = NULL;
    int headless = 0, fresh = 0, shot_ticks = 120, demo = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) headless = 1;
        else if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) map_path = argv[++i];
        else if (strcmp(argv[i], "--font") == 0 && i + 1 < argc) font_path = argv[++i];
        else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) asset_dir = argv[++i];
        else if (strcmp(argv[i], "--save-path") == 0 && i + 1 < argc) save_path = argv[++i];
        else if (strcmp(argv[i], "--new") == 0) fresh = 1;
        else if (strcmp(argv[i], "--demo") == 0) demo = 1;
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot_path = argv[++i];
        else if (strcmp(argv[i], "--shot-ticks") == 0 && i + 1 < argc) shot_ticks = atoi(argv[++i]);
        else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: %s [--map f] [--assets dir] [--font f] [--save-path f] [--new] [--headless] [--shot out.ppm]\n",
                   argv[0]);
            return 0;
        }
    }

    RoWorld world;
    if (!fresh && ro_load(&world, save_path, map_path)) {
        printf("loaded save %s\n", save_path);
    } else if (!ro_world_new(&world, map_path)) {
        fprintf(stderr, "cannot load map %s\n", map_path);
        return 1;
    }

    if (headless) {
        RoInput in;
        memset(&in, 0, sizeof in);
        in.right = 1;
        for (int i = 0; i < 400; i++) ro_tick(&world, &in);
        in.right = 0; in.down = 1;
        for (int i = 0; i < 200; i++) ro_tick(&world, &in);
        in.down = 0; in.attack = 1;
        for (int i = 0; i < 200; i++) ro_tick(&world, &in);
        printf("headless: map %dx%d mons=%d pos=(%.0f,%.0f) level=%d exp=%d hp=%d/%d kills=%d msg=%s\n",
               world.map.w, world.map.h, world.n_mons, world.player.pos.x, world.player.pos.y,
               world.player.level, world.player.exp, world.player.hp, world.player.max_hp,
               world.kills, world.player.msg);
        ro_world_free(&world);
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *win = SDL_CreateWindow("RO Miyoo", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       RO_SCREEN_W, RO_SCREEN_H, SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
    if (!win) {
        fprintf(stderr, "window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GLContext gl = SDL_GL_CreateContext(win);
    if (!gl) {
        fprintf(stderr, "gl: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GL_SetSwapInterval(1);

    RoRenderer *r = ro_render_alloc();
    if (!r || !ro_render_init(r, font_path, asset_dir, map_path)) {
        fprintf(stderr, "render init failed (assets: %s, font: %s)\n", asset_dir, font_path);
        return 1;
    }

    RoInput in;
    memset(&in, 0, sizeof in);
    int running = 1, quit_save = 0;
    Uint64 last = SDL_GetTicks64();
    int acc = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                switch (e.key.keysym.sym) {
                case SDLK_RETURN: case SDLK_ESCAPE: in.pause = 1; break;
                case SDLK_SPACE: case SDLK_j: in.attack = 1; break;
                case SDLK_LCTRL: case SDLK_k: in.interact = 1; break;
                case SDLK_RCTRL: case SDLK_q: quit_save = 1; running = 0; break;
                default: break;
                }
            }
        }
        const Uint8 *ks = SDL_GetKeyboardState(NULL);
        in.up = ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W];
        in.down = ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S];
        in.left = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A];
        in.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];
        /* holding A keeps attacking, like RO's auto-attack */
        if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_J]) in.attack = 1;

        if (shot_path) {
            for (int i = 0; i < shot_ticks; i++) {
                if (demo) demo_input(&world, &in);
                ro_tick(&world, &in);
            }
            ro_render_frame(r, &world);
            ro_render_frame(r, &world);
            int ok = write_shot(shot_path);
            printf("shot %s: %s\n", shot_path, ok ? "ok" : "failed");
            break;
        }

        Uint64 now = SDL_GetTicks64();
        int dt = (int)(now - last);
        last = now;
        if (dt > 250) dt = 250;
        acc += dt;
        while (acc >= RO_TICK_MS) {
            acc -= RO_TICK_MS;
            ro_tick(&world, &in);
            in.attack = 0;
            in.interact = 0;
            in.pause = 0;
        }
        ro_render_frame(r, &world);
        SDL_GL_SwapWindow(win);
    }

    if (quit_save || !shot_path) ro_save(&world, save_path);
    ro_render_free(r);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    ro_world_free(&world);
    return 0;
}
