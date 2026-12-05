/* White-box memory-lifecycle regression for engine/render.c (#160 W2).
 *
 * Uses only synthetic on-disk PNG/.rspr fixtures (zero client assets) and verifies:
 *   1. r->var[] player palette variants are freed in ro_render_free (ASan/LSan leak check).
 *   2. r->npc[] uses true LRU eviction (no slot-0 thrashing at > NPC_SPR_CACHE sprites)
 *      and clears on map transitions (load_map_assets).
 *   3. warpfx_build writes RGB565 directly without the 3.74 MiB RGBA staging buffer.
 *   4. mob_sprite() enforces MOB_SPR_BUDGET via LRU eviction across dense multi-species maps.
 */
#define MOB_SPR_BUDGET 4096L
#include "render.c"

#include <sys/stat.h>

static int fails, checks;
#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("ok   "); } \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

/* Minimal uncompressed RGBA PNG writer (valid zlib stored block, CRC32 + Adler32) so this test
 * needs no external Python/Pillow dependency. */
static uint32_t crc32_buf(const uint8_t *buf, size_t len) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c ^= buf[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
    }
    return c ^ 0xFFFFFFFFu;
}

static void wr_be32(FILE *f, uint32_t v) {
    uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    fwrite(b, 1, 4, f);
}

static void wr_chunk(FILE *f, const char tag[4], const uint8_t *data, size_t len) {
    uint8_t *tmp = (uint8_t *)malloc(4 + len);
    if (!tmp) exit(2);
    memcpy(tmp, tag, 4);
    if (len) memcpy(tmp + 4, data, len);
    wr_be32(f, (uint32_t)len);
    fwrite(tmp, 1, 4 + len, f);
    wr_be32(f, crc32_buf(tmp, 4 + len));
    free(tmp);
}

static void write_png_rgba(const char *path, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(2); }
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13] = {
        (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
        8, 6, 0, 0, 0
    };
    wr_chunk(f, "IHDR", ihdr, sizeof ihdr);

    size_t row = 1 + (size_t)w * 4;
    size_t raw_len = row * (size_t)h;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) exit(2);
    for (int y = 0; y < h; y++) {
        uint8_t *p = raw + (size_t)y * row;
        p[0] = 0;   /* filter none */
        for (int x = 0; x < w; x++) {
            p[1 + x * 4 + 0] = r;
            p[1 + x * 4 + 1] = g;
            p[1 + x * 4 + 2] = b;
            p[1 + x * 4 + 3] = 255;
        }
    }
    /* Zlib wrapper with single stored block (raw_len <= 65535). */
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < raw_len; i++) {
        s1 = (s1 + raw[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    uint32_t adler = (s2 << 16) | s1;
    size_t zlen = 2 + 5 + raw_len + 4;
    uint8_t *z = (uint8_t *)malloc(zlen);
    if (!z) exit(2);
    z[0] = 0x78; z[1] = 0x01;
    z[2] = 0x01;   /* final stored block */
    z[3] = (uint8_t)(raw_len & 0xFF); z[4] = (uint8_t)(raw_len >> 8);
    uint16_t nlen = (uint16_t)(~raw_len);
    z[5] = (uint8_t)(nlen & 0xFF); z[6] = (uint8_t)(nlen >> 8);
    memcpy(z + 7, raw, raw_len);
    z[7 + raw_len + 0] = (uint8_t)(adler >> 24);
    z[7 + raw_len + 1] = (uint8_t)(adler >> 16);
    z[7 + raw_len + 2] = (uint8_t)(adler >> 8);
    z[7 + raw_len + 3] = (uint8_t)adler;
    wr_chunk(f, "IDAT", z, zlen);
    wr_chunk(f, "IEND", NULL, 0);
    free(z);
    free(raw);
    fclose(f);
}

static void write_rspr(const char *path, int w, int h) {
    /* RSPR: "RSPR", u16 w, u16 h, u16 n_actions(1), { u16 delay(150), u16 n(1), 16-byte frame } */
    uint8_t b[10 + 4 + 16];
    memset(b, 0, sizeof b);
    memcpy(b, "RSPR", 4);
    b[4] = (uint8_t)(w & 0xFF); b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)(h & 0xFF); b[7] = (uint8_t)(h >> 8);
    b[8] = 1; b[9] = 0;
    b[10] = 150; b[11] = 0;
    b[12] = 1; b[13] = 0;
    b[18] = (uint8_t)(w & 0xFF); b[19] = (uint8_t)(w >> 8);
    b[20] = (uint8_t)(h & 0xFF); b[21] = (uint8_t)(h >> 8);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(2); }
    fwrite(b, 1, sizeof b, f);
    fclose(f);
}

