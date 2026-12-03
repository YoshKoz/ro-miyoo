/*
 * test_jobs.c — Standalone C99 unit tests for ro_jobs.h / ro_jobs.c.
 *
 * Compile check on host:
 *   cc -std=c99 -Wall -Wextra -Werror -pedantic ro_jobs.c test_jobs.c -o test_jobs && ./test_jobs
 */

#include <limits.h>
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

    /* 2-2 classes and Super Novice (WP-A11..WP-A14) */
    b = ro_job_bonus_stats(RO_JOB_CRUSADER, 50);
    CHECK(b.str == 7 && b.vit == 7 && b.intel == 6 && b.luk == 5, "Crusader JLv 50 (+7 STR, +7 VIT, +6 INT, +5 LUK)");
    b = ro_job_bonus_stats(RO_JOB_MONK, 50);
    CHECK(b.str == 8 && b.agi == 7 && b.vit == 6, "Monk JLv 50 (+8 STR, +7 AGI, +6 VIT)");
    b = ro_job_bonus_stats(RO_JOB_SAGE, 50);
    CHECK(b.intel == 9 && b.str == 5 && b.dex == 5, "Sage JLv 50 (+9 INT, +5 STR, +5 DEX)");
    b = ro_job_bonus_stats(RO_JOB_ROGUE, 50);
    CHECK(b.agi == 7 && b.dex == 7 && b.str == 6 && b.vit == 6, "Rogue JLv 50 (+7 AGI, +7 DEX, +6 STR, +6 VIT)");
    b = ro_job_bonus_stats(RO_JOB_ALCHEMIST, 50);
    CHECK(b.dex == 9 && b.intel == 7 && b.agi == 6, "Alchemist JLv 50 (+9 DEX, +7 INT, +6 AGI)");
    b = ro_job_bonus_stats(RO_JOB_BARD, 50);
    CHECK(b.dex == 9 && b.agi == 7 && b.intel == 5, "Bard JLv 50 (+9 DEX, +7 AGI, +5 INT)");
    b = ro_job_bonus_stats(RO_JOB_DANCER, 50);
    CHECK(b.luk == 8 && b.agi == 7 && b.dex == 5, "Dancer JLv 50 (+8 LUK, +7 AGI, +5 DEX)");
    b = ro_job_bonus_stats(RO_JOB_SUPERNOVICE, 99);
    CHECK(b.str == 5 && b.agi == 5 && b.vit == 5 && b.intel == 5 && b.dex == 5 && b.luk == 5,
          "Super Novice JLv 99 (+5 all stats)");
    CHECK(ro_job_max_job_lv(RO_JOB_SUPERNOVICE) == 99, "Super Novice max job lv 99");
}

