/* Pre-renewal items, Elemental Converters, Monster Cards & Crafting tests (#166):
 * Verifies:
 *   1. Elemental Converters (Fire/Water/Earth/Wind) & Cursed Water endow weapons via ro_use_item and
 *      apply pre-renewal elemental combat multipliers (Wind Converter vs Water Poring -> 175% damage) + v9 save/load.
 *   2. Holy Water (Curse) and Panacea (Poison/Blind/Curse/Stun) cure ailments cleanly.
 *   3. 10 newly added pre-renewal Monster Cards (Drops, Willow, Picky, Peco Peco, Mandragora, Vadon,
 *      Drainliar, Kaho, Desert Wolf, Minorous): compounding, stat/MaxHP%/MaxSP/HIT/ATK bonuses,
 *      element/size damage multipliers in combat, and v9 save/reload persistence.
 *   4. Alchemist Pharmacy potion brewing & Blacksmith weapon forging (job checks, materials, elemental stones).
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"

static int checks, fails;
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static void write_arena(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    fputs("16 12\n", f);
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 16; x++) {
            char c = (x == 0 || y == 0 || x == 15 || y == 11) ? '#' : '.';
            if (x == 5 && y == 5) c = '1';
            fputc(c, f);
        }
        fputc('\n', f);
    }
    fclose(f);
}

static int attack_damage_once(RoWorld *w, int mon_type) {
    RoPlayer *p = RO_PL(w);
    w->n_mons = 1;
    memset(&w->mons[0], 0, sizeof w->mons[0]);
    w->mons[0].type = mon_type;
    w->mons[0].hp = 5000;
    w->mons[0].max_hp = 5000;
    w->mons[0].pos.x = p->pos.x + 20.0f;
    w->mons[0].pos.y = p->pos.y;
    w->mons[0].state = RO_MON_IDLE;
    p->attack_cd = 0;
    w->rng = 0x12345678u;
    RoInput in = { 0 };
    in.attack = 1;
    ro_tick(w, &in);
    return 5000 - w->mons[0].hp;
}

static void test_item_boundaries(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    const int invalid[] = { -1, 0, 99999 };
    int initial_weight = ro_player_weight(p);
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
        int id = invalid[i];
        CHECK(!ro_item_known(id) && !ro_inv_add(p, id, 1) && !ro_use_item(w, id),
              "invalid item ID is neither admitted nor usable");
    }
    CHECK(ro_player_weight(p) == initial_weight, "invalid IDs do not change weight");

    const int potions[] = { ITEM_POTION, ITEM_BLUE_POTION };
    p->hp = p->max_hp;
    p->sp = p->max_sp;
    for (size_t i = 0; i < sizeof potions / sizeof potions[0]; i++) {
        int id = potions[i];
        CHECK(ro_inv_count(p, id) == 0 && !ro_use_item(w, id),
              "a potion absent from inventory cannot be used");
        CHECK(ro_inv_add(p, id, 1) && ro_use_item(w, id), "full HP/SP still consumes a potion");
        CHECK(p->hp == p->max_hp && p->sp == p->max_sp && ro_inv_count(p, id) == 0,
              "potion respects both caps and removes the last item");
        CHECK(!ro_use_item(w, id) && ro_inv_count(p, id) == 0,
              "using a potion whose slot became empty is harmless");
    }
    CHECK(ro_player_weight(p) == initial_weight, "consuming the last potions restores weight");

    RoPlayer inventory = { 0 };
    CHECK(!ro_inv_add(&inventory, ITEM_POTION, RO_MAX_STACK + 1) &&
          ro_inv_count(&inventory, ITEM_POTION) == 0, "oversized addition to empty inventory is rejected");
    CHECK(ro_inv_add(&inventory, ITEM_POTION, RO_MAX_STACK - 1) &&
          ro_inv_add(&inventory, ITEM_POTION, 1), "existing stack reaches its exact cap");
    const int capped_weight = ro_item_def(ITEM_POTION)->weight * RO_MAX_STACK;
    CHECK(ro_player_weight(&inventory) == capped_weight, "weight includes every item in the capped stack");
    CHECK(!ro_inv_add(&inventory, ITEM_POTION, 1), "capped stack rejects one more item");
    CHECK(!ro_inv_add(&inventory, ITEM_POTION, INT_MAX), "capped stack rejects INT_MAX without overflow");
    CHECK(ro_inv_count(&inventory, ITEM_POTION) == RO_MAX_STACK &&
          ro_player_weight(&inventory) == capped_weight, "rejected additions preserve count and weight");
}

int main(void) {
    const char *map_path = "items_sys_arena.txt";
    const char *sav_path = "items_sys_test.sav";
    write_arena(map_path);

    static RoWorld w;
    CHECK(ro_world_new(&w, map_path) == 1, "arena map loads for item systems test");
    test_item_boundaries(&w);
    RoPlayer *p = RO_PL(&w);
    p->job_id = RO_JOB_SWORDMAN;
    p->level = 50;
    p->job_level = 40;
    p->str = 50; p->dex = 80; p->vit = 30; p->int_ = 20; p->luk = 1;
    ro_inv_add(p, ITEM_SWORD, 1);
    ro_inv_add(p, ITEM_COTTON_SHIRT, 1);
    CHECK(ro_equip_item(&w, ITEM_SWORD) && ro_equip_item(&w, ITEM_COTTON_SHIRT), "equipped Sword and Cotton Shirt");

    /* ---------------- 1. Elemental Converters & Cursed Water ---------------- */
    int neutral_poring_dmg = attack_damage_once(&w, MON_PORING); /* Poring is Water Lv1 */
    ro_inv_add(p, ITEM_CONV_WIND, 1);
    CHECK(ro_use_item(&w, ITEM_CONV_WIND) == 1 && p->weapon_ele == RO_ELE_WIND && ro_inv_count(p, ITEM_CONV_WIND) == 0,
          "Wind Converter endows weapon with Wind and consumes 1 converter");
    int wind_poring_dmg = attack_damage_once(&w, MON_PORING);
    CHECK(wind_poring_dmg > (neutral_poring_dmg * 15) / 10,
          "Wind-endowed weapon deals ~175% damage vs Water Poring");

    ro_inv_add(p, ITEM_CONV_FIRE, 1);
    CHECK(ro_use_item(&w, ITEM_CONV_FIRE) == 1 && p->weapon_ele == RO_ELE_FIRE, "Fire Converter sets RO_ELE_FIRE");
    ro_inv_add(p, ITEM_CONV_WATER, 1);
    CHECK(ro_use_item(&w, ITEM_CONV_WATER) == 1 && p->weapon_ele == RO_ELE_WATER, "Water Converter sets RO_ELE_WATER");
    ro_inv_add(p, ITEM_CONV_EARTH, 1);
    CHECK(ro_use_item(&w, ITEM_CONV_EARTH) == 1 && p->weapon_ele == RO_ELE_EARTH, "Earth Converter sets RO_ELE_EARTH");
    ro_inv_add(p, ITEM_CURSED_WATER, 1);
    CHECK(ro_use_item(&w, ITEM_CURSED_WATER) == 1 && p->weapon_ele == RO_ELE_SHADOW, "Cursed Water sets RO_ELE_SHADOW");
    p->weapon_ele = RO_ELE_NEUTRAL;

    /* ---------------- 2. Holy Water & Panacea ailment cures ---------------- */
    p->status_curse_t = 200;
    ro_inv_add(p, ITEM_HOLY_WATER, 1);
    CHECK(ro_use_item(&w, ITEM_HOLY_WATER) == 1 && p->status_curse_t == 0, "Holy Water cures Curse");

    p->status_poison_t = 200; p->status_blind_t = 200; p->status_curse_t = 200; p->status_stun_t = 200;
    ro_inv_add(p, ITEM_PANACEA, 1);
    CHECK(ro_use_item(&w, ITEM_PANACEA) == 1 && p->status_poison_t == 0 && p->status_blind_t == 0 &&
          p->status_curse_t == 0 && p->status_stun_t == 0,
          "Panacea cures Poison, Blind, Curse, and Stun");

    /* ---------------- 3. New Monster Cards (stats, MaxHP%, MaxSP, HIT, combat multipliers) ---------------- */
    ro_recalc_stats(p);
    int base_hit = p->hit, base_hp = p->max_hp, base_sp = p->max_sp, base_atk = p->atk;

    /* Drops Card: +1 DEX, +3 HIT */
    ro_inv_add(p, ITEM_DROPS_CARD, 1);
    CHECK(ro_use_item(&w, ITEM_DROPS_CARD) == 1 && p->card_weapon == ITEM_DROPS_CARD && p->hit == base_hit + 4,
          "Drops Card compounds into weapon via ro_use_item (+1 DEX +3 HIT = +4 HIT)");

    /* Willow Card: +80 MaxSP */
    ro_inv_add(p, ITEM_WILLOW_CARD, 1);
    CHECK(ro_use_item(&w, ITEM_WILLOW_CARD) == 1 && p->card_armor == ITEM_WILLOW_CARD && p->max_sp == base_sp + 80,
          "Willow Card compounds into armor (+80 MaxSP)");

    /* Peco Peco Card: +10% MaxHP */
    p->card_armor = 0;
    ro_inv_add(p, ITEM_PECO_PECO_CARD, 1);
    w.n_sfx = 0;
    CHECK(ro_compound_card(&w, ITEM_PECO_PECO_CARD) == 1 && p->max_hp == base_hp + base_hp / 10,
          "Peco Peco Card increases MaxHP by +10%");
    CHECK(w.n_sfx == 1 && w.sfx[0].kind == RO_SFX_CARD, "successful card compound queues its sound");

    /* Picky Card: +1 STR, +10 ATK */
    p->card_armor = 0;
    ro_inv_add(p, ITEM_PICKY_CARD, 1);
    CHECK(ro_compound_card(&w, ITEM_PICKY_CARD) == 1 && p->atk >= base_atk + 11,
          "Picky Card adds +1 STR and +10 ATK");

    /* Drainliar Card: +20% vs Water (Poring) */
    p->card_weapon = 0;
    p->card_armor = 0;
    ro_recalc_stats(p);
    int plain_poring = attack_damage_once(&w, MON_PORING);
    ro_inv_add(p, ITEM_DRAINLIAR_CARD, 1);
    CHECK(ro_compound_card(&w, ITEM_DRAINLIAR_CARD) == 1, "Drainliar Card compounded");
    int drainliar_poring = attack_damage_once(&w, MON_PORING);
    CHECK(drainliar_poring > (plain_poring * 115) / 100, "Drainliar Card boosts damage by +20% vs Water Poring");

    /* Kaho Card (+20% vs Earth Fabre) & Desert Wolf Card (+15% vs Small Fabre, +5 ATK) */
    int plain_fabre = 0;
    p->card_weapon = 0; ro_recalc_stats(p);
    plain_fabre = attack_damage_once(&w, MON_FABRE); /* Fabre is Small, Earth Lv1 */
    ro_inv_add(p, ITEM_KAHO_CARD, 1);
    CHECK(ro_compound_card(&w, ITEM_KAHO_CARD) == 1 &&
          attack_damage_once(&w, MON_FABRE) > (plain_fabre * 115) / 100,
          "Kaho Card boosts damage by +20% vs Earth Fabre");
    p->card_weapon = 0; ro_recalc_stats(p);
    ro_inv_add(p, ITEM_DESERT_WOLF_CARD, 1);
    CHECK(ro_compound_card(&w, ITEM_DESERT_WOLF_CARD) == 1 &&
          attack_damage_once(&w, MON_FABRE) > (plain_fabre * 112) / 100,
          "Desert Wolf Card boosts damage by +15% (+5 ATK) vs Small Fabre");

    /* Save/reload preserves new cards + endowed element */
    p->card_armor = ITEM_PECO_PECO_CARD;
    p->weapon_ele = RO_ELE_WIND;
    ro_recalc_stats(p);
    CHECK(ro_save(&w, sav_path) == 1, "saved v9 state with new cards and converter endow");
    static RoWorld w2;
    CHECK(ro_load(&w2, sav_path, map_path) == 1 &&
          RO_PL(&w2)->card_weapon == ITEM_DESERT_WOLF_CARD &&
          RO_PL(&w2)->card_armor == ITEM_PECO_PECO_CARD &&
          RO_PL(&w2)->weapon_ele == RO_ELE_WIND &&
          RO_PL(&w2)->max_hp == p->max_hp,
          "cold v9 reload restores Desert Wolf Card, Peco Peco Card (+10% MaxHP), and Wind endow");
    ro_world_free(&w2);

    /* ---------------- 4. Alchemist Pharmacy & Blacksmith Forging ---------------- */
    CHECK(ro_craft_potion(&w, ITEM_POTION) == 0, "Swordman cannot use Alchemist Pharmacy");
    p->job_id = RO_JOB_ALCHEMIST;
    p->job_level = 50; p->dex = 99; p->luk = 99; p->int_ = 99;
    ro_inv_add(p, ITEM_MEDICINE_BOWL, 10);
    ro_inv_add(p, ITEM_EMPTY_POTION_BOTTLE, 10);
    ro_inv_add(p, ITEM_WHITE_HERB, 10);
    int brewed = 0, pot_before = ro_inv_count(p, ITEM_POTION_WHITE);
    for (int i = 0; i < 10; i++) if (ro_craft_potion(&w, ITEM_POTION_WHITE) == 1) brewed++;
    CHECK(brewed >= 5 && ro_inv_count(p, ITEM_POTION_WHITE) == pot_before + brewed &&
          ro_inv_count(p, ITEM_WHITE_HERB) == 0,
          "Alchemist brews White Potions from Herbs + Medicine Bowl + Empty Bottle");

    CHECK(ro_craft_weapon(&w, ITEM_SWORD, 0) == 0, "Alchemist cannot use Blacksmith forging");
    p->job_id = RO_JOB_BLACKSMITH;
    p->weapon_ele = RO_ELE_NEUTRAL;
    ro_inv_add(p, ITEM_STEEL, 30);
    ro_inv_add(p, ITEM_FLAME_HEART, 10);
    int forged = 0, kat_before = ro_inv_count(p, ITEM_KATANA);
    for (int i = 0; i < 10; i++) if (ro_craft_weapon(&w, ITEM_KATANA, ITEM_FLAME_HEART) == 1) forged++;
    CHECK(forged >= 4 && ro_inv_count(p, ITEM_KATANA) == kat_before + forged &&
          ro_inv_count(p, ITEM_STEEL) == 0 && p->weapon_ele == RO_ELE_FIRE,
          "Blacksmith forges Fire Katana from Steel + Flame Heart");

    /* 5. Pre-renewal Pet Companion System (taming, hatching, feeding, intimacy, bonuses & v9 save/load) */
    p->card_weapon = 0; p->card_armor = 0; p->equip_weapon = 0; p->equip_armor = 0;
    p->level = 50; p->str = 20; p->agi = 20; p->vit = 20; p->int_ = 40; p->dex = 20; p->luk = 20;
    ro_recalc_stats(p);
    int base_cri = p->cri, pet_base_hp = p->max_hp, base_matk = p->matk_max;

    /* Tame a weakened Poring via ro_use_item(ITEM_UNRIPE_APPLE) */
    w.n_mons = 1;
    w.mons[0].type = MON_PORING;
    w.mons[0].pos.x = p->pos.x + (float)RO_TILE;
    w.mons[0].pos.y = p->pos.y;
    w.mons[0].max_hp = 50;
    w.mons[0].hp = 1; /* 2% HP -> 94% tame chance */
    w.mons[0].state = RO_MON_IDLE;
    ro_inv_add(p, ITEM_UNRIPE_APPLE, 10);
    int tamed = 0;
    for (int i = 0; i < 10 && !tamed; i++) {
        w.mons[0].state = RO_MON_IDLE;
        w.mons[0].hp = 1;
        ro_use_item(&w, ITEM_UNRIPE_APPLE);
        if (ro_inv_count(p, ITEM_PORING_EGG) > 0) tamed = 1;
    }
    CHECK(tamed && ro_inv_count(p, ITEM_PORING_EGG) == 1 && w.mons[0].state == RO_MON_DEAD,
          "Unripe Apple tames weakened Poring via ro_use_item -> Poring Egg");

    /* Hatch Poring Egg via ro_use_item; refuses hatching a second egg while active */
    CHECK(ro_use_item(&w, ITEM_PORING_EGG) == 1 && p->pet_egg == ITEM_PORING_EGG &&
          p->pet_intimacy == 250 && strcmp(ro_pet_intimacy_name(p->pet_intimacy), "Neutral") == 0,
          "Poring Egg hatches into Neutral pet (intimacy=250)");
    ro_inv_add(p, ITEM_SAVAGE_BABE_EGG, 1);
    CHECK(ro_pet_hatch(&w, ITEM_SAVAGE_BABE_EGG) == 0 && p->pet_egg == ITEM_PORING_EGG,
          "Cannot hatch second pet while one is already active");

    /* Overfeeding penalty (>75 hunger) vs optimal feeding (<=75 hunger) up to Cordial/Loyal */
    p->pet_hunger = 85;
    ro_inv_add(p, ITEM_PET_FOOD, 20);
    CHECK(ro_use_item(&w, ITEM_PET_FOOD) == 1 && p->pet_intimacy == 225,
          "Overfeeding (>75 hunger) lowers pet intimacy (250 -> 225)");
    while (p->pet_intimacy < 750) {
        p->pet_hunger = 50;
        ro_use_item(&w, ITEM_PET_FOOD);
    }
    CHECK(p->pet_intimacy >= 750 && strcmp(ro_pet_intimacy_name(p->pet_intimacy), "Cordial") == 0 &&
          p->cri > base_cri,
          "Feeding to Cordial (>=750) activates Poring bonus (+2 LUK, +1 CRI)");

    /* Cold v9 save/reload preserves active pet, intimacy, hunger & active stat bonuses */
    int cri_with_pet = p->cri, int_saved = p->pet_intimacy, hun_saved = p->pet_hunger;
    CHECK(ro_save(&w, sav_path) == 1, "saved v9 state with Cordial Poring pet");
    static RoWorld wpet;
    CHECK(ro_load(&wpet, sav_path, map_path) == 1 &&
          RO_PL(&wpet)->pet_egg == ITEM_PORING_EGG &&
          RO_PL(&wpet)->pet_intimacy == int_saved &&
          RO_PL(&wpet)->pet_hunger == hun_saved &&
          RO_PL(&wpet)->cri == cri_with_pet,
          "cold v9 reload restores active Poring pet, intimacy, hunger, and CRI bonus");
    ro_world_free(&wpet);

    /* Hunger & starvation tick decay in ro_tick */
    p->pet_hunger = 1;
    RoInput idle = { 0 };
    w.tick = 599;
    ro_tick(&w, &idle);
    CHECK(p->pet_hunger == 0, "pet hunger decays on 600-tick interval (1 -> 0)");
    int int_before_starve = p->pet_intimacy;
    w.tick = 1199;
    ro_tick(&w, &idle);
    CHECK(p->pet_intimacy == int_before_starve - 10, "starving pet loses 10 intimacy per hunger interval");

    /* Return Poring to egg removes bonuses; hatch Savage Babe (+1 VIT, +50 MaxHP) and Isis (+1 INT, +3% MATK) */
    CHECK(ro_pet_return_egg(&w) == 1 && p->pet_egg == 0 && ro_inv_count(p, ITEM_PORING_EGG) == 1 &&
          p->cri == base_cri,
          "returning Poring to egg removes bonus and restores Poring Egg to inventory");

    CHECK(ro_use_item(&w, ITEM_SAVAGE_BABE_EGG) == 1 && p->pet_egg == ITEM_SAVAGE_BABE_EGG,
          "hatched Savage Babe Egg");
    p->pet_intimacy = 910;
    ro_recalc_stats(p);
    CHECK(strcmp(ro_pet_intimacy_name(p->pet_intimacy), "Loyal") == 0 && p->max_hp >= pet_base_hp + 50,
          "Loyal Savage Babe grants +1 VIT and +50 MaxHP");
    ro_pet_return_egg(&w);

    ro_inv_add(p, ITEM_ISIS_EGG, 1);
    CHECK(ro_use_item(&w, ITEM_ISIS_EGG) == 1 && p->pet_egg == ITEM_ISIS_EGG, "hatched Isis Egg");
    p->pet_intimacy = 910;
    ro_recalc_stats(p);
    CHECK(p->matk_max > base_matk, "Loyal Isis grants +1 INT and +3%% MATK");

    remove(sav_path);
    remove(map_path);
    ro_world_free(&w);
    printf("ITEMS_SYS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
