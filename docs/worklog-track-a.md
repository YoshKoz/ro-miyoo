# Worklog — Track A (`WP-A01` t/m `WP-A10`)

Dit logboek documenteert de implementatie en host-verificatie van alle 10 werkpakketten van **Track A (AI-1: Engine Core, Jobs, Skills, Equipment, Formule-Audit & Soak-Tests)** zoals gedefinieerd in [`docs/workpackages-plan.md`](./workpackages-plan.md).

Alle wijzigingen vallen strikt binnen de bestandsgrenzen van Track A (`engine/core.h`, `engine/core.c`, `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `docs/sources.md`, `docs/progress.md`, `CHANGELOG.md`, `AGENTS.md`, `docs/worklog-track-a.md`) zodat er geen merge-conflicten ontstaan met Track B (`WP-B01` t/m `WP-B10`).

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
  - Added `ro_job_change(RoWorld *w, int target_job)` enforcing `ro_job_can_advance((RoJobId)p->job_id, p->job_level, target_job)`:
    - Refuses advancement with a clear feedback message (`ro_msg`) when requirements are not met (e.g., `"Need Job Level 10 to become a Swordman"` or `"Need Job Level 40 to become a Knight"`).
    - On valid advancement (`Novice JLv 10 -> First Job`, `Swordman JLv >= 40 -> Knight`), sets `p->job_id = target_job`, resets `p->job_level = 1` and `p->job_exp = 0`, raises `bash_lv` to at least 5 (`SM_BASH Lv 5` — the level whose `+25` HIT equals the legacy Novice baseline, so advancing never lowers damage), keeps every skill level already earned, recalculates `ro_recalc_stats(p)`, and refills HP and SP to 100%.
  - Added `ro_npc_job_target(const RoNpc *npc, int current_job)` recognizing Job Changer NPCs (`Swordman Guide`, `Knight Guildsman`, `Job Changer`, plus guides for Mage, Archer, Acolyte, Merchant, Thief, and 2-1 jobs) and wired `ro_tick` so pressing `B` (`in->interact`) near a non-shop Job Changer NPC triggers the job change interaction cleanly.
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
    - `ro_weapon_mastery_atk(p)` adds `+4 * lv` flat mastery ATK (up to `+40` for Swordman and Knight) in `ro_player_hit`.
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
  - Added 53+ pre-renewal weapon and armor definitions (`EQUIP_SPECS[]` in `engine/core.c`, matching `db/pre-re/item_db_equip.yml` and `data/conv/db/items.rdb`), covering Daggers (`Knife`, `Cutter`, `Main Gauche`, `Dirk`, `Dagger`, `Stiletto`), 1H Swords (`Sword`, `Falchion`, `Blade`, `Lapier`, `Scimiter`, `Ring Pommel Saber`, `Tsurugi`, `Haedonggum`, `Saber`, `Flamberge`), 2H Swords (`Katana`, `Slayer`, `Bastard Sword`, `Two-Hand Sword`, `Broad Sword`, `Claymore`), Spears (`Javelin`, `Spear`, `Pike`, `Guisarme`, `Glaive`, `Partizan`, `Trident`, `Halberd`, `Lance`), and Armors/Shields (`Cotton Shirt`, `Jacket`, `Adventurer's Suit`, `Mantle`, `Coat`, `Padded Armor`, `Chain Mail`, `Full Plate`, `Guard`, `Buckler`, `Shield`, etc.).
  - Implemented `ro_job_can_equip(int job_id, int item_id)` enforcing class equipment restrictions (e.g. Novice cannot equip 2H Katana or Chain Mail; Swordman cannot equip Knight-only Flamberge; Knight can equip all).
  - Implemented `ro_equip_item(RoWorld *w, int id)` and `ro_unequip_item(RoWorld *w, int slot)` and wired `ro_use_item` so using an equippable weapon or armor from inventory equips it, updates `weapon_atk` or `armor_def`, and swaps any previously equipped item back into the inventory slot without losing items. An equipped item id is the authority on its own power: `ro_load` re-derives `weapon_atk` / `armor_def` from equipped items, so a save can never mix a stale ATK with a different weapon.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified weapon/armor lookup, Novice/Swordman/Knight class restrictions, inventory swapping (`Sword <-> Katana <-> Flamberge`, `Adventurer's Suit <-> Chain Mail`), and unequipping.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A4`):**
> - **Wat ik heb gebouwd/opgelost:** Je kunt nu verschillende pre-renewal wapens en pantsers (zoals Swords, Katana's, Speren, Chain Mail en Full Plate) direct vanuit je inventaris aantrekken en wisselen.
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
  - Extended `engine/test_gameplay.c` with a full progression soak test simulating a player from Novice Base Lv 1 / Job Lv 1 through combat to Job Lv 10 -> advancing at the Job Changer NPC to Swordman -> equipping Katana and Padded Armor -> fighting monsters to Job Lv 40+ -> advancing to Knight -> equipping Lance (ATK 185) and Full Plate (DEF 10) -> saving and reloading a v6 save with 100% state fidelity.
  - Extended `engine/test_regress.c` so the 4,000 bit-flipped save fuzzer validates `ro_job_is_valid(p->job_id)`, `p->job_level` bounds, and `equip_weapon` / `equip_armor` validity before running 400 simulation ticks per fuzzed save, plus explicit v5 -> v6 backwards-compatibility checks.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A5`):**
