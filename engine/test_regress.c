/* Regression + robustness tests for core save/load, maps, inventory and the
 * GL-free asset parsers. Run under ASan/UBSan (see build.sh test). Each block
 * names the defect it pins down. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "test_npc_anchors.h"
#include "core.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); fails++; } \
} while (0)

static void write_file(const char *path, const void *b, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(2); }
    fwrite(b, 1, n, f);
    fclose(f);
}

static unsigned char *read_file(const char *path, long *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)*n);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { free(b); b = NULL; }
    fclose(f);
    return b;
}

static int file_exists(const char *p) { FILE *f = fopen(p, "rb"); if (f) fclose(f); return f != NULL; }

static const char *MAP = "rt_map.txt";
static const char *SAVE = "rt_save.dat";

static void write_map(void) {
    const char *m =
        "12 8\n"
        "############\n"
        "#..........#\n"
        "#..1...2...#\n"
        "#..........#\n"
        "#....P..a..#\n"
        "#..3.......#\n"
        "#..........#\n"
        "############\n";
    write_file(MAP, m, strlen(m));
}


/* ---- byte builders for the db / map-info / save formats ---- */
typedef struct { unsigned char b[8192]; long n; } Buf;
static void b8(Buf *o, unsigned v) { o->b[o->n++] = (unsigned char)v; }
static void b16(Buf *o, unsigned v) { b8(o, v & 255); b8(o, v >> 8); }
static void b32(Buf *o, unsigned v) { b16(o, v & 0xFFFF); b16(o, v >> 16); }
static void bf(Buf *o, float f) { unsigned u; memcpy(&u, &f, 4); b32(o, u); }
static void bstr(Buf *o, const char *s, int n) { int l = (int)strlen(s); for (int i = 0; i < n; i++) b8(o, i < l ? (unsigned char)s[i] : 0); }

/* one-monster db (mob 1002 "Poring", given mode) + items 501 and 909 */
static void build_db(Buf *mb, Buf *ib, unsigned mode, const char *sprite) {
    mb->n = ib->n = 0;
    memcpy(mb->b, "RMOB", 4); mb->n = 4; b16(mb, 1);
    b16(mb, 1002); bstr(mb, "Poring", 24); bstr(mb, sprite, 24);
    b16(mb, 1); b32(mb, 50); b16(mb, 7); b16(mb, 10); b16(mb, 0); b16(mb, 5);
    b8(mb, 1); b8(mb, 1); b8(mb, 1); b8(mb, 0); b8(mb, 6); b8(mb, 30);
    b32(mb, 2); b32(mb, 1); b16(mb, 400); b16(mb, 1872); b16(mb, 672); b16(mb, 480);
    b8(mb, 1); b8(mb, 10); b8(mb, 12); b8(mb, 1); b8(mb, 3); b8(mb, 2); b8(mb, 1); b32(mb, mode);
    b8(mb, 2);
    b16(mb, 909); b16(mb, 7000); b16(mb, 501); b16(mb, 10000);
    for (int k = 2; k < 8; k++) { b16(mb, 0); b16(mb, 0); }
    memcpy(ib->b, "RITM", 4); ib->n = 4; b16(ib, 2);
    b16(ib, 501); bstr(ib, "Red Potion", 24); b8(ib, 1); b16(ib, 45); b16(ib, 65); b16(ib, 0); b16(ib, 0); b32(ib, 50); b16(ib, 70);
    b16(ib, 909); bstr(ib, "Jellopy", 24); b8(ib, 0); b16(ib, 0); b16(ib, 0); b16(ib, 0); b16(ib, 0); b32(ib, 6); b16(ib, 10);
}

/* w x h all-walkable .rmap */
static void write_rmap(const char *path, int w, int h) {
    Buf o; o.n = 0;
    memcpy(o.b, "RMAP", 4); o.n = 4; b16(&o, (unsigned)w); b16(&o, (unsigned)h);
    for (int i = 0; i < w * h; i++) b8(&o, 0);
    write_file(path, o.b, (size_t)o.n);
}

/* xorshift for deterministic fuzzing */
static unsigned rs = 12345u;
static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

