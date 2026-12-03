/* Milestone 3 (#162): deterministic multi-species monster AI, combat, Boss/MVP, map-transition
 * and save/load verification across 12 distinct pre-renewal monster species/archetypes.
 *
 * Species tested:
 *   0. Poring          (1002) Passive + Looter (Water/Plant/Medium)
 *   1. Lunatic         (1063) Passive (Neutral/Brute/Small)
 *   2. Fabre           (1007) Passive (Earth/Insect/Small)
 *   3. Pupa            (1008) Immobile non-attacker (mode=0)
 *   4. Drops           (1113) Passive + Looter (Fire/Plant/Medium)
 *   5. Thief Bug       (1051) Assist pack monster (RO_MD_ASSIST)
 *   6. Hornet          (1004) Assist pack monster (Wind/Insect)
 *   7. Rocker          (1052) Aggressive melee (RO_MD_AGGRESSIVE)
 *   8. Mandragora      (1020) Stationary ranged aggressive (!CANMOVE, range=4)
 *   9. Archer Skeleton (1016) Mobile ranged aggressive (CANMOVE, range=9)
 *  10. Guard Dummy     (1099) NoRandomWalk (RO_MD_NORANDOMWALK: still while idle, chases when hit)
 *  11. Eddga           (1115) MVP Boss via RO_MD_MVP bit (+50% MVP bonus EXP)
 *
 * It also audits a staged asset set instead of running the synthetic suite:
 *   ro_monsters --audit-assets ASSETS [map...]
 * reads ASSETS/db, checks every species against the engine's own rules, then loads each map and
 * checks the spawns that map actually creates (known species, walkable cell). Read-only: it writes
 * nothing and changes no rule. Exit 0 every check passed, 1 a finding, 77 not run (no readable db/,
 * no .rmap). Without map arguments every .rmap in ASSETS/maps is audited.
 */
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "core.h"

static int fails, checks;
#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("ok   "); } \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

typedef struct {
    uint16_t id;
    const char *name;
    const char *sprite;
    uint16_t lv;
    uint32_t hp;
    uint16_t atk_min, atk_max, def;
    uint32_t bexp, jexp;
    uint16_t walk_ms, atk_delay;
    uint8_t range, skill_range, chase_range;
    uint8_t size, race, ele;
    uint32_t mode;
    uint16_t drop_id;
} MobSpec;

