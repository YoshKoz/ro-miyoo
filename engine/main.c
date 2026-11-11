/* SDL2 + GLES2 host/device entry point. Fixed 25 ms tick, 30 fps cap.
 *
 * Keys (Miyoo): D-pad = arrows, X = attack, Y = interact, START = pause.
 * Keys (PC preview): WASD/arrows, J = attack, K = interact, ESC = pause.
 */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "render.h"

#define DEFAULT_MAP "assets/maps/prontera.txt"
#define DEFAULT_FONT "assets/fonts/LiberationSans-Regular.ttf"

int main(int argc, char **argv) {
    const char *map_path = DEFAULT_MAP;
    const char *font_path = DEFAULT_FONT;
    const char *save_path = RO_SAVE_PATH;
    int headless = 0, do_save = 0, do_load = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) headless = 1;
        else if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) map_path = argv[++i];
        else if (strcmp(argv[i], "--font") == 0 && i + 1 < argc) font_path = argv[++i];
        else if (strcmp(argv[i], "--save") == 0) do_save = 1;
        else if (strcmp(argv[i], "--load") == 0) do_load = 1;
        else if (strcmp(argv[i], "--save-path") == 0 && i + 1 < argc) save_path = argv[++i];
        else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: %s [--map f] [--font f] [--save] [--load] [--save-path f] [--headless]\n",
                   argv[0]);
            return 0;
        }
    }

    RoWorld world;
    if (do_load && ro_load(&world, save_path, map_path)) {
        printf("loaded save\n");
    } else {
        if (!ro_world_new(&world, map_path)) {
            fprintf(stderr, "cannot load map %s\n", map_path);
            return 1;
        }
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
        in.attack = 0;
        printf("headless: pos=(%.0f,%.0f) level=%d exp=%d hp=%d/%d kills=%d msg=%s\n",
               world.player.pos.x, world.player.pos.y, world.player.level,
               world.player.exp, world.player.hp, world.player.max_hp,
               world.kills, world.player.msg);
        ro_world_free(&world);
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *win = SDL_CreateWindow("RO Miyoo", SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED, RO_SCREEN_W, RO_SCREEN_H,
                                       SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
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

    RoRenderer *r = ro_render_alloc();
    if (!r || !ro_render_init(r, font_path)) {
        fprintf(stderr, "render init failed (font: %s)\n", font_path);
        return 1;
    }

    RoInput in;
    memset(&in, 0, sizeof in);
    int running = 1;
    Uint64 last = SDL_GetTicks64();
    int acc = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_KEYDOWN) {
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: in.pause = 1; break;
                case SDLK_x: case SDLK_j: in.attack = 1; break;
                case SDLK_y: case SDLK_k: in.interact = 1; break;
                default: break;
                }
            }
        }
        const Uint8 *ks = SDL_GetKeyboardState(NULL);
        in.up = ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W];
        in.down = ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S];
        in.left = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A];
        in.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];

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
        SDL_Delay(1);
    }

    if (do_save) ro_save(&world, save_path);
    ro_render_free(r);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    ro_world_free(&world);
    return 0;
}