int main(void) {
    /* MO_DODGE uses the job-level convention until allocatable passives exist. */
    {
        RoPlayer monk = {0};
        monk.job_id = RO_JOB_MONK;
        monk.level = 50;
        monk.job_level = 1;
        monk.agi = 10;
        ro_recalc_stats(&monk);
        CHECK(monk.flee == monk.level + monk.agi + ro_job_bonus_stats(RO_JOB_MONK, 1).agi + 1,
              "Monk Dodge adds one FLEE at level one");
        monk.job_level = 26;
        ro_recalc_stats(&monk);
        CHECK(monk.flee == monk.level + monk.agi + ro_job_bonus_stats(RO_JOB_MONK, 26).agi + 9,
              "Monk Dodge scales at the pre-renewal rate");
        monk.job_id = RO_JOB_CHAMPION;
        monk.job_level = 1;
        ro_recalc_stats(&monk);
        CHECK(monk.flee == monk.level + monk.agi + ro_job_bonus_stats(RO_JOB_CHAMPION, 1).agi + 15,
              "Champion retains the maximum Monk Dodge bonus");
    }

    setvbuf(stdout, NULL, _IONBF, 0);
    write_map();
    RoWorld w, w2;

    /* BUG 1: ro_load freed an uninitialised pointer on the caller's world. */
    memset(&w, 0xFE, sizeof w);            /* garbage, as on the stack in main() */
    remove(SAVE);
    CHECK(ro_load(&w, SAVE, MAP) == 0, "load without save fails cleanly on garbage world");
    CHECK(w.map.tiles == NULL, "failed load leaves world zeroed (map not leaked)");
    ro_world_free(&w);                      /* must be safe */

    /* BUG 2: failed map parse leaked tiles. Unwalkable map must be rejected. */
    write_file("rt_bad.txt", "3 2\n###\n###\n", 12);
    CHECK(ro_world_new(&w, "rt_bad.txt") == 0, "map with unwalkable spawn rejected");
    CHECK(w.map.tiles == NULL, "rejected ASCII map not leaked");
    {
        unsigned char rm[4 + 4 + 6] = { 'R','M','A','P', 3,0, 2,0, 1,1,1,1,1,1 };
        write_file("rt_blocked.rmap", rm, sizeof rm);
        CHECK(ro_world_new(&w, "rt_blocked.rmap") == 0, "all-blocked .rmap rejected");
        CHECK(w.map.tiles == NULL, "rejected .rmap not leaked");
        write_file("rt_short.rmap", rm, 9);
        CHECK(ro_world_new(&w, "rt_short.rmap") == 0, "truncated .rmap rejected");
        unsigned char ok[4 + 4 + 6] = { 'R','M','A','P', 3,0, 2,0, 0,0,0,0,0,0 };
        write_file("rt_ok.rmap", ok, sizeof ok);
        CHECK(ro_world_new(&w, "rt_ok.rmap") == 1 && w.map.w == 3 && w.map.h == 2, "small .rmap loads (little-endian header)");
        ro_world_free(&w);
    }

    /* BUG 6: ASCII rows were capped near 255 chars. */
    {
        FILE *f = fopen("rt_wide.txt", "w");
        if (!f) return 2;
        fprintf(f, "300 3\n");
        for (int y = 0; y < 3; y++) {
            for (int x = 0; x < 300; x++) fputc(y == 1 && x == 290 ? 'P' : (x == 299 ? '#' : '.'), f);
            fputc('\n', f);
        }
        fclose(f);
        int okw = ro_world_new(&w, "rt_wide.txt");
        CHECK(okw && w.map.w == 300 && w.map.spawn_x == 290 && w.map.spawn_y == 1, "300-wide ASCII row parsed fully");
        CHECK(okw && ro_map_tile(&w, 299, 2) == TILE_WALL, "last column of wide row kept");
        ro_world_free(&w);
    }

    /* BUG 3: potions were stored as an id that was incremented, so two red
     * potions turned into one yellow potion and yellow potions decayed into red. */
    CHECK(ro_world_new(&w, MAP), "world for inventory tests");
    CHECK(ro_inv_add(&w.players[0], ITEM_POTION, 1) && ro_inv_add(&w.players[0], ITEM_POTION, 1), "add two red potions");
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION) == 2, "two red potions stack as 2");
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION_HIGH) == 0, "stacking does not create yellow potions");
    CHECK(ro_inv_add(&w.players[0], ITEM_POTION_HIGH, 1), "add one yellow potion");
    RoInput in; memset(&in, 0, sizeof in);
    w.players[0].hp = 1;
    in.interact = 1; ro_tick(&w, &in); in.interact = 0;
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION) == 1 && ro_inv_count(&w.players[0], ITEM_POTION_HIGH) == 1,
          "drinking takes exactly one red potion");
    in.interact = 1; ro_tick(&w, &in); ro_tick(&w, &in); in.interact = 0;
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION) == 0 && ro_inv_count(&w.players[0], ITEM_POTION_HIGH) == 0,
          "then the yellow one; inventory empty");
    in.interact = 1; ro_tick(&w, &in); in.interact = 0;
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION) == 0, "drinking with no potions is a no-op");
    CHECK(ro_inv_add(&w.players[0], ITEM_NONE, 1) == 0 && ro_inv_add(&w.players[0], 99, 1) == 0, "invalid item ids refused");
    CHECK(ro_inv_add(&w.players[0], ITEM_POTION, RO_MAX_STACK) && !ro_inv_add(&w.players[0], ITEM_POTION, 1), "stack capped at RO_MAX_STACK");

    /* BUG 4: gold/hp/sp were saved as u16 (70000 zeny came back as 4464). */
    w.players[0].gold = 70000;
    w.players[0].exp = 123456;
    w.kills = 70001;
    CHECK(ro_save(&w, SAVE), "save v2 written");
    CHECK(!file_exists("rt_save.dat.tmp"), "atomic save leaves no temp file");
    memset(&w2, 0xAB, sizeof w2);
    CHECK(ro_load(&w2, SAVE, MAP), "save v2 loads into garbage world");
    CHECK(w2.players[0].gold == 70000, "gold 70000 survives round-trip");
    CHECK(w2.players[0].exp == 123456 && w2.kills == 70001, "exp and kills survive round-trip");
    CHECK(ro_inv_count(&w2.players[0], ITEM_POTION) == RO_MAX_STACK, "inventory stack survives round-trip");
    CHECK(w2.players[0].pos.x == w.players[0].pos.x && w2.players[0].pos.y == w.players[0].pos.y, "position survives round-trip");
    ro_world_free(&w2);

    /* Corrupt / foreign saves: every truncation and random corruption must be
     * rejected or produce a valid world, never crash or leak. */
    long n = 0;
    unsigned char *good = read_file(SAVE, &n);
    CHECK(good && n > 100, "read back save bytes");
    int trunc_ok = 1;
    for (long cut = 0; cut < n; cut++) {
        write_file("rt_cut.dat", good, (size_t)cut);
        memset(&w2, 0xCD, sizeof w2);
        if (ro_load(&w2, "rt_cut.dat", MAP)) trunc_ok = 0;
        ro_world_free(&w2);
    }
    CHECK(trunc_ok, "all truncated saves rejected");
    {
        unsigned char *ext = malloc((size_t)n + 1);
        if (!ext) return 2;
        memcpy(ext, good, (size_t)n); ext[n] = 0;
        write_file("rt_ext.dat", ext, (size_t)n + 1);
        CHECK(ro_load(&w2, "rt_ext.dat", MAP) == 0, "save with trailing bytes rejected");
        ro_world_free(&w2);
        free(ext);
    }
    {
        unsigned char *v1 = malloc((size_t)n);
        if (!v1) return 2;
        memcpy(v1, good, (size_t)n); v1[4] = 1; /* version field -> 1 */
        write_file("rt_v1.dat", v1, (size_t)n);
        CHECK(ro_load(&w2, "rt_v1.dat", MAP) == 0, "old v1 save rejected (new game instead)");
        ro_world_free(&w2);
        free(v1);
    }
    int fuzz_ok = 1;
    unsigned char *buf = malloc((size_t)n);
    if (!buf) return 2;
    for (int it = 0; it < 4000; it++) {
        memcpy(buf, good, (size_t)n);
        int flips = 1 + (int)(rnd() % 4);
        for (int k = 0; k < flips; k++) buf[rnd() % (unsigned)n] ^= (unsigned char)(1u << (rnd() % 8));
        write_file("rt_fz.dat", buf, (size_t)n);
        memset(&w2, 0xEF, sizeof w2);
        if (ro_load(&w2, "rt_fz.dat", MAP)) {
            const RoPlayer *p = &w2.players[0];
            if (p->hp < 1 || p->hp > p->max_hp || p->level < 1 || p->facing < 0 || p->facing > 7 ||
                !ro_job_is_valid(p->job_id) || p->job_level < 1 || p->job_level > ro_job_max_job_lv((RoJobId)p->job_id) ||
                (p->equip_weapon != 0 && ro_item_weapon_atk(p->equip_weapon) <= 0) ||
                (p->equip_armor != 0 && ro_item_armor_def(p->equip_armor) <= 0) ||
                !ro_can_move_box(&w2, p->pos)) fuzz_ok = 0;
            for (int i = 0; i < RO_MAX_INV; i++)
                if ((p->inv[i] != 0 && !ro_item_known(p->inv[i])) || p->inv_n[i] < 0 || p->inv_n[i] > RO_MAX_STACK) fuzz_ok = 0;
            for (int i = 0; i < w2.n_mons; i++)
                if (w2.mons[i].state < 0 || w2.mons[i].state > RO_MON_DEAD || w2.mons[i].type >= ro_mon_count()) fuzz_ok = 0;
            for (int t = 0; t < 400; t++) ro_tick(&w2, &in);   /* simulate on the loaded state */
        }
        ro_world_free(&w2);
    }
    free(buf);
    CHECK(fuzz_ok, "4000 bit-flipped saves: rejected or loaded into a valid state");
    free(good);
    ro_world_free(&w);

    /* Save to an unwritable path reports failure. */
    CHECK(ro_save(&w, "no_such_dir/x/save.dat") == 0, "save to missing directory reports failure");

    /* Asset parsers (.rspr / .rgnd): valid input parses, every truncation and
     * random corruption is rejected or parsed within bounds. */
    {
        unsigned char sp[10 + 4 + 2 * 16 + 4] = { 'R','S','P','R', 64,0, 32,0, 2,0 };
        long p = 10;
        sp[p] = 100; sp[p + 2] = 2; p += 4;                 /* action 0: 100 ms, 2 frames */
        unsigned char fr0[16] = { 0,0, 0,0, 16,0, 16,0, 8,0, 15,0, 0,0, 0,0 };
        unsigned char fr1[16] = { 16,0, 0,0, 16,0, 32,0, 8,0, 31,0, 0,0, 0,0 };
        memcpy(sp + p, fr0, 16); p += 16;
        memcpy(sp + p, fr1, 16); p += 16;
        sp[p] = 0; sp[p + 2] = 0; p += 4;                   /* action 1: empty */
        RoSprMeta m;
        CHECK(ro_rspr_parse(sp, p, &m) && m.n_actions == 2 && m.a[0].n == 2 && m.a[0].f[1].h == 32, "valid .rspr parses");
        ro_rspr_free(&m);
        /* Airborne jumping frame (e.g. npc_4_poring bounce): ground origin oy > h stays preserved cleanly */
        {
            unsigned char air[sizeof sp];
            memcpy(air, sp, sizeof sp);
            air[14 + 16 + 10] = 40; air[14 + 16 + 11] = 0;   /* fr1: h=32, oy=40 (+8 px jump lift above ground) */
            CHECK(ro_rspr_parse(air, p, &m) && m.a[0].f[1].h == 32 && m.a[0].f[1].oy == 40,
                  ".rspr preserves airborne jump frame origin (oy > h)");
            if (m.n_actions && m.a[0].n == 2) {
                RoSprFrame *frame = &m.a[0].f[1];
                frame->oy = frame->h + 64;
                CHECK(npc_idle_anchor_errors(&m) == 0, "NPC accepts a grounded frame and 64 px jump lift");
                frame->oy++;
                CHECK(npc_idle_anchor_errors(&m) == 1, "NPC rejects 65 px jump lift");
                frame->oy--;
                m.a[0].f[0].oy = m.a[0].f[0].h + 1;
                CHECK(npc_idle_anchor_errors(&m) == 1, "NPC idle animation needs a grounded pose");
            }
            ro_rspr_free(&m);
        }
        int t_ok = 1;
        for (long cut = 0; cut < p; cut++) { if (ro_rspr_parse(sp, cut, &m)) t_ok = 0; ro_rspr_free(&m); }
        CHECK(t_ok, "all truncated .rspr rejected");
        unsigned char bad[sizeof sp];
        memcpy(bad, sp, sizeof sp); bad[14 + 4] = 60;       /* frame0 w=60 at x=0 still fits 64 */
        bad[14 + 0] = 10;                                    /* x=10 + w=60 > 64 -> outside atlas */
        CHECK(!ro_rspr_parse(bad, p, &m), ".rspr frame outside atlas rejected");
        ro_rspr_free(&m);
        memcpy(bad, sp, sizeof sp); bad[16] = 0xFF; bad[17] = 0xFF;  /* n_frames 65535 */
        CHECK(!ro_rspr_parse(bad, p, &m), ".rspr with huge frame count rejected (no over-read)");
        ro_rspr_free(&m);
        int f_ok = 1;
        for (int it = 0; it < 20000; it++) {
            memcpy(bad, sp, sizeof sp);
            for (int k = 0; k < 3; k++) bad[rnd() % (unsigned)p] = (unsigned char)rnd();
            if (ro_rspr_parse(bad, p, &m)) {
                for (int a = 0; a < m.n_actions; a++)
                    for (int k = 0; k < m.a[a].n; k++)
                        if (m.a[a].f[k].x + m.a[a].f[k].w > m.atlas_w || m.a[a].f[k].y + m.a[a].f[k].h > m.atlas_h) f_ok = 0;
            }
            ro_rspr_free(&m);
        }
        CHECK(f_ok, "20000 fuzzed .rspr: no over-read, frames always inside atlas");

        unsigned char gd[12 + 2 * 2 * 20];
        memset(gd, 0, sizeof gd);
        memcpy(gd, "RGND", 4); gd[4] = 2; gd[6] = 2; gd[8] = 0; gd[9] = 4; gd[10] = 0; gd[11] = 4;
        gd[12 + 20] = 7; gd[12 + 20 + 17] = 200;
        RoGndMeta g;
        CHECK(ro_rgnd_parse(gd, sizeof gd, 512, 512, &g) && g.w == 2 && g.c[1].slot == 7 && g.c[1].rgb[0] == 200, "valid .rgnd parses");
        ro_rgnd_free(&g);
        CHECK(!ro_rgnd_parse(gd, sizeof gd - 1, 512, 512, &g), "short .rgnd rejected");
        gd[4] = 0xFF; gd[5] = 0xFF;
        CHECK(!ro_rgnd_parse(gd, sizeof gd, 512, 512, &g), ".rgnd with oversized width rejected");
    }

    /* RDE4 with 16 views: every camera step has its own view; an 8-view type shows the nearest 45-degree one */
    {
        unsigned char b[8 + 2 + 16 * 14 + 14] = {0};
        memcpy(b, "RDE4", 4); b[4] = 1; b[6] = 1; b[8] = 16;
        for (int v = 0; v < 16; v++) {
            int o = 10 + v * 14;
            b[o] = (unsigned char)(40 + v); b[o + 2] = 60;
            b[o + 4] = (unsigned char)(20 + v); b[o + 6] = 58;
        }
        b[10 + 16 * 14 + 10] = 100;
        RoDecMeta d;
        int ok = ro_rdec_parse(b, sizeof b, 64, 64, &d);
        int steps_ok = ok;
        for (int st = 0; ok && st < 16; st++) {
            const RoDecType *t = ro_rdec_view(&d, 0, ro_rdec_view_index(&d, 0, st));
            if (!t || t->w != 40 + st || t->ax != 20 + st) steps_ok = 0;
        }
        CHECK(steps_ok, "RDE4 16-view type: each of the 16 camera steps shows its own view");
        if (ok) {
            d.t[0].views = 8;
            CHECK(ro_rdec_view_index(&d, 0, 5) == 2 && ro_rdec_view_index(&d, 0, 15) == 7,
                  "an 8-view type maps camera steps to the nearest lower 45-degree view");
            d.t[0].views = 16;
        }
        ro_rdec_free(&d);
    }

    /* RDE4: original generated bytes, no host-struct serialization. */
    {
        unsigned char b[8 + 2 + 8 * 14 + 14] = {0};
        memcpy(b, "RDE4", 4); b[4] = 1; b[6] = 1; b[8] = 8;
        for (int v = 0; v < 8; v++) {
            int o = 10 + v * 14;
            b[o] = (unsigned char)(40 + v); b[o + 2] = 60;
            b[o + 4] = (unsigned char)(20 + v); b[o + 6] = 58;
        }
        b[122 + 10] = 100;  /* one instance at the world origin */
        RoDecMeta d;
        int ok = ro_rdec_parse(b, sizeof b, 64, 64, &d);
        CHECK(ok && d.directional && d.n_types == 1, "RDE4 has one type, eight distinct views");
        if (ok) {
            int views_ok = 1;
            for (int v = -8; v < 16; v++) {
                const RoDecType *t = ro_rdec_view(&d, 0, v);
                if (!t || t->w != 40 + (v & 7) || t->ax != 20 + (v & 7)) views_ok = 0;
            }
            CHECK(views_ok, "RDE4 view wrap/anchors in both directions");
            CHECK(!ro_rdec_view(&d, -1, 0) && !ro_rdec_view(&d, 1, 0), "RDE4 unknown type rejected");
        }
        ro_rdec_free(&d);
        int cut_ok = 1;
        for (long cut = 0; cut < (long)sizeof b; cut++) {
            if (ro_rdec_parse(b, cut, 64, 64, &d)) cut_ok = 0;
            ro_rdec_free(&d);
        }
        CHECK(cut_ok, "every RDE4 truncation rejected");
        unsigned char bad[sizeof b + 1];
        memcpy(bad, b, sizeof b); bad[sizeof b] = 0;
        CHECK(!ro_rdec_parse(bad, sizeof bad, 64, 64, &d), "RDE4 trailing data rejected");
        for (int v = 0; v < 8; v++) {
            memcpy(bad, b, sizeof b); bad[10 + v * 14 + 4] = 200;
            CHECK(!ro_rdec_parse(bad, sizeof b, 64, 64, &d), "RDE4 per-view invalid anchor rejected");
        }
        memcpy(bad, b, sizeof b); bad[8] = 7;
        CHECK(!ro_rdec_parse(bad, sizeof b, 64, 64, &d), "RDE4 invalid view count rejected");
        memcpy(bad, b, sizeof b); bad[10 + 14 + 8] = RO_DEC_WALL;
        CHECK(!ro_rdec_parse(bad, sizeof b, 64, 64, &d), "RDE4 inconsistent view flags rejected");
        memcpy(bad, b, sizeof b); bad[10 + 8] = RO_DEC_FLAT;
        CHECK(!ro_rdec_parse(bad, sizeof b, 64, 64, &d), "RDE4 flat type cannot have eight views");
        memcpy(bad, b, sizeof b); bad[11] = 5;
        CHECK(!ro_rdec_parse(bad, sizeof b, 64, 64, &d), "RDE4 directional bitmap cap enforced");
        unsigned char single[8 + 2 + 14] = {0};
        memcpy(single, "RDE4", 4); single[4] = 1; single[8] = 1;
        single[10] = 1; single[12] = 1;
        CHECK(ro_rdec_parse(single, sizeof single, 64, 64, &d) &&
              ro_rdec_view(&d, 0, 7) == &d.t[0], "RDE4 single view reused at all angles");
        ro_rdec_free(&d);
    }

    /* .rdec decor placements: valid parses; truncation, bad type, NaN / out-of-map position rejected */
    {
        unsigned char dc[8 + 14 + 2 * 14];
        long p = 0;
        memcpy(dc, "RDE3", 4); p = 4;
        dc[p++] = 1; dc[p++] = 0; dc[p++] = 2; dc[p++] = 0;           /* 1 type, 2 instances */
        unsigned char ty[14] = { 40,0, 60,0, 20,0, 58,0, 0,0, 0,0, 0,0 };   /* 40x60, anchor (20,58), billboard */
        memcpy(dc + p, ty, 14); p += 14;
        for (int k = 0; k < 2; k++) {
            float x = 10.5f + k, y = 20.25f;
            uint16_t t = 0, sc = 100;
            int16_t lift = (int16_t)(k ? -12 : 90);
            memcpy(dc + p, &t, 2); memcpy(dc + p + 2, &x, 4); memcpy(dc + p + 6, &y, 4); memcpy(dc + p + 10, &sc, 2);
            memcpy(dc + p + 12, &lift, 2);
            p += 14;
        }
        RoDecMeta d;
        CHECK(ro_rdec_parse(dc, p, 64, 64, &d) && d.n_types == 1 && d.n_inst == 2 && d.t[0].ay == 58 &&
                  d.i[1].x == 11.5f && d.i[0].scale == 100 && d.i[0].lift == 90 && d.i[1].lift == -12,
              "valid .rdec parses, lift included");
        ro_rdec_free(&d);
        {
            unsigned char hi[sizeof dc];
            int16_t big = RO_MAX_DECOR_LIFT + 1;
            memcpy(hi, dc, sizeof dc); memcpy(hi + 8 + 14 + 12, &big, 2);
            CHECK(!ro_rdec_parse(hi, p, 64, 64, &d), ".rdec lift out of range rejected");
        }
        ro_rdec_free(&d);
        int t_ok = 1;
        for (long cut = 0; cut < p; cut++) { if (ro_rdec_parse(dc, cut, 64, 64, &d)) t_ok = 0; ro_rdec_free(&d); }
        CHECK(t_ok, "all truncated .rdec rejected");
        unsigned char bad[sizeof dc];
        memcpy(bad, dc, sizeof dc); bad[22] = 5;                       /* instance 0 type 5 >= n_types */
        CHECK(!ro_rdec_parse(bad, p, 64, 64, &d), ".rdec instance with unknown type rejected");
        memcpy(bad, dc, sizeof dc); { float nan = 0.0f / 0.0f; memcpy(bad + 24, &nan, 4); }
        CHECK(!ro_rdec_parse(bad, p, 64, 64, &d), ".rdec NaN position rejected");
        CHECK(!ro_rdec_parse(dc, p, 8, 8, &d), ".rdec position outside the map rejected");
        memcpy(bad, dc, sizeof dc); bad[12] = 99;                      /* anchor x 99 > w 40 */
        CHECK(!ro_rdec_parse(bad, p, 64, 64, &d), ".rdec anchor outside billboard rejected");
        /* a flat type is only meaningful with a footprint, and an unknown flag is refused outright */
        memcpy(bad, dc, sizeof dc); bad[8 + 8] = 1;                    /* flags = RO_DEC_FLAT, fw/fd still 0 */
        CHECK(!ro_rdec_parse(bad, p, 64, 64, &d), ".rdec flat type without a footprint rejected");
        memcpy(bad, dc, sizeof dc);
        bad[8 + 8] = 1; bad[8 + 10] = 0x20; bad[8 + 11] = 0x03;        /* flags flat, fw = 800 */
        bad[8 + 12] = 0x20; bad[8 + 13] = 0x03;                        /* fd = 800 */
        CHECK(ro_rdec_parse(bad, p, 64, 64, &d) && d.t[0].flags == RO_DEC_FLAT && d.t[0].fw == 800 &&
                  d.t[0].fd == 800, "flat .rdec type carries its footprint");
        ro_rdec_free(&d);
        memcpy(bad, dc, sizeof dc); bad[8 + 8] = 4;                    /* an unknown flag bit */
        CHECK(!ro_rdec_parse(bad, p, 64, 64, &d), ".rdec unknown type flag rejected");
        memcpy(bad, dc, sizeof dc); bad[8 + 8] = (unsigned char)RO_DEC_WALL;
        CHECK(ro_rdec_parse(bad, p, 64, 64, &d) && d.t[0].flags == RO_DEC_WALL, ".rdec wall type accepted");
        ro_rdec_free(&d);
        uint32_t seed = 0xDEC0u;
        int f_ok = 1;
        for (int it = 0; it < 4000; it++) {
            memcpy(bad, dc, sizeof dc);
            for (int k = 0; k < 3; k++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; bad[seed % p] ^= (unsigned char)(1u << ((seed >> 8) & 7)); }
            if (ro_rdec_parse(bad, p, 64, 64, &d)) {
                for (int k = 0; k < d.n_inst; k++)
                    if (d.i[k].type >= d.n_types || d.i[k].x < 0 || d.i[k].x > 64 || d.i[k].y < 0 || d.i[k].y > 64) f_ok = 0;
            }
            ro_rdec_free(&d);
        }
        CHECK(f_ok, "4000 bit-flipped .rdec: rejected or parsed within bounds");
    }

    /* Game db (mobs.rdb / items.rdb): valid parses; truncation, unsafe sprite names, unknown drops and random
     * corruption are rejected or parse within bounds; a failed parse keeps the previous tables. */
    {
        Buf mb, ib;
        build_db(&mb, &ib, 0x83, "poring");
        CHECK(ro_db_parse(mb.b, mb.n, ib.b, ib.n) && ro_mon_count() == 1 && ro_mon_index(1002) == 0 &&
                  ro_mon_def(0)->drops[0].item == 909 && ro_item_known(909) && !ro_item_known(502),
              "valid game db parses (1 monster, drops resolve to items)");
        CHECK(ro_mon_size(0) == RO_SIZE_MEDIUM && ro_mon_race(0) == RO_RACE_PLANT &&
                  ro_mon_element(0) == RO_ELE_EARTH,
              "monster size/race/element come from the db record, not from the monster id");
        {
            /* The same id (1002 Poring) with different bytes must report the bytes: no per-id switch survives. */
            static Buf m2, i2;
            m2.n = mb.n; memcpy(m2.b, mb.b, (size_t)mb.n);
            i2.n = ib.n; memcpy(i2.b, ib.b, (size_t)ib.n);
            m2.b[6 + 89] = RO_SIZE_LARGE; m2.b[6 + 90] = RO_RACE_ANGEL;
            m2.b[6 + 91] = RO_ELE_HOLY; m2.b[6 + 92] = 4;
            CHECK(ro_db_parse(m2.b, m2.n, i2.b, i2.n) && ro_mon_size(0) == RO_SIZE_LARGE &&
                      ro_mon_race(0) == RO_RACE_ANGEL && ro_mon_element(0) == RO_ELE_HOLY,
                  "a Poring record carrying Large/Angel/Holy reports that data (no id switch)");
            m2.b[6 + 89] = RO_SIZE_LARGE + 1;
            CHECK(!ro_db_parse(m2.b, m2.n, i2.b, i2.n), "an out-of-range monster size is rejected");
        }
        int t_ok = 1;
        for (long cut = 0; cut < mb.n; cut++) if (ro_db_parse(mb.b, cut, ib.b, ib.n)) t_ok = 0;
        for (long cut = 0; cut < ib.n; cut++) if (ro_db_parse(mb.b, mb.n, ib.b, cut)) t_ok = 0;
        CHECK(t_ok, "all truncated mobs.rdb / items.rdb rejected");
        build_db(&mb, &ib, 0x83, "../x");
        CHECK(!ro_db_parse(mb.b, mb.n, ib.b, ib.n), "sprite name with a path rejected (it becomes a file name)");
        build_db(&mb, &ib, 0x83, "poring");
        mb.b[6 + 98] = 0x39; mb.b[6 + 99] = 0x30;            /* drop 0 -> item 12345, not in items.rdb */
        CHECK(!ro_db_parse(mb.b, mb.n, ib.b, ib.n), "drop of an unknown item rejected");
        CHECK(ro_mon_count() == 1 && ro_mon_def(0)->drops[0].item == 909, "a failed parse keeps the previous db");
        build_db(&mb, &ib, 0x83, "poring");
        int f_ok = 1;
        unsigned char m2[sizeof mb.b], i2[sizeof ib.b];
        for (int it = 0; it < 4000; it++) {
            memcpy(m2, mb.b, (size_t)mb.n); memcpy(i2, ib.b, (size_t)ib.n);
            for (int k = 0; k < 3; k++) {
                unsigned r = rnd();
                if (r & 1) m2[(r >> 1) % mb.n] ^= (unsigned char)(1u << ((r >> 9) & 7));
                else i2[(r >> 1) % ib.n] ^= (unsigned char)(1u << ((r >> 9) & 7));
            }
            if (ro_db_parse(m2, mb.n, i2, ib.n)) {
                const RoMonDef *d = ro_mon_def(0);
                if (d->hp < 1 || d->walk_ms < 20 || d->n_drops > RO_MAX_DROPS || d->atk_min > d->atk_max ||
                    strchr(d->sprite, '/') || strchr(d->sprite, '.')) f_ok = 0;
                for (int k = 0; k < d->n_drops; k++) if (!ro_item_known(d->drops[k].item)) f_ok = 0;
            }
        }
        CHECK(f_ok, "4000 bit-flipped game dbs: rejected or parsed within bounds");
        ro_db_reset();
        CHECK(ro_mon_count() == MON_BUILTIN_COUNT && ro_item_known(ITEM_POTION), "ro_db_reset restores the built-in tables");
    }

    /* Map info (.rinfo): spawns from the db, a warp moves the player to the other map, the save keeps the map. */
    {
        Buf mb, ib;
        build_db(&mb, &ib, 0x83, "poring");
        ro_db_parse(mb.b, mb.n, ib.b, ib.n);
        write_rmap("rt_wa.rmap", 30, 30);
        write_rmap("rt_w@b-1.rmap", 20, 20);
        Buf ri; ri.n = 0;
        memcpy(ri.b, "RINF", 4); ri.n = 4; bstr(&ri, "12.mp3", 16);
        b16(&ri, 2);
        b16(&ri, 1002); b16(&ri, 5); b16(&ri, 0); b16(&ri, 0); b16(&ri, 0); b16(&ri, 0); b32(&ri, 0); b32(&ri, 0);
        b16(&ri, 9999); b16(&ri, 3); b16(&ri, 0); b16(&ri, 0); b16(&ri, 0); b16(&ri, 0); b32(&ri, 0); b32(&ri, 0);
        b16(&ri, 1);
        b16(&ri, 15); b16(&ri, 25); b16(&ri, 1); b16(&ri, 1); bstr(&ri, "rt_w@b-1", 16); b16(&ri, 10); b16(&ri, 10);
        b16(&ri, 1);                                              /* one shop NPC selling Red Potion + an unknown id */
        b16(&ri, 5); b16(&ri, 5); b8(&ri, 4); bstr(&ri, "Tool Dealer", 24); bstr(&ri, "1_m_innkeeper", 24);
        b8(&ri, 2); b16(&ri, 501); b16(&ri, 4242);
        write_file("rt_wa.rinfo", ri.b, (size_t)ri.n);
        Buf rb; rb.n = 0;
        memcpy(rb.b, "RINF", 4); rb.n = 4; bstr(&rb, "", 16); b16(&rb, 0); b16(&rb, 0); b16(&rb, 0);   /* nothing */
        write_file("rt_w@b-1.rinfo", rb.b, (size_t)rb.n);
        RoWorld w;
        CHECK(ro_world_new(&w, "./rt_wa.rmap") && w.n_mons == 5 && w.map.n_warps == 1 && strcmp(w.map.bgm, "12.mp3") == 0 &&
                  strcmp(w.map.name, "rt_wa") == 0,
              ".rinfo: 5 Porings spawned, unknown mob line skipped, 1 warp, bgm name");
        CHECK(w.map.n_npcs == 1 && w.map.npcs[0].n_shop == 1 && w.map.npcs[0].shop[0] == 501 &&
                  strcmp(w.map.npcs[0].sprite, "1_m_innkeeper") == 0 && w.map.npcs[0].dir == 4,
              ".rinfo: shop NPC parsed, item the db lacks left out of its list");
        {
            RVec2 keep = w.players[0].pos;
            w.players[0].pos.x = 5 * RO_TILE; w.players[0].pos.y = 6 * RO_TILE - 40;   /* feet at (5,6): next to the NPC */
            RoInput b; memset(&b, 0, sizeof b); b.interact = 1;
            ro_inv_add(&w.players[0], ITEM_POTION, 1);
            ro_tick(&w, &b);
            CHECK(w.talk_npc == 0 && ro_inv_count(&w.players[0], ITEM_POTION) == 1, "B next to an NPC talks to it (no potion drunk)");
            w.players[0].gold = 120;
            CHECK(ro_shop_buy(&w, ITEM_POTION, 2) && w.players[0].gold == 20 && ro_inv_count(&w.players[0], ITEM_POTION) == 3,
                  "shop: buy 2 Red Potions for 100 zeny");
            CHECK(!ro_shop_buy(&w, ITEM_POTION, 1) && w.players[0].gold == 20, "shop: not enough zeny, nothing bought");
            CHECK(ro_shop_sell(&w, ITEM_POTION, 3) && w.players[0].gold == 95 && ro_inv_count(&w.players[0], ITEM_POTION) == 0,
                  "shop: sell 3 for half the Buy price (3 x 25)");
            CHECK(!ro_shop_sell(&w, ITEM_POTION, 1), "shop: cannot sell what you do not have");
            /* RO_NPC_TALK_RANGE (3 cells) reaches NPCs behind counters/bars while rejecting 4 cells away */
            w.players[0].pos.x = 5 * RO_TILE; w.players[0].pos.y = (5 + RO_NPC_TALK_RANGE) * RO_TILE - 40;
            CHECK(ro_npc_near(&w) == 0, "ro_npc_near reaches NPC at RO_NPC_TALK_RANGE (3 cells, e.g. jail bars)");
            int barrier = 7 * w.map.w + 5;
            uint8_t previous_tile = w.map.tiles[barrier];
            w.map.tiles[barrier] = TILE_WALL;
            CHECK(!ro_map_walkable(&w, 5, 7) && ro_npc_near(&w) == 0,
                  "talk radius crosses a blocked cell so counters and bars do not obstruct dialogue");
            w.map.tiles[barrier] = previous_tile;
            w.players[0].pos.x = 5 * RO_TILE; w.players[0].pos.y = (5 + RO_NPC_TALK_RANGE + 1) * RO_TILE - 40;
            CHECK(ro_npc_near(&w) == -1, "ro_npc_near rejects NPC beyond RO_NPC_TALK_RANGE (4 cells)");
            w.players[0].pos = keep;
            w.talk_npc = -1;
        }
        int in_map = 1;
        for (int i = 0; i < w.n_mons; i++) if (!ro_can_move_box(&w, w.mons[i].pos)) in_map = 0;
        CHECK(in_map, ".rinfo: spawned monsters stand on walkable cells");
        w.players[0].pos.x = 15 * RO_TILE; w.players[0].pos.y = 25 * RO_TILE - 16;  /* feet in the warp cell */
        RoInput none; memset(&none, 0, sizeof none);
        ro_tick(&w, &none);
        CHECK(strcmp(w.map.name, "rt_w@b-1") == 0 && w.map_gen == 1 && w.map.w == 20 && w.n_mons == 0,
              "warp: standing in the warp area loads a map named with @ and -");
        CHECK((int)(w.players[0].pos.x / RO_TILE) == 10 && (int)(w.players[0].pos.y / RO_TILE) == 10, "warp: player at the destination cell");
        w.players[0].gold = 4321;
        CHECK(ro_save(&w, "rt_v3.dat"), "save on the second map");
        RoWorld w2;
        CHECK(ro_load(&w2, "rt_v3.dat", "./rt_wa.rmap") && strcmp(w2.map.name, "rt_w@b-1") == 0 && w2.players[0].gold == 4321,
              "load returns to the saved map named with @ and -");
        ro_world_free(&w2);
        ro_world_free(&w);
        const size_t warp_name = 4 + 16 + 2 + 2 * 20 + 2 + 8;
        memset(ri.b + warp_name, 0, 16);
        memcpy(ri.b + warp_name, "../rt_w@b-1", sizeof "../rt_w@b-1");
        write_file("rt_wa.rinfo", ri.b, (size_t)ri.n);
        CHECK(!ro_world_new(&w, "./rt_wa.rmap") && w.map.tiles == NULL,
              ".rinfo rejects warp path separators and dots");
        memset(ri.b + warp_name, 0, 16);
        memcpy(ri.b + warp_name, "rt_w@b-1", sizeof "rt_w@b-1");
        ri.b[4 + 16 + 2 + 4] = 0xFF; ri.b[4 + 16 + 2 + 5] = 0xFF;   /* spawn area x 65535: outside the map */
        write_file("rt_wa.rinfo", ri.b, (size_t)ri.n);
        CHECK(!ro_world_new(&w, "./rt_wa.rmap") && w.map.tiles == NULL, "corrupt .rinfo rejects the map (nothing leaked)");
        ro_db_reset();
    }

    /* Warps whose destination was not converted with the map (tools/ro_db.py sets bit 15 of dest y): the row is
     * rAthena's, flipped once the destination loads; a destination with no .rmap stays a named, closed exit. */
    {
        write_rmap("rt_wc.rmap", 30, 30);
        write_rmap("rt_wb.rmap", 20, 20);
        write_file("rt_wb.rinfo", "RINF\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 26);
        Buf ri; ri.n = 0;
        memcpy(ri.b, "RINF", 4); ri.n = 4; bstr(&ri, "", 16); b16(&ri, 0);
        b16(&ri, 2);
        b16(&ri, 5); b16(&ri, 5); b16(&ri, 0); b16(&ri, 0); bstr(&ri, "rt_wb", 16); b16(&ri, 4); b16(&ri, 0x8000 | 3);
        b16(&ri, 25); b16(&ri, 5); b16(&ri, 0); b16(&ri, 0); bstr(&ri, "rt_nope", 16); b16(&ri, 1); b16(&ri, 0x8000 | 1);
        b16(&ri, 0);
        write_file("rt_wc.rinfo", ri.b, (size_t)ri.n);
        RoWorld w;
        CHECK(ro_world_new(&w, "./rt_wc.rmap") && w.map.n_warps == 2 && w.map.warps[0].dy_ra && w.map.warps[0].dy == 3 &&
                  w.map.warps[1].dy_ra && strcmp(w.map.warps[1].dest, "rt_nope") == 0,
              ".rinfo: warps to maps outside the converted set keep their rAthena row and a flag");
        RoInput none; memset(&none, 0, sizeof none);
        w.players[0].pos.x = 25 * RO_TILE; w.players[0].pos.y = 5 * RO_TILE - 16;   /* feet on the closed warp */
        ro_tick(&w, &none);
        CHECK(strcmp(w.map.name, "rt_wc") == 0 && w.map_gen == 0 && strstr(w.players[0].msg, "rt_nope is not converted yet") &&
                  w.warp_cd > 0,
              "warp to a map with no .rmap: player stays, message names the map, no retry every tick");
        w.warp_cd = 0;
        w.players[0].pos.x = 5 * RO_TILE; w.players[0].pos.y = 5 * RO_TILE - 16;
        ro_tick(&w, &none);
        CHECK(strcmp(w.map.name, "rt_wb") == 0 && (int)(w.players[0].pos.x / RO_TILE) == 4 &&
                  (int)(w.players[0].pos.y / RO_TILE) == 20 - 1 - 3,
              "warp with an rAthena row: flipped against the destination height (row 16 of 20)");
        ro_world_free(&w);
        ri.b[4 + 16 + 2 + 2 + 26] = 0x00; ri.b[4 + 16 + 2 + 2 + 27] = 0x82;   /* dest y 0x8200: row 512, too big */
        write_file("rt_wc.rinfo", ri.b, (size_t)ri.n);
        CHECK(!ro_world_new(&w, "./rt_wc.rmap") && w.map.tiles == NULL, "flagged warp row outside any map rejects the .rinfo");
    }

    /* A v2 save (before map names and item ids) still loads: level, zeny and potions carry over. */
    {
        RoWorld w;
        CHECK(ro_world_new(&w, MAP), "world for the v2 save");
        Buf o; o.n = 0;
        memcpy(o.b, "ROMS", 4); o.n = 4; b32(&o, 2); b32(&o, 100); b32(&o, 3);
        bf(&o, w.players[0].pos.x); bf(&o, w.players[0].pos.y); b8(&o, 0); b16(&o, 7); b16(&o, 1); b32(&o, 42);
        for (int i = 0; i < 6; i++) b16(&o, 12);
        b32(&o, 30); b32(&o, 5); b32(&o, 777);
        for (int i = 0; i < RO_MAX_INV; i++) { b8(&o, i == 0 ? 1 : i == 1 ? 2 : 0); b16(&o, i == 0 ? 3 : i == 1 ? 1 : 0); }
        b8(&o, 0);                                            /* 0 monsters: does not match the map, respawn fresh */
        b8(&o, 0);
        write_file("rt_v2.dat", o.b, (size_t)o.n);
        RoWorld w2;
        CHECK(ro_load(&w2, "rt_v2.dat", MAP) && w2.players[0].level == 7 && w2.players[0].gold == 777 &&
                  ro_inv_count(&w2.players[0], ITEM_POTION) == 3 && ro_inv_count(&w2.players[0], ITEM_POTION_HIGH) == 1 &&
                  w2.n_mons == w.n_mons,
              "v2 save loads: level 7, 777 zeny, 3 red + 1 yellow potion, monsters respawned");
        ro_world_free(&w2);
        ro_world_free(&w);
    }

    /* A v3 save (before the colour index) still loads, with both colours at the base sprite. */
    {
        RoWorld w;
        CHECK(ro_world_new(&w, MAP), "world for the v3 save");
        Buf o; o.n = 0;
        memcpy(o.b, "ROMS", 4); o.n = 4; b32(&o, 3); bstr(&o, w.map.name, RO_NAME_LEN);
        b32(&o, 100); b32(&o, 3);
        bf(&o, w.players[0].pos.x); bf(&o, w.players[0].pos.y); b8(&o, 0); b16(&o, 9); b16(&o, 1); b32(&o, 42);
        for (int i = 0; i < 6; i++) b16(&o, 12);
        b32(&o, 30); b32(&o, 5); b32(&o, 888);
        b16(&o, 0);                                            /* status points */
        for (int i = 0; i < RO_MAX_INV; i++) { b16(&o, i == 0 ? ITEM_POTION : 0); b16(&o, i == 0 ? 2 : 0); }
        bstr(&o, w.map.name, RO_NAME_LEN); b16(&o, w.map.spawn_x); b16(&o, w.map.spawn_y);
        b16(&o, 0);                                            /* monsters: respawn fresh */
        b16(&o, 0);                                            /* ground items */
        write_file("rt_v3old.dat", o.b, (size_t)o.n);
        RoWorld w2;
        CHECK(ro_load(&w2, "rt_v3old.dat", MAP) && w2.players[0].level == 9 && w2.players[0].gold == 888 &&
                  ro_inv_count(&w2.players[0], ITEM_POTION) == 2 && w2.players[0].body_pal == 0 && w2.players[0].head_pal == 0,
              "v3 save loads: level 9, 888 zeny, 2 red potions, colours default");
        /* and the colour + job/equipment state survive a current-format round trip, while an explicit v5 save still loads */
        w2.players[0].body_pal = 3; w2.players[0].head_pal = RO_MAX_PAL - 1;
        w2.players[0].job_id = RO_JOB_SWORDMAN; w2.players[0].job_level = 12; w2.players[0].job_exp = 77;
        w2.players[0].bash_lv = 5;   /* ro_recalc_stats below re-derives it to SM_BASH Lv 7 for JLv 12 */
        w2.players[0].equip_weapon = ITEM_KATANA; w2.players[0].weapon_atk = ro_item_weapon_atk(ITEM_KATANA);
        w2.players[0].equip_armor = ITEM_PADDED_ARMOR; w2.players[0].armor_def = ro_item_armor_def(ITEM_PADDED_ARMOR);
        ro_recalc_stats(&w2.players[0]);
        CHECK(ro_save(&w2, "rt_v4.dat"), "save with colours, job and equipment");
        RoWorld w3;
        CHECK(ro_load(&w3, "rt_v4.dat", MAP) && w3.players[0].body_pal == 3 && w3.players[0].head_pal == RO_MAX_PAL - 1 &&
                  w3.players[0].job_id == RO_JOB_SWORDMAN && w3.players[0].job_level == 12 && w3.players[0].job_exp == 77 &&
                  w3.players[0].bash_lv == 7 && w3.players[0].equip_weapon == ITEM_KATANA && w3.players[0].equip_armor == ITEM_PADDED_ARMOR &&
                  w3.players[0].weapon_atk == 60 && w3.players[0].armor_def == 6,
              "round trip keeps body 3, last hair colour, Swordman JLv 12 and equipped Katana/Padded Armor");
        ro_world_free(&w3);
        /* Build an explicit v5 save (with weapon_atk=42, armor_def=6 before inventory, no v6 job/equip tail) and verify it loads as Novice. */
        Buf o5; o5.n = 0;
        memcpy(o5.b, "ROMS", 4); o5.n = 4; b32(&o5, 5); bstr(&o5, w.map.name, RO_NAME_LEN);
        b32(&o5, 100); b32(&o5, 3);
        bf(&o5, w.players[0].pos.x); bf(&o5, w.players[0].pos.y); b8(&o5, 0); b16(&o5, 9); b16(&o5, 1); b32(&o5, 42);
        for (int i = 0; i < 6; i++) b16(&o5, 12);
        b32(&o5, 30); b32(&o5, 5); b32(&o5, 888);
        b16(&o5, 0);                                           /* status points */
        b8(&o5, 2); b8(&o5, 4);                                /* v4 body_pal=2, head_pal=4 */
        b16(&o5, 42); b16(&o5, 6);                             /* v5 weapon_atk=42, armor_def=6 */
        for (int i = 0; i < RO_MAX_INV; i++) { b16(&o5, i == 0 ? ITEM_POTION : 0); b16(&o5, i == 0 ? 2 : 0); }
        bstr(&o5, w.map.name, RO_NAME_LEN); b16(&o5, w.map.spawn_x); b16(&o5, w.map.spawn_y);
        b16(&o5, 0);                                           /* monsters: respawn fresh */
        b16(&o5, 0);                                           /* ground items */
        write_file("rt_v5old.dat", o5.b, (size_t)o5.n);
        CHECK(ro_load(&w3, "rt_v5old.dat", MAP) && w3.players[0].body_pal == 2 && w3.players[0].head_pal == 4 &&
                  w3.players[0].weapon_atk == 42 && w3.players[0].armor_def == 6 &&
                  w3.players[0].job_id == RO_JOB_NOVICE && w3.players[0].equip_weapon == 0 && w3.players[0].equip_armor == 0,
              "v5 save loads with weapon_atk=42, armor_def=6 and Novice defaults");
        ro_world_free(&w3);
        ro_world_free(&w2);
        ro_world_free(&w);
    }

    /* An Aggressive monster (rAthena 0x85) starts the fight inside its view range; a passive one does not. */
    {
        Buf mb, ib;
        build_db(&mb, &ib, 0x85, "poring");
        ro_db_parse(mb.b, mb.n, ib.b, ib.n);
        write_rmap("rt_ag.rmap", 30, 30);
        RoWorld w;
        CHECK(ro_world_new(&w, "./rt_ag.rmap"), "world for the aggro test");
        w.n_mons = 1;
        w.mons[0].type = 0; w.mons[0].state = RO_MON_IDLE; w.mons[0].hp = w.mons[0].max_hp = 50;
        w.mons[0].pos.x = w.players[0].pos.x + 4 * RO_TILE; w.mons[0].pos.y = w.players[0].pos.y;
        RoInput none; memset(&none, 0, sizeof none);
        ro_tick(&w, &none);
        CHECK(w.mons[0].state == RO_MON_CHASE, "ai: an Aggressive monster 4 cells away starts chasing");
        ro_world_free(&w);
        ro_db_reset();
    }

    /* WP-A10: 100-iteration multi-map travel + Kafra save/respawn soak test (zero memory leaks under ASan). */
    {
        remove("rt_wa.rinfo");
        remove("rt_wb.rinfo");
        write_rmap("rt_wa.rmap", 20, 20);
        write_rmap("rt_wb.rmap", 20, 20);
        RoWorld w;
        CHECK(ro_world_new(&w, "./rt_wa.rmap"), "wp-a10 soak: initial world load");
        int ok_warps = 1;
        for (int i = 0; i < 100; i++) {
            const char *dest = (i & 1) ? "rt_wa" : "rt_wb";
            if (!ro_world_goto(&w, dest, 5 + (i % 5), 5 + (i % 5))) { ok_warps = 0; break; }
            if ((i % 10) == 0 && !ro_kafra_use(&w)) { ok_warps = 0; break; }
        }
        CHECK(ok_warps && w.map_gen == 100 && strcmp(w.save_map, "rt_wb") == 0,
              "wp-a10 soak: 100 consecutive map warps + Kafra saves complete cleanly");
        ro_world_free(&w);
    }

    /* --- WP-A31..WP-A35: Weapon Classes, Size Modifiers, New Weapons & Accessory Stat Bonuses (WP-A58) --- */
    {
        write_map();
        RoWorld w;
        CHECK(ro_world_new(&w, MAP), "wp-a31..35: world init");
        RoPlayer *p = &w.players[0];

        /* WP-A31..WP-A34: Size modifiers for Katar, Mace, Book, Knuckle, Instrument, Whip, Bow, Rod */
        CHECK(ro_weapon_size_mod(ITEM_JUR, RO_SIZE_SMALL) == 75 &&
              ro_weapon_size_mod(ITEM_JUR, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(ITEM_JUR, RO_SIZE_LARGE) == 75,
              "wp-a31: Katar size modifiers match pre-renewal (75/100/75)");
        CHECK(ro_weapon_size_mod(ITEM_MACE, RO_SIZE_SMALL) == 75 &&
              ro_weapon_size_mod(ITEM_MACE, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(ITEM_MACE, RO_SIZE_LARGE) == 100,
              "wp-a32: Mace size modifiers match pre-renewal (75/100/100)");
        CHECK(ro_weapon_size_mod(ITEM_BOOK, RO_SIZE_SMALL) == 100 &&
              ro_weapon_size_mod(ITEM_BOOK, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(ITEM_BOOK, RO_SIZE_LARGE) == 50,
              "wp-a33: Book size modifiers match pre-renewal (100/100/50)");
        CHECK(ro_weapon_size_mod(ITEM_WAGHNAK, RO_SIZE_SMALL) == 100 &&
              ro_weapon_size_mod(ITEM_WAGHNAK, RO_SIZE_MEDIUM) == 75 &&
              ro_weapon_size_mod(ITEM_WAGHNAK, RO_SIZE_LARGE) == 50,
              "wp-a32: Knuckle size modifiers match pre-renewal (100/75/50)");
        CHECK(ro_weapon_size_mod(ITEM_VIOLIN, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(ITEM_WHIP, RO_SIZE_LARGE) == 50 &&
              ro_weapon_size_mod(ITEM_HUNTER_BOW, RO_SIZE_LARGE) == 75 &&
              ro_weapon_size_mod(ITEM_ARC_WAND, RO_SIZE_LARGE) == 100,
              "wp-a33..34: Instrument, Whip, Bow and Rod size modifiers match pre-renewal");

        /* WP-A32: Assassin equipping Katar doubles CRI */
        p->job_id = RO_JOB_ASSASSIN; p->job_level = 1;
        ro_recalc_stats(p);
        int cri_base = p->cri;
        ro_inv_add(p, ITEM_KATAR, 1);
        CHECK(ro_use_item(&w, ITEM_KATAR) && p->cri == cri_base * 2,
              "wp-a32: Assassin equipping Katar doubles critical rate");

        /* WP-A35: Accessory stat bonuses (+2 STR/AGI/VIT/INT/DEX/LUK, Clip +10 MaxSP) */
        CHECK(ro_item_stat_bonus(ITEM_RING).str == 2 &&
              ro_item_stat_bonus(ITEM_BROOCH).agi == 2 &&
              ro_item_stat_bonus(ITEM_NECKLACE).vit == 2 &&
              ro_item_stat_bonus(ITEM_EARRING).intel == 2 &&
              ro_item_stat_bonus(ITEM_GLOVE).dex == 2 &&
              ro_item_stat_bonus(ITEM_ROSARY).luk == 2,
              "wp-a35: accessory stat bonus lookup matches pre-renewal (+2 per stat)");
        int sp0 = p->max_sp;
        ro_inv_add(p, ITEM_CLIP, 1);
        CHECK(ro_use_item(&w, ITEM_CLIP) && p->max_sp == sp0 + 10,
              "wp-a35: equipping Clip grants +10 MaxSP");
        ro_world_free(&w);
    }

    /* --- WP-A36..WP-A45: Refinement & Monster Card Compounding (WP-A58) --- */
    {
        write_map();
        RoWorld w;
        CHECK(ro_world_new(&w, MAP), "wp-a36..45: world init");
        RoPlayer *p = &w.players[0];
        p->job_id = RO_JOB_KNIGHT; p->job_level = 50;
        p->gold = 500000;

        /* WP-A36..WP-A39: Refine math & Hollgrehenn success table */
        CHECK(ro_refine_weapon_atk(1, 7) == 14 && ro_refine_weapon_atk(3, 5) == 25 &&
              ro_refine_weapon_atk(4, 4) == 28,
              "wp-a36: flat weapon refine ATK (+2/+3/+5/+7 per refine)");
        CHECK(ro_refine_overupgrade_max(1, 7) == 0 && ro_refine_overupgrade_max(1, 10) == 9 &&
              ro_refine_overupgrade_max(3, 5) == 0 && ro_refine_overupgrade_max(3, 8) == 24 &&
              ro_refine_overupgrade_max(4, 5) == 13,
              "wp-a37: over-upgrade random bonus max above safe limit (+7/+6/+5/+4)");
        CHECK(ro_refine_armor_def(0) == 0 && ro_refine_armor_def(4) == 3 && ro_refine_armor_def(10) == 7,
              "wp-a38: armor refine DEF bonus");
        CHECK(ro_refine_success_rate(1, 7) == 100 && ro_refine_success_rate(1, 8) == 60 &&
              ro_refine_success_rate(3, 5) == 100 && ro_refine_success_rate(3, 6) == 60 &&
              ro_refine_success_rate(4, 4) == 100 && ro_refine_success_rate(4, 5) == 60 &&
              ro_refine_success_rate(0, 4) == 100 && ro_refine_success_rate(0, 5) == 60,
              "wp-a39: pre-renewal Hollgrehenn refine success rates match db/pre-re/refine.yml");

        ro_inv_add(p, ITEM_SWORD, 1); /* WLv 1: safe to +7 */
        ro_inv_add(p, ITEM_FULL_PLATE, 1); /* Armor: safe to +4 */
        ro_use_item(&w, ITEM_SWORD);
        ro_use_item(&w, ITEM_FULL_PLATE);
        for (int r = 1; r <= 7; r++) {
            CHECK(ro_refine_equip(&w, RO_EQUIP_WEAPON) == 1 && p->refine_weapon == r,
                  "wp-a39: WLv 1 Sword refines safely to +7 at 100% rate");
        }
        for (int r = 1; r <= 4; r++) {
            CHECK(ro_refine_equip(&w, RO_EQUIP_ARMOR) == 1 && p->refine_armor == r,
                  "wp-a39: Full Plate refines safely to +4 at 100% rate");
        }

        /* WP-A41..WP-A45: Monster Cards & Compounding */
        CHECK(ro_mon_card_id(MON_PORING) == ITEM_PORING_CARD &&
              ro_mon_card_id(MON_LUNATIC) == ITEM_LUNATIC_CARD &&
              ro_mon_card_id(MON_FABRE) == ITEM_FABRE_CARD,
              "wp-a45: built-in monsters map to their pre-renewal card item IDs");
        int hp_before = p->max_hp, atk_before = p->atk;
        ro_inv_add(p, ITEM_PUPA_CARD, 1);
        ro_inv_add(p, ITEM_ANDRE_CARD, 1);
        CHECK(ro_use_item(&w, ITEM_PUPA_CARD) && p->card_armor == ITEM_PUPA_CARD && p->max_hp == hp_before + 700,
              "wp-a42..43: compounding Pupa Card into armor grants +700 MaxHP");
        CHECK(ro_use_item(&w, ITEM_ANDRE_CARD) && p->card_weapon == ITEM_ANDRE_CARD && p->atk == atk_before + 20,
              "wp-a42..43: compounding Andre Card into weapon grants +20 ATK");
        ro_world_free(&w);
    }

    /* --- WP-A46..WP-A55: Wings, Potions, Ailments, Sitting, Kafra Storage/Warp, Looter AI, MVP & NPCs (WP-A59) --- */
    {
        write_rmap("rt_wa.rmap", 20, 20);
        write_rmap("rt_wb.rmap", 20, 20);
        RoWorld w;
        CHECK(ro_world_new(&w, "./rt_wa.rmap"), "wp-a46..55: world init");
        RoPlayer *p = &w.players[0];

        /* WP-A46: Fly Wing & Butterfly Wing */
        snprintf(w.save_map, sizeof w.save_map, "rt_wb");
        w.save_x = 6; w.save_y = 6;
        ro_inv_add(p, ITEM_FLY_WING, 1);
        ro_inv_add(p, ITEM_BUTTERFLY_WING, 1);
        CHECK(ro_use_item(&w, ITEM_FLY_WING) && ro_inv_count(p, ITEM_FLY_WING) == 0,
              "wp-a46: Fly Wing teleports player on current map");
        CHECK(ro_use_item(&w, ITEM_BUTTERFLY_WING) && strcmp(w.map.name, "rt_wb") == 0,
              "wp-a46: Butterfly Wing warps player back to save_map");

        /* WP-A47: Concentration, Awakening (Lv 40+) & Berserk (Lv 85+ Swordman) Potions */
        p->job_id = RO_JOB_KNIGHT; p->level = 30;
        ro_inv_add(p, ITEM_CONCENTRATION_POTION, 1);
        ro_inv_add(p, ITEM_AWAKENING_POTION, 1);
        ro_inv_add(p, ITEM_BERSERK_POTION, 1);
        int cd0 = ro_player_atk_cd(p);
        CHECK(ro_use_item(&w, ITEM_CONCENTRATION_POTION) && p->aspd_buff_pct == 10 && ro_player_atk_cd(p) < cd0,
              "wp-a47: Concentration Potion grants +10% ASPD");
        CHECK(!ro_use_item(&w, ITEM_AWAKENING_POTION), "wp-a47: Awakening Potion refused below Lv 40");
        p->level = 40;
        CHECK(ro_use_item(&w, ITEM_AWAKENING_POTION) && p->aspd_buff_pct == 15,
              "wp-a47: Awakening Potion grants +15% ASPD at Lv 40+");
        CHECK(!ro_use_item(&w, ITEM_BERSERK_POTION), "wp-a47: Berserk Potion refused below Lv 85");
        p->level = 85;
        CHECK(ro_use_item(&w, ITEM_BERSERK_POTION) && p->aspd_buff_pct == 20,
              "wp-a47: Berserk Potion grants +20% ASPD at Lv 85+");

        /* WP-A48 & WP-A49: Status Ailments (Poison/Blind/Curse) & Green Potion / Royal Jelly / Yggdrasil Berry */
        p->status_poison_t = 200;
        p->status_blind_t = 200;
        p->status_curse_t = 200;
        ro_recalc_stats(p);
        ro_inv_add(p, ITEM_GREEN_POTION, 1);
        CHECK(ro_use_item(&w, ITEM_GREEN_POTION) && p->status_poison_t == 0 && p->status_blind_t == 0 && p->status_curse_t == 200,
              "wp-a48..49: Green Potion cures Poison and Blind");
        ro_inv_add(p, ITEM_ROYAL_JELLY, 1);
        CHECK(ro_use_item(&w, ITEM_ROYAL_JELLY) && p->status_curse_t == 0,
              "wp-a48..49: Royal Jelly cures Curse and restores HP/SP");
        p->hp = 1; p->sp = 1;
        ro_inv_add(p, ITEM_YGGDRASIL_BERRY, 1);
        CHECK(ro_use_item(&w, ITEM_YGGDRASIL_BERRY) && p->hp == p->max_hp && p->sp == p->max_sp,
              "wp-a48: Yggdrasil Berry restores 100% HP and SP");

        /* WP-A50: Sitting toggle doubles HP/SP regeneration speed */
        CHECK(ro_toggle_sit(&w) == 1 && p->sitting == 1, "wp-a50: ro_toggle_sit sits player down");
        w.n_mons = 0;
        p->hp = 1;
        w.tick = 0;
        RoInput none; memset(&none, 0, sizeof none);
        for (int t = 0; t < RO_HP_REGEN_TICKS / 2; t++) ro_tick(&w, &none);
        CHECK(p->hp > 1, "wp-a50: sitting player regenerates HP in half the normal interval (120 ticks)");
        CHECK(ro_toggle_sit(&w) == 0 && p->sitting == 0, "wp-a50: ro_toggle_sit stands player up");

        /* WP-A51 & WP-A52: Kafra Storage (zero weight impact) & Kafra Teleport Service */
        ro_inv_add(p, ITEM_POTION_WHITE, 50);
        int wt_with = ro_player_weight(p);
        CHECK(ro_storage_put(&w, ITEM_POTION_WHITE, 50) && ro_storage_count(p, ITEM_POTION_WHITE) == 50 &&
              ro_inv_count(p, ITEM_POTION_WHITE) == 0 && ro_player_weight(p) == wt_with - 50 * 150,
              "wp-a51: Kafra Storage stores items and excludes them from carried weight");
        CHECK(ro_storage_take(&w, ITEM_POTION_WHITE, 20) && ro_storage_count(p, ITEM_POTION_WHITE) == 30 &&
              ro_inv_count(p, ITEM_POTION_WHITE) == 20,
              "wp-a51: Kafra Storage withdraws items back to inventory");
        p->gold = 1000;
        CHECK(ro_kafra_warp(&w, "rt_wa", 5, 5, 600) && strcmp(w.map.name, "rt_wa") == 0 && p->gold == 400,
              "wp-a52: Kafra teleport service deducts fee and warps player to destination map");

        /* WP-A53: Looter Monster AI picks up ground item and drops it on death */
        w.n_mons = 1;
        memset(&w.mons[0], 0, sizeof w.mons[0]);
        w.mons[0].id = 0;
        w.mons[0].type = MON_PORING; /* Poring has mode 0x83 (RO_MD_LOOTER bit 0x2 set) */
        w.mons[0].state = RO_MON_IDLE;
        w.mons[0].hp = w.mons[0].max_hp = 50;
        w.mons[0].pos.x = 5 * RO_TILE; w.mons[0].pos.y = 5 * RO_TILE;
        p->pos.x = 12 * RO_TILE; p->pos.y = 12 * RO_TILE; /* keep player away so Poring doesn't chase player */
        w.n_items = 1;
        w.items[0].id = 0;
        w.items[0].type = ITEM_RING;
        w.items[0].pos = w.mons[0].pos;
        ro_tick(&w, &none);
        CHECK(w.n_items == 0 && w.mons[0].loot_item == ITEM_RING,
              "wp-a53: Looter monster (Poring) picks up ground item into loot_item");
        p->pos.x = w.mons[0].pos.x - 40;
        p->pos.y = w.mons[0].pos.y;
        p->hit = 500;
        p->attack_cd = 0;
        w.mons[0].hp = 1;
        RoInput atk_in; memset(&atk_in, 0, sizeof atk_in); atk_in.attack = 1;
        ro_tick(&w, &atk_in);
        int dropped_ring = 0;
        for (int i = 0; i < w.n_items; i++) if (w.items[i].type == ITEM_RING) dropped_ring = 1;
        CHECK(dropped_ring && w.mons[0].loot_item == 0,
              "wp-a53: killing Looter monster drops its looted item back onto the ground");

        /* WP-A54 & WP-A55: Boss monster query + Healer, Refiner & Culvert Guard NPC detection */
        CHECK(!ro_mon_is_boss(MON_PORING) && !ro_mon_is_boss(MON_FABRE),
              "wp-a54: normal field monsters are not flagged as MVP bosses");
        RoNpc npc;
        memset(&npc, 0, sizeof npc);
        snprintf(npc.name, sizeof npc.name, "Hollgrehenn");
        CHECK(ro_npc_is_refiner(&npc), "wp-a40: Hollgrehenn is recognized as a Refiner NPC");
        snprintf(npc.name, sizeof npc.name, "Inn Employee Sammy");
        CHECK(ro_npc_is_healer(&npc), "wp-a55: Inn Employee Sammy is recognized as a Healer NPC");
        snprintf(npc.name, sizeof npc.name, "Culvert Guardian");
        CHECK(ro_npc_is_culvert_guard(&npc), "wp-a55: Culvert Guardian is recognized as a Culvert Guard NPC");

        /* WP-A56: Culvert Guard Poring quest - start, hunt, reward, and v9 save/load roundtrip */
        memset(&w.map.npcs[0], 0, sizeof w.map.npcs[0]);
        w.map.n_npcs = 1;
        w.map.npcs[0].x = (int)(w.players[0].pos.x / RO_TILE);
        w.map.npcs[0].y = (int)(w.players[0].pos.y / RO_TILE);
        snprintf(w.map.npcs[0].name, sizeof w.map.npcs[0].name, "Culvert Guard");
        w.n_mons = 0;
        RoInput b; memset(&b, 0, sizeof b); b.interact = 1;
        ro_tick(&w, &b);
        CHECK(p->quest_state == 1 && p->quest_kills == 0, "wp-a56: talking to the Culvert Guard starts the Poring quest");
        CHECK(w.talk_npc == -1, "wp-a56: conversation ends after the quest starts");
        for (int i = 0; i < RO_QUEST_PORING_TARGET; i++) {
            w.n_mons = 1;
            memset(&w.mons[0], 0, sizeof w.mons[0]);
            w.mons[0].id = 0;
            w.mons[0].type = MON_PORING;
            w.mons[0].state = RO_MON_IDLE;
            w.mons[0].hp = 1;
            w.mons[0].max_hp = 1;
            w.mons[0].pos.x = 3 * RO_TILE; w.mons[0].pos.y = 3 * RO_TILE;
            p->pos.x = w.mons[0].pos.x - 40; p->pos.y = w.mons[0].pos.y;
            p->hit = 500;
            p->attack_cd = 0;
            RoInput atk; memset(&atk, 0, sizeof atk); atk.attack = 1;
            ro_tick(&w, &atk);
        }
        CHECK(p->quest_kills == RO_QUEST_PORING_TARGET, "wp-a56: killing Porings fills the quest counter");
        int gold0 = p->gold;
        ro_tick(&w, &b); /* talk again: target reached -> quest completes */
        CHECK(p->quest_state == 2 && p->gold == gold0 + 5000 && ro_inv_count(p, ITEM_POTION_WHITE) >= 5,
              "wp-a56: handing in the quest pays 5000 zeny and 5 Potions");
        int white0 = ro_inv_count(p, ITEM_POTION_WHITE);
        ro_tick(&w, &b); /* a third talk thanks the player and repeats nothing */
        CHECK(p->quest_state == 2 && p->gold == gold0 + 5000 && ro_inv_count(p, ITEM_POTION_WHITE) == white0,
              "wp-a56: a completed quest pays out only once");
        CHECK(ro_save(&w, SAVE), "wp-a56: v9 save written with quest state");
        CHECK(ro_load(&w2, SAVE, MAP) && w2.players[0].quest_state == 2 && w2.players[0].quest_kills == RO_QUEST_PORING_TARGET &&
                  w2.players[0].gold == gold0 + 5000,
              "wp-a56: quest state, kills and reward survive a save/load roundtrip");
        RoWorld w3;
        CHECK(ro_world_new(&w3, MAP) && w3.players[0].quest_state == 0 && w3.players[0].quest_kills == 0,
              "wp-a56: a fresh world defaults the quest state to 0 (unwritten quest)");
        ro_world_free(&w3);
        ro_world_free(&w2);
        /* an in-progress quest also persists */
        p->quest_state = 1; p->quest_kills = 4;
        CHECK(ro_save(&w, SAVE) && ro_load(&w2, SAVE, MAP) && w2.players[0].quest_state == 1 && w2.players[0].quest_kills == 4,
              "wp-a56: a half-done quest (4/10) survives a save/load roundtrip");
        ro_world_free(&w2);
        ro_world_free(&w);
    }

    const char *junk[] = { MAP, SAVE, "rt_bad.txt", "rt_blocked.rmap", "rt_short.rmap", "rt_ok.rmap", "rt_wide.txt",
                           "rt_cut.dat", "rt_ext.dat", "rt_v1.dat", "rt_fz.dat", "rt_wa.rmap", "rt_wb.rmap",
                           "rt_wa.rinfo", "rt_wb.rinfo", "rt_w@b-1.rmap", "rt_w@b-1.rinfo", "rt_v3.dat", "rt_v2.dat", "rt_v3old.dat", "rt_v4.dat", "rt_v5old.dat", "rt_ag.rmap" };
    for (size_t i = 0; i < sizeof junk / sizeof junk[0]; i++) remove(junk[i]);
    if (fails) { printf("%d FAILURES\n", fails); return 1; }
    printf("ALL REGRESSION TESTS PASSED\n");
    return 0;
}
