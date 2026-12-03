/* Packaged-content tests: the real converted maps and game db staged in assets/ (./build.sh assets from your
 * own data.grf via data/conv). The fixture tests (test_regress, test_gameplay) use tiny generated maps; this
 * file checks what the Miyoo package actually ships: the start, the prontera / prt_fild08 / prt_in warp graph,
 * death and respawn across maps, the Tool Dealer's prices, a full save round-trip and 20 travel cycles.
 * Every asset the game would fall back on is named. Run from the folder holding assets/ (build.sh content),
 * under ASan/UBSan. The RNG seed is the engine's fixed 0xC0FFEE (ro_world_new). Exit code = failed checks;
 * 77 = no converted content staged (NOT RUN, not a pass). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "audio.h"
#include "core.h"
#include "npcvm.h"

static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("ok   "); printf(__VA_ARGS__); printf("\n"); } \
    else { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("  (%s:%d)\n", __FILE__, __LINE__); } \
} while (0)

#define DIR "assets/maps"
/* tools/ro_assets.sh's default slice: Prontera, its fields and interiors, and every map a city exit leads to */
static const char *const MAPS[] = { "prontera", "prt_fild08", "prt_in", "prt_fild01", "prt_fild02", "prt_fild03",
                                    "prt_fild04", "prt_fild05", "prt_fild06", "prt_fild07", "izlude", "izlude_in",
                                    "prt_church", "prt_castle", "prt_fild00", "prt_fild09", "prt_monk", "prt_gld",
                                    "prt_maze01", "gef_fild01", "gef_fild02", "mjolnir_09", "mjolnir_10",
                                    "mjolnir_11", "moc_fild01" };
#define N_MAPS 25
/* main.c's new-game start: prontera, rAthena cell 156,191 */
#define START_RA_X 156
#define START_RA_Y 191

static int exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static int n_missing;
/* A file the game can run without (it falls back to a placeholder or silence): named, not failed. */
static void want(const char *kind, const char *path) {
    if (exists(path)) return;
    printf("fallback %-6s %s missing\n", kind, path);
    n_missing++;
}

static int feet_x(const RoWorld *w) { return (int)((RO_PL(w)->pos.x + 24) / RO_TILE); }
static int feet_y(const RoWorld *w) { return (int)((RO_PL(w)->pos.y + 40) / RO_TILE); }

/* index of the warp whose area holds cell (x, y), -1 none */
static int warp_at(const RoWorld *w, int x, int y) {
    for (int i = 0; i < w->map.n_warps; i++) {
        const RoWarp *wp = &w->map.warps[i];
        if (abs(x - wp->x) <= wp->xs && abs(y - wp->y) <= wp->ys) return i;
    }
    return -1;
}

static int warp_to(const RoWorld *w, const char *dest) {
    for (int i = 0; i < w->map.n_warps; i++)
        if (strcmp(w->map.warps[i].dest, dest) == 0) return i;
    return -1;
}

static void idle(RoWorld *w, int n) {
    RoInput in;
    memset(&in, 0, sizeof in);
    for (int i = 0; i < n; i++) ro_tick(w, &in);
}

static void park_monsters(RoWorld *w);

/* Stand on warp i of the current map and let ro_tick take it (the real check_warps path). 1 if the map changed.
 * Monsters are parked: a level-1 player dies within seconds on aggressive maps (prt_maze01), which is not a warp. */
static int take_warp(RoWorld *w, int i) {
    if (i < 0 || i >= w->map.n_warps) return 0;
    const RoWarp wp = w->map.warps[i];
    int gen = w->map_gen;
    if (!ro_world_goto(w, w->map.name, wp.x, wp.y)) return 0;   /* same map: puts the player on the warp cell */
    park_monsters(w);
    gen = w->map_gen;
    for (int t = 0; t < 80 && w->map_gen == gen; t++) idle(w, 1);
    return w->map_gen != gen && strcmp(w->map.name, wp.dest) == 0;
}

/* only the progression fields a warp, death or save must keep */
static int same_progress(const RoPlayer *a, const RoPlayer *b) {
    return a->level == b->level && a->job_level == b->job_level && a->exp == b->exp && a->gold == b->gold &&
           a->str == b->str && a->agi == b->agi && a->vit == b->vit && a->int_ == b->int_ && a->dex == b->dex &&
           a->luk == b->luk && a->status_points == b->status_points &&
           memcmp(a->inv, b->inv, sizeof a->inv) == 0 && memcmp(a->inv_n, b->inv_n, sizeof a->inv_n) == 0;
}

static void park_monsters(RoWorld *w) {
    for (int i = 0; i < w->n_mons; i++) { w->mons[i].state = RO_MON_DEAD; w->mons[i].respawn_cd = 100000; }
}

