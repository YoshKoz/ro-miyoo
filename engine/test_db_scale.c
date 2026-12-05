/* Full-world database capacity & O(1) lookup verification (#161, #162, #166):
 * Verifies RO_MAX_MOB_DEFS (1024) and RO_MAX_ITEM_DEFS (8192) parse cleanly,
 * perform O(1) lookups for first/middle/last/missing IDs, reject overflow/duplicates/
 * unknown drops atomically without corrupting the active DB, and restore built-ins on reset.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"

#define MOB_REC 130
#define ITEM_REC 41

static int checks, fails;
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) { wr16(p, (uint16_t)(v & 0xFFFF)); wr16(p + 2, (uint16_t)(v >> 16)); }
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)(v & 0xFFFFFFFFu)); wr32(p + 4, (uint32_t)(v >> 32)); }

#define ITEM_REC_V2 84

static uint8_t *make_items_v2(int ni, long *out_len) {
    long len = 6 + (long)ni * ITEM_REC_V2;
    uint8_t *b = (uint8_t *)calloc(1, (size_t)len);
    if (!b) return NULL;
    memcpy(b, "RIT2", 4);
    wr16(b + 4, (uint16_t)ni);
    for (int i = 0; i < ni; i++) {
        uint8_t *q = b + 6 + (size_t)i * ITEM_REC_V2;
        uint16_t id = (uint16_t)(501 + i * 3);
        wr16(q, id);
        snprintf((char *)(q + 2), RO_NAME_LEN, "ItemV2_%d", i);
        q[26] = RO_ITEM_ETC;
        wr32(q + 35, (uint32_t)(100 + i));
        wr16(q + 39, 10);
        q[76] = (uint8_t)-1; q[77] = (uint8_t)-1; q[78] = (uint8_t)-1;
    }
    /* Slot 0 -> Custom data-driven 2H Sword outside hardcoded EQUIP_SPECS (ID 19001) */
    if (ni >= 4) {
        uint8_t *q = b + 6;
        wr16(q, 19001);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Executioner");
        q[26] = RO_ITEM_WEAPON;
        wr32(q + 35, 20000); wr16(q + 39, 2200);
        q[41] = RO_IFLAG_EQUIP | RO_IFLAG_TWO_HANDED | RO_IFLAG_REFINEABLE;
        q[42] = RO_EQUIP_WEAPON;
        q[43] = 4;   /* WeaponLevel 4 */
        q[44] = 3;   /* WC_2HSWORD */
        q[45] = 1;   /* 1 slot */
        q[46] = 0;
        wr16(q + 47, 155); /* ATK 155 */
        wr16(q + 49, 2);   /* View 2 */
        q[51] = 2;   /* +2 STR */
        wr64(q + 61, (UINT64_C(1) << RO_JOB_KNIGHT) | (UINT64_C(1) << RO_JOB_LORD_KNIGHT));
        q[76] = (uint8_t)-1; q[77] = (uint8_t)-1; q[78] = (uint8_t)-1;

        /* Slot 1 -> Custom data-driven Headgear (ID 5014 Lord Kaho's Horn) */
        q = b + 6 + ITEM_REC_V2;
        wr16(q, 5014);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Lord Kaho's Horn");
        q[26] = RO_ITEM_ARMOR;
        wr32(q + 35, 20); wr16(q + 39, 100);
        q[41] = RO_IFLAG_EQUIP;
        q[42] = RO_EQUIP_HEAD;
        wr16(q + 47, 5);   /* DEF 5 */
        wr16(q + 49, 99);  /* View 99 */
        q[51] = 5; q[52] = 10; q[53] = 10; q[54] = 5; q[56] = 20; /* +5 STR, +10 AGI/VIT, +5 INT, +20 LUK */
        wr16(q + 59, 40);  /* +40 MaxSP */
        wr64(q + 61, (UINT64_C(1) << RO_JOB_COUNT) - 1);
        q[76] = (uint8_t)-1; q[77] = (uint8_t)-1; q[78] = (uint8_t)-1;

        /* Slot 2 -> Custom data-driven Staff (ID 19003) with MATK +20% */
        q = b + 6 + 2 * ITEM_REC_V2;
        wr16(q, 19003);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Wizardry Staff");
        q[26] = RO_ITEM_WEAPON;
        wr32(q + 35, 50000); wr16(q + 39, 2400);
        q[41] = RO_IFLAG_EQUIP | RO_IFLAG_TWO_HANDED;
        q[42] = RO_EQUIP_WEAPON;
        q[43] = 4;
        q[44] = 7; /* WC_ROD */
        q[46] = 20; /* MATK +20% */
        wr16(q + 47, 120);
        q[54] = 6; /* +6 INT */
        wr64(q + 61, (UINT64_C(1) << RO_JOB_WIZARD) | (UINT64_C(1) << RO_JOB_HIGH_WIZARD));
        q[76] = (uint8_t)-1; q[77] = (uint8_t)-1; q[78] = (uint8_t)-1;

        /* Slot 3 -> Custom data-driven Card outside CARD_TABLE[80] (ID 4399) */
        q = b + 6 + 3 * ITEM_REC_V2;
        wr16(q, 4399);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Data Card");
        q[26] = RO_ITEM_CARD;
        wr32(q + 35, 20); wr16(q + 39, 10);
        q[41] = RO_IFLAG_CARD | RO_IFLAG_CARD_WEAPON;
        wr16(q + 47, 25); /* +25 ATK */
        q[51] = 3;        /* +3 STR */
        q[76] = RO_RACE_DRAGON;
        q[77] = (uint8_t)-1;
        q[78] = (uint8_t)-1;
        q[79] = 20;       /* +20% vs Dragon */
    }
    *out_len = len;
    return b;
}

