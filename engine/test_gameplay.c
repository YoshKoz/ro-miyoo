/* Gameplay tests: natural regeneration, Bash, level-up stat growth. Run under ASan/UBSan (build.sh test). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); fails++; } \
} while (0)

static const char *MAP = "gp_map.txt";

static void write_map(void) {
    FILE *f = fopen(MAP, "w");
    if (!f) { perror(MAP); exit(2); }
    /* player next to one Fabre (200 hp, def 5): survives several hits so Bash vs normal can be compared */
    fputs("12 5\n############\n#..........#\n#.P3.......#\n#..........#\n############\n", f);
    fclose(f);
}

static void ticks(RoWorld *w, int n, const RoInput *in) { for (int i = 0; i < n; i++) ro_tick(w, in); }

/* ---- evidence trace ---- */

/* Reads <path> back into buf and returns its length; 0 when the file cannot be read. */
static size_t slurp(const char *path, char *buf, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t got = fread(buf, 1, n - 1, f);
    fclose(f);
    buf[got] = 0;
    return got;
}

static void trace_tests(void) {
    const char *TR = "gp_trace.jsonl";
    char buf[4096];
    write_map();                                    /* rules_tests() removes the map it was given */
    memset(buf, 0, sizeof buf);
    CHECK(!ro_trace_open(NULL), "trace: no path opens nothing");
    CHECK(ro_trace_open(TR), "trace: opens the evidence file");
    RoWorld w;
    if (!ro_world_new(&w, MAP)) { CHECK(0, "trace: world"); return; }
    w.n_mons = 0;
    ro_trace_yaw(3);
    ro_msg(&w, "Bought %d %s for %d zeny.", 2, "Red Potion", 24);
    ro_trace_mark(&w, "quote", "a\"b\\c");        /* JSON escaping, not a broken line */
    ro_trace_close();
    CHECK(slurp(TR, buf, sizeof buf) > 0, "trace: writes the file on close");
    CHECK(strstr(buf, "\"kind\":\"event\"") && strstr(buf, "Bought 2 Red Potion for 24 zeny."),
          "trace: a ro_msg event becomes a JSON line");
    CHECK(strstr(buf, "\"map\":\"gp_map\"") != NULL, "trace: every line carries the map");
    CHECK(strstr(buf, "\"yaw\":3"), "trace: the camera step is recorded");
    CHECK(strstr(buf, "a\\\"b\\\\c"), "trace: quotes and backslashes are escaped");
    {
        int lines = 0;
        for (const char *p = buf; *p; p++) lines += *p == '\n';
        CHECK(lines == 2, "trace: one line per event, no split records");
    }
    ro_trace_mark(&w, "event", "after close");      /* the file must not grow after close */
    slurp(TR, buf, sizeof buf);
    CHECK(strstr(buf, "after close") == NULL, "trace: closed trace drops later events");
    ro_world_free(&w);
    remove(TR);
}


/* ---- pathfinding ---- */

/* rows of text -> map file; '#' wall, 't' tree (both unwalkable), '.' grass, P spawn, 1 Poring */
static void write_rows(const char *path, int w, int h, const char *const *rows) {
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(2); }
    fprintf(f, "%d %d\n", w, h);
    for (int y = 0; y < h; y++) fprintf(f, "%s\n", rows[y]);
    fclose(f);
}

