/* Co-op partner rendering (issue #250): a second player in the world is drawn from its own state
 * and moves when that player's position changes. White-box test, like test_render_mem.c, with only
 * a synthetic text map and no converted client data. */
#include "render.c"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;
#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) printf("ok   "); \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

static const char *MAP = "coop_render_map.txt";

static void write_map(void) {
    FILE *f = fopen(MAP, "w");
    if (!f) { perror(MAP); exit(2); }
    fputs("24 16\n", f);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 24; x++) fputc((y == 0 || y == 15 || x == 0 || x == 23) ? '#' : '.', f);
        fputc('\n', f);
    }
    fputs("........................\n", f);
    fputs(".........P..............\n", f);
    fclose(f);
}

static uint32_t frame_hash(const RoRenderer *r) {
    const uint16_t *px = ro_render_pixels(r);
    uint32_t h = 2166136261u;
    for (int i = 0; i < RO_SCREEN_W * RO_SCREEN_H; i++) {
        h ^= px[i];
        h *= 16777619u;
    }
    return h;
}

int main(void) {
    write_map();
    RoWorld w;
    if (!ro_world_new(&w, MAP)) { fprintf(stderr, "cannot load %s\n", MAP); return 2; }
    RoRenderer *r = ro_render_alloc();
    if (!r || !ro_render_init(r, "no_font.ttf", ".", "no_map.rmap")) {
        fprintf(stderr, "render init failed\n");
        ro_render_free(r);
        ro_world_free(&w);
        return 2;
    }
    CHECK(w.n_players == 1, "the world starts with one player");
    ro_render_frame(r, &w);
    uint32_t solo = frame_hash(r);

    RoPlayer peer = w.players[0];
    peer.pos.x += 64.0f;
    peer.facing = 2;
    peer.body_pal = 1;
    CHECK(ro_player_join(&w, &peer) == 1 && w.n_players == 2, "a partner joins as player 1");
    ro_render_frame(r, &w);
    uint32_t two = frame_hash(r);
    CHECK(two != solo, "a frame with a partner differs from a solo frame");

    w.players[1].pos.x += 48.0f;
    ro_render_frame(r, &w);
    uint32_t moved = frame_hash(r);
    CHECK(moved != two, "moving the partner changes the frame (its own animation state)");

    ro_render_free(r);
    ro_world_free(&w);
    remove(MAP);
    if (fails) { printf("COOP RENDER FAILED: %d\n", fails); return 1; }
    printf("COOP RENDER: %d/%d checks passed\n", checks, checks);
    return 0;
}