static uint8_t *make_items(int ni, long *out_len) {
    long len = 6 + (long)ni * ITEM_REC;
    uint8_t *b = (uint8_t *)calloc(1, (size_t)len);
    if (!b) return NULL;
    memcpy(b, "RITM", 4);
    wr16(b + 4, (uint16_t)ni);
    for (int i = 0; i < ni; i++) {
        uint8_t *q = b + 6 + (size_t)i * ITEM_REC;
        uint16_t id = (uint16_t)(501 + i * 3); /* spans 501..25074 */
        wr16(q, id);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Item_%d", i);
        q[26] = (uint8_t)(i % (RO_ITEM_OTHER + 1));
        wr16(q + 27, 10);
        wr16(q + 29, 20);
        wr32(q + 35, (uint32_t)(100 + i));
        wr16(q + 39, 10);
    }
    *out_len = len;
    return b;
}

static uint8_t *make_mobs(int nm, uint16_t drop_item_id, long *out_len) {
    long len = 6 + (long)nm * MOB_REC;
    uint8_t *b = (uint8_t *)calloc(1, (size_t)len);
    if (!b) return NULL;
    memcpy(b, "RMOB", 4);
    wr16(b + 4, (uint16_t)nm);
    for (int i = 0; i < nm; i++) {
        uint8_t *q = b + 6 + (size_t)i * MOB_REC;
        uint16_t id = (uint16_t)(1001 + i * 2); /* spans 1001..3047 */
        wr16(q, id);
        snprintf((char *)(q + 2), RO_NAME_LEN, "Mob_%d", i);
        snprintf((char *)(q + 26), RO_NAME_LEN, "mob_%d", i);
        wr16(q + 50, (uint16_t)(1 + (i % 99)));
        wr32(q + 52, (uint32_t)(50 + i * 10));
        wr16(q + 56, 10);
        wr16(q + 58, 20);
        wr16(q + 60, 5);
        wr16(q + 62, 5);
        q[64] = 5; q[65] = 5; q[66] = 5; q[67] = 5; q[68] = 5; q[69] = 5;
        wr32(q + 70, 100);
        wr32(q + 74, 50);
        wr16(q + 78, 200);
        wr16(q + 80, 1000);
        q[86] = 1; q[87] = 10; q[88] = 12;
        q[89] = RO_SIZE_MEDIUM; q[90] = RO_RACE_BRUTE; q[91] = RO_ELE_NEUTRAL; q[92] = 1;
        wr32(q + 93, RO_MD_CANMOVE | RO_MD_CANATTACK);
        q[97] = 1;
        wr16(q + 98, drop_item_id);
        wr16(q + 100, 5000);
    }
    *out_len = len;
    return b;
}

