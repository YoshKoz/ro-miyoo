# Worklog — Track A (`WP-A1` t/m `WP-A5`)

Dit logboek documenteert de implementatie en host-verificatie van alle 5 werkpakketten van **Track A (AI-1: Engine Core, Jobs, Skills, Equipment & Soak-Tests)** zoals gedefinieerd in [`docs/workpackages-plan.md`](./workpackages-plan.md).

Alle wijzigingen vallen strikt binnen de bestandsgrenzen van Track A (`engine/core.h`, `engine/core.c`, `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `CHANGELOG.md`, `AGENTS.md`, `docs/worklog-track-a.md`) zodat er geen merge-conflicten ontstaan met Track B (`WP-B1` t/m `WP-B5`).

---

## WP-A1 — `TASK-06`: Job System Integration in `RoPlayer` & Save Migration

### Technical Verification
- **Workpackage:** `WP-A1` — `TASK-06`: Job System Integration in `RoPlayer` & Save Migration
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_headless.c`, `engine/test_regress.c`
- **Implementation Summary:**
  - Included `"ro_jobs.h"` in `engine/core.h` and linked `engine/ro_jobs.c` next to `engine/core.c` in every target (`build.sh`, `tools/hostcheck.sh`, `tools/devtest.py`, `tools/test_device_harness.py`) so all targets and host harnesses link `ro_job_*` symbols. It is a separate translation unit on purpose: `#include`ing a `.c` file would define every `ro_job_*` symbol twice in any target that also lists `ro_jobs.c`.
  - Added `job_id`, `job_exp`, `job_exp_next`, `bash_lv`, `equip_weapon`, and `equip_armor` to `RoPlayer`.
  - Updated `ro_recalc_stats` to compute cumulative pre-renewal job-level stat bonuses (`ro_job_bonus_stats`) and job-specific MaxHP/MaxSP (`ro_job_calc_max_hp`, `ro_job_calc_max_sp`), while preserving the exact Novice HP/SP curve (`40 HP / 11 SP` at Lv 1 all 1s; `44 HP / 12 SP` at all 10s).
  - Added pre-renewal job EXP tables (`NOVICE_JOB_EXP`, `FIRST_JOB_EXP`, `SECOND_JOB_EXP` via `ro_job_exp_next`) and job EXP awards from the monster definition (`d->job_exp`) in `ro_kill_monster`, with automatic Job Level-ups capped at `ro_job_max_job_lv(job_id)` (`10` for Novice, `50` for 1st/2nd jobs).
  - Bumped `RO_SAVE_VERSION` from `5` to `6`, persisting `job_id`, `job_exp`, `bash_lv`, `equip_weapon`, and `equip_armor` while preserving 100% backwards-compatible loading for `v2`, `v3`, `v4`, and `v5` saves.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_headless`: **42/42 checks passed** (including v4, v5, and v6 save compatibility)
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A1`):**
> - **Wat ik heb gebouwd/opgelost:** Het klassensysteem (Novice, Swordsman, Knight en de overige 1st jobs) is nu gekoppeld aan je personage in de game-engine, inclusief Job EXP en opgeslagen voortgang (save-versie v6 met behoud van al je bestaande savegames).
> - **Wat jij hiervan merkt in het spel:** Elk monster dat je verslaat geeft nu ook Job EXP waarmee je Job Level stijgt, en hogere klassen krijgen automatisch veel meer HP, SP en extra stat-bonussen.
> - **Hoe je het kunt testen:** Versla monsters om je Job Level te zien stijgen en sla het spel op en laad het opnieuw; ook oudere save-bestanden blijven gewoon laden.
> - **Volgende stap:** `WP-A2` (`TASK-07`: Job Change Quest / NPC).

---

## WP-A2 — `TASK-07`: Job Change Quest / NPC (`Novice -> Swordman -> Knight`)

