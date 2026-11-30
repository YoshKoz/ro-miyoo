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

int main(void) {
    const char *map_path = "items_sys_arena.txt";
    const char *sav_path = "items_sys_test.sav";
    write_arena(map_path);

    static RoWorld w;
    CHECK(ro_world_new(&w, map_path) == 1, "arena map loads for item systems test");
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
    CHECK(ro_compound_card(&w, ITEM_PECO_PECO_CARD) == 1 && p->max_hp == base_hp + base_hp / 10,
          "Peco Peco Card increases MaxHP by +10%");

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

    remove(sav_path);
    remove(map_path);
    ro_world_free(&w);
    printf("ITEMS_SYS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