/* ---- A01: start, map and db selection, asset inventory ---- */
static void start_and_assets(void) {
    CHECK(ro_db_load("assets/db"), "A01 db: assets/db/mobs.rdb + items.rdb load (%d monsters)", ro_mon_count());

    /* Element/race classification must match rAthena db/pre-re/mob_db.yml for the monsters in this slice; Drops
     * is Fire/Plant there and must not fall through to the Neutral/Formless default. */
    {
        int poring = ro_mon_index(1002), drops = ro_mon_index(1113), pupa = ro_mon_index(1008);
        if (poring >= 0)
            CHECK(ro_mon_element(poring) == RO_ELE_WATER && ro_mon_race(poring) == RO_RACE_PLANT,
                  "A02 bestiary: Poring is Water/Plant per mob_db.yml");
        if (pupa >= 0)
            CHECK(ro_mon_element(pupa) == RO_ELE_EARTH && ro_mon_race(pupa) == RO_RACE_INSECT,
                  "A02 bestiary: Pupa is Earth/Insect per mob_db.yml");
        if (drops >= 0)
            CHECK(ro_mon_element(drops) == RO_ELE_FIRE && ro_mon_race(drops) == RO_RACE_PLANT,
                  "A02 bestiary: Drops is Fire/Plant per mob_db.yml");
    }
    CHECK(ro_mon_count() > 0 && ro_item_known(ITEM_POTION) && strcmp(ro_item_def(ITEM_POTION)->name, "Red Potion") == 0,
          "A01 db: Red Potion (501) is known with its client name");

    RoWorld w;
    char path[300];
    snprintf(path, sizeof path, DIR "/%s.rmap", MAPS[0]);
    int ok = ro_world_new(&w, path);
    CHECK(ok && strcmp(w.map.name, "prontera") == 0, "A01 start: the default map is prontera (real content, not playtest.txt)");
    if (ok) {
        int row = ro_row_from_ra(&w, START_RA_Y);
        CHECK(ro_world_goto(&w, "prontera", START_RA_X, row) && abs(feet_x(&w) - START_RA_X) <= 1 && abs(feet_y(&w) - row) <= 1,
              "A01 start: new-game cell %d,%d (ra y %d) is walkable, player at %d,%d", START_RA_X, row, START_RA_Y,
              feet_x(&w), feet_y(&w));
        CHECK(warp_at(&w, feet_x(&w), feet_y(&w)) < 0, "A01 start: the start cell is not inside a warp");
        ro_world_free(&w);
    }

    /* Required files: without them the map does not load or is drawn with placeholder tiles. */
    for (int k = 0; k < N_MAPS; k++) {
        static const char *const ext[] = { ".rmap", ".rinfo", ".rgnd", "_ground.png" };
        int have = 1;
        for (int e = 0; e < 4; e++) {
            snprintf(path, sizeof path, DIR "/%s%s", MAPS[k], ext[e]);
            if (!exists(path)) { printf("missing %s\n", path); have = 0; }
        }
        CHECK(have, "A01 assets: %s has walk grid, info, ground mesh and ground texture", MAPS[k]);
        snprintf(path, sizeof path, DIR "/%s.rmap", MAPS[k]);
        RoWorld m;
        if (!ro_world_new(&m, path)) { CHECK(0, "A01 assets: %s loads", MAPS[k]); continue; }
        if (m.map.bgm[0]) {
            snprintf(path, sizeof path, "assets/bgm/%s", m.map.bgm);
            CHECK(exists(path), "A01 assets: %s BGM %s present", MAPS[k], path);
        }
        long len;
        snprintf(path, sizeof path, DIR "/%s.rdec", MAPS[k]);
        uint8_t *b = (uint8_t *)ro_slurp(path, &len);
        RoDecMeta d;
        int decor_ok = 1;
        if (b && ro_rdec_parse(b, len, RO_MAX_MAP_W * 2, RO_MAX_MAP_H * 2, &d)) {
            for (int i = 0; i < d.n_types; i++) {
                /* same naming as render.c: 8- and 16-view types ship one PNG per view */
                for (int v = 0; v < d.t[i].views; v++) {
                    if (d.t[i].views > 1) snprintf(path, sizeof path, "assets/decor/%s/%d-%d.png", MAPS[k], i, v);
                    else snprintf(path, sizeof path, "assets/decor/%s/%d.png", MAPS[k], i);
                    if (!exists(path)) { printf("  %s decor type %d: %s missing\n", MAPS[k], i, path); decor_ok = 0; }
                }
            }
            ro_rdec_free(&d);
        } else {
            printf("  %s: .rdec does not parse\n", MAPS[k]);
            decor_ok = 0;
        }
        free(b);
        /* Not a fallback: a dropped billboard leaves a hole in the map, and this is how the missing-yaw and
         * dropped-node bugs survived. */
        CHECK(decor_ok, "A01 assets: %s every decor billboard the .rdec names is on disk", MAPS[k]);
        for (int i = 0; i < m.map.n_npcs; i++) {
            /* likewise an NPC whose sprite converted to an empty .rspr is invisible, not a placeholder */
            snprintf(path, sizeof path, "assets/sprites/npc_%s.rspr", m.map.npcs[i].sprite);
            long slen = 0;
            uint8_t *sb = (uint8_t *)ro_slurp(path, &slen);
            RoSprMeta meta;
            int good = sb && ro_rspr_parse(sb, slen, &meta);
            free(sb);
            int frames = 0;
            if (good) {
                for (int a = 0; a < meta.n_actions; a++) frames += meta.a[a].n;
                ro_rspr_free(&meta);
            }
            CHECK(good && frames > 0, "A01 assets: %s npc '%s' (npc_%s) parses with %d frames", MAPS[k],
                  m.map.npcs[i].name, m.map.npcs[i].sprite, frames);
            for (int j = 0; j < m.map.npcs[i].n_shop; j++) {
                snprintf(path, sizeof path, "assets/icons/%d.png", m.map.npcs[i].shop[j]);
                want("icon", path);
            }
        }
        ro_world_free(&m);
    }

    /* Sprites the game always draws (player, drops) and every monster in the db, parsed like render.c does. */
    const char *base[] = { "novice_m_body", "novice_m_head", "drops" };
    int spr_ok = 1;
    for (int i = 0; i < 3 + ro_mon_count(); i++) {
        const char *name = i < 3 ? base[i] : ro_mon_def(i - 3)->sprite;
        long len;
        snprintf(path, sizeof path, "assets/sprites/%s.rspr", name);
        uint8_t *b = (uint8_t *)ro_slurp(path, &len);
        RoSprMeta meta;
        int good = b && ro_rspr_parse(b, len, &meta);
        free(b);
        if (good) ro_rspr_free(&meta);
        snprintf(path, sizeof path, "assets/sprites/%s.png", name);
        if (!good || !exists(path)) { printf("missing or corrupt sprite %s\n", name); spr_ok = 0; }
    }
    CHECK(spr_ok, "A01 assets: player, drop and all %d monster sprites parse (no placeholder sprites)", ro_mon_count());

    for (int i = 0; i < ro_mon_count(); i++)
        for (int j = 0; j < ro_mon_def(i)->n_drops; j++) {
            snprintf(path, sizeof path, "assets/icons/%d.png", ro_mon_def(i)->drops[j].item);
            want("icon", path);
        }
    /* every sound event the core can raise, for every monster */
    for (int kind = 0; kind < RO_SFX_COUNT; kind++)
        for (int mt = 0; mt < ro_mon_count(); mt++) {
            RoSfx e = { kind, mt };
            char name[48];
            ro_audio_sfx_name(&e, name, sizeof name);
            if (!name[0]) continue;
            snprintf(path, sizeof path, "assets/wav/%s.wav", name);
            if (kind < RO_SFX_MON_ATTACK || kind > RO_SFX_MON_DIE) { if (mt == 0) want("wav", path); }
            else want("wav", path);
        }
    /* window chrome and the warp portal sprite: optional (the menu falls back to rectangles, a warp to its
     * glow), but a build that ships them should name every missing piece. */
    static const char *const chrome[] = { "tab_l", "tab_m", "tab_r", "tab_a_l", "tab_a_m", "tab_a_r",
                                          "btn_out_left", "btn_out_mid", "btn_out_right",
                                          "menu_icon/bt_item", "menu_icon/bt_status", "menu_icon/bt_shop" };
    int n_ui = 0;
    for (size_t i = 0; i < sizeof chrome / sizeof chrome[0]; i++) {
        snprintf(path, sizeof path, "assets/ui/%s.png", chrome[i]);
        if (exists(path)) n_ui++;
        else want("ui", path);
    }
    want("warp", "assets/effects/ring_blue.png");
    printf("A01 assets: %d/%d UI chrome pieces staged\n", n_ui, (int)(sizeof chrome / sizeof chrome[0]));
    printf("A01 assets: %d optional file(s) missing (game uses a placeholder or silence for each, named above)\n", n_missing);
}