static const MobSpec SPECS[12] = {
    { 1002, "Poring",          "poring",          1,  50,  7, 10, 0,  20, 10, 400, 1000, 1, 10, 12, RO_SIZE_MEDIUM, RO_RACE_PLANT,   RO_ELE_WATER,   RO_MD_CANMOVE | RO_MD_LOOTER | RO_MD_CANATTACK, 909 },
    { 1063, "Lunatic",         "lunatic",         3,  60,  9, 12, 0,  25, 12, 200, 1000, 1, 10, 12, RO_SIZE_SMALL,  RO_RACE_BRUTE,   RO_ELE_NEUTRAL, RO_MD_CANMOVE | RO_MD_CANATTACK,                909 },
    { 1007, "Fabre",           "fabre",           2,  63,  8, 11, 0,  22, 11, 400, 1000, 1, 10, 12, RO_SIZE_SMALL,  RO_RACE_INSECT,  RO_ELE_EARTH,   RO_MD_CANMOVE | RO_MD_CANATTACK,                909 },
    { 1008, "Pupa",            "pupa",            2,  80,  1,  2, 0,  24, 14, 1000,1000, 1, 10, 12, RO_SIZE_SMALL,  RO_RACE_INSECT,  RO_ELE_EARTH,   0,                                              909 },
    { 1113, "Drops",           "drops",           3,  55, 10, 13, 0,  26, 13, 300, 1000, 1, 10, 12, RO_SIZE_MEDIUM, RO_RACE_PLANT,   RO_ELE_FIRE,    RO_MD_CANMOVE | RO_MD_LOOTER | RO_MD_CANATTACK, 909 },
    { 1051, "Thief Bug",       "thief_bug",       6,  80, 15, 20, 2,  35, 20, 200, 1000, 1, 10, 12, RO_SIZE_SMALL,  RO_RACE_INSECT,  RO_ELE_SHADOW,  RO_MD_CANMOVE | RO_MD_ASSIST | RO_MD_CANATTACK, 909 },
    { 1004, "Hornet",          "hornet",          8,  85, 18, 22, 3,  40, 22, 180,  900, 1, 10, 12, RO_SIZE_SMALL,  RO_RACE_INSECT,  RO_ELE_WIND,    RO_MD_CANMOVE | RO_MD_ASSIST | RO_MD_CANATTACK, 909 },
    { 1052, "Rocker",          "rocker",          9,  95, 20, 26, 4,  45, 25, 200,  900, 1, 10, 12, RO_SIZE_MEDIUM, RO_RACE_INSECT,  RO_ELE_EARTH,   RO_MD_CANMOVE | RO_MD_AGGRESSIVE | RO_MD_CANATTACK, 909 },
    { 1020, "Mandragora",      "mandragora",     12,  90, 24, 30, 2,  60, 30, 1000, 600, 4, 10, 12, RO_SIZE_MEDIUM, RO_RACE_PLANT,   RO_ELE_EARTH,   RO_MD_AGGRESSIVE | RO_MD_CANATTACK,             909 },
    { 1016, "Archer Skeleton", "archer_skeleton",22, 120, 32, 40, 5,  90, 50, 250,  600, 9, 10, 12, RO_SIZE_MEDIUM, RO_RACE_UNDEAD,  RO_ELE_UNDEAD,  RO_MD_CANMOVE | RO_MD_AGGRESSIVE | RO_MD_CANATTACK, 909 },
    { 1099, "Guard Dummy",     "guard_dummy",    10,  70, 12, 16, 1,  30, 15, 200,  800, 1, 10, 12, RO_SIZE_MEDIUM, RO_RACE_FORMLESS,RO_ELE_NEUTRAL, RO_MD_CANMOVE | RO_MD_NORANDOMWALK | RO_MD_CANATTACK, 909 },
    { 1115, "Eddga",           "eddga",          65, 220, 45, 55, 8, 200,100, 200,  700, 1, 10, 12, RO_SIZE_LARGE,  RO_RACE_BRUTE,   RO_ELE_FIRE,    RO_MD_CANMOVE | RO_MD_AGGRESSIVE | RO_MD_CANATTACK | RO_MD_MVP, 501 },
};

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)(v >> 24);
}

static void load_12_species_db(void) {
    size_t ml = 6 + 12 * 130;
    uint8_t *mb = (uint8_t *)calloc(1, ml);
    memcpy(mb, "RMOB", 4);
    wr16(mb + 4, 12);
    for (int i = 0; i < 12; i++) {
        const MobSpec *s = &SPECS[i];
        uint8_t *q = mb + 6 + (size_t)i * 130;
        wr16(q + 0, s->id);
        snprintf((char *)(q + 2), 24, "%s", s->name);
        snprintf((char *)(q + 26), 24, "%s", s->sprite);
        wr16(q + 50, s->lv);
        wr32(q + 52, s->hp);
        wr16(q + 56, s->atk_min);
        wr16(q + 58, s->atk_max);
        wr16(q + 60, s->def);
        q[64] = 5; q[65] = 1; q[66] = 1; q[67] = 1; q[68] = 40; q[69] = 1;
        wr32(q + 70, s->bexp);
        wr32(q + 74, s->jexp);
        wr16(q + 78, s->walk_ms);
        wr16(q + 80, s->atk_delay);
        q[86] = s->range; q[87] = s->skill_range; q[88] = s->chase_range;
        q[89] = s->size; q[90] = s->race; q[91] = s->ele; q[92] = 1;
        wr32(q + 93, s->mode);
        q[97] = 1;
        wr16(q + 98, s->drop_id);
        wr16(q + 100, 10000);   /* 100% deterministic drop for simulation checks */
    }
    uint8_t ib[6 + 2 * 41];
    memset(ib, 0, sizeof ib);
    memcpy(ib, "RITM", 4);
    wr16(ib + 4, 2);
    wr16(ib + 6, 501); snprintf((char *)(ib + 8), 24, "Red Potion"); ib[32] = 1; wr16(ib + 33, 45); wr16(ib + 35, 65); wr32(ib + 41, 50);
    wr16(ib + 47, 909); snprintf((char *)(ib + 49), 24, "Jellopy");   ib[73] = 0; wr32(ib + 82, 6);
    CHECK(ro_db_parse(mb, (long)ml, ib, (long)sizeof ib) == 1 && ro_mon_count() == 12,
          "loaded 12-species pre-renewal monster database");
    free(mb);
}