static void path_tests(void) {
    const char *PM = "gp_path.txt";
    /* a vertical wall at x=6 with a single gap at y=7 */
    const char *rows[9] = {
        "##############",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#............#",
        "##############",
    };
    write_rows(PM, 14, 9, rows);
    RoWorld w;
    if (!ro_world_new(&w, PM)) exit(2);
    int nx = -1, ny = -1;

    CHECK(!ro_path_next(&w, 3, 3, 3, 3, &nx, &ny), "path: start == goal gives no step");
    CHECK(ro_path_next(&w, 3, 3, 5, 3, &nx, &ny) && nx == 4 && ny == 3, "path: open ground steps straight at the goal");
    CHECK(ro_path_next(&w, 5, 3, 8, 3, &nx, &ny) && ny > 3, "path: wall in the way, first step heads for the gap");
    CHECK(!(nx == 6 && ny == 3), "path: never steps into the wall");
    CHECK(!ro_path_next(&w, 3, 3, 6, 3, &nx, &ny), "path: goal inside the wall gives no path");

    /* walk a full path and check it arrives in a sane number of steps and never crosses the wall */
    int cx = 5, cy = 3, steps = 0, crossed = 0;
    while (!(cx == 8 && cy == 3) && steps < 40 && ro_path_next(&w, cx, cy, 8, 3, &nx, &ny)) {
        if (!ro_map_walkable(&w, nx, ny)) crossed = 1;
        cx = nx; cy = ny; steps++;
    }
    CHECK(cx == 8 && cy == 3, "path: reaches the goal tile around the wall");
    CHECK(steps <= 12 && !crossed, "path: route is short and only uses walkable tiles");
    ro_world_free(&w);

    /* a goal farther than RO_PATH_R tiles is outside the search window */
    const char *far[3] = {
        "################################",
        "#..............................#",
        "################################",
    };
    write_rows(PM, 32, 3, far);
    if (!ro_world_new(&w, PM)) exit(2);
    CHECK(!ro_path_next(&w, 2, 1, 2 + RO_PATH_R + 1, 1, &nx, &ny), "path: goal outside the search window gives no path");
    CHECK(ro_path_next(&w, 2, 1, 2 + RO_PATH_R, 1, &nx, &ny) && nx == 3, "path: goal on the window edge is still found");
    ro_world_free(&w);

    /* a goal sealed in by walls on every side */
    const char *sealed[5] = { "#######", "#.#...#", "###...#", "#.....#", "#######" };
    write_rows(PM, 7, 5, sealed);
    if (!ro_world_new(&w, PM)) exit(2);
    CHECK(!ro_path_next(&w, 4, 3, 1, 1, &nx, &ny), "path: sealed-off goal gives no path");
    ro_world_free(&w);

    /* two diagonal walls: the path may not squeeze between them */
    const char *diag[5] = { "#####", "#.#.#", "##.##", "#.#.#", "#####" };
    write_rows(PM, 5, 5, diag);
    if (!ro_world_new(&w, PM)) exit(2);
    CHECK(!ro_path_next(&w, 1, 1, 3, 3, &nx, &ny), "path: no diagonal squeeze between two blocked corners");
    ro_world_free(&w);

    /* a Poring chases the player around the wall and reaches attack range */
    const char *chase[9] = {
        "##############",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#.....#......#",
        "#............#",
        "##############",
    };
    /* player at (5,3), Poring at (7,3): 96 px apart, inside aggro range, wall between */
    write_rows(PM, 14, 9, chase);
    if (!ro_world_new(&w, PM)) exit(2);
    w.n_mons = 1;
    w.mons[0].type = MON_PORING;
    w.mons[0].state = RO_MON_IDLE;
    w.mons[0].hp = w.mons[0].max_hp = 100000;
    w.mons[0].atk_min = w.mons[0].atk_max = 0;
    w.mons[0].pos.x = 7 * RO_TILE;
    w.mons[0].pos.y = 3 * RO_TILE - 12;
    w.player.pos.x = 5 * RO_TILE;
    w.player.pos.y = 3 * RO_TILE - 12;
    w.player.hp = w.player.max_hp = 1000000;
    RoInput none; memset(&none, 0, sizeof none);
    for (int t = 0; t < 200; t++) ro_tick(&w, &none);
    CHECK(w.mons[0].state == RO_MON_IDLE, "ai: a passive Poring (Ai 02, no Aggressive bit) does not start a fight");
    w.mons[0].pos.x = 7 * RO_TILE;
    w.mons[0].pos.y = 3 * RO_TILE - 12;
    w.mons[0].state = RO_MON_CHASE;                 /* as after being hit (ro_player_hit) */
    int reached = -1;
    for (int t = 0; t < 600; t++) {
        ro_tick(&w, &none);
        if (w.mons[0].state == RO_MON_ATTACK) { reached = t; break; }
    }
    CHECK(reached >= 0, "chase: a monster behind a wall finds the gap and reaches the player");
    ro_world_free(&w);
    remove(PM);
}