/* ---- A02: every warp of the three maps ---- */
static void warp_graph(void) {
    char path[300];
    for (int k = 0; k < N_MAPS; k++) {
        RoWorld w;
        snprintf(path, sizeof path, DIR "/%s.rmap", MAPS[k]);
        if (!ro_world_new(&w, path)) { CHECK(0, "A02 %s loads", MAPS[k]); continue; }
        int n = w.map.n_warps, bad = 0, closed = 0;
        for (int i = 0; i < n; i++) {
            RoWarp wp = w.map.warps[i];
            char dest[300];
            snprintf(dest, sizeof dest, DIR "/%s.rmap", wp.dest);
            if (!ro_world_goto(&w, MAPS[k], wp.x, wp.y)) { printf("  %s warp %d: cannot stand on it\n", MAPS[k], i); bad++; continue; }
            if (!exists(dest)) {
                /* A real exit to a map not converted yet: the player stays and is told which map it is. */
                int gen = w.map_gen;
                park_monsters(&w);
                idle(&w, 45);                          /* past the 40-tick arrival guard of the goto above */
                if (w.map_gen != gen || !strstr(w.players[0].msg, "not converted yet")) {
                    printf("  %s warp %d -> %s: unconverted map not reported\n", MAPS[k], i, wp.dest);
                    bad++;
                }
                closed++;
            } else if (!take_warp(&w, i)) { printf("  %s warp %d -> %s: not taken\n", MAPS[k], i, wp.dest); bad++; }
            else {
                int fx = feet_x(&w), fy = feet_y(&w), loop = warp_at(&w, fx, fy);
                int want_y = wp.dy_ra ? w.map.h - 1 - wp.dy : wp.dy;
                if (loop >= 0) { printf("  %s warp %d -> %s %d,%d lands inside warp %d (loop)\n", MAPS[k], i, wp.dest, fx, fy, loop); bad++; }
                if (abs(fx - wp.dx) > 2 || abs(fy - want_y) > 2) {
                    printf("  %s warp %d -> %s: arrived %d,%d, wanted %d,%d\n", MAPS[k], i, wp.dest, fx, fy, wp.dx, want_y);
                    bad++;
                }
                int gen = w.map_gen;
                park_monsters(&w);
                idle(&w, 120);                         /* 3 s standing still: no re-warp */
                if (w.map_gen != gen) { printf("  %s warp %d -> %s: re-warped while standing\n", MAPS[k], i, wp.dest); bad++; }
            }
            ro_world_free(&w);
            if (!ro_world_new(&w, path)) { bad++; break; }
        }
        CHECK(bad == 0, "A02 %s: all %d warps lead to a walkable cell near their target, no loop while standing 3 s; "
              "%d lead to maps not converted yet and say so", MAPS[k], n, closed);
        ro_world_free(&w);
    }
}

