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
    int potions0 = ro_inv_count(&w.player, ITEM_POTION);
    w.player.pos.x = it0->pos.x;
    w.player.pos.y = it0->pos.y;
    for (int i = 0; i < 5; i++) ro_tick(&w, &in);
    int potions1 = ro_inv_count(&w.player, ITEM_POTION);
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

    /* TASK-05 + WP-A1..A4: equipped weapon/armour and job fields travel in the save (v6), and a fresh world
     * starts as Novice Lv 1 / JLv 1 with the starter weapon ATK. */
    CHECK(w.player.job_id == RO_JOB_NOVICE && w.player.job_level == 1, "a new game starts as Novice JLv 1");
    CHECK(w.player.weapon_atk == RO_WEAPON_ATK, "a new game starts with the base weapon ATK");
    CHECK(w.player.armor_def == 0, "a new game starts with no armour DEF");
    w.player.weapon_atk = 42;
    w.player.armor_def = 7;
    w.player.job_id = RO_JOB_SWORDMAN;
    w.player.job_level = 15;
    w.player.job_exp = 321;
    w.player.bash_lv = 4;
    ro_recalc_stats(&w.player);
    CHECK(ro_save(&w, save_path), "save wrote with v6 job state and no equipped item ids");
    CHECK(ro_load(&w2, save_path, map_path), "load read with v6 job state");
    CHECK(w2.player.weapon_atk == 42, "weapon ATK round-trips through the save");
    CHECK(w2.player.armor_def == 7, "armour DEF round-trips through the save");
    CHECK(w2.player.job_id == RO_JOB_SWORDMAN && w2.player.job_level == 15, "job_id and job_level round-trip");
    CHECK(w2.player.job_exp == 321, "job_exp round-trips through the save");
    CHECK(w2.player.bash_lv == 8,
          "bash_lv is re-derived from the job level on load (Swordman JLv 15 -> SM_BASH Lv 8)");
    ro_world_free(&w2);

    /* An equipped item is the authority on its own power: a v6 save whose weapon_atk/armor_def disagree with the
     * equipped item IDs loads with what the equipped items actually give (Katana 60, Chain Mail 8), so combat can
     * never mix a wmax from one weapon with the weapon level of another. */
    w.player.equip_weapon = ITEM_KATANA;
    w.player.equip_armor = ITEM_CHAIN_MAIL;
    CHECK(ro_save(&w, save_path), "save wrote with equipped item ids");
    CHECK(ro_load(&w2, save_path, map_path), "load read with equipped item ids");
    CHECK(w2.player.equip_weapon == ITEM_KATANA && w2.player.equip_armor == ITEM_CHAIN_MAIL,
          "equipped weapon and armour item IDs round-trip");
    CHECK(w2.player.weapon_atk == 60 && w2.player.weapon_atk == ro_item_weapon_atk(ITEM_KATANA),
          "an equipped Katana replaces a stale weapon_atk in the save (60)");
    CHECK(w2.player.armor_def == 8 && w2.player.armor_def == ro_item_armor_def(ITEM_CHAIN_MAIL),
          "an equipped Chain Mail replaces a stale armor_def in the save (8)");
    ro_world_free(&w2);

    /* Backwards compatibility (v5 and v4):
     *   - A v5 save has weapon_atk + armor_def (4 bytes) after the 2 colour bytes, but lacks the 10 v6 bytes
     *     (u8 job_id, u32 job_exp, u8 bash_lv, u16 equip_weapon, u16 equip_armor).
     *   - A v4 save has neither the 4 v5 bytes nor the 10 v6 bytes (14 bytes shorter than v6). */
    {
        w.player.job_level = 8;
        CHECK(ro_save(&w, save_path), "save wrote for v5/v4 conversion");
        FILE *fv = fopen(save_path, "rb");
        CHECK(fv != NULL, "v5/v4 conversion: reopen the save");
        if (fv) {
            static unsigned char buf[65536], b5[65536], b4[65536];
            size_t len = fread(buf, 1, sizeof buf, fv);
            fclose(fv);
            const size_t off_v5 = 4 + 4 + 24 + 4 + 4 + 4 + 4 + 1 + 2 + 2 + 4 + 12 + 4 + 4 + 4 + 2 + 1 + 1;
            const size_t off_v6 = off_v5 + 4;
            CHECK(len > off_v6 + 10, "v5/v4 conversion: save holds v5 + v6 fields");
            if (len > off_v6 + 10) {
                /* Convert v6 -> v5 by dropping the 10 v6 bytes and stamping version 5 */
                memcpy(b5, buf, len);
                b5[4] = 5; b5[5] = 0; b5[6] = 0; b5[7] = 0;
                memmove(b5 + off_v6, b5 + off_v6 + 10, len - off_v6 - 10);
                FILE *fo = fopen(save_path, "wb");
                if (fo) { fwrite(b5, 1, len - 10, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v5 save still loads");
                CHECK(w2.player.weapon_atk == 42 && w2.player.armor_def == 7,
                      "a v5 save preserves weapon_atk and armor_def");
                CHECK(w2.player.job_id == RO_JOB_NOVICE && w2.player.equip_weapon == 0 && w2.player.equip_armor == 0,
                      "a v5 save defaults job_id to Novice and equip IDs to 0");
                ro_world_free(&w2);

                /* Convert v6 -> v4 by dropping the 4 v5 bytes + 10 v6 bytes (14 bytes) and stamping version 4 */
                memcpy(b4, buf, len);
                b4[4] = 4; b4[5] = 0; b4[6] = 0; b4[7] = 0;
                memmove(b4 + off_v5, b4 + off_v5 + 14, len - off_v5 - 14);
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b4, 1, len - 14, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v4 save still loads");
                CHECK(w2.player.weapon_atk == RO_WEAPON_ATK,
                      "a v4 save loads with the weapon ATK its hardcoded constant used to give");
                CHECK(w2.player.armor_def == 0, "a v4 save loads with no armour DEF");
                ro_world_free(&w2);
            }
        }
    }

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
