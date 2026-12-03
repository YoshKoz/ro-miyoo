# Integratiegids voor `ro_jobs` (WP-04 / TASK-06)

Deze zelfstandige C99-module (`engine/ro_jobs.h`, `engine/ro_jobs.c` en `engine/test_jobs.c`) bevat de pre-renewal job-definities (`Novice`, de 6 originele first jobs en `Knight`), de exacte pre-renewal HP/SP-schalingsformules uit rAthena, de cumulatieve Job Level stat-bonustabellen en de baanwissel-regels (`ro_job_can_advance`).

## Koppeling bij `WP-04` (`TASK-06`)
1. Voeg `engine/ro_jobs.c` toe aan `SRC` en aan de test-targets in `build.sh`.
2. Voeg `int job_id;` (standaard `RO_JOB_NOVICE = 0`) toe aan `RoPlayer` in `engine/core.h`.
3. Roep in `ro_recalc_stats(RoPlayer *p)` in `engine/core.c`:
   - `RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);` aan om de cumulatieve job-statbonussen op te tellen bij de effectieve stats (`STR`, `AGI`, `VIT`, `INT`, `DEX`, `LUK`).
   - `p->max_hp = ro_job_calc_max_hp((RoJobId)p->job_id, p->level, p->vit + jb.vit);`
   - `p->max_sp = ro_job_calc_max_sp((RoJobId)p->job_id, p->level, p->int_ + jb.intel);`
4. Bewaar `job_id` in de save-file met behoud van backwards compatibility (oudere saves laden met `RO_JOB_NOVICE`).