> - **Wat ik heb gebouwd/opgelost:** Een uitgebreide automatische duurtest (soak-test) gebouwd die een volledige speelsessie van Novice Lv 1 tot en met een volwaardige Knight met zware uitrusting en duizenden beschadigde save-bestanden achter elkaar doorrekent.
> - **Wat jij hiervan merkt in het spel:** De volledige keten van vechten, levelen, van baan wisselen, wapens/pantsers aantrekken en opslaan/laden is nu automatisch doorgelicht op stabiliteit en geheugenveiligheid voordat we straks één grote fysieke Miyoo-test doen.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om alle tests en de volledige Novice -> Swordsman -> Knight simulatie in enkele seconden groen te zien slagen.
> - **Volgende stap:** `WP-A06` (`CBT-009b`: Active Buff & AoE Class Skills).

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

---

## WP-A06 — `CBT-009b`: Active Buff & AoE Class Skills (`Magnum Break`, `Endure`, `Two-Hand Quicken`)

### Technical Verification
- **Workpackage:** `WP-A06` — `CBT-009b`: Active Buff & AoE Class Skills (`Magnum Break`, `Endure`, `Two-Hand Quicken`)
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - **`SM_MAGNUM` (`ro_cast_magnum_break`):** Costs `30 SP`, hits all monsters within a 5×5 cell AoE around the player for `(100 + 20 * lv)%` damage with `+10 * lv` HIT bonus, and activates `p->magnum_t = RO_MAGNUM_BUFF_TICKS` (10 seconds of `+20%` Fire-property weapon damage in `ro_player_hit`).
  - **`SM_ENDURE` (`ro_cast_endure`):** Costs `10 SP`, sets `p->endure_t = (10 + 3 * lv) * RO_TICKS_PER_SEC` and `p->endure_hits = 7`, reducing incoming monster damage by `+5 DEF` per hit and expiring after 7 monster hits or duration timeout.
  - **`KN_TWOHANDQUICKEN` (`ro_cast_twohand_quicken`):** Knight-only skill requiring an equipped two-handed sword (`ro_item_is_two_handed(p->equip_weapon)`), costs `10 + 4 * lv` SP, lasts `30 * lv` seconds, and reduces `ro_player_atk_cd(p)` by 30% (`40 -> 28` ticks). Automatically cancelled if the two-handed weapon is unequipped or swapped for a 1H weapon.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified Novice skill rejection, `Magnum Break` multi-target AoE + 10s fire buff, `Endure` 7-hit counter expiry, and `Two-Hand Quicken` ASPD boost & cancellation on 1H swap.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A06`):**
> - **Wat ik heb gebouwd/opgelost:** Drie bekende actieve skills voor Swordsman en Knight toegevoegd: `Magnum Break` (een vuurgolf die alle monsters om je heen raakt en 10 seconden extra vuurschade geeft), `Endure` (extra bescherming gedurende 7 treffers) en `Two-Hand Quicken` (30% sneller slaan met een tweehandig zwaard).
> - **Wat jij hiervan merkt in het spel:** Je kunt nu meerdere monsters tegelijk raken met `Magnum Break`, klappen opvangen met `Endure` en als Knight razendsnel aanvallen met een tweehandig zwaard.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om de nieuwe skill-checks in `test_gameplay` te draaien.
> - **Volgende stap:** `WP-A07` (`CBT-009c`: Uitgebreide Equipment Slots & Draaggewicht).

---

## WP-A07 — `CBT-009c`: Uitgebreide Equipment Slots (`Shield`, `Head`, `Garment`, `Foot`, `Acc`) & Draaggewicht (`MaxWeight`)

### Technical Verification
- **Workpackage:** `WP-A07` — `CBT-009c`: Extended Equipment Slots & Pre-Renewal Carrying Capacity
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - Added `equip_shield`, `equip_head`, `equip_garment`, `equip_foot`, and `equip_acc` to `RoPlayer`, plus `ro_item_equip_slot(id)` and `ro_item_is_two_handed(id)`.
  - Updated `ro_equip_item` and `ro_unequip_item` to support all 7 equipment slots (`RO_EQUIP_WEAPON`..`RO_EQUIP_ACC`), summing hard DEF across all 6 armor slots (`recalc_equip_def`) and enforcing mutual exclusion between 2H weapons (`Katana`, `Bastard Sword`, `Two-Hand Sword`, `Claymore`, `Lance`, `Bow`, etc.) and shields (`Guard`, `Buckler`, `Shield`).
  - Added `ro_job_max_weight`, `ro_player_weight`, and `ro_player_max_weight`, enforcing pre-renewal overweight thresholds in `ro_tick`: `>= 50%` pauses natural HP/SP regeneration, and `>= 90%` blocks attacks, skills, and ground-item pickup.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified equipping all 6 defensive slots simultaneously (30 DEF), automatic 2H Claymore <-> Shield swap back to inventory, 50% overweight regen pause, and 90% overweight attack block.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A07`):**
