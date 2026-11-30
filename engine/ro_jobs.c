/*
 * ro_jobs.c — Pre-renewal job specifications, HP/SP formulas, and job stat bonus tables.
 *
 * Pure C99, zero dynamic allocations, static const tables in .rodata.
 */

#include <limits.h>

#include "ro_jobs.h"

static const RoJobSpec JOB_SPECS[RO_JOB_COUNT] = {
    /* id                  name            base_job         tier             max_jlv  hp_f  hp_inc  sp_f  max_wt */
    { RO_JOB_NOVICE,      "Novice",       RO_JOB_NOVICE,   RO_TIER_NOVICE,  10,      0,    500,    100,  20000 },
    { RO_JOB_SWORDMAN,    "Swordman",     RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     70,    500,    200,  28000 },
    { RO_JOB_MAGE,        "Mage",         RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     30,    500,    600,  22000 },
    { RO_JOB_ARCHER,      "Archer",       RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     50,    500,    200,  26000 },
    { RO_JOB_ACOLYTE,     "Acolyte",      RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     40,    500,    500,  24000 },
    { RO_JOB_MERCHANT,    "Merchant",     RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     40,    500,    300,  28000 },
    { RO_JOB_THIEF,       "Thief",        RO_JOB_NOVICE,   RO_TIER_FIRST,   50,     50,    500,    200,  24000 },
    { RO_JOB_KNIGHT,      "Knight",       RO_JOB_SWORDMAN, RO_TIER_SECOND,  50,    150,    500,    300,  28000 },
    { RO_JOB_WIZARD,      "Wizard",       RO_JOB_MAGE,     RO_TIER_SECOND,  50,     55,    500,    900,  24000 },
    { RO_JOB_HUNTER,      "Hunter",       RO_JOB_ARCHER,   RO_TIER_SECOND,  50,     85,    500,    400,  27000 },
    { RO_JOB_PRIEST,      "Priest",       RO_JOB_ACOLYTE,  RO_TIER_SECOND,  50,     75,    500,    800,  26000 },
    { RO_JOB_BLACKSMITH,  "Blacksmith",   RO_JOB_MERCHANT, RO_TIER_SECOND,  50,     90,    500,    400,  30000 },
    { RO_JOB_ASSASSIN,    "Assassin",     RO_JOB_THIEF,    RO_TIER_SECOND,  50,    110,    500,    400,  24000 },
    { RO_JOB_CRUSADER,    "Crusader",     RO_JOB_SWORDMAN, RO_TIER_SECOND,  50,    110,    500,    470,  28000 },
    { RO_JOB_MONK,        "Monk",         RO_JOB_ACOLYTE,  RO_TIER_SECOND,  50,     90,    500,    470,  26000 },
    { RO_JOB_SAGE,        "Sage",         RO_JOB_MAGE,     RO_TIER_SECOND,  50,     75,    500,    800,  24000 },
    { RO_JOB_ROGUE,       "Rogue",        RO_JOB_THIEF,    RO_TIER_SECOND,  50,     85,    500,    500,  24000 },
    { RO_JOB_ALCHEMIST,   "Alchemist",    RO_JOB_MERCHANT, RO_TIER_SECOND,  50,     90,    500,    400,  30000 },
    { RO_JOB_BARD,           "Bard",           RO_JOB_ARCHER,     RO_TIER_SECOND, 50,  75, 500, 600, 27000 },
    { RO_JOB_DANCER,         "Dancer",         RO_JOB_ARCHER,     RO_TIER_SECOND, 50,  75, 500, 600, 27000 },
    { RO_JOB_SUPERNOVICE,    "Super Novice",   RO_JOB_NOVICE,     RO_TIER_FIRST,  99,   0, 500, 100, 20000 },
    /* Transcendent 2nd classes (db/pre-re/job_stats.yml @ 1ca3e77009: +25% HP/SP, Max JLv 70) */
    { RO_JOB_LORD_KNIGHT,    "Lord Knight",    RO_JOB_KNIGHT,     RO_TIER_TRANS,  70, 150, 500, 300, 28000 },
    { RO_JOB_HIGH_WIZARD,    "High Wizard",    RO_JOB_WIZARD,     RO_TIER_TRANS,  70,  55, 500, 900, 24000 },
    { RO_JOB_SNIPER,         "Sniper",         RO_JOB_HUNTER,     RO_TIER_TRANS,  70,  85, 500, 400, 27000 },
    { RO_JOB_HIGH_PRIEST,    "High Priest",    RO_JOB_PRIEST,     RO_TIER_TRANS,  70,  75, 500, 800, 26000 },
    { RO_JOB_WHITESMITH,     "Whitesmith",     RO_JOB_BLACKSMITH, RO_TIER_TRANS,  70,  90, 500, 400, 30000 },
    { RO_JOB_ASSASSIN_CROSS, "Assassin Cross", RO_JOB_ASSASSIN,   RO_TIER_TRANS,  70, 110, 500, 400, 24000 },
    { RO_JOB_PALADIN,        "Paladin",        RO_JOB_CRUSADER,   RO_TIER_TRANS,  70, 110, 500, 470, 28000 },
    { RO_JOB_CHAMPION,       "Champion",       RO_JOB_MONK,       RO_TIER_TRANS,  70,  90, 500, 470, 26000 },
    { RO_JOB_PROFESSOR,      "Professor",      RO_JOB_SAGE,       RO_TIER_TRANS,  70,  75, 500, 800, 24000 },
    { RO_JOB_STALKER,        "Stalker",        RO_JOB_ROGUE,      RO_TIER_TRANS,  70,  85, 500, 500, 24000 },
    { RO_JOB_CREATOR,        "Creator",        RO_JOB_ALCHEMIST,  RO_TIER_TRANS,  70,  90, 500, 400, 30000 },
    { RO_JOB_CLOWN,          "Clown",          RO_JOB_BARD,       RO_TIER_TRANS,  70,  75, 500, 600, 27000 },
    { RO_JOB_GYPSY,          "Gypsy",          RO_JOB_DANCER,     RO_TIER_TRANS,  70,  75, 500, 600, 27000 },
    /* Expanded pre-renewal classes (db/pre-re/job_stats.yml @ 1ca3e77009) */
    { RO_JOB_TAEKWON,        "Taekwon",        RO_JOB_NOVICE,     RO_TIER_FIRST,  50,  70, 500, 200, 24000 },
    { RO_JOB_STAR_GLADIATOR, "Star Gladiator", RO_JOB_TAEKWON,    RO_TIER_SECOND, 50,  90, 500, 400, 24000 },
    { RO_JOB_SOUL_LINKER,    "Soul Linker",    RO_JOB_TAEKWON,    RO_TIER_SECOND, 50,  75, 500, 900, 24000 },
    { RO_JOB_NINJA,          "Ninja",          RO_JOB_NOVICE,     RO_TIER_FIRST,  70,  65, 500, 375, 26000 },
    { RO_JOB_GUNSLINGER,     "Gunslinger",     RO_JOB_NOVICE,     RO_TIER_FIRST,  70,  65, 500, 375, 26000 }
};