/* ---- A02 / A03 / A06: walk town -> field -> town -> interior, die in the field, save and reload ---- */
static void travel_death_save(void) {
    RoWorld w, w2;
    if (!ro_world_new(&w, DIR "/prontera.rmap")) { CHECK(0, "A02 prontera loads"); return; }
    RoPlayer *p = &w.players[0];
    p->gold = 4321; p->exp = 5; p->status_points = 7; p->str = 12;
    ro_inv_add(p, ITEM_POTION, 3);
    ro_inv_add(p, 909, 2);
    RoPlayer before = *p;

    /* walk south out of the gate: real input, not a teleport */
    int gate = warp_to(&w, "prt_fild08");
    RoWarp g = w.map.warps[gate];
    CHECK(gate >= 0 && ro_world_goto(&w, "prontera", g.x, g.y - g.ys - 4), "A02 stand 4 cells north of the south gate");
    RoInput in;
    memset(&in, 0, sizeof in);
    in.down = 1;
    for (int t = 0; t < 200 && strcmp(w.map.name, "prontera") == 0; t++) ro_tick(&w, &in);
    CHECK(strcmp(w.map.name, "prt_fild08") == 0 && w.n_mons > 0, "A02 walking south enters prt_fild08 (%d monsters)", w.n_mons);
    in.down = 0;
    ro_tick(&w, &in);
    CHECK(same_progress(p, &before), "A02 level, zeny, stats and inventory unchanged by the warp");

    /* A06 on the field: save, reload with a different map path, compare everything the save contract lists */
    park_monsters(&w);
    CHECK(ro_save(&w, "ct_save.dat"), "A06 save on prt_fild08");
    CHECK(ro_load(&w2, "ct_save.dat", DIR "/prontera.rmap"), "A06 reload (map path prontera: the save names its map)");
    CHECK(strcmp(w2.map.name, "prt_fild08") == 0 && w2.players[0].pos.x == p->pos.x && w2.players[0].pos.y == p->pos.y &&
              w2.players[0].facing == p->facing,
          "A06 map, position and facing survive (%s %.0f,%.0f)", w2.map.name, w2.players[0].pos.x, w2.players[0].pos.y);
    CHECK(same_progress(&w2.players[0], p) && w2.players[0].hp == p->hp && w2.players[0].sp == p->sp && w2.kills == w.kills,
          "A06 level/EXP, zeny, stats, status points, item ids/counts, HP/SP and kills survive");
    CHECK(strcmp(w2.save_map, w.save_map) == 0 && w2.save_x == w.save_x && w2.save_y == w.save_y,
          "A06 respawn point survives (%s %d,%d)", w2.save_map, w2.save_x, w2.save_y);
    CHECK(w2.n_mons == w.n_mons, "A06 monster table matches the map (%d)", w2.n_mons);
    ro_world_free(&w2);

    /* A03: die in the field, respawn in town; nothing lost, no stale target */
    {
        RoWorld pr;                                  /* the new-game respawn point, as main.c sets it */
        CHECK(ro_world_new(&pr, DIR "/prontera.rmap"), "A03 prontera loads for the respawn point");
        snprintf(w.save_map, sizeof w.save_map, "prontera");
        w.save_x = START_RA_X; w.save_y = ro_row_from_ra(&pr, START_RA_Y);
        ro_world_free(&pr);
    }
    RoMonster *m = &w.mons[0];
    m->state = RO_MON_CHASE; m->pos = w.players[0].pos; m->pos.x += 30; m->hp = m->max_hp;
    m->atk_min = m->atk_max = 999; m->attack_cd = 0;
    p->hp = 1;
    RoPlayer pre = *p;
    int gen = w.map_gen;
    for (int t = 0; t < 400 && w.map_gen == gen; t++) idle(&w, 1);
    CHECK(strcmp(w.map.name, "prontera") == 0 && strncmp(p->msg, "You died", 8) == 0,
          "A03 death in prt_fild08 respawns in prontera (\"%s\")", p->msg);
    CHECK(abs(feet_x(&w) - w.save_x) <= 1 && abs(feet_y(&w) - w.save_y) <= 1, "A03 at the respawn point %d,%d", w.save_x, w.save_y);
    CHECK(p->hp == p->max_hp && same_progress(p, &pre), "A03 HP refilled; level, EXP, zeny and inventory kept (no death penalty)");
    CHECK(w.n_mons == w.map.n_mons, "A03 respawn uses the destination spawn table (%d monsters)", w.n_mons);
    /* Prontera can have its own monsters. Keep them clear of the test attack. */
    for (int i = 0; i < w.n_mons; i++) {
        CHECK(w.mons[i].type == w.map.mon_type[i], "A03 destination monster %d matches its spawn", i);
        w.mons[i].pos.x = p->pos.x + 256;
    }
    in.attack = 1;
    ro_tick(&w, &in);
    in.attack = 0;
    CHECK(strcmp(p->msg, "Nothing to attack nearby.") == 0, "A03 after respawn no target from the old map");

    /* into the Tool Dealer's building and back */
    int door = -1;
    for (int i = 0; i < w.map.n_warps; i++)
        if (strcmp(w.map.warps[i].dest, "prt_in") == 0 && w.map.warps[i].dx == 131) door = i;
    CHECK(take_warp(&w, door), "A02 prontera -> prt_in (Tool Dealer building)");
    int dealer = -1;
    for (int i = 0; i < w.map.n_npcs; i++)
        if (strcmp(w.map.npcs[i].name, "Tool Dealer") == 0) dealer = i;
    CHECK(dealer >= 0, "A04 Tool Dealer is in prt_in");
    int back = warp_at(&w, feet_x(&w) + 4, feet_y(&w));
    if (back < 0) back = warp_to(&w, "prontera");
    CHECK(take_warp(&w, back) && strcmp(w.map.name, "prontera") == 0, "A02 prt_in -> prontera");
    ro_world_free(&w);
}

