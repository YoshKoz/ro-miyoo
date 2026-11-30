/*
 * ro_jobs.h — Pre-renewal job definitions, HP/SP scaling, and job-level stat bonuses.
 *
 * Standalone C99 module prepared for RO Miyoo (TASK-06 / WP-04).
 * Zero SDL dependencies, zero dynamic allocation, pre-renewal rules only.
 */

#ifndef RO_JOBS_H
#define RO_JOBS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RO_MAX_BASE_LEVEL 99
#define RO_NOVICE_MAX_JOB_LEVEL 10
#define RO_CLASS_MAX_JOB_LEVEL 50
#define RO_TRANS_MAX_JOB_LEVEL 70
#define RO_SUPERNOVICE_MAX_JOB_LEVEL 99

typedef enum RoJobId {
    RO_JOB_NOVICE         = 0,
    RO_JOB_SWORDMAN       = 1,
    RO_JOB_MAGE           = 2,
    RO_JOB_ARCHER         = 3,
    RO_JOB_ACOLYTE        = 4,
    RO_JOB_MERCHANT       = 5,
    RO_JOB_THIEF          = 6,
    RO_JOB_KNIGHT         = 7,
    RO_JOB_WIZARD         = 8,
    RO_JOB_HUNTER         = 9,
    RO_JOB_PRIEST         = 10,
    RO_JOB_BLACKSMITH     = 11,
    RO_JOB_ASSASSIN       = 12,
    RO_JOB_CRUSADER       = 13,
    RO_JOB_MONK           = 14,
    RO_JOB_SAGE           = 15,
    RO_JOB_ROGUE          = 16,
    RO_JOB_ALCHEMIST      = 17,
    RO_JOB_BARD           = 18,
    RO_JOB_DANCER         = 19,
    RO_JOB_SUPERNOVICE    = 20,
    /* Transcendent 2nd classes (pre-renewal rebirth: +25% HP/SP, Max JLv 70) */
    RO_JOB_LORD_KNIGHT    = 21,
    RO_JOB_HIGH_WIZARD    = 22,
    RO_JOB_SNIPER         = 23,
    RO_JOB_HIGH_PRIEST    = 24,
    RO_JOB_WHITESMITH     = 25,
    RO_JOB_ASSASSIN_CROSS = 26,
    RO_JOB_PALADIN        = 27,
    RO_JOB_CHAMPION       = 28,
    RO_JOB_PROFESSOR      = 29,
    RO_JOB_STALKER        = 30,
    RO_JOB_CREATOR        = 31,
    RO_JOB_CLOWN          = 32,
    RO_JOB_GYPSY          = 33,
    /* Expanded pre-renewal classes */
    RO_JOB_TAEKWON        = 34,
    RO_JOB_STAR_GLADIATOR = 35,
    RO_JOB_SOUL_LINKER    = 36,
    RO_JOB_NINJA          = 37,
    RO_JOB_GUNSLINGER     = 38,
    RO_JOB_COUNT
} RoJobId;

typedef enum RoJobTier {
    RO_TIER_NOVICE = 0,
    RO_TIER_FIRST  = 1,
    RO_TIER_SECOND = 2,
    RO_TIER_TRANS  = 3
} RoJobTier;

typedef struct RoJobStatBonus {
    int8_t str;
    int8_t agi;
    int8_t vit;
    int8_t intel;
    int8_t dex;
    int8_t luk;
} RoJobStatBonus;

typedef struct RoJobSpec {
    RoJobId id;
    const char *name;
    RoJobId base_job;      /* Parent job required to advance (RO_JOB_NOVICE for 1st jobs) */
    uint8_t tier;          /* RoJobTier */
    uint8_t max_job_lv;    /* 10 for Novice, 50 for pre-renewal 1st/2nd jobs, 99 for Super Novice */
    uint16_t hp_factor;    /* rAthena pre-re HpFactor (0, 70, 150, ...) */
    uint16_t hp_increase;  /* rAthena pre-re HpIncrease (500 = +5 HP/lv linear) */
    uint16_t sp_factor;    /* rAthena pre-re SpFactor (100, 200, 300, ...) */
    uint16_t max_weight;   /* Base max weight in 0.1 weight units (20000 = 2000.0) */
} RoJobSpec;

/* Returns 1 if job_id maps to a supported RoJobId, 0 otherwise. */
int ro_job_is_valid(int job_id);

/* Returns the spec for job, falling back to RO_JOB_NOVICE if invalid. */
const RoJobSpec *ro_job_spec(RoJobId job);

/* Returns the human-readable pre-renewal job name ("Novice", "Swordman", "Knight", ...). */
const char *ro_job_name(RoJobId job);

/* Returns the maximum job level for job (10 for Novice, 50 for 1st/2nd jobs, 99 for Super Novice). */
int ro_job_max_job_lv(RoJobId job);

/*
 * Returns pre-renewal maximum weight capacity (in 0.1 weight units):
 *   max_weight = spec->max_weight + clamp(base_str, 0, 999) * 300
 */
int ro_job_max_weight(RoJobId job, int base_str);

/*
 * Returns cumulative job-level stat bonuses for (job, job_lv).
 * Clamps job_lv to [1, max_job_lv]; returns all-zero for invalid job or Novice.
 */
RoJobStatBonus ro_job_bonus_stats(RoJobId job, int job_lv);

/*
 * Calculates pre-renewal MaxHP from job, base_lv [1..99], and total VIT (>= 0):
 *   base = 35 + (base_lv * hp_increase) / 100
 *             + sum_{i=2..base_lv} ((hp_factor * i + 50) / 100)
 *   max_hp = (base * (100 + total_vit)) / 100
 * Always returns >= 1.
 */
int ro_job_calc_max_hp(RoJobId job, int base_lv, int total_vit);

/*
 * Calculates pre-renewal MaxSP from job, base_lv [1..99], and total INT (>= 0):
 *   base = 10 + (base_lv * sp_factor) / 100
 *   max_sp = (base * (100 + total_int)) / 100
 * Always returns >= 1.
 */
int ro_job_calc_max_sp(RoJobId job, int base_lv, int total_int);

/*
 * Checks if a character with (current_job, job_lv) meets the pre-renewal
 * job-change requirement to advance to target_job:
 *   - Novice -> any 1st job or Super Novice requires job_lv >= 10
 *   - 1st job -> its 2-1 or 2-2 job requires job_lv >= 40 (up to 50)
 * Returns 1 if allowed, 0 otherwise.
 */
int ro_job_can_advance(RoJobId current_job, int job_lv, RoJobId target_job);

/* Returns the 2-1 job for a 1st job (e.g. Swordman -> Knight), or RO_JOB_NOVICE if none. */
RoJobId ro_job_branch_2_1(RoJobId first_job);

/* Returns the 2-2 job for a 1st job (e.g. Swordman -> Crusader, Archer -> Bard), or RO_JOB_NOVICE if none. */
RoJobId ro_job_branch_2_2(RoJobId first_job);

/* Returns the Transcendent counterpart of a 2nd job (e.g. Knight -> Lord Knight), or RO_JOB_NOVICE if none. */
RoJobId ro_job_transcendent(RoJobId second_job);

#ifdef __cplusplus
}
#endif

#endif /* RO_JOBS_H */