### Technical Verification
- **Workpackage:** `WP-A2` — `TASK-07`: Job Change Quest / NPC (`Novice -> Swordman -> Knight`)
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - Added `ro_job_change(RoWorld *w, RoJobId target_job)` enforcing `ro_job_can_advance((RoJobId)p->job_id, p->job_level, target_job)`:
    - Refuses advancement with a clear feedback message (`ro_msg`) when requirements are not met (e.g., `"Need Novice Job Lv 10 to become Swordman"` or `"Need Job Lv 40 to advance to Knight"`).
    - On valid advancement (`Novice JLv 10 -> First Job`, `Swordman JLv >= 40 -> Knight`), sets `p->job_id = target_job`, resets `p->job_level = 1` and `p->job_exp = 0`, raises `bash_lv` to at least 5 (`SM_BASH Lv 5` — the level whose `+25` HIT equals the legacy Novice baseline, so advancing never lowers damage), keeps every skill level already earned, recalculates `ro_recalc_stats(p)`, and refills HP and SP to 100%.
  - Added `ro_npc_job_target(const RoNpc *npc, int current_job)` recognizing Job Changer NPCs (`Swordman Guide`, `Knight Guildsman`, `Job Changer`, plus guides for Mage, Archer, Acolyte, Merchant, and Thief) and wired `ro_tick` so pressing `B` (`in->interact`) near a non-shop Job Changer NPC triggers the job change interaction cleanly.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified refusal below JLv 10, advancement `Novice JLv 10 -> Swordman JLv 1`, and advancement `Swordman JLv 50 -> Knight JLv 1`.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A2`):**
> - **Wat ik heb gebouwd/opgelost:** Je kunt nu bij een Job Changer NPC (zoals de Swordman Guide of Knight Guildsman) van beroep wisselen zodra je het vereiste Job Level hebt bereikt.
> - **Wat jij hiervan merkt in het spel:** Als je als Novice Job Level 10 haalt en met de instructeur praat (`B`-knop), word je een Swordsman (en vanaf Job Level 40 kun je doorgroeien naar Knight), waarbij je HP en SP direct volledig worden hersteld.
> - **Hoe je het kunt testen:** Loop op Job Level 10 naar een Job Changer NPC en druk op `B` om van Novice naar Swordsman te veranderen.
> - **Volgende stap:** `WP-A3` (`CBT-009`: Swordsman & Knight Class Skills).

---

## WP-A3 — `CBT-009`: Swordsman & Knight Class Skills (`Bash`, `HP Recovery`, `Mastery`)

### Technical Verification
- **Workpackage:** `WP-A3` — `CBT-009`: Swordsman & Knight Class Skills
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - **`SM_BASH` (`Bash` Lv 1..10):**
    - `ro_bash_sp_cost(lv)`: 8 SP for Lv 1..5, 15 SP for Lv 6..10 (matching pre-renewal `db/pre-re/skill_db.yml`).
    - `ro_bash_atk_mult(lv)`: `100 + 30 * lv`% ATK (`130%` at Lv 1 up to `400%` at Lv 10; preserves legacy `160%` fallback when `bash_lv == 0` so existing Novice tests are unchanged).
    - `ro_bash_hit_bonus(lv)`: `+5 * lv`% HIT bonus (`+5%` at Lv 1 up to `+50%` at Lv 10; `+25` fallback at `bash_lv == 0`).
    - Automatically scales `bash_lv` with Swordman/Knight Job Level (`5 + (job_level - 1) / 4`, so Lv 10 from JLv 21) and never lowers it: `ro_recalc_stats` re-derives it on every level-up, job change and save load.
  - **`SM_RECOVERY` (`Increase HP Recovery` Lv 1..10):**
    - `ro_hp_recovery_lv(p)` scales from Lv 1..10 for Swordman and Knight.
    - Adds `+5 * lv` HP per natural regeneration tick in `ro_tick` and boosts potion healing in `ro_use_item` by `+10% * lv` (up to `2x` healing at Lv 10).
  - **`SM_SWORD` (`Sword Mastery` Lv 1..10):**
    - `ro_weapon_mastery_atk(p)` adds `+4 * lv` flat mastery ATK (up to `+40` ATK) in `player_damage` for Swordman and Knight.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified `SM_BASH` Lv 1..10 SP/ATK/HIT curves, `SM_RECOVERY` Lv 10 doubling Red Potion healing (`>= 90 HP`), and `SM_SWORD` `+40` flat ATK bonus.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A3`):**
