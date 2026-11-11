/* Headless gameplay test: movement, collision, combat, XP, pickup, save/load. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s\n", msg); fails++; } \
} while (0)

static void write_map(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }
    fputs("16 12\n", f);
    fputs("################\n", f);
    fputs("#................#\n", f);
    fputs("#.tttttttttttt..#\n", f);
    fputs("#................#\n", f);
    fputs("#....1..........#\n", f);
    fputs("#................#\n", f);
    fputs("#....2....a.....#\n", f);
    fputs("#................#\n", f);
    fputs("#....3..........#\n", f);
    fputs("#.....P.........#\n", f);
    fputs("################\n", f);
    fclose(f);
}

int main(void) {
    const char *map_path = "test_map.txt";
    const char *save_path = "test_save.dat";
    write_map(map_path);

    RoWorld w;
    if (!ro_world_new(&w, map_path)) {
        fprintf(stderr, "world init failed\n");
        return 1;
    }
    CHECK(w.map.w == 16 && w.map.h == 12, "map parsed 16x12");
    CHECK(w.n_mons == 3, "3 monsters spawned");
    CHECK(w.n_items == 1, "1 ground item spawned");

    RoInput in;
    memset(&in, 0, sizeof in);

    /* collision: walk up from spawn (col 6, under the tree row) */
    float y0 = w.player.pos.y;
    in.up = 1;
    for (int i = 0; i < 200; i++) ro_tick(&w, &in);
    in.up = 0;
    CHECK(w.player.pos.y > y0 - 400, "blocked by trees (y did not pass row 2)");

    /* movement: 100 ticks right = 600 px, clamped by wall */
    float x0 = w.player.pos.x;
    float y1 = w.player.pos.y;
    in.right = 1;
    for (int i = 0; i < 100; i++) ro_tick(&w, &in);
    in.right = 0;
    CHECK(w.player.pos.x > x0 + 300, "moved right");
    CHECK(w.player.pos.x <= (float)(w.map.w * RO_TILE - 13), "clamped at right wall");
    CHECK(w.player.pos.y == y1, "no vertical drift");

    /* combat: reset every monster to a known clean state (spawn tile, IDLE,
     * full HP) so the result is deterministic regardless of how the AI
     * wandered during the movement tests. The player is placed ABOVE the
     * poring so it is the unique nearest target — the lunatic sits below
     * the poring and is 144 px away, outside the 64 px attack range. */
    for (int i = 0; i < w.n_mons; i++) {
        RoMonster *m = &w.mons[i];
        m->pos.x = (float)(m->spawn_tx * RO_TILE);
        m->pos.y = (float)(m->spawn_ty * RO_TILE);
        m->state = RO_MON_IDLE;
        m->hp = m->max_hp;
        m->attack_cd = 0;
        m->wander_t = 0;
    }
    const RoMonster *m0 = &w.mons[0];
    w.player.pos.x = m0->pos.x;
    w.player.pos.y = m0->pos.y - 48; /* just above it */
    int kills0 = w.kills;
    int exp0 = w.player.exp;
    in.attack = 1;
    for (int i = 0; i < 40 * 12; i++) {
        ro_tick(&w, &in);
        if (w.mons[0].state == RO_MON_DEAD) break;
    }
    in.attack = 0;
    CHECK(w.kills == kills0 + 1, "killed poring");
    CHECK(w.player.exp > exp0, "gained exp");

    /* item pickup: walk onto the potion */
    const RoGroundItem *it0 = &w.items[0];
    int potions0 = 0;
    for (int i = 0; i < RO_MAX_INV; i++) if (w.player.inv[i] == ITEM_POTION) potions0++;
    w.player.pos.x = it0->pos.x;
    w.player.pos.y = it0->pos.y;
    for (int i = 0; i < 5; i++) ro_tick(&w, &in);
    int potions1 = 0;
    for (int i = 0; i < RO_MAX_INV; i++) if (w.player.inv[i] == ITEM_POTION) potions1++;
    CHECK(potions1 == potions0 + 1, "picked up potion");

    /* use potion via interact */
    w.player.hp = 1;
    in.interact = 1;
    ro_tick(&w, &in);
    in.interact = 0;
    CHECK(w.player.hp > 1, "potion restored hp");

    /* save/load round trip */
    CHECK(ro_save(&w, save_path), "save wrote");
    RoWorld w2;
    CHECK(ro_load(&w2, save_path, map_path), "load read");
    CHECK(w2.player.level == w.player.level, "level matches");
    CHECK(w2.player.exp == w.player.exp, "exp matches");
    CHECK(w2.player.hp == w.player.hp, "hp matches");
    CHECK(w2.kills == w.kills, "kills match");
    CHECK(w2.player.pos.x == w.player.pos.x && w2.player.pos.y == w.player.pos.y,
          "position matches");

    ro_world_free(&w2);
    ro_world_free(&w);
    remove(map_path);
    remove(save_path);

    if (fails) {
        printf("%d FAILURES\n", fails);
        return 1;
    }
    printf("ALL TESTS PASSED\n");
    return 0;
}