/* ---- rAthena pre-renewal rules (values worked out by hand from the cited sources) ---- */
static void sfx_tests(void) {
    write_map();
    RoWorld w;
    if (!ro_world_new(&w, MAP)) exit(2);
    w.n_mons = 1;
    w.mons[0].type = MON_PORING; w.mons[0].state = RO_MON_IDLE;
    w.mons[0].hp = w.mons[0].max_hp = 1; w.mons[0].agi = 0; w.mons[0].mlevel = 0;
    w.mons[0].pos.x = w.player.pos.x + 20; w.mons[0].pos.y = w.player.pos.y;
    w.player.hit = 500;                                     /* never miss */
    RoInput a; memset(&a, 0, sizeof a); a.attack = 1;
    w.n_sfx = 0;
    ro_tick(&w, &a);
    int swing = 0, hit = 0, die = 0;
    for (int i = 0; i < w.n_sfx; i++) {
        swing += w.sfx[i].kind == RO_SFX_SWING;
        hit += w.sfx[i].kind == RO_SFX_HIT;
        die += w.sfx[i].kind == RO_SFX_MON_DIE && w.sfx[i].mon_type == MON_PORING;
    }
    CHECK(swing == 1 && hit == 1 && die == 1, "sfx: a killing blow raises swing, hit and the Poring's death sound");
    w.n_sfx = 0;
    for (int i = 0; i < 100; i++) { RoInput none; memset(&none, 0, sizeof none); ro_tick(&w, &none); }
    for (int i = 0; i < RO_MAX_SFX + 5; i++) { ro_inv_add(&w.player, ITEM_POTION, 1); ro_use_item(&w, ITEM_POTION); }
    CHECK(w.n_sfx == RO_MAX_SFX, "sfx: the queue is bounded (extra events dropped)");
    ro_world_free(&w);
}

static void status_point_tests(void) {
    CHECK(ro_stat_cost(1) == 2 && ro_stat_cost(10) == 2 && ro_stat_cost(11) == 3 && ro_stat_cost(98) == 11,
          "stat cost: 1 + (value + 9) / 10 -> 2 at 1..10, 3 at 11, 11 at 98");
    CHECK(ro_status_points_gain(2) == 3 && ro_status_points_gain(6) == 4 && ro_status_points_gain(11) == 5 &&
              ro_status_points_gain(99) == 22,
          "status points per level match statpoint.yml (3, 4, 5 .. 22)");
    RoPlayer p;
    memset(&p, 0, sizeof p);
    p.level = 1; p.str = p.agi = p.vit = p.int_ = p.dex = p.luk = 10;
    p.status_points = 5;
    CHECK(ro_raise_stat(&p, 0) && p.str == 11 && p.status_points == 3, "raise STR 10 -> 11 costs 2");
    CHECK(ro_raise_stat(&p, 0) && p.str == 12 && p.status_points == 0, "raise STR 11 -> 12 costs 3");
    CHECK(!ro_raise_stat(&p, 0) && p.str == 12, "no points left: refused");
    p.status_points = 99; p.luk = 99;
    CHECK(!ro_raise_stat(&p, 5) && p.luk == 99, "stats cap at 99");
    CHECK(!ro_raise_stat(&p, 6), "unknown stat index refused");
}