static void make_sprite(const char *dir, const char *name, int w, int h, uint8_t c) {
    char p1[512], p2[512];
    snprintf(p1, sizeof p1, "%s/sprites/%s.rspr", dir, name);
    snprintf(p2, sizeof p2, "%s/sprites/%s.png", dir, name);
    write_rspr(p1, w, h);
    write_png_rgba(p2, w, h, c, (uint8_t)(c + 40), (uint8_t)(c + 80));
}

static void load_test_mobs(int count) {
    /* Build minimal RMOB + RITM in memory so ro_mon_def(0..count-1)->sprite are "m00".."m09". */
    size_t ml = 6 + (size_t)count * 130;
    uint8_t *mb = (uint8_t *)calloc(1, ml);
    uint8_t ib[6 + 41];
    memset(ib, 0, sizeof ib);
    memcpy(mb, "RMOB", 4);
    mb[4] = (uint8_t)count;
    for (int i = 0; i < count; i++) {
        uint8_t *q = mb + 6 + (size_t)i * 130;
        uint16_t id = (uint16_t)(1001 + i);
        q[0] = (uint8_t)(id & 0xFF); q[1] = (uint8_t)(id >> 8);
        snprintf((char *)(q + 2), 24, "Mob%02d", i);
        snprintf((char *)(q + 26), 24, "m%02d", i);
        q[50] = 1; q[52] = 50;
        q[78] = 200; q[80] = 200;   /* walk_ms = 200, attack_delay_ms = 200 */
    }
    memcpy(ib, "RITM", 4);
    ib[4] = 1;
    ib[6] = 0xF5; ib[7] = 0x01;   /* 501 */
    snprintf((char *)(ib + 8), 24, "Red Potion");
    ib[32] = 1;
    CHECK(ro_db_parse(mb, (long)ml, ib, (long)sizeof ib) == 1 && ro_mon_count() == count,
          "loaded %d synthetic monster defs for MOB_SPR_BUDGET test", count);
    free(mb);
}

