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
    int reached = -1;
    for (int t = 0; t < 600; t++) {
        ro_tick(&w, &none);
        if (w.mons[0].state == RO_MON_ATTACK) { reached = t; break; }
    }
    CHECK(reached >= 0, "chase: a monster behind a wall finds the gap and reaches the player");
    ro_world_free(&w);
    remove(PM);
}

int main(void) {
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
    CHECK((w.player.str - str0) + (w.player.vit - vit0) + (w.player.agi - agi0) + (w.player.dex - dex0) == gained,
          "exactly one stat point per level");
    CHECK(w.player.str > str0 && w.player.vit > vit0 && w.player.agi > agi0 && w.player.dex > dex0,
          "points spread over STR/VIT/AGI/DEX");
    CHECK(w.player.hp == w.player.max_hp && w.player.sp == w.player.max_sp, "level-up refills HP and SP");
    ro_world_free(&w);

    path_tests();

    remove(MAP);
    printf(fails ? "GAMEPLAY TESTS FAILED: %d\n" : "ALL GAMEPLAY TESTS PASSED\n", fails);
    return fails != 0;
}