static void rules_tests(void) {
    CHECK(ro_exp_next(1) == 9 && ro_exp_next(2) == 16 && ro_exp_next(4) == 36 && ro_exp_next(5) == 77,
          "exp: first levels match job_exp.yml (9, 16, 36, 77)");
    CHECK(ro_exp_next(99) == 99999999 && ro_exp_next(500) == 99999999 && ro_exp_next(0) == 9,
          "exp: clamped to levels 1..99");

    RoPlayer p;
    memset(&p, 0, sizeof p);
    p.level = 1; p.str = p.agi = p.vit = p.int_ = p.dex = p.luk = 1;
    p.hp = p.sp = 1;
    ro_recalc_stats(&p);
    CHECK(p.max_hp == 40 && p.max_sp == 11, "stats: level 1, all 1s -> HP 40, SP 11 (35+5, 10+1, +1%)");
    CHECK(p.atk == 1 && p.def == 1 && p.hit == 2 && p.flee == 2, "stats: batk 1, soft DEF 1, hit 2, flee 2");
    CHECK(p.cri == 13 && p.flee2 == 11, "stats: crit 1.3%, perfect flee 1.1%");

    p.level = 1; p.str = p.agi = p.vit = p.int_ = p.dex = p.luk = 10;
    ro_recalc_stats(&p);
    CHECK(p.max_hp == 44 && p.max_sp == 12, "stats: all 10s -> HP 44, SP 12");
    CHECK(p.atk == 15, "stats: batk = 10 + (10/10)^2 + 10/5 + 10/5 = 15");
    CHECK(p.hit == 11 && p.flee == 11 && p.cri == 43 && p.flee2 == 20, "stats: hit/flee 11, crit 4.3%, perfect flee 2%");

    p.level = 50; p.vit = 30;
    ro_recalc_stats(&p);
    CHECK(p.max_hp == 370, "stats: level 50, VIT 30 -> (35+250)*1.3 = 370");

    /* a Novice with all-10 stats and the starter knife against a Poring (Def 0, VIT 1, Luk 30, Agi 1):
     * weapon 10..16 + batk 15 - vit_def 1 = 24..30; Luk 30*2 = 60 > crit 43, so no crit ever;
     * hit rate 80 + 11 - (1+1) = 89% */
    write_map();
    RoWorld w;
    if (!ro_world_new(&w, MAP)) exit(2);
    w.n_mons = 1;
    memset(&w.mons[0], 0, sizeof w.mons[0]);
    w.map.mon_type[0] = MON_PORING;
    w.mons[0].type = MON_PORING;
    {
        const RoMonDef *d = ro_mon_def(MON_PORING);
        w.mons[0].hp = w.mons[0].max_hp = 1000000;
        w.mons[0].atk_min = d->atk_min; w.mons[0].atk_max = d->atk_max;
        w.mons[0].def = d->def; w.mons[0].agi = d->agi; w.mons[0].vit = d->vit;
        w.mons[0].dex = d->dex; w.mons[0].luk = d->luk; w.mons[0].mlevel = d->level;
    }
    w.player.hp = w.player.max_hp = 100000000;
    RoInput atk, none;
    memset(&atk, 0, sizeof atk); memset(&none, 0, sizeof none);
    atk.attack = 1;
    int misses = 0, dmin = 1 << 30, dmax = 0, n = 800;
    for (int i = 0; i < n; i++) {
        w.mons[0].pos.x = w.player.pos.x + 20;
        w.mons[0].pos.y = w.player.pos.y;
        w.mons[0].state = RO_MON_IDLE;
        w.mons[0].attack_cd = 1000;                    /* keep the Poring from fighting back here */
        w.player.attack_cd = 0;
        int before = w.mons[0].hp;
        ticks(&w, 1, &atk);
        int d = before - w.mons[0].hp;
        if (d > 0) { if (d < dmin) dmin = d; if (d > dmax) dmax = d; } else misses++;
        ticks(&w, 3, &none);
    }
    CHECK(dmin >= 24 && dmax <= 30, "combat: damage vs a Poring stays within 24..30 (no crits at LUK 10)");
    CHECK(dmin <= 25 && dmax >= 29, "combat: the damage range is actually used (not a constant)");
    CHECK(misses >= n * 5 / 100 && misses <= n * 17 / 100, "combat: ~11% misses (89% hit rate)");

    /* a Poring (ATK 7..10) against VIT 10: vit_def = 3 + 0 + 5 = 8, so every hit does 1 */
    int mdmg_max = 0, mhits = 0, mn = 800;
    w.player.hp = w.player.max_hp = 100000000;
    for (int i = 0; i < mn; i++) {
        w.mons[0].pos.x = w.player.pos.x + 20;
        w.mons[0].pos.y = w.player.pos.y;
        w.mons[0].state = RO_MON_ATTACK;
        w.mons[0].attack_cd = 0;
        int before = w.player.hp;
        ticks(&w, 1, &none);
        int d = before - w.player.hp;
        if (d > 0) { mhits++; if (d > mdmg_max) mdmg_max = d; }
    }
    CHECK(mhits > 0 && mdmg_max == 1, "combat: a Poring only ever scratches a VIT 10 Novice for 1");
    CHECK(mhits >= mn * 60 / 100 && mhits <= mn * 90 / 100, "combat: Poring hits ~76% (80 + 7 - 11, less 2% perfect flee)");
    ro_world_free(&w);
    remove(MAP);
}