static void write_rmap_pair(void) {
    const int W = 28, H = 20;
    uint8_t cells[28 * 20];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            cells[y * W + x] = (x == 0 || y == 0 || x == W - 1 || y == H - 1) ? 1 : 0;

    /* Map A: m3_field_a (empty spawns; warps to m3_field_b at (25, 10)) */
    {
        FILE *f = fopen("m3_field_a.rmap", "wb");
        uint8_t hdr[8] = { 'R', 'M', 'A', 'P', (uint8_t)W, 0, (uint8_t)H, 0 };
        fwrite(hdr, 1, 8, f); fwrite(cells, 1, sizeof cells, f); fclose(f);

        uint8_t ri[20 + 2 + 2 + 28 + 2];
        memset(ri, 0, sizeof ri);
        memcpy(ri, "RINF", 4);
        wr16(ri + 22, 1);   /* 1 warp */
        wr16(ri + 24, 25); wr16(ri + 26, 10);
        snprintf((char *)(ri + 32), 16, "m3_field_b");
        wr16(ri + 48, 5); wr16(ri + 50, 10);
        f = fopen("m3_field_a.rinfo", "wb");
        fwrite(ri, 1, sizeof ri, f); fclose(f);
    }
    /* Map B: m3_field_b (spawns 2 Rockers at (15,10)) */
    {
        FILE *f = fopen("m3_field_b.rmap", "wb");
        uint8_t hdr[8] = { 'R', 'M', 'A', 'P', (uint8_t)W, 0, (uint8_t)H, 0 };
        fwrite(hdr, 1, 8, f); fwrite(cells, 1, sizeof cells, f); fclose(f);

        uint8_t ri[20 + 2 + 20 + 2 + 2];
        memset(ri, 0, sizeof ri);
        memcpy(ri, "RINF", 4);
        wr16(ri + 20, 1);   /* 1 spawn: 2 Rockers (1052) */
        wr16(ri + 22, 1052); wr16(ri + 24, 2); wr16(ri + 26, 15); wr16(ri + 28, 10);
        f = fopen("m3_field_b.rinfo", "wb");
        fwrite(ri, 1, sizeof ri, f); fclose(f);
    }
}

static void setup_world(RoWorld *w) {
    if (!ro_world_new(w, "m3_field_a.rmap")) { fprintf(stderr, "ro_world_new failed\n"); exit(2); }
    RoPlayer *p = RO_PL(w);
    p->level = 50; p->str = 60; p->vit = 30; p->dex = 80; p->agi = 10; p->luk = 1;
    p->weapon_atk = 40;
    ro_recalc_stats(p);
    p->hp = p->max_hp;
    p->sp = p->max_sp;
    w->n_mons = 0;
    w->n_items = 0;
}

static void spawn_mon(RoWorld *w, int idx, int type, int dx_cells, int dy_cells) {
    const RoMonDef *d = ro_mon_def(type);
    if (idx >= w->n_mons) w->n_mons = idx + 1;
    RoMonster *m = &w->mons[idx];
    memset(m, 0, sizeof *m);
    m->id = idx + 1;
    m->type = type;
    m->pos.x = RO_PL(w)->pos.x + (float)(dx_cells * RO_TILE);
    m->pos.y = RO_PL(w)->pos.y + (float)(dy_cells * RO_TILE);
    m->hp = m->max_hp = d->hp;
    m->atk_min = d->atk_min;
    m->atk_max = d->atk_max;
    m->def = d->def;
    m->agi = d->agi;
    m->vit = d->vit;
    m->dex = d->dex;
    m->luk = d->luk;
    m->mlevel = d->level;
    m->exp = d->exp;
    m->state = RO_MON_IDLE;
    m->respawn_cd = 0;
}

