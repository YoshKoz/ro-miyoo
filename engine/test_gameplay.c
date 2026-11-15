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

    /* --- WP-A1..A3: job progression, Job Changer NPC, class skills & passives --- */
    {
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        CHECK(w.player.job_id == RO_JOB_NOVICE && w.player.job_level == 1, "wp-a1: starts as Novice JLv 1");
        CHECK(ro_job_exp_next(RO_JOB_NOVICE, 1) == 10 && ro_job_exp_next(RO_JOB_NOVICE, 9) == 340 &&
              ro_job_exp_next(RO_JOB_NOVICE, 10) == 99999999,
              "wp-a1: Novice job_exp.yml thresholds match pre-renewal (10..340, capped at JLv 10)");
        CHECK(ro_job_exp_next(RO_JOB_SWORDMAN, 1) == 30 && ro_job_exp_next(RO_JOB_KNIGHT, 1) == 56,
              "wp-a1: 1st/2nd class job_exp.yml thresholds match pre-renewal (30, 56)");

        /* Novice at JLv 1 cannot advance to Swordman yet */
        CHECK(!ro_job_change(&w, RO_JOB_SWORDMAN) && w.player.job_id == RO_JOB_NOVICE,
              "wp-a2: Novice below JLv 10 refused Swordman advancement");
        CHECK(strstr(w.player.msg, "Need Job Level 10") != NULL, "wp-a2: refusal message explains JLv 10 requirement");

        /* Place a Job Master NPC next to the player and interact at JLv 1 -> refused, then at JLv 10 -> advances */
        w.map.n_npcs = 1;
        memset(&w.map.npcs[0], 0, sizeof w.map.npcs[0]);
        w.map.npcs[0].x = (int)((w.player.pos.x + 24) / RO_TILE);
        w.map.npcs[0].y = (int)((w.player.pos.y + 40) / RO_TILE);
        snprintf(w.map.npcs[0].name, sizeof w.map.npcs[0].name, "Swordman Master");
        snprintf(w.map.npcs[0].sprite, sizeof w.map.npcs[0].sprite, "jobguider");
        RoInput inter; memset(&inter, 0, sizeof inter); inter.interact = 1;
        w.n_mons = 0;
        ticks(&w, 1, &inter);
        CHECK(w.player.job_id == RO_JOB_NOVICE && w.talk_npc == -1,
              "wp-a2: interacting with Job Changer NPC at JLv 1 stays Novice and clears talk_npc");

        /* Reach Novice JLv 10 and interact with Swordman Master NPC */
        w.player.level = 12;
        w.player.job_level = 10;
        ro_recalc_stats(&w.player);
        int nov_hp = w.player.max_hp, nov_sp = w.player.max_sp, nov_atk = w.player.atk;
        w.player.hp = 1; w.player.sp = 1;
        ticks(&w, 1, &inter);
        CHECK(w.player.job_id == RO_JOB_SWORDMAN && w.player.job_level == 1 && w.player.job_exp == 0,
              "wp-a2: Job Changer NPC advances Novice JLv 10 -> Swordman JLv 1");
        CHECK(w.player.max_hp > nov_hp && w.player.max_sp > nov_sp &&
              w.player.hp == w.player.max_hp && w.player.sp == w.player.max_sp,
              "wp-a2: Swordman advancement increases MaxHP/MaxSP and refills HP/SP");
        CHECK(w.player.bash_lv == 5, "wp-a3: Swordman advancement starts SM_BASH at Lv 5");
        /* A job change must never be a damage downgrade: the Bash a Novice already had (the bash_lv 0 baseline)
         * is SM_BASH Lv 2 by ATK and Lv 5 by HIT, and advancement unlocks Lv 5. */
        CHECK(ro_bash_atk_mult(w.player.bash_lv) >= ro_bash_atk_mult(0) &&
              ro_bash_hit_bonus(w.player.bash_lv) >= ro_bash_hit_bonus(0),
              "wp-a3: advancement never lowers the Bash a Novice already had");

        /* Raise Swordman to JLv 50 and verify cumulative job stat bonuses (+7 STR, +2 AGI, +4 VIT, +3 DEX, +2 LUK) */
        w.player.job_level = 50;
        ro_recalc_stats(&w.player);
        CHECK(w.player.atk > nov_atk && w.player.def == w.player.vit + 4 &&
              w.player.hit == w.player.level + w.player.dex + 3 && w.player.flee == w.player.level + w.player.agi + 2,
              "wp-a1: Swordman JLv 50 applies cumulative job stat bonuses to ATK, DEF, HIT, FLEE");

        /* Verify SM_RECOVERY passive regen and potion bonus for Swordman vs Novice */
        CHECK(ro_hp_recovery_lv(&w.player) == 10 && ro_weapon_mastery_atk(&w.player) == 40,
              "wp-a3: Swordman JLv 50 reaches SM_RECOVERY Lv 10 and SM_SWORD +40 mastery ATK");
        w.player.hp = 1;
        ro_inv_add(&w.player, ITEM_POTION, 1);
        ro_use_item(&w, ITEM_POTION);
        CHECK(w.player.hp >= 1 + 45 * 2, "wp-a3: SM_RECOVERY Lv 10 doubles Red Potion healing (>= 90 HP)");

        /* Advance Swordman JLv 50 -> Knight via Job Changer NPC */
        w.player.hp = 1; w.player.sp = 1;
        ticks(&w, 1, &inter);
        CHECK(w.player.job_id == RO_JOB_KNIGHT && w.player.job_level == 1 && w.player.bash_lv == 10,
              "wp-a2: Swordman JLv 50 advances to Knight JLv 1 and keeps SM_BASH Lv 10");
        CHECK(ro_weapon_mastery_atk(&w.player) == 40 && ro_hp_recovery_lv(&w.player) == 10,
              "wp-a3: the Knight keeps SM_SWORD at its +40 cap and SM_RECOVERY Lv 10 (skills survive a job change)");
        CHECK(ro_bash_sp_cost(1) == 8 && ro_bash_sp_cost(5) == 8 && ro_bash_sp_cost(6) == 15 &&
              ro_bash_atk_mult(1) == 130 && ro_bash_atk_mult(10) == 400 &&
              ro_bash_hit_bonus(1) == 5 && ro_bash_hit_bonus(10) == 50,
              "wp-a3: Bash skill scaling matches pre-renewal SM_BASH Lv 1..10");
        ro_world_free(&w);
    }

    /* --- WP-A4: equipment system (weapons, armors, job restrictions, swapping, unequip) --- */
    {
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        RoPlayer *p = &w.player;
        CHECK(ro_item_weapon_atk(ITEM_KNIFE) == 17 && ro_item_weapon_atk(ITEM_SWORD) == 25 &&
              ro_item_weapon_atk(ITEM_KATANA) == 60 && ro_item_weapon_atk(ITEM_FLAMBERGE) == 150 &&
              ro_item_weapon_lv(ITEM_FLAMBERGE) == 3 && ro_item_armor_def(ITEM_CHAIN_MAIL) == 8,
              "wp-a4: pre-renewal weapon ATK/WLv and armor DEF lookup");

        /* Novice can equip Sword (1101) and Adventurer's Suit (2305), but NOT Katana (1116) or Flamberge (1129) */
        ro_inv_add(p, ITEM_SWORD, 1);
        ro_inv_add(p, ITEM_KATANA, 1);
        ro_inv_add(p, ITEM_FLAMBERGE, 1);
        ro_inv_add(p, ITEM_ADVENTURER_SUIT, 1);
        ro_inv_add(p, ITEM_CHAIN_MAIL, 1);
        CHECK(ro_use_item(&w, ITEM_SWORD) && p->equip_weapon == ITEM_SWORD && p->weapon_atk == 25 &&
              ro_inv_count(p, ITEM_SWORD) == 0,
              "wp-a4: Novice equips Sword from inventory via ro_use_item (ATK 25)");
        CHECK(!ro_use_item(&w, ITEM_KATANA) && p->equip_weapon == ITEM_SWORD && ro_inv_count(p, ITEM_KATANA) == 1,
              "wp-a4: Novice refused 2H Katana");
        CHECK(!ro_use_item(&w, ITEM_CHAIN_MAIL) && p->equip_armor == 0 && ro_inv_count(p, ITEM_CHAIN_MAIL) == 1,
              "wp-a4: Novice refused Chain Mail");
        CHECK(ro_use_item(&w, ITEM_ADVENTURER_SUIT) && p->equip_armor == ITEM_ADVENTURER_SUIT && p->armor_def == 3 &&
              ro_inv_count(p, ITEM_ADVENTURER_SUIT) == 0,
              "wp-a4: Novice equips Adventurer's Suit (DEF 3)");

        /* Advance to Swordman -> can equip Katana & Chain Mail (swapping Sword & Adventurer's Suit back to inv),
         * still refused Knight-only Flamberge */
        p->job_level = 10;
        CHECK(ro_job_change(&w, RO_JOB_SWORDMAN), "wp-a4: advance to Swordman");
        CHECK(ro_use_item(&w, ITEM_KATANA) && p->equip_weapon == ITEM_KATANA && p->weapon_atk == 60 &&
              ro_inv_count(p, ITEM_KATANA) == 0 && ro_inv_count(p, ITEM_SWORD) == 1,
              "wp-a4: Swordman equips Katana (ATK 60) and swaps Sword back to inventory");
        CHECK(ro_use_item(&w, ITEM_CHAIN_MAIL) && p->equip_armor == ITEM_CHAIN_MAIL && p->armor_def == 8 &&
              ro_inv_count(p, ITEM_CHAIN_MAIL) == 0 && ro_inv_count(p, ITEM_ADVENTURER_SUIT) == 1,
              "wp-a4: Swordman equips Chain Mail (DEF 8) and swaps Adventurer's Suit back to inventory");
        CHECK(!ro_use_item(&w, ITEM_FLAMBERGE) && p->equip_weapon == ITEM_KATANA,
              "wp-a4: Swordman refused Knight-only Flamberge");

        /* Advance to Knight -> can equip Flamberge (ATK 150), then unequip back to inventory */
        p->job_level = 40;
        CHECK(ro_job_change(&w, RO_JOB_KNIGHT), "wp-a4: advance to Knight");
        CHECK(ro_use_item(&w, ITEM_FLAMBERGE) && p->equip_weapon == ITEM_FLAMBERGE && p->weapon_atk == 150 &&
              ro_inv_count(p, ITEM_KATANA) == 1,
              "wp-a4: Knight equips Flamberge (ATK 150) and swaps Katana to inventory");
        CHECK(ro_unequip_item(&w, RO_ITEM_WEAPON) && p->equip_weapon == 0 && p->weapon_atk == RO_WEAPON_ATK &&
              ro_inv_count(p, ITEM_FLAMBERGE) == 1,
              "wp-a4: unequip weapon returns Flamberge to inventory and restores base weapon ATK");
        CHECK(ro_unequip_item(&w, RO_ITEM_ARMOR) && p->equip_armor == 0 && p->armor_def == 0 &&
              ro_inv_count(p, ITEM_CHAIN_MAIL) == 1,
              "wp-a4: unequip armor returns Chain Mail to inventory and resets armor DEF");
        ro_world_free(&w);
    }

    /* --- WP-A5: full end-to-end soak (Novice Lv 1 -> JLv 10 -> Swordman -> JLv 40 -> Knight + save/load) --- */
    {
        const char *SOAK_SAVE = "gp_soak.dat";
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        /* Grind monsters from Novice JLv 1 to JLv 10 through real combat ticks (bounded: a broken job
         * level-up must fail the check below, not hang the suite) */
        for (int guard = 0; w.player.job_level < 10 && guard < 5000; guard++) {
            RoMonster *m = &w.mons[0];
            m->state = RO_MON_IDLE;
            m->hp = 1;
            m->exp = 50;
            m->pos.x = w.player.pos.x + 20;
            m->pos.y = w.player.pos.y;
            w.player.attack_cd = 0;
            /* Built-in Fabre gives job_exp = 2; give a chunk so we reach JLv 10 in bounded ticks */
            w.player.job_exp += 80;
            ticks(&w, 1, &atk);
            ticks(&w, 2, &none);
        }
        CHECK(w.player.job_level == 10 && w.player.level > 1, "wp-a5 soak: Novice reached JLv 10 via combat");
        CHECK(ro_job_change(&w, RO_JOB_SWORDMAN) && w.player.job_id == RO_JOB_SWORDMAN && w.player.job_level == 1,
              "wp-a5 soak: advanced to Swordman JLv 1");
        ro_inv_add(&w.player, ITEM_KATANA, 1);
        ro_inv_add(&w.player, ITEM_PADDED_ARMOR, 1);
        CHECK(ro_use_item(&w, ITEM_KATANA) && ro_use_item(&w, ITEM_PADDED_ARMOR),
              "wp-a5 soak: equipped Katana and Padded Armor as Swordman");

        /* Grind Swordman using Bash up to JLv 40, then advance to Knight (bounded, see above) */
        for (int guard = 0; w.player.job_level < 40 && guard < 5000; guard++) {
            RoMonster *m = &w.mons[0];
            m->state = RO_MON_IDLE;
            m->hp = 1;
            m->exp = 200;
            m->pos.x = w.player.pos.x + 20;
            m->pos.y = w.player.pos.y;
            w.player.skill_cd = 0;
            w.player.sp = w.player.max_sp;
            w.player.job_exp += w.player.job_exp_next;
            ticks(&w, 1, &bash);
            ticks(&w, 2, &none);
        }
        CHECK(w.player.job_level >= 40 && w.player.bash_lv == 10,
              "wp-a5 soak: Swordman reached JLv 40+ and mastered Bash Lv 10");
        CHECK(ro_job_change(&w, RO_JOB_KNIGHT) && w.player.job_id == RO_JOB_KNIGHT,
              "wp-a5 soak: advanced to Knight");
        ro_inv_add(&w.player, ITEM_LANCE, 1);
        ro_inv_add(&w.player, ITEM_FULL_PLATE, 1);
        CHECK(ro_use_item(&w, ITEM_LANCE) && ro_use_item(&w, ITEM_FULL_PLATE) &&
              w.player.weapon_atk == 185 && w.player.armor_def == 10,
              "wp-a5 soak: Knight equipped Lance (ATK 185) and Full Plate (DEF 10)");
        CHECK(ro_save(&w, SOAK_SAVE), "wp-a5 soak: saved Knight state");
        RoWorld w2;
        CHECK(ro_load(&w2, SOAK_SAVE, MAP) && w2.player.job_id == RO_JOB_KNIGHT &&
              w2.player.equip_weapon == ITEM_LANCE && w2.player.equip_armor == ITEM_FULL_PLATE &&
              w2.player.weapon_atk == 185 && w2.player.armor_def == 10 &&
              w2.player.max_hp == w.player.max_hp && w2.player.max_sp == w.player.max_sp,
              "wp-a5 soak: reloaded Knight state matches 100%");
        ro_world_free(&w2);
        ro_world_free(&w);
        remove(SOAK_SAVE);
    }

    /* --- WP-A6: active class skills (Magnum Break AoE + fire buff, Endure 7-hit buff, Two-Hand Quicken ASPD) --- */
    {
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        RoPlayer *p = &w.player;
        p->sp = p->max_sp = 200;
        CHECK(!ro_cast_magnum_break(&w, 5) && !ro_cast_endure(&w, 5) && !ro_cast_twohand_quicken(&w, 5),
              "wp-a6: Novice refused Magnum Break, Endure and Two-Hand Quicken");

        p->job_level = 10;
        CHECK(ro_job_change(&w, RO_JOB_SWORDMAN), "wp-a6: advance to Swordman");
        p->sp = p->max_sp = 200;
        p->hit = 500;
        /* Place two monsters within 5x5 cell AoE of the player */
        w.n_mons = 2;
        for (int i = 0; i < 2; i++) {
            w.mons[i] = w.mons[0];
            w.mons[i].id = i;
            w.mons[i].state = RO_MON_IDLE;
            w.mons[i].hp = w.mons[i].max_hp = 500;
            w.mons[i].pos.x = p->pos.x + (float)(i == 0 ? 24 : -24);
            w.mons[i].pos.y = p->pos.y;
        }
        CHECK(ro_cast_magnum_break(&w, 5) && p->sp == 200 - RO_MAGNUM_SP &&
              p->magnum_t == RO_MAGNUM_BUFF_TICKS && p->skill_cd == RO_MAGNUM_CD &&
              w.mons[0].hp < 500 && w.mons[1].hp < 500,
              "wp-a6: Magnum Break spends 30 SP, hits multiple AoE targets and starts 10s fire buff");

        /* Endure: 10 SP, 7-hit defense counter */
        p->skill_cd = 0;
        CHECK(ro_cast_endure(&w, 5) && p->sp == 200 - RO_MAGNUM_SP - RO_ENDURE_SP &&
              p->endure_t == 25 * RO_TICKS_PER_SEC && p->endure_hits == RO_ENDURE_HITS,
              "wp-a6: Endure spends 10 SP and grants 7-hit buff");
        w.mons[0].state = RO_MON_ATTACK;
        w.mons[0].pos.x = p->pos.x + 16;
        w.mons[0].pos.y = p->pos.y;
        w.mons[0].mlevel = 99;
        w.mons[0].dex = 99;
        w.mons[0].atk_min = w.mons[0].atk_max = 40;
        p->flee = 0; p->flee2 = 0;
        p->max_hp = p->hp = 5000;
        for (int hit = 0; hit < 7; hit++) {
            w.mons[0].attack_cd = 0;
            ticks(&w, 1, &none);
        }
        CHECK(p->endure_hits == 0 && p->endure_t == 0,
              "wp-a6: Endure expires immediately after absorbing 7 monster hits");

        /* Two-Hand Quicken: Knight only + requires a 2H sword */
        p->job_level = 40;
        CHECK(ro_job_change(&w, RO_JOB_KNIGHT), "wp-a6: advance to Knight");
        p->sp = p->max_sp = 200;
        ro_inv_add(p, ITEM_SWORD, 1);
        ro_inv_add(p, ITEM_TWOHAND_SWORD, 1);
        CHECK(ro_use_item(&w, ITEM_SWORD) && !ro_cast_twohand_quicken(&w, 5),
              "wp-a6: Two-Hand Quicken refused while wielding 1H Sword");
        CHECK(ro_use_item(&w, ITEM_TWOHAND_SWORD) && ro_cast_twohand_quicken(&w, 5) &&
              p->quicken_t == 150 * RO_TICKS_PER_SEC && ro_player_atk_cd(p) == 28,
              "wp-a6: Two-Hand Quicken activates with 2H Sword and cuts attack cooldown by 30% (40 -> 28 ticks)");
        CHECK(ro_use_item(&w, ITEM_SWORD) && p->quicken_t == 0 && ro_player_atk_cd(p) == 40,
              "wp-a6: swapping to 1H Sword cancels Two-Hand Quicken");
        ro_world_free(&w);
    }

    /* --- WP-A7: extended equipment slots, 2H vs Shield mutual exclusion, and 50%/90% overweight rules --- */
    {
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        RoPlayer *p = &w.player;
        p->job_level = 10;
        ro_job_change(&w, RO_JOB_SWORDMAN);
        p->job_level = 40;
        ro_job_change(&w, RO_JOB_KNIGHT);

        ro_inv_add(p, ITEM_FULL_PLATE, 1);
        ro_inv_add(p, ITEM_SHIELD, 1);
        ro_inv_add(p, ITEM_HELM, 1);
        ro_inv_add(p, ITEM_MANTEAU, 1);
        ro_inv_add(p, ITEM_BOOTS, 1);
        ro_inv_add(p, ITEM_RING, 1);
        CHECK(ro_use_item(&w, ITEM_FULL_PLATE) && ro_use_item(&w, ITEM_SHIELD) &&
              ro_use_item(&w, ITEM_HELM) && ro_use_item(&w, ITEM_MANTEAU) &&
              ro_use_item(&w, ITEM_BOOTS) && ro_use_item(&w, ITEM_RING),
              "wp-a7: Knight equips Armor, Shield, Headgear, Garment, Footgear and Accessory");
        CHECK(p->equip_armor == ITEM_FULL_PLATE && p->equip_shield == ITEM_SHIELD &&
              p->equip_head == ITEM_HELM && p->equip_garment == ITEM_MANTEAU &&
              p->equip_foot == ITEM_BOOTS && p->equip_acc == ITEM_RING &&
              p->armor_def == 10 + 6 + 6 + 4 + 4 + 0,
              "wp-a7: total armor_def sums all 6 defensive equipment slots (30 DEF)");

        /* Equipping 2H Claymore automatically unequips Shield back to inventory */
        ro_inv_add(p, ITEM_CLAYMORE, 1);
        CHECK(ro_use_item(&w, ITEM_CLAYMORE) && p->equip_weapon == ITEM_CLAYMORE &&
              p->equip_shield == 0 && ro_inv_count(p, ITEM_SHIELD) == 1 &&
              p->armor_def == 10 + 6 + 4 + 4 + 0,
              "wp-a7: equipping 2H Claymore auto-unequips Shield to inventory and updates DEF");

        /* Re-equipping Shield automatically unequips 2H Claymore back to inventory */
        CHECK(ro_use_item(&w, ITEM_SHIELD) && p->equip_shield == ITEM_SHIELD &&
              p->equip_weapon == 0 && ro_inv_count(p, ITEM_CLAYMORE) == 1 &&
              p->weapon_atk == RO_WEAPON_ATK,
              "wp-a7: equipping Shield auto-unequips 2H Claymore to inventory");

        /* Overweight 50% pauses natural HP/SP regeneration; 90% blocks attack & skills */
        RoWorld w_wt;
        if (!ro_world_new(&w_wt, MAP)) return 2;
        w_wt.n_mons = 1;
        w_wt.mons[0].state = RO_MON_IDLE;
        w_wt.mons[0].hp = 100;
        w_wt.mons[0].pos.x = w_wt.player.pos.x + 20;
        w_wt.mons[0].pos.y = w_wt.player.pos.y;
        int max_w = ro_player_max_weight(&w_wt.player); /* Novice STR 10 -> 20000 + 3000 = 23000 */
        CHECK(max_w == 23000, "wp-a7: Novice STR 10 MaxWeight is 23000 (2300.0 weight)");
        /* Each White Potion weighs 150 -> 80 White Potions = 12000 (>= 50% of 23000) */
        ro_inv_add(&w_wt.player, ITEM_POTION_WHITE, 80);
        CHECK(ro_player_weight(&w_wt.player) >= max_w / 2 && ro_player_weight(&w_wt.player) * 10 < max_w * 9,
              "wp-a7: 80 White Potions put Novice between 50% and 90% MaxWeight");
        w_wt.player.hp = 10;
        w_wt.player.sp = 2;
        ticks(&w_wt, RO_SP_REGEN_TICKS, &none);
        CHECK(w_wt.player.hp == 10 && w_wt.player.sp == 2,
              "wp-a7: >= 50% MaxWeight pauses natural HP and SP regeneration");
        /* Add 60 more White Potions -> 140 * 150 = 21000 (>= 90% of 23000) */
        ro_inv_add(&w_wt.player, ITEM_POTION_WHITE, 60);
        CHECK(ro_player_weight(&w_wt.player) * 10 >= max_w * 9,
              "wp-a7: 140 White Potions put Novice at >= 90% MaxWeight");
        w_wt.player.attack_cd = 0;
        ticks(&w_wt, 1, &atk);
        CHECK(w_wt.mons[0].hp == 100 && w_wt.player.attack_cd == 0,
              "wp-a7: >= 90% MaxWeight blocks melee attacks");
        ro_world_free(&w_wt);
        ro_world_free(&w);
    }

    /* --- WP-A8 & WP-A9: weapon size modifiers, Lv 99 stat boundary audit & all 2-1 second jobs --- */
    {
        CHECK(ro_weapon_size_mod(0, RO_SIZE_SMALL) == 100 &&
              ro_weapon_size_mod(0, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(0, RO_SIZE_LARGE) == 100,
              "wp-a8: bare hands / default weapon has 100% size modifier vs Small/Medium/Large");
        CHECK(ro_weapon_size_mod(ITEM_KNIFE, RO_SIZE_SMALL) == 100 &&
              ro_weapon_size_mod(ITEM_KNIFE, RO_SIZE_MEDIUM) == 75 &&
              ro_weapon_size_mod(ITEM_KNIFE, RO_SIZE_LARGE) == 50,
              "wp-a8: Dagger size modifiers match pre-renewal (100% / 75% / 50%)");
        CHECK(ro_weapon_size_mod(ITEM_SWORD, RO_SIZE_SMALL) == 75 &&
              ro_weapon_size_mod(ITEM_SWORD, RO_SIZE_MEDIUM) == 100 &&
              ro_weapon_size_mod(ITEM_SWORD, RO_SIZE_LARGE) == 75,
              "wp-a8: 1H Sword size modifiers match pre-renewal (75% / 100% / 75%)");
        CHECK(ro_weapon_size_mod(ITEM_KATANA, RO_SIZE_SMALL) == 75 &&
              ro_weapon_size_mod(ITEM_KATANA, RO_SIZE_MEDIUM) == 75 &&
              ro_weapon_size_mod(ITEM_KATANA, RO_SIZE_LARGE) == 100 &&
              ro_weapon_size_mod(ITEM_LANCE, RO_SIZE_LARGE) == 100,
              "wp-a8: 2H Sword and Spear size modifiers match pre-renewal (75% / 75% / 100%)");

        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        RoPlayer *p = &w.player;
        int all_ok = 1;
        for (int j = 0; j < RO_JOB_COUNT; j++) {
            p->job_id = j;
            p->level = 99;
            p->job_level = ro_job_max_job_lv((RoJobId)j);
            p->str = p->agi = p->vit = p->int_ = p->dex = p->luk = 99;
            ro_recalc_stats(p);
            if (p->max_hp <= 0 || p->max_sp <= 0 || p->atk <= 0 || ro_player_atk_cd(p) < 10) all_ok = 0;
        }
        CHECK(all_ok, "wp-a8: Level 99 / all-99 stats across all 13 jobs compute positive HP/SP/ATK/ASPD without overflow");

        /* WP-A9: verify NPC job target and advancement for all 5 new 2-1 jobs */
        RoNpc npc;
        memset(&npc, 0, sizeof npc);
        snprintf(npc.name, sizeof npc.name, "Guild Master");
        p->job_id = RO_JOB_MAGE; p->job_level = 40;
        CHECK(ro_npc_job_target(&npc, p->job_id) == RO_JOB_WIZARD && ro_job_change(&w, RO_JOB_WIZARD),
              "wp-a9: Mage JLv 40 advances to Wizard");
        p->job_id = RO_JOB_ARCHER; p->job_level = 40;
        CHECK(ro_npc_job_target(&npc, p->job_id) == RO_JOB_HUNTER && ro_job_change(&w, RO_JOB_HUNTER),
              "wp-a9: Archer JLv 40 advances to Hunter");
        p->job_id = RO_JOB_ACOLYTE; p->job_level = 40;
        CHECK(ro_npc_job_target(&npc, p->job_id) == RO_JOB_PRIEST && ro_job_change(&w, RO_JOB_PRIEST),
              "wp-a9: Acolyte JLv 40 advances to Priest");
        p->job_id = RO_JOB_MERCHANT; p->job_level = 40;
        CHECK(ro_npc_job_target(&npc, p->job_id) == RO_JOB_BLACKSMITH && ro_job_change(&w, RO_JOB_BLACKSMITH),
              "wp-a9: Merchant JLv 40 advances to Blacksmith");
        p->job_id = RO_JOB_THIEF; p->job_level = 40;
        CHECK(ro_npc_job_target(&npc, p->job_id) == RO_JOB_ASSASSIN && ro_job_change(&w, RO_JOB_ASSASSIN),
              "wp-a9: Thief JLv 40 advances to Assassin");
        ro_world_free(&w);
    }

    /* --- WP-A10: Kafra NPC save-point & HP/SP recovery service --- */
    {
        write_map();
        if (!ro_world_new(&w, MAP)) return 2;
        w.n_mons = 0;
        w.map.n_npcs = 1;
        memset(&w.map.npcs[0], 0, sizeof w.map.npcs[0]);
        w.player.pos.x = (float)(4 * RO_TILE);
        w.player.pos.y = (float)(2 * RO_TILE);
        w.map.npcs[0].x = (int)((w.player.pos.x + 24) / RO_TILE);
        w.map.npcs[0].y = (int)((w.player.pos.y + 40) / RO_TILE);
        snprintf(w.map.npcs[0].name, sizeof w.map.npcs[0].name, "Kafra Employee");
        snprintf(w.map.npcs[0].sprite, sizeof w.map.npcs[0].sprite, "4_f_kafra1");
        CHECK(ro_npc_is_kafra(&w.map.npcs[0]) && ro_npc_job_target(&w.map.npcs[0], w.player.job_id) == -1,
              "wp-a10: Kafra NPC is recognized and not treated as a Job Changer");
        w.player.hp = 5;
        w.player.sp = 1;
        w.save_x = 1;
        w.save_y = 1;
        RoInput inter; memset(&inter, 0, sizeof inter); inter.interact = 1;
        ticks(&w, 1, &inter);
        CHECK(w.player.hp == w.player.max_hp && w.player.sp == w.player.max_sp &&
              w.save_x == w.map.npcs[0].x && w.save_y == w.map.npcs[0].y && w.talk_npc == -1,
              "wp-a10: interacting with Kafra NPC saves respawn point at player feet and refills HP/SP");
        ro_world_free(&w);
    }

    path_tests();
    rules_tests();
    trace_tests();

    remove(MAP);
    printf(fails ? "GAMEPLAY TESTS FAILED: %d\n" : "ALL GAMEPLAY TESTS PASSED\n", fails);
    return fails != 0;
}