/*
 * Cumulative pre-renewal Job Level stat bonuses (index 0 = Job Lv 1 .. index 49 = Job Lv 50).
 * Swordman Lv 50 total: +7 STR, +2 AGI, +4 VIT, +0 INT, +3 DEX, +2 LUK (18 pts).
 */
static const RoJobStatBonus SWORDMAN_BONUSES[RO_CLASS_MAX_JOB_LEVEL] = {
    { 0, 0, 0, 0, 0, 0 }, /* Lv  1 */
    { 1, 0, 0, 0, 0, 0 }, /* Lv  2 */
    { 1, 0, 0, 0, 0, 0 }, /* Lv  3 */
    { 1, 0, 0, 0, 0, 0 }, /* Lv  4 */
    { 1, 0, 0, 0, 0, 0 }, /* Lv  5 */
    { 1, 0, 1, 0, 0, 0 }, /* Lv  6 */
    { 1, 0, 1, 0, 0, 0 }, /* Lv  7 */
    { 1, 0, 1, 0, 0, 0 }, /* Lv  8 */
    { 1, 0, 1, 0, 0, 0 }, /* Lv  9 */
    { 1, 0, 1, 0, 1, 0 }, /* Lv 10 */
    { 1, 0, 1, 0, 1, 0 }, /* Lv 11 */
    { 1, 0, 1, 0, 1, 0 }, /* Lv 12 */
    { 1, 0, 1, 0, 1, 0 }, /* Lv 13 */
    { 2, 0, 1, 0, 1, 0 }, /* Lv 14 */
    { 2, 0, 1, 0, 1, 0 }, /* Lv 15 */
    { 2, 0, 1, 0, 1, 0 }, /* Lv 16 */
    { 2, 0, 1, 0, 1, 0 }, /* Lv 17 */
    { 2, 0, 2, 0, 1, 0 }, /* Lv 18 */
    { 2, 0, 2, 0, 1, 0 }, /* Lv 19 */
    { 2, 0, 2, 0, 1, 0 }, /* Lv 20 */
    { 2, 0, 2, 0, 1, 0 }, /* Lv 21 */
    { 2, 0, 2, 0, 2, 0 }, /* Lv 22 */
    { 2, 0, 2, 0, 2, 0 }, /* Lv 23 */
    { 2, 0, 2, 0, 2, 0 }, /* Lv 24 */
    { 2, 0, 2, 0, 2, 0 }, /* Lv 25 */
    { 2, 0, 2, 0, 2, 1 }, /* Lv 26 */
    { 2, 0, 2, 0, 2, 1 }, /* Lv 27 */
    { 2, 0, 2, 0, 2, 1 }, /* Lv 28 */
    { 2, 0, 2, 0, 2, 1 }, /* Lv 29 */
    { 2, 1, 2, 0, 2, 1 }, /* Lv 30 */
    { 2, 1, 2, 0, 2, 1 }, /* Lv 31 */
    { 2, 1, 2, 0, 2, 1 }, /* Lv 32 */
    { 3, 1, 2, 0, 2, 1 }, /* Lv 33 */
    { 3, 1, 2, 0, 2, 1 }, /* Lv 34 */
    { 3, 1, 2, 0, 2, 1 }, /* Lv 35 */
    { 3, 1, 2, 0, 3, 1 }, /* Lv 36 */
    { 3, 1, 2, 0, 3, 1 }, /* Lv 37 */
    { 3, 1, 3, 0, 3, 1 }, /* Lv 38 */
    { 3, 1, 3, 0, 3, 1 }, /* Lv 39 */
    { 4, 1, 3, 0, 3, 1 }, /* Lv 40 */
    { 4, 1, 3, 0, 3, 1 }, /* Lv 41 */
    { 4, 1, 4, 0, 3, 1 }, /* Lv 42 */
    { 4, 1, 4, 0, 3, 1 }, /* Lv 43 */
    { 4, 1, 4, 0, 3, 2 }, /* Lv 44 */
    { 4, 1, 4, 0, 3, 2 }, /* Lv 45 */
    { 4, 2, 4, 0, 3, 2 }, /* Lv 46 */
    { 5, 2, 4, 0, 3, 2 }, /* Lv 47 */
    { 5, 2, 4, 0, 3, 2 }, /* Lv 48 */
    { 6, 2, 4, 0, 3, 2 }, /* Lv 49 */
    { 7, 2, 4, 0, 3, 2 }  /* Lv 50 */
};