> - **Wat ik heb gebouwd/opgelost:** De klassieke Swordsman- en Knight-vaardigheden (`Bash` Lv 1-10, `Increase HP Recovery` en `Sword Mastery`) zitten nu met de originele pre-renewal formules in het gevechtssysteem.
> - **Wat jij hiervan merkt in het spel:** Als Swordsman of Knight wordt je `Bash`-aanval steeds krachtiger (tot 400% schade op Lv 10), sla je harder dankzij Sword Mastery (+40 ATK) en herstellen zowel je natuurlijke HP-regeneratie als drankjes tot twee keer zoveel HP.
> - **Hoe je het kunt testen:** Gebruik `X` (`Bash`) in gevechten als Swordsman/Knight en drink een Red Potion om het extra HP-herstel te zien.
> - **Volgende stap:** `WP-A4` (Equipment System: Wapens & Pantsers uitrusten vanuit je rugzak).

---

## WP-A4 — Equipment System: Equip/Unequip Weapons & Armor from Inventory

### Technical Verification
- **Workpackage:** `WP-A4` — Equipment System: Equip/Unequip Weapons & Armor from Inventory
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - Added 53 pre-renewal weapon and armor definitions (`EQUIP_SPECS[]` in `engine/core.c`, matching `db/pre-re/item_db_equip.yml` and `data/conv/db/items.rdb`), covering Daggers (`Knife`, `Cutter`, `Main Gauche`, `Dirk`, `Dagger`, `Stiletto`), 1H Swords (`Sword`, `Falchion`, `Blade`, `Lapier`, `Scimiter`, `Ring Pommel Saber`, `Tsurugi`, `Haedonggum`, `Saber`, `Flamberge`), 2H Swords (`Katana`, `Slayer`, `Bastard Sword`, `Two-Hand Sword`, `Broad Sword`, `Claymore`), Spears (`Javelin`, `Spear`, `Pike`, `Guisarme`, `Glaive`, `Partizan`, `Trident`, `Halberd`, `Lance`), and Armors/Shields (`Cotton Shirt`, `Jacket`, `Adventurer's Suit`, `Mantle`, `Coat`, `Padded Armor`, `Chain Mail`, `Full Plate`, `Guard`, `Buckler`, `Shield`, etc.).
  - Implemented `ro_job_can_equip(RoJobId job_id, int item_id)` enforcing class equipment restrictions (e.g. Novice cannot equip 2H Katana or Chain Mail; Swordman cannot equip Knight-only Flamberge; Knight can equip all).
  - Implemented `ro_equip_item(RoWorld *w, int id)` and `ro_unequip_item(RoWorld *w, int slot)` and wired `ro_use_item` so using an equippable weapon or armor from inventory equips it, updates `weapon_atk` / `weapon_lv` or `armor_def`, and swaps any previously equipped item back into the inventory slot without losing items. An equipped item id is the authority on its own power: `ro_load` re-derives `weapon_atk` / `armor_def` from `equip_weapon` / `equip_armor`, so a save can never mix a stale ATK with a different weapon.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified weapon/armor lookup, Novice/Swordman/Knight class restrictions, inventory swapping (`Sword <-> Katana <-> Flamberge`, `Adventurer's Suit <-> Chain Mail`), and unequipping.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A4`):**
> - **Wat ik heb gebouwd/opgelost:** Je kunt nu 53 verschillende pre-renewal wapens en pantsers (zoals Swords, Katana's, Speren, Chain Mail en Full Plate) direct vanuit je inventaris aantrekken en wisselen.
> - **Wat jij hiervan merkt in het spel:** Wanneer je een wapen of pantser gebruikt in je Item-menu, trekt je personage het direct aan, gaat je oude uitrusting netjes terug in je rugzak, en stijgen je aanvalskracht (ATK) en verdediging (DEF) meteen; ook controleert het spel of jouw klasse het item mag dragen.
> - **Hoe je het kunt testen:** Koop of pak een wapen of pantser op, open je inventaris en selecteer het item om het aan te trekken en je nieuwe ATK/DEF in het Status-scherm te bekijken.
> - **Volgende stap:** `WP-A5` (End-to-End Job & Combat Soak Test Suite).

---

## WP-A5 — End-to-End Job & Combat Soak Test Suite

### Technical Verification
- **Workpackage:** `WP-A5` — End-to-End Job & Combat Soak Test Suite
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c`
- **Implementation Summary:**
  - Extended `engine/test_gameplay.c` with a full progression soak test simulating a player from Novice Base Lv 1 / Job Lv 1 through combat to Job Lv 10 -> advancing at the Job Changer NPC to Swordman -> equipping Katana and Padded Armor -> fighting monsters to Job Lv 40+ (unlocking `Bash` Lv 10, `SM_RECOVERY` Lv 10, and `SM_SWORD` Lv 10) -> advancing to Knight -> equipping Lance (ATK 185) and Full Plate (DEF 10) -> saving and reloading a v6 save with 100% state fidelity.
  - Extended `engine/test_regress.c` so the 4,000 bit-flipped save fuzzer validates `ro_job_is_valid(p->job_id)`, `p->job_level` bounds, and `equip_weapon` / `equip_armor` validity before running 400 simulation ticks per fuzzed save, plus explicit v5 -> v6 backwards-compatibility checks.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings, all headless, regression, soft_gfx, gameplay, job, and mob_scan suites green)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - Memory & Sanitizer status: 0 leaks / 0 UBSan/ASan errors across all suites and 4,000 fuzzed saves x 400 ticks.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A5`):**
> - **Wat ik heb gebouwd/opgelost:** Een uitgebreide automatische duurtest (soak-test) gebouwd die een volledige speelsessie van Novice Lv 1 tot en met een volwaardige Knight met zware uitrusting en duizenden beschadigde save-bestanden achter elkaar doorrekent.
> - **Wat jij hiervan merkt in het spel:** De volledige keten van vechten, levelen, van baan wisselen, wapens/pantsers aantrekken en opslaan/laden is nu automatisch doorgelicht op stabiliteit en geheugenveiligheid voordat we straks één grote fysieke Miyoo-test doen.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om alle tests en de volledige Novice -> Swordsman -> Knight simulatie in enkele seconden groen te zien slagen.
> - **Volgende stap:** Klaar voor samenvoeging met Track B (`WP-B1` t/m `WP-B5`).

---

## Reviewvolgingen (PR #71 code review)

Na de eerste review zijn deze punten rechtgezet; alle suites hieronder zijn daarna opnieuw gedraaid.

- **Bash mag nooit zwakker worden door een baanwissel.** De Novice-baseline (`bash_lv == 0`, 160% ATK / +25 HIT) is precies `SM_BASH` Lv 2 (ATK) en Lv 5 (HIT). Een baanwissel zet `bash_lv` daarom op minimaal 5 en verlaagt nooit een skill-level; een nieuwe test bewaakt dat.
- **`SM_SWORD` voor Knight is terug op de echte bovengrens.** Was `40 + 4 * lv` (tot +80), nu +40 — het maximum van de skill in rAthena. De skill-levels blijven behouden na de overstap naar Knight (net als `SM_RECOVERY` Lv 10), in plaats van terug te vallen.
- **`bash_lv` groeit nu zoals gedocumenteerd** (`5 + (job_level - 1) / 4`, Lv 10 vanaf JLv 21) en wordt in `ro_recalc_stats` afgeleid, zodat level-up, baanwissel en save-load hetzelfde uitkomen.
- **Uitrusting is de baas over zijn eigen waarde.** `ro_load` herberekent `weapon_atk` / `armor_def` uit `equip_weapon` / `equip_armor`; een v6-save kan dus geen oude ATK met een ander wapen combineren.
- **`ro_item_weapon_atk` / `ro_item_armor_def`** lezen niet langer het genezingsveld `hp_min` als ATK/DEF.
- **`ro_jobs.c` wordt gelinkt in plaats van ge-`#include`d**, zodat geen enkel target de `ro_job_*`-symbolen dubbel definieert.
- **Mastery-ATK telt mee vóór de DEF-vermindering** (zoals rAthena), niet erachter.
- **Soak-loops hebben een bovengrens**, zodat een kapotte job-level-up de suite laat falen in plaats van te laten hangen.

### Herverificatie
- `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings) — `test_headless` 42/42, `test_regress`, `test_soft`, `test_gameplay`, `test_jobs` 45/45
- `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
- `bash tools/hostcheck.sh`: **PASS** (host-integratie + alle negatieve cases)
- `bash build.sh content`: **PASS** (82/82), `bash build.sh shops`: **PASS**, `bash build.sh host`: **PASS**
- `python3 tools/test_device_harness.py` 52/52, `tools/test_startgate.py` 32/32, `tools/test_board.py` en `tools/board.py check`: **PASS**
- Device status: **NOT RUN (deferred to milestone hardware test)**