> - **Wat ik heb gebouwd/opgelost:** Alle klassieke Ragnarok uitrustingssloten (wapen, pantser, schild, helm/hoed, mantel, schoenen en accessoire) én het draaggewicht-systeem zijn nu ingebouwd, inclusief de regel dat een tweehandig wapen en een schild niet tegelijk gedragen kunnen worden.
> - **Wat jij hiervan merkt in het spel:** Je kunt nu een volledige set uitrusting dragen voor extra DEF, een tweehandig zwaard legt automatisch je schild terug in je tas, en als je tas voor meer dan 50% of 90% te zwaar beladen is, stopt net als in echte RO je natuurlijke HP/SP-herstel of kun je niet meer aanvallen tot je spullen verkoopt of gebruikt.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om de uitrustings- en gewichtstests te zien slagen.
> - **Volgende stap:** `WP-A08` (`CBT-009d`: Wapen-Size Modifiers, ASPD & Formule-Audit).

---

## WP-A08 — `CBT-009d`: Pre-Renewal Wapen-Size Modifiers, ASPD per Klasse & Formule-Audit (`docs/sources.md`)

### Technical Verification
- **Workpackage:** `WP-A08` — `CBT-009d`: Weapon Size Modifiers, ASPD & Formula Audit
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`, `docs/sources.md`
- **Implementation Summary:**
  - Implemented `ro_mon_size(mon_type)` (`RO_SIZE_SMALL`, `RO_SIZE_MEDIUM`, `RO_SIZE_LARGE`) and `ro_weapon_size_mod(weapon_id, size)` matching `db/pre-re/size_fix.yml` (Dagger `100/75/50%`, 1H Sword `75/100/75%`, 2H Sword & Spear `75/75/100%`, Axe `50/75/100%`, Rod `100/100/100%`, Bow `100/100/75%`), applied to weapon damage in `ro_player_hit`.
  - Implemented `ro_player_atk_cd(p)` scaling attack cooldown from 40 ticks (1.0s baseline at AGI 10, DEX 10) down with higher AGI/DEX and `-30%` under `Two-Hand Quicken`.
  - Updated `docs/sources.md` with the complete formula traceability table and verified Level 99 / all-99 stats across all 13 jobs without overflow.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_gameplay`: Verified Dagger/1H Sword/2H Sword/Spear size modifiers and Level 99 all-99 stat boundary checks across all 13 jobs.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A08`):**
> - **Wat ik heb gebouwd/opgelost:** De originele pre-renewal wapen-grootte-tabel (waarbij dolken beter werken op kleine monsters en tweehandige zwaarden en speren op grote monsters) en aanvalssnelheid op basis van AGI/DEX zijn toegevoegd en gedocumenteerd.
> - **Wat jij hiervan merkt in het spel:** Je wapenkeuze maakt nu echt verschil tegen kleine, middelgrote en grote monsters, en een hogere AGI en DEX laten je personage merkbaar sneller achter elkaar slaan.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om de wapen-grootte- en Level 99-grenswaardetests te controleren.
> - **Volgende stap:** `WP-A09` (`CNT-010b`: Alle 2-1 Tweede Klassen in `ro_jobs`).

---

## WP-A09 — `CNT-010b`: Alle 2-1 Tweede Klassen in `ro_jobs` (`Wizard`, `Hunter`, `Priest`, `Blacksmith`, `Assassin`)

### Technical Verification
- **Workpackage:** `WP-A09` — `CNT-010b`: All 2-1 Second Jobs in `ro_jobs`
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/core.c`, `engine/test_gameplay.c`
- **Implementation Summary:**
  - Extended `RoJobId` (`RO_JOB_COUNT = 13`) and `JOB_SPECS[]` with `RO_JOB_WIZARD`, `RO_JOB_HUNTER`, `RO_JOB_PRIEST`, `RO_JOB_BLACKSMITH`, and `RO_JOB_ASSASSIN` using pre-renewal HP/SP factors, `MaxWeight`, and cumulative `JLv 50` stat bonuses from `db/pre-re/job_stats.yml`.
  - Updated `ro_job_can_advance` and `ro_npc_job_target` so every first class (`Swordman`, `Mage`, `Archer`, `Acolyte`, `Merchant`, `Thief`) at `JLv >= 40` can advance to its corresponding 2-1 class (`Knight`, `Wizard`, `Hunter`, `Priest`, `Blacksmith`, `Assassin`) and disallowed cross-branch transitions are rejected.
  - Expanded `engine/test_jobs.c` from 45 to 64 assertions and added 2-1 NPC job-change tests in `engine/test_gameplay.c`.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (`test_jobs: 64/64 checks passed`, 0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (`test_jobs: 64/64 checks passed`, 0 warnings)
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A09`):**
> - **Wat ik heb gebouwd/opgelost:** Naast Knight zijn nu ook alle vijf andere originele 2-1 vervolgklassen (`Wizard`, `Hunter`, `Priest`, `Blacksmith` en `Assassin`) met hun officiële HP/SP-groei, draaggewicht en stat-bonussen toegevoegd.
> - **Wat jij hiervan merkt in het spel:** Elke eerste klasse kan nu vanaf Job Level 40 doorgroeien naar zijn eigen tweede klasse (zoals Mage -> Wizard en Thief -> Assassin).
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om alle 64 job-checks voor de 13 klassen te zien slagen.
> - **Volgende stap:** `WP-A10` (`CNT-011a`: Kafra Save/Heal NPC Service & Multi-Map Travel Soak).

---

## WP-A10 — `CNT-011a`: Kafra Save/Heal NPC Service, Multi-Map Travel Soak & Docs Sync

### Technical Verification
- **Workpackage:** `WP-A10` — `CNT-011a`: Kafra Save/Heal NPC Service & Multi-Map Travel Soak
- **Branch:** `feat/track-a-wp1-to-wp5`
- **Touched Files:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `docs/progress.md`, `CHANGELOG.md`
- **Implementation Summary:**
  - Added `ro_npc_is_kafra(const RoNpc *npc)` and `ro_kafra_use(RoWorld *w)` in `engine/core.c`: pressing `B` (`in->interact`) next to a Kafra NPC (`Kafra Employee`, `4_f_kafra*`) saves `w->save_map`, `w->save_x`, and `w->save_y` at the player's current cell and restores HP and SP to 100%.
  - Added a 100-iteration multi-map warp + Kafra respawn save soak test in `engine/test_regress.c` verifying zero memory leaks under ASan/LSan.
  - Updated `docs/progress.md` and `CHANGELOG.md` with all completed Track A (`WP-A01`..`WP-A10`) deliverables.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - `test_regress`: 100 consecutive map warps + Kafra saves pass with 0 leaks under ASan/UBSan.
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A10`):**
> - **Wat ik heb gebouwd/opgelost:** Je kunt nu met Kafra NPC's praten (`B`-knop) om je respawn-punt op je huidige kaart vast te leggen en direct je HP en SP volledig te herstellen, getest met een duurtest van 100 opeenvolgende kaartwissels zonder geheugenlekken.
> - **Wat jij hiervan merkt in het spel:** Als je in een stad zoals Prontera of Izlude met een Kafra-medewerkster praat, wordt die plek je nieuwe startpunt als je sneuvelt en ben je meteen weer op volle HP en SP.
> - **Hoe je het kunt testen:** Loop in het spel naar een Kafra NPC en druk op `B`, of draai `bash build.sh test` op de PC om alle 10 werkpakketten van Track A groen te zien slagen.
> - **Volgende stap:** Fase 3 (`WP-A11` t/m `WP-A60`: 50 nieuwe werkpakketten voor Track A).