static void test_advancement_rules(void)
{
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 9, RO_JOB_SWORDMAN) == 0, "Novice JLv 9 cannot advance");
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_SWORDMAN) == 1, "Novice JLv 10 -> Swordman");
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_SUPERNOVICE) == 1, "Novice JLv 10 -> Super Novice");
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

    /* 2-2 advancements & branch helpers (WP-A11..WP-A14, WP-A56) */
    CHECK(ro_job_can_advance(RO_JOB_SWORDMAN, 40, RO_JOB_CRUSADER) == 1, "Swordman JLv 40 -> Crusader");
    CHECK(ro_job_can_advance(RO_JOB_ACOLYTE, 40, RO_JOB_MONK) == 1, "Acolyte JLv 40 -> Monk");
    CHECK(ro_job_can_advance(RO_JOB_MAGE, 40, RO_JOB_SAGE) == 1, "Mage JLv 40 -> Sage");
    CHECK(ro_job_can_advance(RO_JOB_THIEF, 40, RO_JOB_ROGUE) == 1, "Thief JLv 40 -> Rogue");
    CHECK(ro_job_can_advance(RO_JOB_MERCHANT, 40, RO_JOB_ALCHEMIST) == 1, "Merchant JLv 40 -> Alchemist");
    CHECK(ro_job_can_advance(RO_JOB_ARCHER, 40, RO_JOB_BARD) == 1, "Archer JLv 40 -> Bard");
    CHECK(ro_job_can_advance(RO_JOB_ARCHER, 40, RO_JOB_DANCER) == 1, "Archer JLv 40 -> Dancer");
    CHECK(ro_job_can_advance(RO_JOB_SUPERNOVICE, 99, RO_JOB_KNIGHT) == 0, "Super Novice cannot advance to 2nd job");
    CHECK(ro_job_branch_2_1(RO_JOB_SWORDMAN) == RO_JOB_KNIGHT &&
          ro_job_branch_2_2(RO_JOB_SWORDMAN) == RO_JOB_CRUSADER, "Swordman 2-1/2-2 branches");
    CHECK(ro_job_branch_2_1(RO_JOB_MAGE) == RO_JOB_WIZARD &&
          ro_job_branch_2_2(RO_JOB_MAGE) == RO_JOB_SAGE, "Mage 2-1/2-2 branches");
    CHECK(ro_job_branch_2_1(RO_JOB_ARCHER) == RO_JOB_HUNTER &&
          ro_job_branch_2_2(RO_JOB_ARCHER) == RO_JOB_BARD, "Archer 2-1/2-2 branches");
    CHECK(ro_job_branch_2_1(RO_JOB_ACOLYTE) == RO_JOB_PRIEST &&
          ro_job_branch_2_2(RO_JOB_ACOLYTE) == RO_JOB_MONK, "Acolyte 2-1/2-2 branches");
    CHECK(ro_job_branch_2_1(RO_JOB_MERCHANT) == RO_JOB_BLACKSMITH &&
          ro_job_branch_2_2(RO_JOB_MERCHANT) == RO_JOB_ALCHEMIST, "Merchant 2-1/2-2 branches");
    CHECK(ro_job_branch_2_1(RO_JOB_THIEF) == RO_JOB_ASSASSIN &&
          ro_job_branch_2_2(RO_JOB_THIEF) == RO_JOB_ROGUE, "Thief 2-1/2-2 branches");

    /* Monotonicity & positive HP/SP/weight across all 39 pre-renewal jobs (#165) */
    CHECK(RO_JOB_COUNT == 39, "All 39 pre-renewal job classes defined");
    for (int j = 0; j < RO_JOB_COUNT; j++) {
        int hp1 = ro_job_calc_max_hp((RoJobId)j, 1, 0);
        int hp99 = ro_job_calc_max_hp((RoJobId)j, 99, 99);
        int sp1 = ro_job_calc_max_sp((RoJobId)j, 1, 0);
        int sp99 = ro_job_calc_max_sp((RoJobId)j, 99, 99);
        int wt = ro_job_max_weight((RoJobId)j, 99);
        CHECK(hp1 >= 40 && hp99 > hp1 && sp1 >= 11 && sp99 > sp1 && wt >= 49700,
              "All 39 jobs have positive monotonic HP/SP/MaxWeight curves");
    }

    /* Transcendent 2nd classes: +25% HP/SP rebirth bonus, Max JLv 70, JLv 50 advancement (#165) */
    CHECK(strcmp(ro_job_name(RO_JOB_LORD_KNIGHT), "Lord Knight") == 0 &&
          ro_job_max_job_lv(RO_JOB_LORD_KNIGHT) == 70, "Lord Knight spec (Max JLv 70)");
    CHECK(ro_job_calc_max_hp(RO_JOB_LORD_KNIGHT, 99, 0) == (ro_job_calc_max_hp(RO_JOB_KNIGHT, 99, 0) * 125) / 100,
          "Lord Knight gets exact +25% pre-renewal transcendent MaxHP");
    CHECK(ro_job_calc_max_sp(RO_JOB_HIGH_WIZARD, 99, 0) == (ro_job_calc_max_sp(RO_JOB_WIZARD, 99, 0) * 125) / 100,
          "High Wizard gets exact +25% pre-renewal transcendent MaxSP");
    CHECK(ro_job_can_advance(RO_JOB_KNIGHT, 49, RO_JOB_LORD_KNIGHT) == 0 &&
          ro_job_can_advance(RO_JOB_KNIGHT, 50, RO_JOB_LORD_KNIGHT) == 1,
          "Knight requires JLv 50 to transcend to Lord Knight");
    CHECK(ro_job_can_advance(RO_JOB_LORD_KNIGHT, 70, RO_JOB_KNIGHT) == 0,
          "Transcendent class cannot regress");

    static const RoJobId sec_jobs[13] = {
        RO_JOB_KNIGHT, RO_JOB_WIZARD, RO_JOB_HUNTER, RO_JOB_PRIEST, RO_JOB_BLACKSMITH,
        RO_JOB_ASSASSIN, RO_JOB_CRUSADER, RO_JOB_MONK, RO_JOB_SAGE, RO_JOB_ROGUE,
        RO_JOB_ALCHEMIST, RO_JOB_BARD, RO_JOB_DANCER
    };
    for (int i = 0; i < 13; i++) {
        RoJobId tr = ro_job_transcendent(sec_jobs[i]);
        CHECK(tr != RO_JOB_NOVICE && ro_job_spec(tr)->tier == RO_TIER_TRANS &&
              ro_job_can_advance(sec_jobs[i], 50, tr) == 1,
              "Every 2nd job maps to its Transcendent counterpart at JLv 50");
    }

    /* Expanded classes: Taekwon -> Star Gladiator / Soul Linker, Ninja, Gunslinger */
    CHECK(ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_TAEKWON) == 1 &&
          ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_NINJA) == 1 &&
          ro_job_can_advance(RO_JOB_NOVICE, 10, RO_JOB_GUNSLINGER) == 1,
          "Novice JLv 10 can advance to Taekwon, Ninja, and Gunslinger");
    CHECK(ro_job_can_advance(RO_JOB_TAEKWON, 39, RO_JOB_STAR_GLADIATOR) == 0 &&
          ro_job_can_advance(RO_JOB_TAEKWON, 40, RO_JOB_STAR_GLADIATOR) == 1 &&
          ro_job_can_advance(RO_JOB_TAEKWON, 40, RO_JOB_SOUL_LINKER) == 1 &&
          ro_job_branch_2_1(RO_JOB_TAEKWON) == RO_JOB_STAR_GLADIATOR &&
          ro_job_branch_2_2(RO_JOB_TAEKWON) == RO_JOB_SOUL_LINKER,
          "Taekwon JLv 40 advances to Star Gladiator (2-1) or Soul Linker (2-2)");
    CHECK(ro_job_max_job_lv(RO_JOB_NINJA) == 70 && ro_job_max_job_lv(RO_JOB_GUNSLINGER) == 70,
          "Ninja and Gunslinger have Max JLv 70");
    RoJobStatBonus lkb = ro_job_bonus_stats(RO_JOB_LORD_KNIGHT, 70);
    CHECK(lkb.str == 15 && lkb.dex == 9, "Lord Knight JLv 70 bonuses (+15 STR, +9 DEX)");
    RoJobStatBonus hwb = ro_job_bonus_stats(RO_JOB_HIGH_WIZARD, 70);
    CHECK(hwb.intel == 17 && hwb.dex == 10, "High Wizard JLv 70 bonuses (+17 INT, +10 DEX)");
    RoJobStatBonus slb = ro_job_bonus_stats(RO_JOB_SOUL_LINKER, 50);
    CHECK(slb.intel == 12 && slb.agi == 12, "Soul Linker JLv 50 bonuses (+12 INT, +12 AGI)");
}