static void test_all_12_species_lifecycle(void) {
    static RoWorld w;
    for (int s = 0; s < 12; s++) {
        setup_world(&w);
        RoPlayer *p = RO_PL(&w);
        spawn_mon(&w, 0, s, 1, 0);
        const RoMonDef *d = ro_mon_def(s);
        int exp0 = p->exp, lv0 = p->level, kills0 = w.kills;
        int damaged = 0, m_hp0 = w.mons[0].hp;
        for (int t = 0; t < 300 && w.mons[0].state != RO_MON_DEAD; t++) {
            RoInput in = { 0 };
            in.attack = 1;
            ro_tick(&w, &in);
            if (w.mons[0].hp < m_hp0) damaged = 1;
        }
        int expected_exp = ro_mon_is_boss(s) ? (d->exp + d->exp / 2) : d->exp;
        CHECK(damaged && w.mons[0].state == RO_MON_DEAD && w.kills == kills0 + 1 &&
              (p->exp >= exp0 + expected_exp || p->level > lv0) &&
              (w.n_items >= 1 || ro_inv_count(p, SPECS[s].drop_id) >= 1),
              "species %2d (%-15s): spawn -> damage -> death -> EXP (+%d) -> loot drop",
              s, d->name, expected_exp);
        ro_world_free(&w);
    }
}

