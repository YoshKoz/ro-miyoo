/* Headless gameplay test: movement, collision, combat, XP, pickup, save/load. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0700)
#define RMDIR(p) rmdir(p)
#endif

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
    float y0 = w.players[0].pos.y;
    in.up = 1;
    for (int i = 0; i < 200; i++) ro_tick(&w, &in);
    in.up = 0;
    CHECK(w.players[0].pos.y > y0 - 400, "blocked by trees (y did not pass row 2)");

    /* movement: 100 ticks right = 600 px, clamped by wall */
    float x0 = w.players[0].pos.x;
    float y1 = w.players[0].pos.y;
    in.right = 1;
    for (int i = 0; i < 100; i++) ro_tick(&w, &in);
    in.right = 0;
    CHECK(w.players[0].pos.x > x0 + 300, "moved right");
    CHECK(w.players[0].pos.x <= (float)(w.map.w * RO_TILE - 13), "clamped at right wall");
    CHECK(w.players[0].pos.y == y1, "no vertical drift");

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
    w.players[0].pos.x = m0->pos.x;
    w.players[0].pos.y = m0->pos.y - 48; /* just above it */
    int kills0 = w.kills;
    int exp0 = w.players[0].exp;
    in.attack = 1;
    for (int i = 0; i < 40 * 12; i++) {
        ro_tick(&w, &in);
        if (w.mons[0].state == RO_MON_DEAD) break;
    }
    in.attack = 0;
    CHECK(w.kills == kills0 + 1, "killed poring");
    CHECK(w.players[0].exp > exp0, "gained exp");

    /* item pickup: walk onto the potion */
    const RoGroundItem *it0 = &w.items[0];
    int potions0 = ro_inv_count(&w.players[0], ITEM_POTION);
    w.players[0].pos.x = it0->pos.x;
    w.players[0].pos.y = it0->pos.y;
    for (int i = 0; i < 5; i++) ro_tick(&w, &in);
    int potions1 = ro_inv_count(&w.players[0], ITEM_POTION);
    CHECK(potions1 == potions0 + 1, "picked up potion");

    /* use potion via interact */
    w.players[0].hp = 1;
    in.interact = 1;
    ro_tick(&w, &in);
    in.interact = 0;
    CHECK(w.players[0].hp > 1, "potion restored hp");

    /* save/load round trip */
    CHECK(ro_save(&w, save_path), "save wrote");
    RoWorld w2;
    CHECK(ro_load(&w2, save_path, map_path), "load read");
    CHECK(w2.players[0].level == w.players[0].level, "level matches");
    CHECK(w2.players[0].exp == w.players[0].exp, "exp matches");
    CHECK(w2.players[0].hp == w.players[0].hp, "hp matches");
    CHECK(w2.kills == w.kills, "kills match");
    CHECK(w2.players[0].pos.x == w.players[0].pos.x && w2.players[0].pos.y == w.players[0].pos.y,
          "position matches");

    ro_world_free(&w2);

    /* Issue #84: a save over an existing save replaces it (the Windows CRT rename() refused an existing
     * target), and a save that cannot be written leaves the previous valid save in place. */
    {
        int exp_old = w.players[0].exp;
        w.players[0].exp = exp_old + 7;
        CHECK(ro_save(&w, save_path) && ro_load(&w2, save_path, map_path) && w2.players[0].exp == exp_old + 7,
              "a second save replaces the existing save");
        ro_world_free(&w2);
        char tmp[300];
        snprintf(tmp, sizeof tmp, "%s.tmp", save_path);
        CHECK(MKDIR(tmp) == 0, "block the temp file with a directory");
        w.players[0].exp = exp_old + 9;
        CHECK(!ro_save(&w, save_path), "a save that cannot write its temp file reports failure");
        CHECK(ro_load(&w2, save_path, map_path) && w2.players[0].exp == exp_old + 7,
              "a failed save keeps the previous valid save");
        ro_world_free(&w2);
        CHECK(RMDIR(tmp) == 0, "the blocking directory is untouched");
        w.players[0].exp = exp_old;
    }

    /* TASK-05 + WP-A1..A4: equipped weapon/armour and job fields travel in the save, and a fresh world
     * starts as Novice Lv 1 / JLv 1 with the starter weapon ATK. */
    CHECK(w.players[0].job_id == RO_JOB_NOVICE && w.players[0].job_level == 1, "a new game starts as Novice JLv 1");
    CHECK(w.players[0].weapon_atk == RO_WEAPON_ATK, "a new game starts with the base weapon ATK");
    CHECK(w.players[0].armor_def == 0, "a new game starts with no armour DEF");
    w.players[0].weapon_atk = 42;
    w.players[0].armor_def = 7;
    w.players[0].job_id = RO_JOB_SWORDMAN;
    w.players[0].job_level = 15;
    w.players[0].job_exp = 321;
    w.players[0].bash_lv = 4;
    ro_recalc_stats(&w.players[0]);
    CHECK(ro_save(&w, save_path), "save wrote with job state and no equipped item ids");
    CHECK(ro_load(&w2, save_path, map_path), "load read with job state");
    CHECK(w2.players[0].weapon_atk == 42, "weapon ATK round-trips through the save");
    CHECK(w2.players[0].armor_def == 7, "armour DEF round-trips through the save");
    CHECK(w2.players[0].job_id == RO_JOB_SWORDMAN && w2.players[0].job_level == 15, "job_id and job_level round-trip");
    CHECK(w2.players[0].job_exp == 321, "job_exp round-trips through the save");
    CHECK(w2.players[0].bash_lv == 8,
          "bash_lv is re-derived from the job level on load (Swordman JLv 15 -> SM_BASH Lv 8)");
    ro_world_free(&w2);

    /* An equipped item is the authority on its own power: a save whose weapon_atk/armor_def disagree with the
     * equipped item IDs loads with what the equipped items actually give (Katana 60, Chain Mail 8), so combat can
     * never mix a wmax from one weapon with the weapon level of another. */
    w.players[0].equip_weapon = ITEM_KATANA;
    w.players[0].equip_armor = ITEM_CHAIN_MAIL;
    CHECK(ro_save(&w, save_path), "save wrote with equipped item ids");
    CHECK(ro_load(&w2, save_path, map_path), "load read with equipped item ids");
    CHECK(w2.players[0].equip_weapon == ITEM_KATANA && w2.players[0].equip_armor == ITEM_CHAIN_MAIL,
          "equipped weapon and armour item IDs round-trip");
    CHECK(w2.players[0].weapon_atk == 60 && w2.players[0].weapon_atk == ro_item_weapon_atk(ITEM_KATANA),
          "an equipped Katana replaces a stale weapon_atk in the save (60)");
    CHECK(w2.players[0].armor_def == 8 && w2.players[0].armor_def == ro_item_armor_def(ITEM_CHAIN_MAIL),
          "an equipped Chain Mail replaces a stale armor_def in the save (8)");
    ro_world_free(&w2);

    /* Every equipped item must survive a reload, including the five newer slots. */
    w.players[0].equip_weapon = ITEM_BLADE;
    w.players[0].equip_shield = ITEM_SHIELD;
    w.players[0].equip_head = ITEM_HELM;
    w.players[0].equip_garment = ITEM_MANTEAU;
    w.players[0].equip_foot = ITEM_BOOTS;
    w.players[0].equip_acc = ITEM_RING;
    CHECK(ro_save(&w, save_path) && ro_load(&w2, save_path, map_path), "save and load a full outfit");
    CHECK(w2.players[0].equip_shield == ITEM_SHIELD && w2.players[0].equip_head == ITEM_HELM &&
          w2.players[0].equip_garment == ITEM_MANTEAU && w2.players[0].equip_foot == ITEM_BOOTS &&
          w2.players[0].equip_acc == ITEM_RING, "all five additional equipment slots survive reload");
    CHECK(w2.players[0].armor_def == 28, "reload derives total DEF from all six defensive slots");
    CHECK(ro_player_weight(&w2.players[0]) == ro_player_weight(&w.players[0]), "equipped weight survives reload");
    ro_world_free(&w2);
    w.players[0].equip_weapon = ITEM_KATANA;
    w.players[0].equip_shield = w.players[0].equip_head = w.players[0].equip_garment = 0;
    w.players[0].equip_foot = w.players[0].equip_acc = 0;

    /* v8: refinement, compounded cards, weapon endow, ailments, sitting and Kafra storage survive a reload. */
    w.players[0].refine_weapon = 7;
    w.players[0].refine_armor = 4;
    w.players[0].card_weapon = ITEM_ANDRE_CARD;
    w.players[0].card_armor = ITEM_PUPA_CARD;
    w.players[0].weapon_ele = RO_ELE_FIRE;
    w.players[0].sitting = 1;
    w.players[0].status_poison_t = 120;
    w.players[0].status_stun_t = 7;
    w.players[0].status_blind_t = 30;
    w.players[0].status_curse_t = 0;
    w.players[0].card_weapon = ITEM_ANDRE_CARD;
    ro_recalc_stats(&w.players[0]);
    int carded_hp = w.players[0].max_hp, carded_atk = w.players[0].atk;
    ro_inv_add(&w.players[0], ITEM_POTION, 12);
    ro_inv_add(&w.players[0], ITEM_YGGDRASIL_BERRY, 3);
    CHECK(ro_storage_put(&w, ITEM_POTION, 12) && ro_storage_put(&w, ITEM_YGGDRASIL_BERRY, 3),
          "v8: 12 potions and 3 berries moved into Kafra storage");
    CHECK(ro_save(&w, save_path), "save wrote with v8 state");
    CHECK(ro_load(&w2, save_path, map_path), "load read with v8 state");
    CHECK(w2.players[0].refine_weapon == 7 && w2.players[0].refine_armor == 4,
          "v8: weapon and armour refinement survive the save");
    CHECK(w2.players[0].card_weapon == ITEM_ANDRE_CARD && w2.players[0].card_armor == ITEM_PUPA_CARD,
          "v8: compounded cards survive the save");
    CHECK(w2.players[0].weapon_ele == RO_ELE_FIRE && w2.players[0].sitting == 1, "v8: weapon endow and sitting survive the save");
    CHECK(w2.players[0].status_poison_t == 120 && w2.players[0].status_stun_t == 7 &&
          w2.players[0].status_blind_t == 30 && w2.players[0].status_curse_t == 0,
          "v8: status ailment timers survive the save");
    CHECK(ro_storage_count(&w2.players[0], ITEM_POTION) == 12 && ro_storage_count(&w2.players[0], ITEM_YGGDRASIL_BERRY) == 3,
          "v8: Kafra storage contents survive the save");
    CHECK(w2.players[0].max_hp == carded_hp && w2.players[0].atk == carded_atk,
          "v8: cards are re-applied to the stats on load (MaxHP and ATK match)");
    ro_world_free(&w2);
    w.players[0].refine_weapon = w.players[0].refine_armor = 0;
    w.players[0].card_weapon = w.players[0].card_armor = 0;
    w.players[0].weapon_ele = RO_ELE_NEUTRAL;
    w.players[0].sitting = 0;
    w.players[0].status_poison_t = w.players[0].status_stun_t = w.players[0].status_blind_t = w.players[0].status_curse_t = 0;
    for (int i = 0; i < RO_MAX_STORAGE; i++) { w.players[0].storage[i] = 0; w.players[0].storage_n[i] = 0; }
    ro_recalc_stats(&w.players[0]);

    /* Backwards compatibility: v7 adds 10 equipment bytes after the v6 fields;
     * v5 also lacks the 10 job/equipment bytes, and v4 lacks another 4 ATK/DEF bytes. */
    {
        w.players[0].job_level = 8;
        CHECK(ro_save(&w, save_path), "save wrote for legacy conversion");
        FILE *fv = fopen(save_path, "rb");
        CHECK(fv != NULL, "legacy conversion: reopen the save");
        if (fv) {
            static unsigned char buf[65536], b7[65536], b6[65536], b5[65536], b4[65536];
            size_t len = fread(buf, 1, sizeof buf, fv);
            fclose(fv);
            const size_t off_v5 = 4 + 4 + 24 + 4 + 4 + 4 + 4 + 1 + 2 + 2 + 4 + 12 + 4 + 4 + 4 + 2 + 1 + 1;
            const size_t off_v6 = off_v5 + 4;
            const size_t off_v7 = off_v6 + 10;
            const size_t off_v8 = off_v7 + 10;                 /* after the five v7 equipment slots */
            const size_t v8_bytes = 8 + 8 + RO_MAX_STORAGE * 4; /* refines, cards, endow, sitting, ailments, storage */
            const size_t quest_bytes = 3;                      /* v10 quest_state u8, quest_kills u16 */
            size_t len7 = 0;
            /* v10 -> v8: this map has no NPC scripts, so the tail is an empty variable block (u16 0);
             * the three quest bytes sit right after the Kafra storage block. */
            CHECK(len > 2 && buf[len - 2] == 0 && buf[len - 1] == 0, "legacy conversion: empty variable block");
            len -= 2;
            CHECK(len > off_v8 + v8_bytes + quest_bytes, "legacy conversion: save holds the quest bytes");
            if (len > off_v8 + v8_bytes + quest_bytes) {
                memmove(buf + off_v8 + v8_bytes, buf + off_v8 + v8_bytes + quest_bytes,
                        len - off_v8 - v8_bytes - quest_bytes);
                len -= quest_bytes;
            }
            buf[4] = 8; buf[5] = 0; buf[6] = 0; buf[7] = 0;
            {
                FILE *f8 = fopen(save_path, "wb");
                if (f8) { fwrite(buf, 1, len, f8); fclose(f8); }
                CHECK(ro_load(&w2, save_path, map_path) && w2.players[0].job_level == 8, "a v8 save still loads");
                ro_world_free(&w2);
            }
            CHECK(len > off_v8 + v8_bytes, "legacy conversion: save holds the v8 fields");
            if (len > off_v8 + v8_bytes) {
                /* v8 -> v7: drop the v8 block and stamp version 7 (the base for every older conversion below). */
                memcpy(b7, buf, len);
                b7[4] = 7; b7[5] = 0; b7[6] = 0; b7[7] = 0;
                memmove(b7 + off_v8, b7 + off_v8 + v8_bytes, len - off_v8 - v8_bytes);
                len7 = len - v8_bytes;
                FILE *fo = fopen(save_path, "wb");
                if (fo) { fwrite(b7, 1, len7, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v7 save still loads");
                CHECK(w2.players[0].refine_weapon == 0 && w2.players[0].card_weapon == 0 && w2.players[0].weapon_ele == RO_ELE_NEUTRAL &&
                      w2.players[0].sitting == 0 && w2.players[0].status_poison_t == 0 &&
                      ro_storage_count(&w2.players[0], ITEM_POTION) == 0,
                      "a v7 save defaults refinement, cards, endow, ailments, sitting and storage");
                CHECK(w2.players[0].equip_weapon == ITEM_KATANA, "a v7 save keeps its equipped weapon");
                ro_world_free(&w2);

                /* v7 -> v6: drop the five equipment slots */
                memcpy(b6, b7, len7);
                b6[4] = 6;
                memmove(b6 + off_v7, b6 + off_v7 + 10, len7 - off_v7 - 10);
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b6, 1, len7 - 10, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v6 save still loads");
                CHECK(w2.players[0].equip_weapon == ITEM_KATANA && w2.players[0].equip_armor == ITEM_CHAIN_MAIL &&
                      w2.players[0].armor_def == 8, "a v6 save keeps its weapon and armour");
                CHECK(w2.players[0].equip_shield == 0 && w2.players[0].equip_head == 0 && w2.players[0].equip_garment == 0 &&
                      w2.players[0].equip_foot == 0 && w2.players[0].equip_acc == 0, "a v6 save defaults the additional slots to empty");
                ro_world_free(&w2);

                /* A corrupt shield slot must not load an accessory as a shield. */
                memcpy(b6, b7, len7);
                b6[off_v6 + 6] = ITEM_BLADE & 255; b6[off_v6 + 7] = ITEM_BLADE >> 8;
                b6[off_v7] = ITEM_RING & 255; b6[off_v7 + 1] = ITEM_RING >> 8;
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b6, 1, len7, fo); fclose(fo); }
                CHECK(!ro_load(&w2, save_path, map_path), "a save with equipment in the wrong slot is rejected");

                memcpy(b6, b7, len7);
                b6[off_v7] = ITEM_SHIELD & 255; b6[off_v7 + 1] = ITEM_SHIELD >> 8;
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b6, 1, len7, fo); fclose(fo); }
                CHECK(!ro_load(&w2, save_path, map_path), "a save combining a two-handed weapon and shield is rejected");

                /* The weapon and body-armour fields must hold items of their own slot: a shield there would
                 * duplicate DEF (shields, headgear and accessories all share RO_ITEM_ARMOR) and would pair a
                 * two-handed weapon with a shield without going through the check above. */
                memcpy(b6, b7, len7);
                b6[off_v6 + 8] = ITEM_SHIELD & 255; b6[off_v6 + 9] = ITEM_SHIELD >> 8;
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b6, 1, len7, fo); fclose(fo); }
                CHECK(!ro_load(&w2, save_path, map_path), "a save with a shield in the armour field is rejected");

                memcpy(b6, b7, len7);
                b6[off_v6 + 6] = ITEM_SHIELD & 255; b6[off_v6 + 7] = ITEM_SHIELD >> 8;
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b6, 1, len7, fo); fclose(fo); }
                CHECK(!ro_load(&w2, save_path, map_path), "a save with a shield in the weapon field is rejected");

                /* v7 -> v5: drop the 20 v6/v7 bytes */
                memcpy(b5, b7, len7);
                b5[4] = 5; b5[5] = 0; b5[6] = 0; b5[7] = 0;
                memmove(b5 + off_v6, b5 + off_v6 + 20, len7 - off_v6 - 20);
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b5, 1, len7 - 20, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v5 save still loads");
                CHECK(w2.players[0].weapon_atk == 42 && w2.players[0].armor_def == 7,
                      "a v5 save preserves weapon_atk and armor_def");
                CHECK(w2.players[0].job_id == RO_JOB_NOVICE && w2.players[0].equip_weapon == 0 && w2.players[0].equip_armor == 0,
                      "a v5 save defaults job_id to Novice and equip IDs to 0");
                ro_world_free(&w2);

                /* v7 -> v4: drop the 24 v5/v6/v7 bytes */
                memcpy(b4, b7, len7);
                b4[4] = 4; b4[5] = 0; b4[6] = 0; b4[7] = 0;
                memmove(b4 + off_v5, b4 + off_v5 + 24, len7 - off_v5 - 24);
                fo = fopen(save_path, "wb");
                if (fo) { fwrite(b4, 1, len7 - 24, fo); fclose(fo); }
                CHECK(ro_load(&w2, save_path, map_path), "a v4 save still loads");
                CHECK(w2.players[0].weapon_atk == RO_WEAPON_ATK,
                      "a v4 save loads with the weapon ATK its hardcoded constant used to give");
                CHECK(w2.players[0].armor_def == 0, "a v4 save loads with no armour DEF");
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
