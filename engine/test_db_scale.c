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

    /* Reset restores built-in tables cleanly */
    ro_db_reset();
    CHECK(ro_mon_count() == MON_BUILTIN_COUNT && ro_mon_index(1002) == MON_PORING &&
          ro_item_known(ITEM_POTION) && !ro_item_known(last_item_id),
          "ro_db_reset restores built-in monster and item tables");

    free(mb);
    free(ib);
    printf("DB_SCALE: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