static void test_trans_and_expanded_bounds(void)
{
    /* Zero-stat endpoints from the pre-renewal job factors, including rebirth. */
    static const struct {
        RoJobId job;
        int max_job_lv, hp1, sp1, hp99, sp99;
    } cases[] = {
        { RO_JOB_SUPERNOVICE,     99, 40, 11,   530,  109 },
        { RO_JOB_LORD_KNIGHT,     70, 50, 16,  9972,  383 },
        { RO_JOB_HIGH_WIZARD,     70, 50, 23,  4067, 1126 },
        { RO_JOB_SNIPER,          70, 50, 17,  5923,  507 },
        { RO_JOB_HIGH_PRIEST,     70, 50, 22,  5317, 1002 },
        { RO_JOB_WHITESMITH,      70, 50, 17,  6236,  507 },
        { RO_JOB_ASSASSIN_CROSS,  70, 50, 17,  7473,  507 },
        { RO_JOB_PALADIN,         70, 50, 17,  7473,  593 },
        { RO_JOB_CHAMPION,        70, 50, 17,  6236,  593 },
        { RO_JOB_PROFESSOR,       70, 50, 22,  5317, 1002 },
        { RO_JOB_STALKER,         70, 50, 18,  5923,  631 },
        { RO_JOB_CREATOR,         70, 50, 17,  6236,  507 },
        { RO_JOB_CLOWN,           70, 50, 20,  5317,  755 },
        { RO_JOB_GYPSY,           70, 50, 20,  5317,  755 },
        { RO_JOB_TAEKWON,         50, 40, 12,  3999,  208 },
        { RO_JOB_STAR_GLADIATOR,  50, 40, 14,  4989,  406 },
        { RO_JOB_SOUL_LINKER,     50, 40, 19,  4254,  901 },
        { RO_JOB_NINJA,           70, 40, 13,  3749,  381 },
        { RO_JOB_GUNSLINGER,      70, 40, 13,  3749,  381 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        RoJobId job = cases[i].job;
        int failures_before = checks_failed;
        CHECK(ro_job_max_job_lv(job) == cases[i].max_job_lv, "maximum job level");
        CHECK(ro_job_calc_max_hp(job, 1, 0) == cases[i].hp1, "level 1 HP");
        CHECK(ro_job_calc_max_sp(job, 1, 0) == cases[i].sp1, "level 1 SP");
        CHECK(ro_job_calc_max_hp(job, 99, 0) == cases[i].hp99, "level 99 HP");
        CHECK(ro_job_calc_max_sp(job, 99, 0) == cases[i].sp99, "level 99 SP");
        CHECK(ro_job_calc_max_hp(job, 1, 99) == cases[i].hp1 * 199 / 100, "level 1 VIT 99");
        CHECK(ro_job_calc_max_sp(job, 1, 99) == cases[i].sp1 * 199 / 100, "level 1 INT 99");
        CHECK(ro_job_calc_max_hp(job, 99, 99) == cases[i].hp99 * 199 / 100, "level 99 VIT 99");
        CHECK(ro_job_calc_max_sp(job, 99, 99) == cases[i].sp99 * 199 / 100, "level 99 INT 99");
        CHECK(ro_job_calc_max_hp(job, INT_MIN, INT_MIN) == cases[i].hp1, "HP lower clamps");
        CHECK(ro_job_calc_max_sp(job, INT_MIN, INT_MIN) == cases[i].sp1, "SP lower clamps");
        CHECK(ro_job_calc_max_hp(job, INT_MAX, 0) == cases[i].hp99, "HP upper level clamp");
        CHECK(ro_job_calc_max_sp(job, INT_MAX, 0) == cases[i].sp99, "SP upper level clamp");
        CHECK(ro_job_calc_max_hp(job, 99, INT_MAX) == INT_MAX, "extreme VIT saturation");
        CHECK(ro_job_calc_max_sp(job, 99, INT_MAX) == INT_MAX, "extreme INT saturation");
        if (checks_failed != failures_before)
            fprintf(stderr, "  job ID %d\n", (int)job);
    }

    /* Last unsaturated stat and the next step for one HP and one SP curve. */
    const int64_t limit = ((int64_t)INT_MAX + 1) * 100 - 1;
    const int vit = (int)(limit / 9972) - 100;
    const int intel = (int)(limit / 1126) - 100;
    CHECK(ro_job_calc_max_hp(RO_JOB_LORD_KNIGHT, 99, vit) ==
          (int)((int64_t)9972 * (vit + 100) / 100), "HP just below saturation");
    CHECK(ro_job_calc_max_hp(RO_JOB_LORD_KNIGHT, 99, vit + 1) == INT_MAX, "first saturated HP");
    CHECK(ro_job_calc_max_sp(RO_JOB_HIGH_WIZARD, 99, intel) ==
          (int)((int64_t)1126 * (intel + 100) / 100), "SP just below saturation");
    CHECK(ro_job_calc_max_sp(RO_JOB_HIGH_WIZARD, 99, intel + 1) == INT_MAX, "first saturated SP");
}

int main(void)
{
    test_specs_and_names();
    test_max_hp_sp_formulas();
    test_job_stat_bonuses();
    test_advancement_rules();
    test_trans_and_expanded_bounds();

    printf("test_jobs: %d/%d checks passed\n", checks_run - checks_failed, checks_run);
    return checks_failed == 0 ? 0 : 1;
}