int main(void) {
    CHECK(RO_MAX_MOB_DEFS == 1024 && RO_MAX_ITEM_DEFS == 8192,
          "full-world limits configured (1024 mobs, 8192 items)");

    long ilen = 0, mlen = 0;
    uint8_t *ib = make_items(RO_MAX_ITEM_DEFS, &ilen);
    uint16_t last_item_id = (uint16_t)(501 + (RO_MAX_ITEM_DEFS - 1) * 3);
    uint8_t *mb = make_mobs(RO_MAX_MOB_DEFS, last_item_id, &mlen);
    CHECK(ib != NULL && mb != NULL, "allocated 1024-mob and 8192-item binary payloads");

    CHECK(ro_db_parse(mb, mlen, ib, ilen) == 1, "ro_db_parse succeeds at full capacity (1024 mobs, 8192 items)");
    CHECK(ro_mon_count() == RO_MAX_MOB_DEFS, "ro_mon_count reports 1024 loaded monsters");

    /* O(1) lookup verification across first, middle, last, and missing IDs */
    CHECK(ro_item_known(501) && strcmp(ro_item_def(501)->name, "Item_0") == 0,
          "first item (501) resolves via O(1) LUT");
    uint16_t mid_item = (uint16_t)(501 + 4096 * 3);
    CHECK(ro_item_known(mid_item) && strcmp(ro_item_def(mid_item)->name, "Item_4096") == 0 &&
          ro_item_def(mid_item)->price == 100 + 4096,
          "middle item (Item_4096) resolves accurately");
    CHECK(ro_item_known(last_item_id) && strcmp(ro_item_def(last_item_id)->name, "Item_8191") == 0,
          "last item (Item_8191) resolves accurately");
    CHECK(!ro_item_known(502) && !ro_item_known(0) && !ro_item_known(65535) && !ro_item_known(-1) &&
          !ro_item_known(70000),
          "missing and out-of-range item IDs return unknown cleanly");

    CHECK(ro_mon_index(1001) == 0 && strcmp(ro_mon_def(0)->name, "Mob_0") == 0,
          "first mob (1001) resolves via O(1) LUT");
    uint16_t last_mob = (uint16_t)(1001 + (RO_MAX_MOB_DEFS - 1) * 2);
    CHECK(ro_mon_index(last_mob) == RO_MAX_MOB_DEFS - 1 &&
          strcmp(ro_mon_def(RO_MAX_MOB_DEFS - 1)->name, "Mob_1023") == 0,
          "last mob (Mob_1023) resolves accurately");
    CHECK(ro_mon_index(1002) == -1 && ro_mon_index(0) == -1 && ro_mon_index(70000) == -1,
          "missing and out-of-range mob IDs return -1 cleanly");

    /* Atomic rollback checks: duplicate item ID, duplicate mob ID, unknown drop item, over-capacity */
    wr16(ib + 6 + ITEM_REC, 501); /* duplicate item id 501 at slot 1 */
    CHECK(ro_db_parse(mb, mlen, ib, ilen) == 0 && ro_mon_count() == RO_MAX_MOB_DEFS && ro_item_known(last_item_id),
          "duplicate item ID rejected atomically without corrupting active DB");
    wr16(ib + 6 + ITEM_REC, 504); /* restore */

    wr16(mb + 6 + MOB_REC, 1001); /* duplicate mob id 1001 at slot 1 */
    CHECK(ro_db_parse(mb, mlen, ib, ilen) == 0 && ro_mon_index(last_mob) == RO_MAX_MOB_DEFS - 1,
          "duplicate mob ID rejected atomically without corrupting active DB");
    wr16(mb + 6 + MOB_REC, 1003); /* restore */

    wr16(mb + 6 + 98, 502); /* drop references unknown item ID 502 */
    CHECK(ro_db_parse(mb, mlen, ib, ilen) == 0 && ro_item_known(last_item_id),
          "unknown drop item ID rejected atomically");
    wr16(mb + 6 + 98, last_item_id);

    long over_mlen = 0;
    uint8_t *over_mb = make_mobs(RO_MAX_MOB_DEFS + 1, last_item_id, &over_mlen);
    CHECK(over_mb != NULL && ro_db_parse(over_mb, over_mlen, ib, ilen) == 0 && ro_mon_count() == RO_MAX_MOB_DEFS,
          "over-capacity mob DB (1025 > 1024) rejected atomically");
    free(over_mb);

    /* AG-OM-01: Versioned RIT2 full-capacity parse + data-driven equipment & card resolution */
    CHECK(ro_item_db_version() == 1, "legacy RITM v1 reports db version 1");
    long ilen2 = 0;
    uint8_t *ib2 = make_items_v2(RO_MAX_ITEM_DEFS, &ilen2);
    CHECK(ib2 != NULL && ro_db_parse(mb, mlen, ib2, ilen2) == 1 && ro_item_db_version() == 2,
          "RIT2 parses at full 8192-item capacity and reports db version 2");
    CHECK(ro_item_weapon_atk(19001) == 155 && ro_item_weapon_lv(19001) == 4 &&
          ro_item_is_two_handed(19001) == 1 && ro_item_slots(19001) == 1 &&
          ro_item_view_id(19001) == 2 && ro_weapon_size_mod(19001, RO_SIZE_LARGE) == 100 &&
          ro_weapon_size_mod(19001, RO_SIZE_SMALL) == 75 &&
          ro_job_can_equip(RO_JOB_KNIGHT, 19001) && !ro_job_can_equip(RO_JOB_MAGE, 19001),
          "RIT2 data-driven 2H weapon resolves ATK, Lv, 2H, slots, view, size mod & job mask");
    CHECK(ro_item_armor_def(5014) == 5 && ro_item_equip_slot(5014) == RO_EQUIP_HEAD &&
          ro_item_view_id(5014) == 99 && ro_item_stat_bonus(5014).luk == 20 &&
          ro_item_stat_bonus(5014).str == 5,
          "RIT2 data-driven headgear resolves DEF, Head slot, view ID & stat bonuses");
    CHECK(ro_item_weapon_matk_pct(19003) == 20 && ro_item_stat_bonus(19003).intel == 6 &&
          ro_job_can_equip(RO_JOB_WIZARD, 19003) && !ro_job_can_equip(RO_JOB_KNIGHT, 19003),
          "RIT2 data-driven staff resolves custom MATK%%, INT bonus & job mask");

    /* Verify data-driven equipment + card bonuses flow into ro_recalc_stats() */
    RoPlayer pl;
    memset(&pl, 0, sizeof pl);
    pl.job_id = RO_JOB_KNIGHT; pl.level = 50; pl.job_level = 30;
    pl.str = 30; pl.agi = 20; pl.vit = 20; pl.int_ = 10; pl.dex = 20; pl.luk = 10;
    ro_recalc_stats(&pl);
    int base_atk = pl.atk, base_sp = pl.max_sp;
    pl.equip_weapon = 19001;
    pl.equip_head = 5014;
    pl.card_weapon = 4399;
    ro_recalc_stats(&pl);
    CHECK(pl.atk > base_atk + 25 && pl.max_sp >= base_sp + 40,
          "RIT2 data-driven equip + non-hardcoded card bonuses apply in ro_recalc_stats");

    /* Atomic rollback on corrupt RIT2 (invalid weapon_class >= 15) */
    ib2[6 + 44] = 99;
    CHECK(ro_db_parse(mb, mlen, ib2, ilen2) == 0 && ro_item_db_version() == 2 && ro_item_weapon_atk(19001) == 155,
          "corrupt RIT2 rejected atomically without disturbing active DB");
    ib2[6 + 44] = 3;
    free(ib2);
    CHECK(ro_db_parse(mb, mlen, ib, ilen) == 1 && ro_item_db_version() == 1 && ro_item_view_id(19001) == 0,
          "switching back to RITM discards the RIT2 extension table");

    /* Reset restores built-in tables cleanly */
    ro_db_reset();
    CHECK(ro_item_db_version() == 0, "ro_db_reset resets item db version to 0");
    CHECK(ro_mon_count() == MON_BUILTIN_COUNT && ro_mon_index(1002) == MON_PORING &&
          ro_item_known(ITEM_POTION) && !ro_item_known(last_item_id),
          "ro_db_reset restores built-in monster and item tables");

    free(mb);
    free(ib);
    printf("DB_SCALE: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