/*
 * Cumulative pre-renewal Job Level stat bonuses for Knight (index 0..49 = Job Lv 1..50).
 * Knight Lv 50 total: +8 STR, +2 AGI, +10 VIT, +0 INT, +6 DEX, +4 LUK (30 pts).
 */
static const RoJobStatBonus KNIGHT_BONUSES[RO_CLASS_MAX_JOB_LEVEL] = {
    { 0, 0,  1, 0, 0, 0 }, /* Lv  1 */
    { 0, 0,  1, 0, 0, 0 }, /* Lv  2 */
    { 0, 0,  2, 0, 0, 0 }, /* Lv  3 */
    { 1, 0,  2, 0, 0, 0 }, /* Lv  4 */
    { 1, 0,  2, 0, 0, 1 }, /* Lv  5 */
    { 1, 0,  2, 0, 0, 1 }, /* Lv  6 */
    { 1, 0,  2, 0, 0, 1 }, /* Lv  7 */
    { 1, 0,  3, 0, 0, 1 }, /* Lv  8 */
    { 1, 0,  3, 0, 0, 1 }, /* Lv  9 */
    { 2, 0,  3, 0, 0, 1 }, /* Lv 10 */
    { 2, 0,  3, 0, 1, 1 }, /* Lv 11 */
    { 2, 0,  4, 0, 1, 1 }, /* Lv 12 */
    { 2, 1,  4, 0, 1, 1 }, /* Lv 13 */
    { 2, 1,  4, 0, 1, 1 }, /* Lv 14 */
    { 3, 1,  4, 0, 1, 1 }, /* Lv 15 */
    { 3, 1,  4, 0, 1, 1 }, /* Lv 16 */
    { 3, 1,  5, 0, 1, 1 }, /* Lv 17 */
    { 3, 1,  6, 0, 1, 1 }, /* Lv 18 */
    { 3, 1,  6, 0, 2, 1 }, /* Lv 19 */
    { 3, 1,  6, 0, 2, 2 }, /* Lv 20 */
    { 4, 1,  6, 0, 2, 2 }, /* Lv 21 */
    { 4, 1,  6, 0, 2, 2 }, /* Lv 22 */
    { 4, 1,  7, 0, 2, 2 }, /* Lv 23 */
    { 4, 1,  7, 0, 2, 2 }, /* Lv 24 */
    { 4, 1,  7, 0, 2, 2 }, /* Lv 25 */
    { 4, 1,  7, 0, 2, 2 }, /* Lv 26 */
    { 5, 1,  7, 0, 2, 2 }, /* Lv 27 */
    { 5, 1,  7, 0, 2, 3 }, /* Lv 28 */
    { 5, 1,  8, 0, 2, 3 }, /* Lv 29 */
    { 5, 1,  8, 0, 2, 3 }, /* Lv 30 */
    { 5, 1,  8, 0, 3, 3 }, /* Lv 31 */
    { 5, 1,  8, 0, 3, 3 }, /* Lv 32 */
    { 6, 1,  8, 0, 3, 3 }, /* Lv 33 */
    { 6, 1,  8, 0, 4, 3 }, /* Lv 34 */
    { 6, 1,  9, 0, 4, 3 }, /* Lv 35 */
    { 6, 1,  9, 0, 5, 3 }, /* Lv 36 */
    { 7, 1,  9, 0, 5, 3 }, /* Lv 37 */
    { 7, 1,  9, 0, 5, 3 }, /* Lv 38 */
    { 7, 1,  9, 0, 5, 4 }, /* Lv 39 */
    { 7, 1,  9, 0, 5, 4 }, /* Lv 40 */
    { 7, 1, 10, 0, 5, 4 }, /* Lv 41 */
    { 7, 2, 10, 0, 5, 4 }, /* Lv 42 */
    { 7, 2, 10, 0, 6, 4 }, /* Lv 43 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 44 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 45 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 46 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 47 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 48 */
    { 8, 2, 10, 0, 6, 4 }, /* Lv 49 */
    { 8, 2, 10, 0, 6, 4 }  /* Lv 50 */
};