/* ---- A04: Tool Dealer transactions with the real prices ---- */
static void shop(void) {
    RoWorld w;
    if (!ro_world_new(&w, DIR "/prt_in.rmap")) { CHECK(0, "A04 prt_in loads"); return; }
    RoPlayer *p = &w.players[0];
    int d = -1;
    for (int i = 0; i < w.map.n_npcs; i++) if (strcmp(w.map.npcs[i].name, "Tool Dealer") == 0) d = i;
    if (d < 0) { CHECK(0, "A04 Tool Dealer present"); ro_world_free(&w); return; }
    const RoNpc *np = &w.map.npcs[d];
    CHECK(ro_world_goto(&w, "prt_in", np->x, np->y + 1) && ro_npc_near(&w) == d, "A04 next to the Tool Dealer");
    int sells_red = 0;
    for (int j = 0; j < np->n_shop; j++) sells_red |= np->shop[j] == ITEM_POTION;
    int price = ro_item_def(ITEM_POTION)->price;
    CHECK(sells_red && price == 50 && ro_sell_price(ITEM_POTION) == 25, "A04 Red Potion sold here, buy 50 z, sell 25 z");

    p->gold = 1000;
    int red0 = ro_inv_count(p, ITEM_POTION);
    CHECK(ro_shop_buy(&w, ITEM_POTION, 3) && p->gold == 850 && ro_inv_count(p, ITEM_POTION) == red0 + 3,
          "A04 buy 3 Red Potion: 1000 -> %d zeny, count %d -> %d", p->gold, red0, ro_inv_count(p, ITEM_POTION));
    int yel = ro_item_def(ITEM_POTION_HIGH)->price;
    CHECK(!ro_shop_buy(&w, ITEM_POTION_HIGH, 850 / yel + 1) && p->gold == 850 && ro_inv_count(p, ITEM_POTION_HIGH) == 0,
          "A04 too little zeny for %d Yellow Potion: refused, no charge", 850 / yel + 1);

    /* full inventory: 24 distinct items, then a new kind is refused without charge; a stacking buy still works */
    for (int i = 0; i < RO_MAX_INV; i++) { p->inv[i] = 0; p->inv_n[i] = 0; }
    ro_inv_add(p, ITEM_POTION, 1);
    int filled = 1;
    for (int k = 0; k < w.map.n_npcs && filled < RO_MAX_INV; k++)
        for (int j = 0; j < w.map.npcs[k].n_shop && filled < RO_MAX_INV; j++) {
            int id = w.map.npcs[k].shop[j];
            if (id != ITEM_POTION_WHITE && ro_inv_count(p, id) == 0 && ro_inv_add(p, id, 1)) filled++;
        }
    CHECK(filled == RO_MAX_INV, "A04 inventory filled with %d distinct items", filled);
    p->gold = 100000;
    CHECK(!ro_shop_buy(&w, ITEM_POTION_WHITE, 1) && p->gold == 100000 && ro_inv_count(p, ITEM_POTION_WHITE) == 0 &&
              strcmp(p->msg, "Inventory full.") == 0,
          "A04 full inventory: new item refused, no charge (\"%s\")", p->msg);
    CHECK(ro_shop_buy(&w, ITEM_POTION, 2) && p->gold == 100000 - 2 * price, "A04 full inventory: stacking buy still works");
    p->inv_n[0] = RO_MAX_STACK;
    CHECK(!ro_shop_buy(&w, ITEM_POTION, 1) && p->gold == 100000 - 2 * price && ro_inv_count(p, ITEM_POTION) == RO_MAX_STACK,
          "A04 stack at %d: refused, no charge, no extra item", RO_MAX_STACK);

    p->inv_n[0] = 3;
    int g0 = p->gold;
    CHECK(ro_shop_sell(&w, ITEM_POTION, 2) && p->gold == g0 + 2 * ro_sell_price(ITEM_POTION) && ro_inv_count(p, ITEM_POTION) == 1,
          "A04 sell 2 Red Potion: +%d zeny exactly, count 3 -> 1", p->gold - g0);
    CHECK(!ro_shop_sell(&w, ITEM_POTION, 2) && p->gold == g0 + 2 * ro_sell_price(ITEM_POTION) && ro_inv_count(p, ITEM_POTION) == 1,
          "A04 selling more than owned: refused, nothing changes");

    const RoItemDef *rd = ro_item_def(ITEM_POTION);
    p->hp = 1;
    CHECK(ro_use_item(&w, ITEM_POTION) && ro_inv_count(p, ITEM_POTION) == 0 && p->hp > 1 &&
              p->hp <= 1 + rd->hp_max + rd->hp_max / 2,
          "A04 using the last Red Potion while injured: HP 1 -> %d, count 1 -> 0", p->hp);
    ro_world_free(&w);
}