static void test_ai_archetypes(void) {
    static RoWorld w;
    RoInput idle = { 0 };

    /* 1. Immobile non-attacker (Pupa, type 3): never moves, never chases, never attacks. */
    setup_world(&w);
    spawn_mon(&w, 0, 3, 1, 0);
    RVec2 pos0 = w.mons[0].pos;
    int hp0 = RO_PL(&w)->hp;
    for (int t = 0; t < 80; t++) ro_tick(&w, &idle);
    CHECK(w.mons[0].state == RO_MON_IDLE && w.mons[0].pos.x == pos0.x && w.mons[0].pos.y == pos0.y &&
          RO_PL(&w)->hp == hp0, "AI immobile (Pupa): stays idle and never moves or attacks");
    ro_world_free(&w);

    /* 2. Assist pack AI (Thief Bug, type 5): hitting one alerts a nearby idle Thief Bug, not an unrelated Lunatic. */
    setup_world(&w);
    spawn_mon(&w, 0, 5, 1, 0);   /* Thief Bug A (next to player) */
    spawn_mon(&w, 1, 5, 5, 0);   /* Thief Bug B (4 cells away -> within assist range!) */
    spawn_mon(&w, 2, 1, 4, 0);   /* Lunatic (different species -> must stay idle) */
    w.mons[0].hp = w.mons[0].max_hp = 500;
    RoInput atk = { 0 };
    atk.attack = 1;
    ro_tick(&w, &atk);
    CHECK((w.mons[0].state == RO_MON_CHASE || w.mons[0].state == RO_MON_ATTACK) &&
          w.mons[1].state == RO_MON_CHASE && w.mons[2].state == RO_MON_IDLE,
          "AI assist (Thief Bug): hitting one alerts same-species pack mate, leaves other species idle");
    ro_world_free(&w);

    /* 3. Looter AI (Poring, type 0): swallows overlapping ground item and drops it back on death. */
    setup_world(&w);
    spawn_mon(&w, 0, 0, 3, 0);
    w.items[0].type = 501;
    w.items[0].pos = w.mons[0].pos;
    w.n_items = 1;
    ro_tick(&w, &idle);
    CHECK(w.n_items == 0 && w.mons[0].loot_item == 501,
          "AI looter (Poring): swallows overlapping ground item while idle");
    w.mons[0].pos.x = RO_PL(&w)->pos.x + RO_TILE;
    for (int t = 0; t < 200 && w.mons[0].state != RO_MON_DEAD; t++) ro_tick(&w, &atk);
    int recovered = ro_inv_count(RO_PL(&w), 501) > 0;
    for (int k = 0; k < w.n_items; k++) if (w.items[k].type == 501) recovered = 1;
    CHECK(w.mons[0].state == RO_MON_DEAD && recovered,
          "AI looter (Poring): returns swallowed item on death");
    ro_world_free(&w);

    /* 4. Stationary ranged aggressive (Mandragora, type 8, range=4): attacks from 3 cells without moving. */
    setup_world(&w);
    spawn_mon(&w, 0, 8, 3, 0);
    pos0 = w.mons[0].pos;
    hp0 = RO_PL(&w)->hp;
    for (int t = 0; t < 120 && RO_PL(&w)->hp == hp0; t++) ro_tick(&w, &idle);
    CHECK(RO_PL(&w)->hp < hp0 && w.mons[0].pos.x == pos0.x && w.mons[0].pos.y == pos0.y,
          "AI stationary ranged (Mandragora): attacks player at 3 cells without moving (HP %d -> %d)",
          hp0, RO_PL(&w)->hp);
    ro_world_free(&w);

    /* 5. Mobile ranged aggressive (Archer Skeleton, type 9, range=9): attacks from 6 cells. */
    setup_world(&w);
    spawn_mon(&w, 0, 9, 6, 0);
    hp0 = RO_PL(&w)->hp;
    for (int t = 0; t < 120 && RO_PL(&w)->hp == hp0; t++) ro_tick(&w, &idle);
    CHECK(RO_PL(&w)->hp < hp0, "AI mobile ranged (Archer Skeleton): attacks player at 6 cells (HP %d -> %d)",
          hp0, RO_PL(&w)->hp);
    ro_world_free(&w);

    /* 6. NoRandomWalk (Guard Dummy, type 10): never wanders while idle, chases/attacks after being hit. */
    setup_world(&w);
    spawn_mon(&w, 0, 10, 1, 0);
    w.mons[0].hp = w.mons[0].max_hp = 500;
    pos0 = w.mons[0].pos;
    for (int t = 0; t < 300; t++) ro_tick(&w, &idle);
    CHECK(w.mons[0].pos.x == pos0.x && w.mons[0].pos.y == pos0.y && w.mons[0].state == RO_MON_IDLE,
          "AI NoRandomWalk: stays fixed during 300 idle ticks");
    ro_tick(&w, &atk);
    CHECK(w.mons[0].state == RO_MON_CHASE || w.mons[0].state == RO_MON_ATTACK,
          "AI NoRandomWalk: engages player when attacked");
    ro_world_free(&w);

    /* 7. MVP Boss recognition via RO_MD_MVP bit (Eddga 1115, not in hardcoded 3-ID list). */
    CHECK(ro_mon_is_boss(11) == 1 && ro_mon_is_boss(0) == 0,
          "Boss/MVP: Eddga (1115, RO_MD_MVP) detected as boss; Poring is not");
}