int main(void) {
    sfx_tests();
    status_point_tests();
    write_map();
    RoWorld w;
    RoInput none, bash;
    memset(&none, 0, sizeof none);
    memset(&bash, 0, sizeof bash);
    bash.skill = 1;

    /* --- regeneration --- */
    if (!ro_world_new(&w, MAP)) return 2;
    w.n_mons = 0;                                   /* nothing may hurt the player in this block */
    w.player.hp = 1;
    w.player.sp = 0;
    ticks(&w, RO_HP_REGEN_TICKS - 1, &none);
    CHECK(w.player.hp == 1, "no HP regen before the interval");
    ticks(&w, 1, &none);
    CHECK(w.player.hp > 1, "HP regenerates at the interval");
    CHECK(w.player.sp == 0, "SP not regenerated yet (longer interval)");
    ticks(&w, RO_SP_REGEN_TICKS, &none);
    CHECK(w.player.sp > 0, "SP regenerates");
    ticks(&w, RO_HP_REGEN_TICKS * 400, &none);
    CHECK(w.player.hp == w.player.max_hp && w.player.sp == w.player.max_sp, "regen stops at the cap");
    ro_world_free(&w);

    /* --- Bash --- */
    if (!ro_world_new(&w, MAP)) return 2;
    w.player.sp = RO_BASH_SP - 1;
    ticks(&w, 1, &bash);
    CHECK(w.player.sp == RO_BASH_SP - 1 && w.player.skill_cd == 0, "Bash refused without enough SP (no SP spent)");

    /* a target in reach: put the Fabre next to the player */
    w.player.sp = RO_BASH_SP + 3;
    w.mons[0].pos.x = w.player.pos.x + 20;
    w.mons[0].pos.y = w.player.pos.y;
    int hp0 = w.mons[0].hp;
    int sp0 = w.player.sp, tries = 0;
    /* a miss still costs SP and starts the cooldown, so retry on a miss */
    while (w.mons[0].hp == hp0 && tries++ < 6 && w.player.sp >= RO_BASH_SP) {
        ticks(&w, 1, &bash);
        ticks(&w, RO_BASH_CD, &none);
        w.mons[0].state = RO_MON_IDLE;
        w.player.hp = w.player.max_hp;
    }
    CHECK(w.mons[0].hp < hp0, "Bash damages the target");
    CHECK(w.player.sp < sp0, "Bash spends SP");

    /* cooldown: a second Bash inside the cooldown does nothing */
    ro_world_free(&w);
    if (!ro_world_new(&w, MAP)) return 2;
    w.player.sp = w.player.max_sp = 100;
    w.mons[0].pos.x = w.player.pos.x + 20;
    w.mons[0].pos.y = w.player.pos.y;
    ticks(&w, 1, &bash);
    int sp1 = w.player.sp;
    CHECK(sp1 == 100 - RO_BASH_SP, "Bash with a target in reach spends exactly RO_BASH_SP");
    CHECK(w.player.skill_cd > 0, "cooldown starts after a Bash");
    ticks(&w, 1, &bash);
    CHECK(w.player.sp == sp1, "second Bash inside the cooldown spends no SP");

    /* no target: refused, SP kept */
    ro_world_free(&w);
    if (!ro_world_new(&w, MAP)) return 2;
    w.n_mons = 0;
    w.player.sp = w.player.max_sp = 50;
    ticks(&w, 1, &bash);
    CHECK(w.player.sp == 50, "Bash with no target keeps the SP");
    ro_world_free(&w);

    /* --- level-up growth --- */
    if (!ro_world_new(&w, MAP)) return 2;
    int str0 = w.player.str, vit0 = w.player.vit, agi0 = w.player.agi, dex0 = w.player.dex;
    int lv0 = w.player.level;
    /* kill one monster that gives far more exp than needed for several levels */
    w.mons[0].exp = 100000;
    w.mons[0].hp = 1;
    w.mons[0].pos.x = w.player.pos.x + 20;
    w.mons[0].pos.y = w.player.pos.y;
    RoInput atk; memset(&atk, 0, sizeof atk); atk.attack = 1;
    for (int i = 0; i < 400 && w.player.level == lv0; i++) { ticks(&w, 1, &atk); ticks(&w, 40, &none); }
    int gained = w.player.level - lv0;
    CHECK(gained >= 4, "several level-ups from one kill");
    int want = 0;
    for (int lv = lv0 + 1; lv <= w.player.level; lv++) want += ro_status_points_gain(lv);
    CHECK(w.player.status_points == want, "level-ups grant the statpoint.yml points (unspent)");
    CHECK(w.player.str == str0 && w.player.vit == vit0 && w.player.agi == agi0 && w.player.dex == dex0,
          "stats change only when the player spends points");
    CHECK(w.player.hp == w.player.max_hp && w.player.sp == w.player.max_sp, "level-up refills HP and SP");
    ro_world_free(&w);

    path_tests();
    rules_tests();
    trace_tests();

    remove(MAP);
    printf(fails ? "GAMEPLAY TESTS FAILED: %d\n" : "ALL GAMEPLAY TESTS PASSED\n", fails);
    return fails != 0;
}