/* ---- A08: 20 cycles town -> field -> town -> interior -> town through the real warps ---- */
static void cycles(void) {
    RoWorld w;
    if (!ro_world_new(&w, DIR "/prontera.rmap")) { CHECK(0, "A08 prontera loads"); return; }
    w.players[0].gold = 777;
    ro_inv_add(&w.players[0], ITEM_POTION, 5);
    RoPlayer before = w.players[0];
    int ok = 1, n = 0, gen0 = w.map_gen;
    for (int c = 0; c < 20 && ok; c++) {
        const char *route[4] = { "prt_fild08", "prontera", "prt_in", "prontera" };
        for (int s = 0; s < 4 && ok; s++) {
            int i = warp_to(&w, route[s]);
            if (!take_warp(&w, i)) { printf("  cycle %d step %d: no warp to %s from %s\n", c, s, route[s], w.map.name); ok = 0; }
            else n++;
            if (w.n_mons > RO_MAX_MONSTERS || w.n_items > RO_MAX_GROUND_ITEMS) ok = 0;
        }
    }
    CHECK(ok && n == 80, "A08 20 cycles prontera -> prt_fild08 -> prontera -> prt_in -> prontera (%d warps)", n);
    CHECK(w.map_gen - gen0 == 160, "A08 map_gen +2 per step (placement on the warp + the warp: renderer/audio reload), %d", w.map_gen - gen0);
    w.players[0].pos = before.pos;
    CHECK(same_progress(&w.players[0], &before), "A08 progression unchanged after 80 warps");
    ro_world_free(&w);
}

