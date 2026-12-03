#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>
#include "core.h"
#include "render.h"

int main(int argc, char **argv) {
    if (argc != 7) return 1;
    if (ro_db_load(argv[1]) != 1) return 1;
    static RoWorld w;
    if (ro_load(&w, argv[3], argv[2]) != 1) return 1;
    if (w.players[0].equip_weapon <= 0 || SDL_Init(SDL_INIT_VIDEO) < 0) {
        ro_world_free(&w);
        return 1;
    }
    RoRenderer *a = ro_render_alloc();
    RoRenderer *b = ro_render_alloc();
    if (!a || !b || !ro_render_init(a, argv[4], argv[5], argv[2]) ||
                    !ro_render_init(b, argv[4], argv[6], argv[2])) {
        if (a) ro_render_free(a);
        if (b) ro_render_free(b);
        ro_world_free(&w);
        SDL_Quit();
        return 1;
    }
    ro_render_frame(a, &w);
    ro_render_frame(b, &w);
    ro_render_finish_transition(a);
    ro_render_finish_transition(b);
    int fail = 0;
    for (int d = 0; d < 8; d++) {
        w.players[0].facing = d;
        int found = 0;
        for (int c = 40; c >= 29; c--) {
            w.players[0].attack_cd = c;
            ro_render_frame(a, &w);
            ro_render_frame(b, &w);
            ro_render_finish_transition(a);
            ro_render_finish_transition(b);
            const uint16_t *pa = ro_render_pixels(a);
            const uint16_t *pb = ro_render_pixels(b);
            int diff = 0;
            for (int y = 115; y < 220; y++)
                for (int x = 260; x < 380; x++)
                    if (pa[y * RO_SCREEN_W + x] != pb[y * RO_SCREEN_W + x]) diff++;
            printf("dir %d cd %d diff %d\n", d, c, diff);
            if (diff > 0) found = 1;
        }
        if (!found) fail = 1;
    }
    ro_render_free(a);
    ro_render_free(b);
    ro_world_free(&w);
    SDL_Quit();
    return fail;
}