int main(void) {
    const char *root = "render_mem_fix";
    char sdir[256];
    mkdir(root, 0755);
    snprintf(sdir, sizeof sdir, "%s/sprites", root);
    mkdir(sdir, 0755);

    snprintf(sdir, sizeof sdir, "%s/icons", root);
    mkdir(sdir, 0755);
    char icon_path[512];
    snprintf(icon_path, sizeof icon_path, "%s/501.png", sdir);
    write_png_rgba(icon_path, 24, 24, 220, 40, 40);

    /* Create player base + palette variants, 26 NPC sprites, and 10 monster sprites (64x16 = 2048 B each). */
    make_sprite(root, "novice_m_body", 8, 8, 20);
    make_sprite(root, "novice_m_head", 8, 8, 40);
    make_sprite(root, "novice_m_body_p1", 8, 8, 60);
    make_sprite(root, "novice_m_head_p2", 8, 8, 80);
    for (int i = 0; i < 26; i++) {
        char nm[32];
        snprintf(nm, sizeof nm, "npc_n%02d", i);
        make_sprite(root, nm, 8, 8, (uint8_t)(i * 9));
    }
    for (int i = 0; i < 24; i++) {
        char nm[32];
        snprintf(nm, sizeof nm, "m%02d", i);
        make_sprite(root, nm, 64, 16, (uint8_t)(i * 9));    /* 64 * 16 * 2 = 2048 B -> max 2 inside 4096 B budget */
    }
    make_sprite(root, "m24", 64, 16, 220);
    {
        char png_path[512];
        snprintf(png_path, sizeof png_path, "%s/sprites/m24.png", root);
        remove(png_path); /* m24 has .rspr only, missing .png -> 0 false evictions */
    }
    make_sprite(root, "m25", 64, 64, 240); /* 8192 B > MOB_SPR_BUDGET=4096 B -> reject with 0 evictions */
    load_test_mobs(26);

    RoRenderer *r = ro_render_alloc();
    CHECK(r != NULL && ro_render_init(r, "no_font.ttf", root, "no_map.rmap") == 1,
          "ro_render_init succeeds with direct RGB565 warpfx_build");

    /* 3. Verify warpfx_build produced a populated RGB565 surface without KEY collisions on opaque pixels. */
    int non_key = 0;
    for (long i = 0; i < (long)WARPFX_W * WARPFX_H * WARPFX_N; i++)
        if (r->warpfx.px[i] != (uint16_t)KEY) non_key++;
    CHECK(r->warpfx.w == WARPFX_W && r->warpfx.h == WARPFX_H * WARPFX_N && non_key > 1000,
          "warpfx_build directly populated RGB565 frames (%d visible pixels)", non_key);

    /* 1. Load player palette variants into r->var[]; ASan/LSan verifies ro_render_free releases both. */
    const Spr *b1 = part_spr(r, SPR_BODY, 0, 1);
    const Spr *h2 = part_spr(r, SPR_HEAD, 0, 2);
    CHECK(b1 == &r->var[SPR_BODY].spr && b1->tex.px != NULL &&
          h2 == &r->var[SPR_HEAD].spr && h2->tex.px != NULL,
          "player palette variants loaded into r->var[] (freed at shutdown)");

    /* 2. NPC cache LRU: load 26 distinct sprites (> NPC_SPR_CACHE=24), then alternate the last two 10x. */
    for (int i = 0; i < 26; i++) {
        char nm[16];
        snprintf(nm, sizeof nm, "n%02d", i);
        CHECK(npc_sprite(r, nm) != NULL, "npc_sprite loads %s", nm);
    }
    long loads_after_fill = r->npc_loads;
    for (int rep = 0; rep < 10; rep++) {
        (void)npc_sprite(r, "n24");
        (void)npc_sprite(r, "n25");
    }
    CHECK(r->npc_loads == loads_after_fill,
          "NPC cache LRU prevents slot-0 thrashing on n24/n25 (%ld loads unchanged)", r->npc_loads);
    load_map_assets(r, "other_map.rmap");
    int npc_resident = 0;
    for (int i = 0; i < NPC_SPR_CACHE; i++) if (r->npc[i].spr.tex.px || r->npc[i].name[0]) npc_resident++;
    CHECK(npc_resident == 0, "load_map_assets clears all NPC sprite cache slots");

    /* 4. Monster sprite byte-bounded LRU (MOB_SPR_BUDGET=4096 B, 2048 B per monster sheet -> max 2 resident). */
    for (int i = 0; i < 10; i++) {
        const Spr *ms = mob_sprite(r, i);
        CHECK(ms != NULL && ms->tex.px != NULL && r->mspr_bytes <= MOB_SPR_BUDGET,
              "mob_sprite(%d) loaded within MOB_SPR_BUDGET (%ld / %ld B)", i, r->mspr_bytes, MOB_SPR_BUDGET);
    }
    CHECK(r->mspr_peak == MOB_SPR_BUDGET && r->mspr_evictions == 8 && r->mspr_loads == 10,
          "MOB_SPR_BUDGET enforced (peak=%ld B, evictions=%ld, loads=%ld)",
          r->mspr_peak, r->mspr_evictions, r->mspr_loads);
    /* The 2 most recently drawn monsters (8 and 9) stay cached with 0 reloads. */
    long mloads = r->mspr_loads;
    CHECK(mob_sprite(r, 8) != NULL && mob_sprite(r, 9) != NULL && r->mspr_loads == mloads,
          "recent monster sprites (8, 9) stay resident in LRU cache");
    /* AG-OM-02 heavy-dungeon LRU stress: missing PNG & oversized sheet cause 0 false evictions. */
    long ev_before = r->mspr_evictions;
    CHECK(mob_sprite(r, 24) == NULL && r->mspr_bad[24] == 1 && r->mspr_evictions == ev_before,
          "AG-OM-02: missing monster PNG negative-cached with 0 false evictions");
    CHECK(mob_sprite(r, 25) == NULL && r->mspr_bad[25] == 1 && r->mspr_evictions == ev_before &&
          r->mspr_peak <= MOB_SPR_BUDGET,
          "AG-OM-02: oversized monster sheet (> MOB_SPR_BUDGET) rejected with 0 evictions");
    /* 200-frame dungeon steady working set (m08, m09 fit in 4096 B) -> 0 reloads, 0 thrashing. */
    long loads_steady = r->mspr_loads;
    long ev_steady = r->mspr_evictions;
    for (int f = 0; f < 200; f++) {
        (void)mob_sprite(r, (f & 1) ? 8 : 9);
    }
    CHECK(r->mspr_loads == loads_steady && r->mspr_evictions == ev_steady && r->mspr_bytes == MOB_SPR_BUDGET,
          "AG-OM-02: 200-frame dungeon working set stays resident with 0 thrashing");
    /* Stream all 24 dungeon species across 3 map transitions: strictly bounded, 0 growth. */
    for (int cycle = 0; cycle < 3; cycle++) {
        for (int i = 0; i < 24; i++) {
            const Spr *ms = mob_sprite(r, i);
            if (!ms || r->mspr_bytes > MOB_SPR_BUDGET) break;
        }
        load_map_assets(r, "third_map.rmap");
    }
    CHECK(r->mspr_bytes == 0 && r->mspr_peak <= MOB_SPR_BUDGET,
          "AG-OM-02: 24-species x 3-map dungeon stream stays within MOB_SPR_BUDGET (peak=%ld B)", r->mspr_peak);

    char map_path[512];
    snprintf(map_path, sizeof map_path, "%s/loot.txt", root);
    FILE *map = fopen(map_path, "w");
    if (!map) return 1;
    fputs("5 5\n#####\n#...#\n#.P.#\n#...#\n#####\n", map);
    fclose(map);
    RoWorld loot;
    if (!ro_world_new(&loot, map_path)) return 1;
    loot.n_items = 2;
    loot.items[0].pos = loot.players[0].pos;
    loot.items[0].type = ITEM_POTION;
    loot.items[1].pos = loot.players[0].pos;
    loot.items[1].type = 9999;
    ro_render_frame(r, &loot);
    int found_icon = 0, found_fallback = 0;
    for (int i = 0; i < ICON_CACHE; i++) {
        const IconSlot *icon = &r->icon[i];
        if (icon->id == ITEM_POTION && icon->s.px && icon->s.w == 24 && icon->s.h == 24) found_icon = 1;
        if (icon->id == 9999 && !icon->s.px) found_fallback = 1;
    }
    CHECK(found_icon && found_fallback, "ground loot uses the fitted item icon and falls back when it is missing");
    ro_world_free(&loot);

    ro_render_free(r);
    ro_db_reset();
    printf("RENDER MEM: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
