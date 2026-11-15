/*
 * test_jobs.c — Standalone C99 unit tests for ro_jobs.h / ro_jobs.c.
 *
 * Compile check on host:
 *   cc -std=c99 -Wall -Wextra -Werror -pedantic ro_jobs.c test_jobs.c -o test_jobs && ./test_jobs
 */

#include <stdio.h>
#include <string.h>
#include "ro_jobs.h"

static int checks_run = 0;
static int checks_failed = 0;

#define CHECK(cond, msg) do {                                                \
    ++checks_run;                                                            \
    if (!(cond)) {                                                           \
        ++checks_failed;                                                     \
        fprintf(stderr, "FAIL (%s:%d): %s\n", __FILE__, __LINE__, (msg));    \
    }                                                                        \
} while (0)

static void test_specs_and_names(void)
{
    CHECK(ro_job_is_valid(RO_JOB_NOVICE) == 1, "Novice valid");
    CHECK(ro_job_is_valid(RO_JOB_KNIGHT) == 1, "Knight valid");
    CHECK(ro_job_is_valid(-1) == 0, "Negative job invalid");
    CHECK(ro_job_is_valid(RO_JOB_COUNT) == 0, "Out-of-range job invalid");

    CHECK(strcmp(ro_job_name(RO_JOB_NOVICE), "Novice") == 0, "Novice name");
    CHECK(strcmp(ro_job_name(RO_JOB_SWORDMAN), "Swordman") == 0, "Swordman name");
    CHECK(strcmp(ro_job_name(RO_JOB_KNIGHT), "Knight") == 0, "Knight name");
    CHECK(strcmp(ro_job_name((RoJobId)999), "Novice") == 0, "Invalid falls back to Novice");

    CHECK(ro_job_max_job_lv(RO_JOB_NOVICE) == 10, "Novice max job lv 10");
    CHECK(ro_job_max_job_lv(RO_JOB_SWORDMAN) == 50, "Swordman max job lv 50");
    CHECK(ro_job_max_job_lv(RO_JOB_KNIGHT) == 50, "Knight max job lv 50");

    /* MaxWeight from db/pre-re/job_stats.yml @1ca3e77009 (0.1 units) + ro_job_max_weight (+300 per STR). */
    CHECK(ro_job_spec(RO_JOB_NOVICE)->max_weight == 20000, "Novice max weight 20000");
    CHECK(ro_job_spec(RO_JOB_SWORDMAN)->max_weight == 28000, "Swordman max weight 28000");
    CHECK(ro_job_spec(RO_JOB_THIEF)->max_weight == 24000, "Thief max weight 24000");
    CHECK(ro_job_spec(RO_JOB_KNIGHT)->max_weight == 28000, "Knight max weight 28000");
    CHECK(ro_job_spec(RO_JOB_WIZARD)->max_weight == 24000, "Wizard max weight 24000");
    CHECK(ro_job_spec(RO_JOB_HUNTER)->max_weight == 27000, "Hunter max weight 27000");
    CHECK(ro_job_spec(RO_JOB_PRIEST)->max_weight == 26000, "Priest max weight 26000");
    CHECK(ro_job_spec(RO_JOB_BLACKSMITH)->max_weight == 30000, "Blacksmith max weight 30000");
    CHECK(ro_job_spec(RO_JOB_ASSASSIN)->max_weight == 24000, "Assassin max weight 24000");
    CHECK(ro_job_max_weight(RO_JOB_SWORDMAN, 10) == 31000, "Swordman STR 10 max weight 31000");
    CHECK(ro_job_max_weight(RO_JOB_BLACKSMITH, 50) == 45000, "Blacksmith STR 50 max weight 45000");
}