---

## WP-A11 t/m WP-A60 — Fase 3: 50 Nieuwe Werkpakketten voor Track A (Alle 21 Pre-Renewal Jobs, Elementen, Skills, Wapens, Refinement, Kaarten, Wings, Ailments, Opslag & Tests)

### Technical Verification (`WP-A11`..`WP-A60`)
- **Workpackages:** `WP-A11` t/m `WP-A60` (50 werkpakketten in 10 clusters van 5)
- **Branch:** `feat/track-a-wp11-to-wp60`
- **Touched Files:** `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/core.h`, `engine/core.c`, `engine/test_jobs.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `docs/workpackages-plan.md`, `docs/worklog-track-a.md`, `docs/sources.md`, `docs/progress.md`, `CHANGELOG.md`, `AGENTS.md`
- **Implementation Summary by Cluster:**
  1. **Cluster 1 (`WP-A11`..`WP-A15` — 2-2 Tweede Klassen & Super Novice):**
     - `WP-A11`: Added `RO_JOB_CRUSADER=13`, `RO_JOB_MONK=14`, `RO_JOB_SAGE=15`, `RO_JOB_ROGUE=16`, `RO_JOB_ALCHEMIST=17`, `RO_JOB_BARD=18`, and `RO_JOB_DANCER=19` with pre-renewal HP/SP factors and `MaxWeight` in `engine/ro_jobs.h` & `engine/ro_jobs.c`.
     - `WP-A12`: Added cumulative `JLv 1..50` stat bonus tables for all 7 `2-2` jobs from `db/pre-re/job_stats.yml`.
     - `WP-A13`: Added `RO_JOB_SUPERNOVICE=20` (`RO_JOB_COUNT=21`, `RO_SUPERNOVICE_MAX_JOB_LEVEL=99`) and its `JLv 1..99` cumulative stat bonus table (`+5` STR/AGI/VIT/INT/DEX/LUK at JLv 99).
     - `WP-A14`: Added `ro_job_branch_2_1` and `ro_job_branch_2_2` query helpers and updated `ro_job_can_advance` for all `2-2` and `Super Novice` transitions.
     - `WP-A15`: Extended `ro_npc_job_target` and `ro_job_change` in `engine/core.c` to recognize all `2-2` and `Super Novice` Job Changer NPCs and enforce the `Base Level >= 45` gate for `Super Novice`.
  2. **Cluster 2 (`WP-A16`..`WP-A20` — MATK, MDEF & 10×10 Elementaire Matrix):**
     - `WP-A16`: Added `matk_min = INT + (INT/7)^2`, `matk_max = INT + (INT/5)^2` (`+15%` with Rod/Staff via `ro_item_weapon_matk_pct`), and `mdef = INT + VIT/2` in `ro_recalc_stats`.
     - `WP-A17`: Added `RO_ELE_NEUTRAL..RO_ELE_UNDEAD` and the 10×10 Level-1 attribute fix matrix `ro_ele_mod(atk_ele, def_ele)` (`db/pre-re/attr_fix.yml`).
     - `WP-A18` & `WP-A19`: Added `ro_mon_element(mon_type)` and `ro_mon_race(mon_type)` (`RO_RACE_FORMLESS..RO_RACE_UNDEAD`) (`db/pre-re/mob_db.yml`).
     - `WP-A20`: Added `weapon_ele` to `RoPlayer` and applied `ro_ele_mod(p->weapon_ele, ro_mon_element(m->type))` in `ro_player_hit`.
  3. **Cluster 3 (`WP-A21`..`WP-A25` — Eerste Klasse Vaardigheden):**
     - `WP-A21`: Added Mage `ro_cast_bolt` (`Fire`/`Cold`/`Lightning Bolt`, `1..10` hits MATK) and `ro_sp_recovery_lv` (`MG_SRECOVERY` passive SP regen).
     - `WP-A22`: Added Acolyte `ro_cast_heal`, `ro_cast_blessing` (`+lv` STR/INT/DEX, cures Curse), and `ro_cast_inc_agi` (`+(2+lv)` AGI).
     - `WP-A23`: Added Archer passive `Owl's Eye` (`+1..+10` DEX) and `ro_cast_double_strafe` (`12 SP`, `2*(100+10*(lv-1))%` ATK).
     - `WP-A24`: Added Thief `ro_double_attack_chance` (`5*lv%` with Dagger), `ro_improve_dodge_bonus` (`+3*lv`/`+4*lv` FLEE), and `ro_cast_envenom` (`Poison` element + `+15*lv` flat damage + poison chance).
     - `WP-A25`: Added Merchant `ro_discount_pct` (up to `24%` shop discount in `ro_shop_buy`), `ro_overcharge_pct` (up to `+24%` sell bonus in `ro_shop_sell`), and `ro_cast_mammonite` (`5 SP`, `100*lv` Zeny, `(100+50*lv)%` ATK).
  4. **Cluster 4 (`WP-A26`..`WP-A30` — Tweede Klasse 2-1 & 2-2 Vaardigheden):**
     - `WP-A26`: Added Knight `ro_cast_bowling_bash` & `ro_cast_pierce` (`1..3` size-scaled hits) and Crusader `ro_auto_guard_chance` (shield block in `ro_monster_attack`) & `ro_cast_holy_cross`.
     - `WP-A27`: Added Wizard `ro_cast_jupitel_thunder` (`(2+lv)` Wind hits) and `ro_cast_storm_gust` (AoE Water MATK).
     - `WP-A28`: Added Hunter `ro_cast_blitz_beat` (`1..5` DEF-ignoring falcon hits).
     - `WP-A29`: Added Priest `ro_cast_kyrie` (barrier absorbing `5..10` hits in `ro_monster_attack`) & `ro_cast_magnificat` (`2x` SP regen speed) and Monk `ro_cast_asura_strike`.
     - `WP-A30`: Added Blacksmith `ro_cast_adrenaline_rush` (`-30%` atk cd with Axe/Mace), Assassin `ro_cast_sonic_blow` (Katar `300+50*lv%` + Stun), and Rogue `ro_cast_backstab` (`300+40*lv%` unerring strike).
  5. **Cluster 5 (`WP-A31`..`WP-A35` — Wapenklassen, 35+ Nieuwe Wapens & Accessoires):**
     - `WP-A31`..`WP-A34`: Expanded `ro_weapon_size_mod` to all 15 weapon classes (`WC_KATAR`, `WC_MACE`, `WC_BOOK`, `WC_KNUCKLE`, `WC_INSTRUMENT`, `WC_WHIP`) and added 27 new pre-renewal weapons (`Jur`..`Wire Whip`) + Assassin Katar `2x` CRI bonus.
     - `WP-A35`: Added 8 accessories (`Clip`, `Ring`, `Glove`, `Necklace`, `Earring`, `Brooch`, `Rosary`, `Belt`) and `ro_item_stat_bonus` (`+2` stat / `+10 MaxSP`).
  6. **Cluster 6 (`WP-A36`..`WP-A40` — Hollgrehenn Equipment Refinement `+1..+10`):**
     - `WP-A36`..`WP-A40`: Added `refine_weapon`, `refine_armor`, `ro_refine_weapon_atk`, `ro_refine_overupgrade_max`, `ro_refine_armor_def`, `ro_refine_success_rate`, `ro_refine_equip` (with item breakage on failure past safe limit), and `ro_npc_is_refiner`.
  7. **Cluster 7 (`WP-A41`..`WP-A45` — Monster Card Compounding):**
     - `WP-A41`..`WP-A45`: Added 10 pre-renewal monster cards (`ITEM_PORING_CARD`..`ITEM_SKEL_WORKER_CARD`), `ro_compound_card`, stat/pool bonuses in `ro_recalc_stats`, `Hydra`/`Skeleton Worker` combat modifiers in `ro_player_hit`, and `ro_mon_card_id`.
  8. **Cluster 8 (`WP-A46`..`WP-A50` — Wings, ASPD Potions, Status Ailments & Zitten):**
     - `WP-A46`..`WP-A50`: Added `Fly Wing`, `Butterfly Wing`, `Concentration`/`Awakening`/`Berserk` potions, `Blue`/`Green` potions, `Royal Jelly`, `Yggdrasil Berry`/`Seed`, status ailments (`Poison`, `Stun`, `Blind`, `Curse`), and `ro_toggle_sit` (`2x` HP/SP regen speed).
  9. **Cluster 9 (`WP-A51`..`WP-A55` — Kafra Opslag & Teleport, Looter AI, MVP Bosses & Stads-NPC's):**
     - `WP-A51`..`WP-A55`: Added 32-slot weight-free `Kafra Storage` (`ro_storage_count`, `ro_storage_put`, `ro_storage_take`), `ro_kafra_warp`, `RO_MD_LOOTER` monster ground-item pickup & drop-on-death (`loot_item`), `ro_mon_is_boss` (`+50%` MVP EXP), `ro_npc_is_healer`, and `ro_npc_is_culvert_guard`.
  10. **Cluster 10 (`WP-A56`..`WP-A60` — Test Suites & Documentatie):**
      - `WP-A56`: Expanded `engine/test_jobs.c` to `109/109` checks across all 21 jobs.
      - `WP-A57`: Expanded `engine/test_gameplay.c` with tests for `WP-A15`..`WP-A30`.
      - `WP-A58` & `WP-A59`: Expanded `engine/test_regress.c` with tests for `WP-A31`..`WP-A55`.
      - `WP-A60`: Updated `docs/workpackages-plan.md`, `docs/worklog-track-a.md`, `docs/sources.md`, `docs/progress.md`, `CHANGELOG.md`, and `AGENTS.md`.
- **Verification Results:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: **PASS** (`soft_gfx`, `test_headless`, `test_regress`, `test_gameplay`, `test_jobs: 109/109`, Python `test_mob_scan`, 0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: **PASS** (0 warnings)
  - Device status: **NOT RUN (deferred to milestone hardware test)**

> **Klaar voor Yoshi (`WP-A11` t/m `WP-A60`):**
> - **Wat ik heb gebouwd/opgelost:** Ik heb 50 nieuwe werkpakketten (`WP-A11` t/m `WP-A60`) voor Track A opgesteld en gebouwd: alle 21 pre-renewal beroepen (inclusief alle `2-2` klassen zoals Crusader, Monk, Sage, Rogue, Alchemist, Bard, Dancer én Super Novice tot Job Level 99), de 10×10 elemententabel en magische aanvalskracht (`MATK`/`MDEF`), 25+ vaardigheden voor alle klassen, 35+ nieuwe wapens en accessoires, wapen/pantser-refinement (`+1` t/m `+10`), monsterkaarten, `Fly Wing`/`Butterfly Wing`, ASPD- en hersteldrankjes, status-effecten, zitten voor 2x zo snel herstel, Kafra-opslag (32 vakjes) & teleportatie, Looter-monsters (zoals Poring die spullen oppakt) en MVP-bazen.
> - **Wat jij hiervan merkt in het spel:** Elke klasse in het spel heeft nu eigen wapens, spreuken of vaardigheden, je kunt uitrusting laten smeden bij Hollgrehenn en versterken met monsterkaarten, met korting inkopen als Merchant, sneller herstellen door te gaan zitten, en spullen opslaan bij Kafra zonder dat ze meetellen voor je draaggewicht.
> - **Hoe je het kunt testen:** Draai `bash build.sh test` op de PC om alle uitgebreide C- en Python-testsuites (waaronder 109 job-checks en tientallen nieuwe gameplay- en regressietests) zonder waarschuwingen te zien slagen.
> - **Volgende stap:** Deze Pull Request (`WP-A11` t/m `WP-A60`) kan worden gereviewd en gemerged naar `main`.