static void test_map_transition_and_save_reload(void) {
    static RoWorld w;
    if (!ro_world_new(&w, "m3_field_b.rmap")) { fprintf(stderr, "ro_world_new m3_field_b failed\n"); exit(2); }
    /* m3_field_b spawns 2 Rockers (type 7) from its real RINF spawn table. */
    w.mons[0].hp = 42;
    w.mons[1].state = RO_MON_DEAD;
    w.mons[1].hp = 0;
    w.mons[1].respawn_cd = 123;

    /* Save and cold reload preserves exact monster states on m3_field_b. */
    CHECK(ro_save(&w, "m3_save.dat") == 1, "save monster states");
    static RoWorld w2;
    memset(&w2, 0, sizeof w2);
    CHECK(ro_load(&w2, "m3_save.dat", "m3_field_a.rmap") == 1 && strcmp(w2.map.name, "m3_field_b") == 0 &&
          w2.n_mons == 2 && w2.mons[0].type == 7 && w2.mons[0].hp == 42 && w2.mons[0].state == RO_MON_IDLE &&
          w2.mons[1].state == RO_MON_DEAD && w2.mons[1].respawn_cd == 123,
          "cold reload preserves map, live HP, dead state, and respawn timer");

    /* Map transition to m3_field_a clears old spawns, then returning to m3_field_b reloads fresh spawns. */
    CHECK(ro_world_goto(&w2, "m3_field_a", 5, 10) == 1 && w2.n_mons == 0,
          "map transition to m3_field_a clears previous map monsters");
    CHECK(ro_world_goto(&w2, "m3_field_b", 5, 10) == 1 && w2.n_mons == 2 &&
          w2.mons[0].type == 7 && w2.mons[1].type == 7 &&
          w2.mons[0].state == RO_MON_IDLE && w2.mons[1].state == RO_MON_IDLE,
          "map transition back to m3_field_b loads fresh spawns (2 Rockers)");

    ro_world_free(&w2);
    ro_world_free(&w);
    remove("m3_save.dat");
}


/* ---- B14: read-only audit of a staged asset set --------------------------------------------
 * Two censuses in one command. The definition census checks every species the staged db holds
 * against the rules the engine applies when it loads that db. The spawn census loads each map and
 * checks the spawns the map actually creates: a known species and a walkable spawn cell.
 * Machine-readable lines (AUDIT_MOBS, AUDIT_SPAWN, AUDIT_MAP, AUDIT_SUMMARY) let a tool compare
 * runs without parsing prose. Nothing is written and no rule is relaxed. */

#define AUDIT_MAX_MAPS 512

static char **audit_map_names(int argc, char **argv, const char *root, int *count, char *dir_buf, size_t dir_len)
{
    static char names[AUDIT_MAX_MAPS][RO_NAME_LEN];
    static char *list[AUDIT_MAX_MAPS];
    int n = 0;

    for (int a = 3; a < argc && n < AUDIT_MAX_MAPS; a++) {
        snprintf(names[n], sizeof names[n], "%s", argv[a]);
        n++;
    }
    if (n == 0) {
        int len = snprintf(dir_buf, dir_len, "%s/maps", root);
        if (len < 0 || (size_t)len >= dir_len) return NULL;
        DIR *d = opendir(dir_buf);
        if (!d) return NULL;
        struct dirent *e;
        while ((e = readdir(d)) != NULL && n < AUDIT_MAX_MAPS) {
            const char *dot = strrchr(e->d_name, '.');
            if (!dot || strcmp(dot, ".rmap") != 0) continue;
            size_t stem = (size_t)(dot - e->d_name);
            if (stem == 0 || stem >= RO_NAME_LEN) continue;
            memcpy(names[n], e->d_name, stem);
            names[n][stem] = 0;
            n++;
        }
        closedir(d);
    }
    for (int i = 0; i < n; i++) list[i] = names[i];
    *count = n;
    return list;
}