static void test_max_hp_sp_formulas(void)
{
    /* Novice BaseHP (VIT=0): Lv1=40, Lv10=85, Lv50=285, Lv99=530 */
    CHECK(ro_job_calc_max_hp(RO_JOB_NOVICE, 1, 0) == 40, "Novice Lv1 HP");
    CHECK(ro_job_calc_max_hp(RO_JOB_NOVICE, 10, 0) == 85, "Novice Lv10 HP");
    CHECK(ro_job_calc_max_hp(RO_JOB_NOVICE, 50, 0) == 285, "Novice Lv50 HP");
    CHECK(ro_job_calc_max_hp(RO_JOB_NOVICE, 99, 0) == 530, "Novice Lv99 HP");

    /* Knight BaseHP (VIT=0): Lv1=40, Lv99=7978 (exact rAthena pre-re formula) */
    CHECK(ro_job_calc_max_hp(RO_JOB_KNIGHT, 1, 0) == 40, "Knight Lv1 HP");
    CHECK(ro_job_calc_max_hp(RO_JOB_KNIGHT, 99, 0) == 7978, "Knight Lv99 HP");

    /* VIT multiplier: +100 VIT doubles MaxHP; negative VIT clamps to 0 */
    CHECK(ro_job_calc_max_hp(RO_JOB_KNIGHT, 99, 100) == 7978 * 2, "Knight Lv99 VIT 100 HP");
    CHECK(ro_job_calc_max_hp(RO_JOB_NOVICE, -5, -10) == 40, "Clamped negative base_lv and VIT");
    CHECK(ro_job_calc_max_hp(RO_JOB_KNIGHT, 999, 0) == 7978, "Clamped base_lv > 99");

    /* MaxSP: Novice 10+lv, Swordman 10+2*lv, Knight 10+3*lv, Wizard 10+9*lv, Priest 10+8*lv */
    CHECK(ro_job_calc_max_sp(RO_JOB_NOVICE, 1, 0) == 11, "Novice Lv1 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_NOVICE, 99, 0) == 109, "Novice Lv99 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_SWORDMAN, 99, 0) == 208, "Swordman Lv99 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_KNIGHT, 99, 0) == 307, "Knight Lv99 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_WIZARD, 99, 0) == 901, "Wizard Lv99 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_PRIEST, 99, 0) == 802, "Priest Lv99 SP");
    CHECK(ro_job_calc_max_sp(RO_JOB_NOVICE, 10, 50) == (20 * 150) / 100, "INT +50% SP");
}

static void test_job_stat_bonuses(void)
{
    RoJobStatBonus b;
    int sum;

    /* Novice gets zero stat bonuses across 1..10 */
    b = ro_job_bonus_stats(RO_JOB_NOVICE, 10);
    CHECK(b.str == 0 && b.agi == 0 && b.vit == 0 &&
          b.intel == 0 && b.dex == 0 && b.luk == 0, "Novice has 0 job bonuses");

    /* Swordman milestone checks + Lv50 total (+7/+2/+4/+0/+3/+2 = 18) */
    b = ro_job_bonus_stats(RO_JOB_SWORDMAN, 1);
    CHECK(b.str == 0 && b.vit == 0 && b.dex == 0, "Swordman JLv 1");
    b = ro_job_bonus_stats(RO_JOB_SWORDMAN, 2);
    CHECK(b.str == 1, "Swordman JLv 2 (+1 STR)");
    b = ro_job_bonus_stats(RO_JOB_SWORDMAN, 6);
    CHECK(b.str == 1 && b.vit == 1, "Swordman JLv 6 (+1 STR, +1 VIT)");
    b = ro_job_bonus_stats(RO_JOB_SWORDMAN, 10);
    CHECK(b.str == 1 && b.vit == 1 && b.dex == 1, "Swordman JLv 10 (+1 DEX)");
    b = ro_job_bonus_stats(RO_JOB_SWORDMAN, 50);
    sum = b.str + b.agi + b.vit + b.intel + b.dex + b.luk;
    CHECK(b.str == 7 && b.agi == 2 && b.vit == 4 &&
          b.intel == 0 && b.dex == 3 && b.luk == 2 && sum == 18,
          "Swordman JLv 50 exact bonuses (sum 18)");

    /* Knight milestone checks + Lv50 total (+8/+2/+10/+0/+6/+4 = 30) */
    b = ro_job_bonus_stats(RO_JOB_KNIGHT, 1);
    CHECK(b.vit == 1 && b.str == 0, "Knight JLv 1 (+1 VIT)");
    b = ro_job_bonus_stats(RO_JOB_KNIGHT, 10);
    CHECK(b.str == 2 && b.vit == 3 && b.luk == 1, "Knight JLv 10");
    b = ro_job_bonus_stats(RO_JOB_KNIGHT, 99); /* Clamped to 50 */
    sum = b.str + b.agi + b.vit + b.intel + b.dex + b.luk;
    CHECK(b.str == 8 && b.agi == 2 && b.vit == 10 &&
          b.intel == 0 && b.dex == 6 && b.luk == 4 && sum == 30,
          "Knight JLv 50 exact bonuses (sum 30)");

    /* Remaining 2-1 classes at JLv 50 */
    b = ro_job_bonus_stats(RO_JOB_WIZARD, 50);
    CHECK(b.intel == 12 && b.dex == 9, "Wizard JLv 50 (+12 INT, +9 DEX)");
    b = ro_job_bonus_stats(RO_JOB_HUNTER, 50);
    CHECK(b.dex == 10 && b.agi == 6, "Hunter JLv 50 (+10 DEX, +6 AGI)");
    b = ro_job_bonus_stats(RO_JOB_PRIEST, 50);
    CHECK(b.luk == 7 && b.intel == 5 && b.vit == 5, "Priest JLv 50 (+7 LUK, +5 INT, +5 VIT)");
    b = ro_job_bonus_stats(RO_JOB_BLACKSMITH, 50);
    CHECK(b.dex == 12 && b.str == 6 && b.vit == 6, "Blacksmith JLv 50 (+12 DEX, +6 STR, +6 VIT)");
    b = ro_job_bonus_stats(RO_JOB_ASSASSIN, 50);
    CHECK(b.agi == 10 && b.dex == 8 && b.str == 6, "Assassin JLv 50 (+10 AGI, +8 DEX, +6 STR)");
}

