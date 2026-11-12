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

    remove(MAP);
    printf(fails ? "GAMEPLAY TESTS FAILED: %d\n" : "ALL GAMEPLAY TESTS PASSED\n", fails);
    return fails != 0;
}