static int audit_assets(int argc, char **argv)
{
    const char *root = argv[2];
    char path[1024];
    int len = snprintf(path, sizeof path, "%s/db", root);
    if (len < 0 || (size_t)len >= sizeof path) return 77;
    if (!ro_db_load(path)) {
        fprintf(stderr, "monsters --audit-assets: no readable db/ in %s: NOT RUN\n", root);
        return 77;
    }

    int species = ro_mon_count();
    printf("AUDIT_MOBS %d\n", species);
    CHECK(species > 0, "audit: the staged db holds at least one species");
    for (int i = 0; i < species; i++) {
        const RoMonDef *m = ro_mon_def(i);
        CHECK(m && m->id > 0 && m->name[0] && m->sprite[0], "audit: species %d has id, name and sprite", i);
        if (!m) continue;
        CHECK(m->hp >= 1 && m->level >= 1 && m->atk_min <= m->atk_max && m->walk_ms >= 20,
              "audit: species %d combat stats are sane", i);
        CHECK(m->n_drops >= 1 && m->n_drops <= RO_MAX_DROPS,
              "audit: species %d has 1..%d drop rows", i, RO_MAX_DROPS);
        for (int k = 0; k < m->n_drops && k < RO_MAX_DROPS; k++)
            CHECK(ro_item_known(m->drops[k].item) && m->drops[k].rate <= 10000,
                  "audit: species %d drop %d is a known item with rate <= 10000", i, k);
        CHECK(ro_mon_element(i) >= 0 && ro_mon_element(i) < RO_ELE_COUNT &&
              ro_mon_race(i) >= 0 && ro_mon_race(i) < RO_RACE_COUNT &&
              ro_mon_size(i) >= RO_SIZE_SMALL && ro_mon_size(i) <= RO_SIZE_LARGE,
              "audit: species %d element/race/size are in range", i);

        snprintf(path, sizeof path, "%s/sprites/%s.rspr", root, m->sprite);
        long rlen = 0;
        uint8_t *rb = ro_slurp(path, &rlen);
        RoSprMeta sm;
        int rspr_ok = rb && ro_rspr_parse(rb, rlen, &sm);
        int atlas_w = rspr_ok ? sm.atlas_w : 0, atlas_h = rspr_ok ? sm.atlas_h : 0;
        if (rspr_ok) ro_rspr_free(&sm);
        free(rb);
        CHECK(rspr_ok && atlas_w > 0 && atlas_h > 0, "audit: species %d companion .rspr parses", i);

        snprintf(path, sizeof path, "%s/sprites/%s.png", root, m->sprite);
        FILE *sheet = fopen(path, "rb");
        if (sheet) fclose(sheet);
        CHECK(sheet != NULL, "audit: species %d companion .png exists", i);
    }

    char map_dir[1024];
    int n_maps = 0;
    char **maps = audit_map_names(argc, argv, root, &n_maps, map_dir, sizeof map_dir);
    if (!maps || n_maps == 0) {
        fprintf(stderr, "monsters --audit-assets: no .rmap in %s/maps: NOT RUN\n", root);
        return 77;
    }

    for (int i = 0; i < n_maps; i++) {
        len = snprintf(path, sizeof path, "%s/maps/%s.rmap", root, maps[i]);
        if (len < 0 || (size_t)len >= sizeof path) return 1;
        static RoWorld w;
        if (!ro_world_new(&w, path)) {
            CHECK(0, "audit: map %s loads", maps[i]);
            continue;
        }
        printf("AUDIT_MAP %s %d\n", maps[i], w.n_mons);
        for (int k = 0; k < w.n_mons; k++) {
            const RoMonDef *m = ro_mon_def(w.map.mon_type[k]);
            CHECK(m != NULL, "audit: %s spawn %d names a loaded species", maps[i], k);
            if (m) printf("AUDIT_SPAWN %s %d\n", maps[i], m->id);
            CHECK(ro_map_walkable(&w, w.map.mon_tx[k], w.map.mon_ty[k]),
                  "audit: %s spawn %d stands on a walkable cell", maps[i], k);
        }
        ro_world_free(&w);
    }

    printf("AUDIT_SUMMARY maps=%d species=%d checks=%d failed=%d\n", n_maps, species, checks, fails);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc > 2 && strcmp(argv[1], "--audit-assets") == 0)
        return audit_assets(argc, argv);
    if (argc > 1 && strcmp(argv[1], "--audit-assets") == 0) {
        fprintf(stderr, "usage: ro_monsters --audit-assets ASSETS [map...]\n");
        return 2;
    }

    load_12_species_db();
    write_rmap_pair();
    test_all_12_species_lifecycle();
    test_ai_archetypes();
    test_map_transition_and_save_reload();
    ro_db_reset();
    remove("m3_field_a.rmap"); remove("m3_field_a.rinfo");
    remove("m3_field_b.rmap"); remove("m3_field_b.rinfo");
    printf("MONSTERS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