static void test_advancement_rules(void)
{
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 9, RO_JOB_SWORDMAN) == 0, "Novice JLv 9 cannot advance");
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_SWORDMAN) == 1, "Novice JLv 10 -> Swordman");
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_KNIGHT) == 0, "Novice cannot skip to Knight");
    CHECK(ro_job_can_advance(RO_JOB_SWORDMAN, 39, RO_JOB_KNIGHT) == 0, "Swordman JLv 39 cannot advance");
    CHECK(ro_job_can_advance(RO_JOB_SWORDMAN, 40, RO_JOB_KNIGHT) == 1, "Swordman JLv 40 -> Knight");
    CHECK(ro_job_can_advance(RO_JOB_SWORDMAN, 50, RO_JOB_KNIGHT) == 1, "Swordman JLv 50 -> Knight");
    CHECK(ro_job_can_advance(RO_JOB_MAGE, 50, RO_JOB_KNIGHT) == 0, "Mage cannot become Knight");
    CHECK(ro_job_can_advance(RO_JOB_MAGE, 40, RO_JOB_WIZARD) == 1, "Mage JLv 40 -> Wizard");
    CHECK(ro_job_can_advance(RO_JOB_ARCHER, 40, RO_JOB_HUNTER) == 1, "Archer JLv 40 -> Hunter");
    CHECK(ro_job_can_advance(RO_JOB_ACOLYTE, 40, RO_JOB_PRIEST) == 1, "Acolyte JLv 40 -> Priest");
    CHECK(ro_job_can_advance(RO_JOB_MERCHANT, 40, RO_JOB_BLACKSMITH) == 1, "Merchant JLv 40 -> Blacksmith");
    CHECK(ro_job_can_advance(RO_JOB_THIEF, 40, RO_JOB_ASSASSIN) == 1, "Thief JLv 40 -> Assassin");
}

int main(void)
{
    test_specs_and_names();
    test_max_hp_sp_formulas();
    test_job_stat_bonuses();
    test_advancement_rules();

    printf("test_jobs: %d/%d checks passed\n", checks_run - checks_failed, checks_run);
    return checks_failed == 0 ? 0 : 1;
}