/* Pre-renewal Job Lv 50 / 99 stat bonus totals from db/pre-re/job_stats.yml @ 1ca3e77009 */
static const RoJobStatBonus JOB_LV50_BONUSES[RO_JOB_COUNT] = {
    { 0,  0,  0,  0,  0, 0 }, /* Novice */
    { 7,  2,  4,  0,  3, 2 }, /* Swordman */
    { 0,  4,  0,  8,  3, 3 }, /* Mage */
    { 3,  3,  1,  2,  7, 2 }, /* Archer */
    { 3,  2,  3,  3,  3, 4 }, /* Acolyte */
    { 5,  1,  4,  1,  5, 2 }, /* Merchant */
    { 4,  4,  2,  1,  4, 3 }, /* Thief */
    { 8,  2, 10,  0,  6, 4 }, /* Knight */
    { 1,  8,  1, 12,  9, 2 }, /* Wizard */
    { 4,  6,  2,  4, 10, 4 }, /* Hunter */
    { 5,  4,  5,  5,  4, 7 }, /* Priest */
    { 6,  2,  6,  2, 12, 2 }, /* Blacksmith */
    { 6, 10,  2,  4,  8, 0 }, /* Assassin */
    { 7,  2,  7,  6,  3, 5 }, /* Crusader (WP-A11) */
    { 8,  7,  6,  2,  4, 3 }, /* Monk (WP-A11) */
    { 5,  5,  3,  9,  5, 3 }, /* Sage (WP-A12) */
    { 6,  7,  6,  4,  7, 0 }, /* Rogue (WP-A12) */
    { 5,  6,  3,  7,  9, 0 }, /* Alchemist (WP-A13) */
    { 2,  7,  3,  5,  9, 4 }, /* Bard (WP-A13) */
    { 2,  7,  3,  5,  5, 8 }, /* Dancer (WP-A13) */
    { 5,  5,  5,  5,  5, 5 }, /* Super Novice JLv 99 (WP-A14) */
    /* Transcendent 2nd classes (JLv 70 totals, db/pre-re/job_stats.yml) */
    { 15,  8,  8,  2,  9, 3 }, /* Lord Knight */
    {  1,  9,  5, 17, 10, 3 }, /* High Wizard */
    {  6, 11,  3,  5, 14, 8 }, /* Sniper */
    {  7,  8,  7, 13,  9, 3 }, /* High Priest */
    { 11,  7,  7,  6, 12, 8 }, /* Whitesmith */
    {  9, 15,  3,  0, 10, 8 }, /* Assassin Cross */
    {  9,  8, 10,  7,  8, 3 }, /* Paladin */
    {  9,  7,  7,  7, 10, 3 }, /* Champion */
    {  3,  8,  5, 13, 11, 2 }, /* Professor */
    {  7, 12,  3,  7, 10, 7 }, /* Stalker */
    {  6,  9,  4, 13, 12, 2 }, /* Creator */
    {  8, 12,  2,  8, 14, 4 }, /* Clown */
    {  5, 14,  3,  6, 15, 5 }, /* Gypsy */
    /* Expanded pre-renewal classes (JLv 50/70 totals) */
    {  6,  6,  3,  0,  6, 0 }, /* Taekwon JLv 50 */
    { 12,  9,  0,  0,  9, 0 }, /* Star Gladiator JLv 50 */
    {  0, 12,  0, 12,  6, 0 }, /* Soul Linker JLv 50 */
    {  8,  8,  1,  6,  6, 1 }, /* Ninja JLv 70 */
    {  4,  9,  1,  4, 11, 4 }  /* Gunslinger JLv 70 */
};