/* Placement: what the client's own data says stands where. Two real bugs survived every other check in this
 * file, so they are pinned here instead of by eye: decor whose foot anchor fell outside its own bitmap made
 * ro_rdec_parse reject the whole map (Prontera drew 0 of its 165 types / 1302 placements while every other check
 * stayed green), and NPC sprites that were missing or had no frames drew a placeholder nobody noticed. */
static void placement(void) {
    char path[300];
    long len;
    /* the warp effect (EF_WARPZONE2) is built from the client's ring_blue texture; without it the renderer draws
     * generated rings instead */
    snprintf(path, sizeof path, "assets/effects/ring_blue.png");
    CHECK(exists(path), "B01 warp: the client's ring_blue effect texture is staged (tools/ro_assets.sh)");

    for (int k = 0; k < N_MAPS; k++) {
        RoWorld w;
        snprintf(path, sizeof path, DIR "/%s.rmap", MAPS[k]);
        if (!ro_world_new(&w, path)) { CHECK(0, "B01 placement: %s loads", MAPS[k]); continue; }

        /* Bounded by the map itself, exactly as the renderer loads it (load_decor passes the ground size): a
         * placement outside the map, or a foot anchor outside its bitmap, makes the parser reject the file. */
        snprintf(path, sizeof path, DIR "/%s.rdec", MAPS[k]);
        uint8_t *b = (uint8_t *)ro_slurp(path, &len);
        RoDecMeta d;
        int parsed = b && ro_rdec_parse(b, len, w.map.w, w.map.h, &d);
        CHECK(parsed, "B01 decor: %s.rdec parses inside the %dx%d map (placements and anchors in range)", MAPS[k], w.map.w,
              w.map.h);
        if (parsed) {
            int dead = 0;
            for (int t = 0; t < d.n_types; t++)
                if (!d.t[t].w || !d.t[t].h) dead++;
            CHECK(d.n_types > 0 && d.n_inst > 0 && dead == 0, "B01 decor: %s has %d types / %d placements, %d empty bitmaps",
                  MAPS[k], d.n_types, d.n_inst, dead);
            ro_rdec_free(&d);
        }
        free(b);

        /* NPCs: a drawable sprite, a cell inside the map, and a walkable cell within the talk range ro_npc_near
         * uses (|dx|,|dy| <= 2) so nothing can be stranded behind walls or left invisible. */
        int spriteless = 0, outside = 0, stranded = 0, bad_anchor = 0, blocked_foot = 0;
        for (int i = 0; i < w.map.n_npcs; i++) {
            const RoNpc *n = &w.map.npcs[i];
            snprintf(path, sizeof path, "assets/sprites/npc_%s.rspr", n->sprite);
            uint8_t *sb = (uint8_t *)ro_slurp(path, &len);
            RoSprMeta s;
            int ok = sb && ro_rspr_parse(sb, len, &s);
            if (!ok || s.n_actions < 1 || s.a[0].n < 1) spriteless++;
            if (ok) {
                /* The .act feet origin (ox, oy) is the ground point draw_frame uses. It has to land inside the
                 * frame the atlas cuts, or the sprite floats above or sinks into its cell. */
                for (int fr = 0; fr < s.a[0].n; fr++) {
                    const RoSprFrame *f = &s.a[0].f[fr];
                    if (f->ox < 0 || f->oy < 0 || f->ox > f->w || f->oy > f->h) bad_anchor++;
                }
                ro_rspr_free(&s);
            }
            free(sb);
            if (n->x < 0 || n->y < 0 || n->x >= w.map.w || n->y >= w.map.h) { outside++; continue; }
            if (!ro_map_walkable(&w, n->x, n->y)) blocked_foot++;
            int reach = 0;
            for (int dy = -2; dy <= 2 && !reach; dy++)
                for (int dx = -2; dx <= 2 && !reach; dx++)
                    if (ro_map_walkable(&w, n->x + dx, n->y + dy)) reach = 1;
            if (!reach) stranded++;
        }
        CHECK(spriteless == 0, "B01 npc: %s draws a sprite with frames for all %d NPCs (%d without)", MAPS[k], w.map.n_npcs,
              spriteless);
        CHECK(outside == 0 && stranded == 0, "B01 npc: %s NPC cells inside the map and reachable (%d outside, %d stranded)",
              MAPS[k], outside, stranded);
        CHECK(bad_anchor == 0, "B01 npc: %s every .act frame puts its feet origin inside the frame (%d out of range)",
              MAPS[k], bad_anchor);
        CHECK(blocked_foot == 0, "B01 npc: %s every NPC stands on a walkable foot cell (%d blocked)", MAPS[k], blocked_foot);
        ro_world_free(&w);
    }
}

