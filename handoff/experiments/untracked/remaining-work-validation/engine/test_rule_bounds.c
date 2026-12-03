/* CBT-009: legal-domain boundary coverage, independent of client assets. */
#include "core.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures, checks;
#define CHECK(c, msg) do { checks++; if (!(c)) { \
    fprintf(stderr, "FAIL %s (%s:%d)\n", msg, __FILE__, __LINE__); failures++; \
} } while (0)

static void job_bounds(void) {
    const int bases[] = {1, 99}, stats[] = {0, 1, 99};
    int states = 0;
    for (int j = 0; j < RO_JOB_COUNT; j++) {
        CHECK(ro_job_calc_max_hp((RoJobId)j, 0, -1) ==
              ro_job_calc_max_hp((RoJobId)j, 1, 0), "HP lower inputs clamp");
        CHECK(ro_job_calc_max_sp((RoJobId)j, 100, -1) ==
              ro_job_calc_max_sp((RoJobId)j, 99, 0), "SP upper level and negative INT clamp");
        for (unsigned a = 0; a < sizeof bases/sizeof *bases; a++)
        for (unsigned b = 0; b < sizeof stats/sizeof *stats; b++)
        for (int endpoint = 0; endpoint < 2; endpoint++)
        for (int buffs = 0; buffs < 2; buffs++) {
            RoPlayer p;
            memset(&p, 0, sizeof p);
            p.job_id = j; p.level = bases[a];
            p.job_level = endpoint ? ro_job_max_job_lv((RoJobId)j) : 1;
            p.str = p.agi = p.vit = p.int_ = p.dex = p.luk = stats[b];
            p.hp = p.sp = INT_MAX;
            if (buffs) {
                p.blessing_t = p.inc_agi_t = 1;
                p.blessing_lv = p.inc_agi_lv = 10;
            }
            ro_recalc_stats(&p);
            CHECK(p.max_hp > 0 && p.max_hp < 1000000, "bounded positive HP");
            CHECK(p.max_sp > 0 && p.max_sp < 100000, "bounded positive SP");
            CHECK(p.hp == p.max_hp && p.sp == p.max_sp, "HP/SP clamped to maxima");
            CHECK(p.atk >= 0 && p.atk < 10000, "bounded ATK");
            CHECK(p.matk_min >= 0 && p.matk_min <= p.matk_max && p.matk_max < 10000,
                  "ordered bounded MATK");
            CHECK(ro_player_atk_cd(&p) > 0 && ro_player_atk_cd(&p) <= 600,
                  "positive bounded attack interval in ticks");
            states++;
        }
    }
    printf("Boundary matrix: %d jobs, %d states\n", RO_JOB_COUNT, states);
}

static void stat_caps(void) {
    for (int s = 0; s < 6; s++) {
        RoPlayer p;
        memset(&p, 0, sizeof p);
        p.level = p.job_level = 1;
        p.str = p.agi = p.vit = p.int_ = p.dex = p.luk = 98;
        ro_recalc_stats(&p);
        CHECK(!ro_raise_stat(&p, s) && ro_stat(&p, s) == 98, "zero points cannot raise stat");
        p.status_points = INT_MAX;
        CHECK(ro_raise_stat(&p, s) && ro_stat(&p, s) == 99 &&
              p.status_points == INT_MAX - ro_stat_cost(98), "98 to 99 charges exact points");
        int remaining = p.status_points;
        CHECK(!ro_raise_stat(&p, s) && ro_stat(&p, s) == 99 &&
              p.status_points == remaining, "99 cap preserves points");
    }
    CHECK(ro_exp_next(0) == ro_exp_next(1) && ro_exp_next(100) == ro_exp_next(99),
          "base EXP clamps at documented level endpoints");
    CHECK(!ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_KNIGHT), "cannot skip Swordman");
    CHECK(!ro_job_can_advance(RO_JOB_SWORDMAN, 39, RO_JOB_KNIGHT) &&
          ro_job_can_advance(RO_JOB_SWORDMAN, 40, RO_JOB_KNIGHT), "Knight threshold 39/40");
}

int main(void) {
    job_bounds();
    stat_caps();
    printf("Rule boundary checks: %d, failures: %d\n", checks, failures);
    return failures ? 1 : 0;
}