static int clamp_int(int val, int lo, int hi)
{
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

int ro_job_is_valid(int job_id)
{
    return job_id >= 0 && job_id < (int)RO_JOB_COUNT;
}

const RoJobSpec *ro_job_spec(RoJobId job)
{
    if (!ro_job_is_valid((int)job)) {
        return &JOB_SPECS[RO_JOB_NOVICE];
    }
    return &JOB_SPECS[job];
}

const char *ro_job_name(RoJobId job)
{
    return ro_job_spec(job)->name;
}

int ro_job_max_job_lv(RoJobId job)
{
    return (int)ro_job_spec(job)->max_job_lv;
}

int ro_job_max_weight(RoJobId job, int base_str)
{
    const RoJobSpec *spec = ro_job_spec(job);
    int str = clamp_int(base_str, 0, 999);
    return (int)spec->max_weight + str * 300;
}

RoJobStatBonus ro_job_bonus_stats(RoJobId job, int job_lv)
{
    RoJobStatBonus zero = { 0, 0, 0, 0, 0, 0 };
    const RoJobSpec *spec;
    int lv;

    if (!ro_job_is_valid((int)job)) {
        return zero;
    }

    spec = &JOB_SPECS[job];
    lv = clamp_int(job_lv, 1, (int)spec->max_job_lv);

    switch (job) {
        case RO_JOB_SWORDMAN:
            return SWORDMAN_BONUSES[lv - 1];
        case RO_JOB_KNIGHT:
            return KNIGHT_BONUSES[lv - 1];
        case RO_JOB_NOVICE:
            return zero;
        default: {
            const RoJobStatBonus *cap = &JOB_LV50_BONUSES[job];
            RoJobStatBonus out;
            int n = lv - 1;
            int denom = (int)spec->max_job_lv > 1 ? (int)spec->max_job_lv - 1 : 49;
            out.str   = (int8_t)((cap->str   * n) / denom);
            out.agi   = (int8_t)((cap->agi   * n) / denom);
            out.vit   = (int8_t)((cap->vit   * n) / denom);
            out.intel = (int8_t)((cap->intel * n) / denom);
            out.dex   = (int8_t)((cap->dex   * n) / denom);
            out.luk   = (int8_t)((cap->luk   * n) / denom);
            return out;
        }
    }
}

int ro_job_calc_max_hp(RoJobId job, int base_lv, int total_vit)
{
    const RoJobSpec *spec = ro_job_spec(job);
    int lv = clamp_int(base_lv, 1, RO_MAX_BASE_LEVEL);
    int vit = total_vit < 0 ? 0 : total_vit;
    int32_t base_hp;
    int32_t sigma = 0;
    int i;
    int64_t result;

    for (i = 2; i <= lv; ++i) {
        sigma += ((int32_t)spec->hp_factor * (int32_t)i + 50) / 100;
    }

    base_hp = 35 + ((int32_t)lv * (int32_t)spec->hp_increase) / 100 + sigma;
    if (spec->tier == RO_TIER_TRANS) {
        base_hp = (int32_t)(((int64_t)base_hp * 125) / 100);
    }
    result = ((int64_t)base_hp * ((int64_t)vit + 100)) / 100;
    if (result > INT_MAX) {
        return INT_MAX;
    }
    return result < 1 ? 1 : (int)result;
}

int ro_job_calc_max_sp(RoJobId job, int base_lv, int total_int)
{
    const RoJobSpec *spec = ro_job_spec(job);
    int lv = clamp_int(base_lv, 1, RO_MAX_BASE_LEVEL);
    int intel = total_int < 0 ? 0 : total_int;
    int32_t base_sp;
    int64_t result;

    base_sp = 10 + ((int32_t)lv * (int32_t)spec->sp_factor) / 100;
    if (spec->tier == RO_TIER_TRANS) {
        base_sp = (int32_t)(((int64_t)base_sp * 125) / 100);
    }
    result = ((int64_t)base_sp * ((int64_t)intel + 100)) / 100;
    if (result > INT_MAX) {
        return INT_MAX;
    }
    return result < 1 ? 1 : (int)result;
}

int ro_job_can_advance(RoJobId current_job, int job_lv, RoJobId target_job)
{
    const RoJobSpec *target;

    if (!ro_job_is_valid((int)current_job) || !ro_job_is_valid((int)target_job)) {
        return 0;
    }
    if (current_job == target_job) {
        return 0;
    }

    target = &JOB_SPECS[target_job];
    if (target->base_job != current_job) {
        return 0;
    }

    if (current_job == RO_JOB_NOVICE && target->tier == RO_TIER_FIRST) {
        return job_lv >= RO_NOVICE_MAX_JOB_LEVEL;
    }
    if (JOB_SPECS[current_job].tier == RO_TIER_FIRST && target->tier == RO_TIER_SECOND) {
        return job_lv >= 40;
    }
    if (JOB_SPECS[current_job].tier == RO_TIER_SECOND && target->tier == RO_TIER_TRANS) {
        return job_lv >= RO_CLASS_MAX_JOB_LEVEL;
    }

    return 0;
}

RoJobId ro_job_branch_2_1(RoJobId first_job)
{
    switch (first_job) {
        case RO_JOB_SWORDMAN: return RO_JOB_KNIGHT;
        case RO_JOB_MAGE:     return RO_JOB_WIZARD;
        case RO_JOB_ARCHER:   return RO_JOB_HUNTER;
        case RO_JOB_ACOLYTE:  return RO_JOB_PRIEST;
        case RO_JOB_MERCHANT: return RO_JOB_BLACKSMITH;
        case RO_JOB_THIEF:    return RO_JOB_ASSASSIN;
        case RO_JOB_TAEKWON:  return RO_JOB_STAR_GLADIATOR;
        default:              return RO_JOB_NOVICE;
    }
}

RoJobId ro_job_branch_2_2(RoJobId first_job)
{
    switch (first_job) {
        case RO_JOB_SWORDMAN: return RO_JOB_CRUSADER;
        case RO_JOB_MAGE:     return RO_JOB_SAGE;
        case RO_JOB_ARCHER:   return RO_JOB_BARD;
        case RO_JOB_ACOLYTE:  return RO_JOB_MONK;
        case RO_JOB_MERCHANT: return RO_JOB_ALCHEMIST;
        case RO_JOB_THIEF:    return RO_JOB_ROGUE;
        case RO_JOB_TAEKWON:  return RO_JOB_SOUL_LINKER;
        default:              return RO_JOB_NOVICE;
    }
}

RoJobId ro_job_transcendent(RoJobId second_job)
{
    switch (second_job) {
        case RO_JOB_KNIGHT:     return RO_JOB_LORD_KNIGHT;
        case RO_JOB_WIZARD:     return RO_JOB_HIGH_WIZARD;
        case RO_JOB_HUNTER:     return RO_JOB_SNIPER;
        case RO_JOB_PRIEST:     return RO_JOB_HIGH_PRIEST;
        case RO_JOB_BLACKSMITH: return RO_JOB_WHITESMITH;
        case RO_JOB_ASSASSIN:   return RO_JOB_ASSASSIN_CROSS;
        case RO_JOB_CRUSADER:   return RO_JOB_PALADIN;
        case RO_JOB_MONK:       return RO_JOB_CHAMPION;
        case RO_JOB_SAGE:       return RO_JOB_PROFESSOR;
        case RO_JOB_ROGUE:      return RO_JOB_STALKER;
        case RO_JOB_ALCHEMIST:  return RO_JOB_CREATOR;
        case RO_JOB_BARD:       return RO_JOB_CLOWN;
        case RO_JOB_DANCER:     return RO_JOB_GYPSY;
        default:                return RO_JOB_NOVICE;
    }
}