/* N01: every script NPC of every map, talked to with the first choice (then the second, ...) until its script ends.
 * Nothing may crash (ASan) or hang; a command the VM lacks has to show up as a named stop, never as silence. The
 * player is restored after each NPC so one script's warp, items or job change does not steer the next. */
static void npc_scripts(void) {
    char path[300];
    int total = 0, finished = 0, gaps = 0, stuck = 0, maps_with = 0;
    for (int k = 0; k < N_MAPS; k++) {
        snprintf(path, sizeof path, DIR "/%s.rnpc", MAPS[k]);
        if (!exists(path)) { CHECK(0, "N01 scripts: %s.rnpc staged (tools/ro_npc.py)", MAPS[k]); continue; }
        RoNpcVm *probe = ro_vm_new();
        int readable = probe && ro_vm_load(probe, path);
        ro_vm_free(probe);
        CHECK(readable, "N01 scripts: %s bytecode accepted by the runtime loader", MAPS[k]);
        if (!readable) continue;
        static RoWorld w;
        snprintf(path, sizeof path, DIR "/%s.rmap", MAPS[k]);
        if (!ro_world_new(&w, path)) { CHECK(0, "N01 scripts: %s loads", MAPS[k]); continue; }
        int n = ro_vm_npc_count(w.vm);
        maps_with += n > 0;
        RoPlayer start = w.players[0];
        int start_x = w.map.spawn_x, start_y = w.map.spawn_y;
        for (int i = 0; i < n; i++) {
            ro_vm_start(&w, i, RO_EV_CLICK);
            total++;
            /* Track menu visits per distinct menu prompt so nested while(1) menus (Bartender#pront,
             * Monster Encyclopedia, PrtGuide) cycle through 1..c independently without modulo resonance,
             * while genuine no-exit loops still hit the wait cap and fail as stuck. */
            unsigned menu_sig[16];
            int menu_pick[16], n_menus = 0;
            int waits = 0, gap = 0;
            while (ro_vm_state(w.vm) != RO_VM_IDLE && waits < 300) {
                for (int l = 0; l < ro_vm_lines(w.vm); l++) gap |= strstr(ro_vm_line(w.vm, l), "[not implemented yet:") != NULL;
                int c = ro_vm_choices(w.vm);
                int pick = 0;
                if (c > 0) {
                    unsigned h = (unsigned)c * 2654435761u;
                    for (int ci = 0; ci < c; ci++)
                        for (const char *s = ro_vm_choice(w.vm, ci); *s; s++) h = h * 31u + (unsigned char)*s;
                    int slot = -1;
                    for (int m = 0; m < n_menus; m++) if (menu_sig[m] == h) { slot = m; break; }
                    if (slot < 0) {
                        slot = n_menus < 16 ? n_menus++ : 15;
                        menu_sig[slot] = h;
                        menu_pick[slot] = 0;
                    }
                    pick = 1 + (menu_pick[slot]++) % c;
                }
                ro_vm_resume(&w, pick);
                waits++;
            }
            if (ro_vm_state(w.vm) != RO_VM_IDLE) { stuck++; ro_vm_abort(w.vm); printf("     stuck: %s %s\n", MAPS[k],
                                                                                    ro_vm_npc(w.vm, i) ? ro_vm_npc(w.vm, i)->name : "?"); }
            else if (gap) gaps++;
            else finished++;
            if (strcmp(w.map.name, MAPS[k]) != 0) ro_world_goto(&w, MAPS[k], start_x, start_y);
            n = ro_vm_npc_count(w.vm);
            w.players[0] = start;
        }
        ro_world_free(&w);
    }
    CHECK(stuck == 0, "N01 scripts: all %d script NPCs on %d maps reach their end (%d ran to the end, %d stopped at a named "
          "missing command, %d stuck)", total, maps_with, finished, gaps, stuck);
    CHECK(total > 0, "N01 scripts: the converted maps carry script NPCs");
}

int main(void) {
    if (!exists(DIR "/prontera.rmap") || !exists("assets/db/mobs.rdb")) {
        printf("content: no converted maps/db in assets/ (run ./build.sh assets with data/conv): NOT RUN\n");
        return 77;
    }
    start_and_assets();
    placement();
    npc_scripts();
    warp_graph();
    travel_death_save();
    shop();
    cycles();
    remove("ct_save.dat");
    printf("%s: %d/%d content checks passed\n", fails ? "CONTENT TEST FAILED" : "ALL CONTENT CHECKS PASSED", checks - fails, checks);
    return fails;
}
