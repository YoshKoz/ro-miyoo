# Gecoördineerd 2x10 AI Werkpakketten- & Rapportageplan — RO Miyoo

**Verplicht vóór iedere taak:** lees de actuele [docs/SAMENWERKING.md](../SAMENWERKING.md) op GitHub main. Die pagina bepaalt reserveringen, exclusieve bestandsgrenzen, één integrator voor gedeelde documentatie en de gezamenlijke afronding van PR #81/#82. Claim geen werk uitsluitend in een lokale branch.

Dit document regelt de werkverdeling, bestandsgrenzen en integratie-afspraken om overlap en merge-conflicten te beperken en het vaste rapportageformat tussen de twee samenwerkende AI-agenten op `YoshKoz/ro-miyoo`.

> **Belangrijke randvoorwaarde van Yoshi:**
> Fysieke Miyoo Mini Plus hardwaretests worden **uitgesteld** tot er een grote, volledig softwarematig geteste build staat. Elke AI verifieert zijn werkpakketten daarom uitputtend op de host (`bash build.sh test` onder zowel `gcc` als `clang` met `-Werror`, ASan/UBSan, `tools/hostcheck.sh` en de Python/C-testsuites).

---

## 1. Architectuur van de Samenwerking (Strict File Ownership)

Om te voorkomen dat twee AI's tegelijkertijd in dezelfde C- of Python-bestanden werken en merge-conflicten veroorzaken, zijn de **20 werkpakketten (2 × 10)** opgedeeld in twee strikt gescheiden sporen (**Track A** en **Track B**):

| Spoor | Verantwoordelijke AI | Domein | Exclusieve Bestanden (Touch Points) |
| :--- | :--- | :--- | :--- |
| **Track A (`WP-A01` t/m `WP-A10`)** | **AI-1 (Core, Jobs, Skills, Combat & Quests)** | `RoPlayer` job-integratie, Job EXP, Job Change NPC-logica, Swordsman/Knight skills & buffs, 53+ wapens/pantsers & gewicht, combat-formules, 2-1 jobs, save v6 migratie, core soak-tests | `engine/core.h`, `engine/core.c`, `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `docs/sources.md`, `docs/progress.md`, `docs/worklog-track-a.md` |
| **Track B (`WP-B01` t/m `WP-B10`)** | **AI-2 (Pipeline, Assets, UI, Render & Content)** | `ro_mob_scan.py` pipeline-koppeling, 14-map & 2e-regio conversie, HUD/Status/Item/Equip UI, Job sprites & ground drops, warp/decor rendering, content- & golden-frame-tests | `tools/ro_mob_scan.py`, `tools/test_mob_scan.py`, `tools/ro_assets.sh`, `tools/ro_db.py`, `tools/ro_decor.py`, `engine/ui.h`, `engine/ui.c`, `engine/render.h`, `engine/render.c`, `engine/test_ui.c`, `engine/test_ui_golden.h`, `engine/test_content.c`, `tools/check_host_edges.py`, `BUILD.md`, `docs/worklog-track-b.md` |

**Gedeelde documentatie (`CHANGELOG.md`, `AGENTS.md`, `TODO.md`, `BOARD.md`):**
- Elke AI logt voortgang/testbewijs alleen in het exclusief gereserveerde taak- of spoorlogboek. Changelog- en README-teksten gaan als voorstel naar de integrator. Alleen die integrator past gedeelde bestanden achtereenvolgens aan; zie SAMENWERKING.md. Een eigen PR is geen toestemming om zelf bovenaan CHANGELOG.md te schrijven.

---

## 2. De 10 Werkpakketten voor Track A (AI-1: Engine Core, Jobs, Skills, Equipment & Soak-Tests)

### Fase 1: Kern-Jobprogressie & Uitrusting (`WP-A01` t/m `WP-A05` — **AFGEROND in PR #71**)

#### `WP-A01` — `TASK-06`: Job System Integration in `RoPlayer` & Save v6 Migration ✅ *(Klaar in PR #71)*
- **Doel:** Koppel de standalone `engine/ro_jobs.h` / `engine/ro_jobs.c` module aan `RoPlayer` en `ro_recalc_stats` in `engine/core.h` / `engine/core.c`.
- **Opgeleverd:**
  - `job_id`, `job_exp`, `job_exp_next`, `bash_lv`, `equip_weapon` en `equip_armor` toegevoegd aan `RoPlayer`.
  - `ro_recalc_stats` gebruikt `ro_job_bonus_stats`, `ro_job_calc_max_hp` en `ro_job_calc_max_sp` met behoud van exacte Novice-baselines (`40 HP / 11 SP` op Lv 1 alle stats 1).
  - Pre-renewal `NOVICE_JOB_EXP` (JLv 1..10), `FIRST_JOB_EXP` (JLv 1..50) en `SECOND_JOB_EXP` (JLv 1..50) tabellen + Job Level-ups in `ro_kill_monster`.
  - `RO_SAVE_VERSION` verhoogd naar `6` met volledige backwards-compatibiliteit voor `v2`, `v3`, `v4` en `v5` saves.

#### `WP-A02` — `TASK-07`: Job Change Quest / NPC (`Novice -> Swordman -> Knight`) ✅ *(Klaar in PR #71)*
- **Doel:** Maak baanwisseling mogelijk via een Job Changer NPC-interactie in de game-engine.
- **Opgeleverd:**
  - `ro_job_change` en `ro_npc_job_target` (`Swordman Guide`, `Knight Guildsman`, etc.) gekoppeld aan `B` (`in->interact`) in `ro_tick`.
  - Controleert `ro_job_can_advance`: `Novice` op `job_level == 10` -> `Swordman` (`job_level = 1`, `job_exp = 0`, `bash_lv = 1`, volledige HP/SP-refill) en `Swordman` op `job_level >= 40` -> `Knight`.

#### `WP-A03` — `CBT-009a`: Swordsman & Knight Class Skills (`Bash`, `HP Recovery`, `Sword Mastery`) ✅ *(Klaar in PR #71)*
- **Doel:** Geef `Swordman` en `Knight` hun pre-renewal klasse-vaardigheden bovenop de basis-combat.
- **Opgeleverd:**
  - `SM_BASH` Lv 1..10 (`ro_bash_sp_cost`: 8 SP op Lv 1..5, 15 SP op Lv 6..10; `ro_bash_atk_mult`: `100 + 30 * lv`% ATK; `ro_bash_hit_bonus`: `+5 * lv`% HIT).
  - `SM_RECOVERY` (`ro_hp_recovery_lv` Lv 1..10): passieve HP-regen bonus (`+5 * lv` HP per tick) en drankjes-herstelbonus (`+10% * lv`, tot 2x op Lv 10).
  - `SM_SWORD` / Knight Mastery (`ro_weapon_mastery_atk`): vlakke wapen-ATK bonus (`+4 * lv`, maximaal `+40` — de bovengrens van de skill; het niveau blijft behouden na de overstap naar Knight).

#### `WP-A04` — Equipment System Phase 1: Wapens & Pantsers Uitrusten vanuit Inventaris ✅ *(Klaar in PR #71)*
- **Doel:** Maak de `weapon_atk` en `armor_def` velden uit `TASK-05` dynamisch bestuurbaar vanuit de inventaris.
- **Opgeleverd:**
  - 53 pre-renewal wapens en pantsers in `EQUIP_SPECS[]` (conform `db/pre-re/item_db_equip.yml` en `items.rdb`).
  - `ro_equip_item`, `ro_unequip_item` en `ro_job_can_equip` gekoppeld aan `ro_use_item`, inclusief automatische terugwissel van het eerder gedragen item naar de inventaris.

#### `WP-A05` — End-to-End Job & Combat Soak Test Suite ✅ *(Klaar in PR #71)*
- **Doel:** Bewijs softwarematig dat de volledige keten van Novice Lv 1 -> Job Lv 10 -> Swordman -> Job Lv 40+ -> Knight foutloos werkt.
- **Opgeleverd:**
  - 33 nieuwe C-assertions in `test_headless.c`, `test_gameplay.c` en `test_regress.c`, inclusief volledige Novice -> Swordman -> Knight soak-test en 4.000 bit-flip fuzzer met job/equipment-invarianten.

---

### Fase 2: Geavanceerde Skills, Volledige Uitrustingssloten, 2-1 Jobs & Wereld-Soak (`WP-A06` t/m `WP-A10` — Afgerond in PR #71)

#### `WP-A06` — `CBT-009b`: Active Buff & AoE Class Skills (`Magnum Break`, `Endure`, `Two-Hand Quicken`) ✅ *(Klaar in PR #71)*
- **Doel:** Breid het actieve skill-systeem voor `Swordman` en `Knight` uit met pre-renewal AoE- en buff-skills zonder dynamische allocaties in `ro_tick`.
- **Taken:**
  1. Voeg `SM_MAGNUM` (`Magnum Break`): 3×3/5×5 cell AoE rondom de speler (30 SP, cooldown, Fire-property bonus-ATK gedurende 10 seconden).
  2. Voeg `SM_ENDURE` (`Endure`): tijdelijke buff (`endure_t`, +DEF/flinch-immuniteit gedurende tot 7 hits of `(10+3*lv)` seconden).
  3. Voeg `KN_TWOHANDQUICKEN` (`Two-Hand Quicken` voor Knight met 2H-zwaard): verhoogt aanvalssnelheid (verlaagt `ro_player_atk_cd` met 30%).
  4. Voeg unit-tests toe in `engine/test_gameplay.c` voor AoE-bereik, SP-verbruik, buff-timers en cooldowns.
- **Bestanden:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`.

#### `WP-A07` — `CBT-009c`: Uitgebreide Equipment Slots (`Shield`, `Headgear`, `Footgear`, `Garment`, `Accessory`) & Draaggewicht (`MaxWeight`) ✅ *(Klaar in PR #71)*
- **Doel:** Splits uitrusting op in de klassieke RO-sloten (met 2H-wapen vs. Schild-regel) en koppel het pre-renewal draaggewicht (`ro_job_max_weight`).
- **Taken:**
  1. Voeg `ro_item_equip_slot(int id)` en `ro_item_is_two_handed(int id)` toe in `engine/core.c`: het uitrusten van een 2H-zwaard (`Katana`, `Two-Hand Sword`, `Bastard Sword`, `Claymore`, `Lance`, etc.) doet automatisch een eventueel gedragen schild (`Guard`, `Buckler`, `Shield`) terug in de inventaris en andersom.
  2. Voeg `ro_player_weight(const RoPlayer *p)` en `ro_player_max_weight(const RoPlayer *p)` (`ro_job_max_weight(job_id, str)`) toe en blokkeer natuurlijke HP/SP-regeneratie bij `>= 50%` overgewicht en aanvallen/skills/item-pickup bij `>= 90%` overgewicht conform pre-renewal rAthena.
  3. Test 2H/Shield-exclusiviteit en overgewicht-drempels in `engine/test_gameplay.c`.
- **Bestanden:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`.

#### `WP-A08` — `CBT-009d`: Pre-Renewal Wapen-Size Modifiers, ASPD per Klasse & Formule-Audit (`docs/sources.md`) ✅ *(Klaar in PR #71)*
- **Doel:** Sluit kaart `CBT-009` volledig af door pre-renewal wapen-grootte-modifiers (`Small` / `Medium` / `Large`) en klasse-ASPD te implementeren en te documenteren in `docs/sources.md`.
- **Taken:**
  1. Implementeer de pre-renewal wapen-size tabel (`db/pre-re/size_fix.yml`: Dagger `100% / 75% / 50%`, 1H Sword `75% / 100% / 75%`, 2H Sword `75% / 75% / 100%`, Spear `75% / 75% / 100%`) in `ro_player_hit`.
  2. Voeg een overzichtstabel toe aan `docs/sources.md` die elke geïmplementeerde formule koppelt aan de exacte rAthena C++-functie en YAML-tabel.
  3. Voeg grenswaarde- en overflowtests (`Level 99`, `STR/AGI/VIT/INT/DEX/LUK = 99`) toe in `engine/test_gameplay.c`.
- **Bestanden:** `engine/core.h`, `engine/core.c`, `engine/test_gameplay.c`, `docs/sources.md`.

#### `WP-A09` — `CNT-010b`: Alle 2-1 Tweede Klassen in `ro_jobs` (`Wizard`, `Hunter`, `Priest`, `Blacksmith`, `Assassin`) ✅ *(Klaar in PR #71)*
- **Doel:** Breid `engine/ro_jobs.h` en `engine/ro_jobs.c` uit zodat elk van de 6 originele eerste klassen zijn bijbehorende pre-renewal 2-1 vervolgklasse heeft.
- **Taken:**
  1. Voeg `RO_JOB_WIZARD`, `RO_JOB_HUNTER`, `RO_JOB_PRIEST`, `RO_JOB_BLACKSMITH` en `RO_JOB_ASSASSIN` toe aan `RoJobId` en `JOB_SPECS[]` met hun exacte `hp_Factor`, `hp_Multiplicator`, `sp_Factor`, `max_weight` en cumulatieve job-stat-bonussen uit `db/pre-re/job_stats.yml`.
  2. Werk `ro_job_can_advance` en `ro_npc_job_target` bij zodat elke 1e klasse op `JLv >= 40` naar zijn eigen 2-1 klasse kan doorgroeien.
  3. Breid `engine/test_jobs.c` uit met HP/SP- en stat-bonus-assertions voor alle 13 klassen (`Novice` + 6 eerste klassen + 6 tweede klassen).
- **Bestanden:** `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/core.c`.

#### `WP-A10` — `CNT-011a`: Kafra Save/Heal NPC Service, Multi-Map Travel Soak & Docs Sync ✅ *(Klaar in PR #72)*
- **Doel:** Voeg Kafra-interactie (Save Point vastleggen + HP/SP-service) toe en bewijs dat herhaald reizen over kaarten 0 bytes geheugengroei veroorzaakt.
- **Taken:**
  1. Herken `Kafra` NPC's in `ro_tick`: interactie met een Kafra NPC legt `w->save_map`, `w->save_x`, `w->save_y` vast op de huidige locatie en herstelt HP/SP.
  2. Voeg in `engine/test_regress.c` een multi-map warp- en Kafra-respawn-soaktest toe (100 opeenvolgende map-wissels zonder geheugenlekken).
  3. Werk `docs/progress.md` en `CHANGELOG.md` bij.
- **Bestanden:** `engine/core.h`, `engine/core.c`, `engine/test_regress.c`, `docs/progress.md`, `CHANGELOG.md`.

---

### Fase 3: De 50 Nieuwe Werkpakketten voor Track A (`WP-A11` t/m `WP-A60`)

Alle 50 werkpakketten (`WP-A11` t/m `WP-A60`) blijven strikt binnen de bestandsgrenzen van **Track A** (`engine/ro_jobs.*`, `engine/core.*`, `engine/test_jobs.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, de expliciet toegewezen Track A-documenten (geen `docs/*`-wildcard), `CHANGELOG.md`, `AGENTS.md`).

#### Cluster 1 (`WP-A11`..`WP-A15`): 2-2 Tweede Klassen & Super Novice
- [x] **`WP-A11` (2-2 Job IDs & Pre-Renewal Specs):** Voeg alle 7 originele `2-2` klassen (`RO_JOB_CRUSADER=13`, `RO_JOB_MONK=14`, `RO_JOB_SAGE=15`, `RO_JOB_ROGUE=16`, `RO_JOB_ALCHEMIST=17`, `RO_JOB_BARD=18`, `RO_JOB_DANCER=19`) toe aan `engine/ro_jobs.h` & `engine/ro_jobs.c` met exacte pre-renewal `HpFactor`, `HpIncrease`, `SpIncrease` en `MaxWeight`.
- [x] **`WP-A12` (2-2 Cumulatieve Job Stat Bonussen JLv 1..50):** Voeg de cumulatieve job-stat-bonustabellen voor alle 7 `2-2` klassen toe in `engine/ro_jobs.c` (`db/pre-re/job_stats.yml`).
- [x] **`WP-A13` (Super Novice Klasse & JLv 99 Bonustabel):** Voeg `RO_JOB_SUPERNOVICE=20` (`RO_JOB_COUNT=21`, `RO_SUPERNOVICE_MAX_JOB_LEVEL=99`) en zijn `JLv 1..99` stat-bonustabel toe aan `engine/ro_jobs.h` & `engine/ro_jobs.c`.
- [x] **`WP-A14` (2-1 / 2-2 Branch Helpers):** Voeg `ro_job_branch_2_1` en `ro_job_branch_2_2` toe en breid `ro_job_can_advance` uit voor alle 2-2 paden en `Novice JLv 10 -> Super Novice`.
- [x] **`WP-A15` (2-2 & Super Novice Job Changer NPCs):** Breid `ro_npc_job_target` en `ro_job_change` in `engine/core.c` uit met herkenning van alle 2-2 Job Changer NPC's en de `Base Level >= 45` eis voor `Super Novice`.

#### Cluster 2 (`WP-A16`..`WP-A20`): Pre-Renewal MATK, MDEF & 10×10 Elementaire Matrix
- [x] **`WP-A16` (Pre-Renewal MATK & Soft MDEF):** Bereken `matk_min = INT + (INT/7)^2`, `matk_max = INT + (INT/5)^2` (`+15%` met Rod/Staff via `ro_item_weapon_matk_pct`) en `mdef = INT + VIT/2` in `ro_recalc_stats`.
- [x] **`WP-A17` (10×10 Level-1 Elementaire Tabel):** Voeg `RO_ELE_NEUTRAL..RO_ELE_UNDEAD` en `ro_ele_mod(atk_ele, def_ele)` toe conform `db/pre-re/attr_fix.yml`.
- [x] **`WP-A18` (Monster Element Classificatie):** Voeg `ro_mon_element(int mon_type)` toe conform `db/pre-re/mob_db.yml`.
- [x] **`WP-A19` (Monster Race Classificatie):** Voeg `RO_RACE_FORMLESS..RO_RACE_UNDEAD` en `ro_mon_race(int mon_type)` toe conform `db/pre-re/mob_db.yml`.
- [x] **`WP-A20` (Elementaire Wapen-Endow in Combat):** Voeg `weapon_ele` toe aan `RoPlayer` en pas `ro_ele_mod(p->weapon_ele, ro_mon_element(m->type))` toe in `ro_player_hit`.

#### Cluster 3 (`WP-A21`..`WP-A25`): Vaardigheden voor Alle 6 Eerste Klassen
- [x] **`WP-A21` (Mage Elemental Bolts & SP Recovery):** Voeg `ro_cast_bolt` (`Fire`/`Cold`/`Lightning Bolt`, `1..10` hits MATK) en `ro_sp_recovery_lv` (`MG_SRECOVERY` passieve SP-regen) toe.
- [x] **`WP-A22` (Acolyte Heal, Blessing & Increase AGI):** Voeg `ro_cast_heal` (`((Lv+INT)/8)*(4+8*lv)`), `ro_cast_blessing` (`+lv STR/INT/DEX`, geneest Curse) en `ro_cast_inc_agi` (`+(2+lv) AGI`) toe.
- [x] **`WP-A23` (Archer Owl's Eye & Double Strafe):** Voeg passieve `Owl's Eye` (`+1..+10 DEX`) in `ro_recalc_stats` en `ro_cast_double_strafe` (`12 SP`, `2*(100+10*(lv-1))%` schade) toe.
- [x] **`WP-A24` (Thief Double Attack, Improve Dodge & Envenom):** Voeg `ro_double_attack_chance` (`5*lv%` met Dagger), `ro_improve_dodge_bonus` (`+3*lv` / `+4*lv` FLEE) en `ro_cast_envenom` (`Poison` + `+15*lv` schade + kans op vergiftiging) toe.
- [x] **`WP-A25` (Merchant Discount, Overcharge & Mammonite):** Voeg `ro_discount_pct` (tot `24%` korting in `ro_shop_buy`), `ro_overcharge_pct` (tot `+24%` verkoopbonus in `ro_shop_sell`) en `ro_cast_mammonite` (`5 SP`, `100*lv` Zeny, `(100+50*lv)%` ATK) toe.

#### Cluster 4 (`WP-A26`..`WP-A30`): Vaardigheden voor 2-1 & 2-2 Tweede Klassen
- [x] **`WP-A26` (Knight Bowling Bash & Pierce; Crusader Auto Guard & Holy Cross):** Voeg `ro_cast_bowling_bash`, `ro_cast_pierce` (`1..3` hits op basis van `ro_mon_size`), `ro_auto_guard_chance` (schild-blokkering in `ro_monster_attack`) en `ro_cast_holy_cross` (`Holy` schade) toe.
- [x] **`WP-A27` (Wizard Jupitel Thunder & Storm Gust):** Voeg `ro_cast_jupitel_thunder` (`(2+lv)` Wind hits) en `ro_cast_storm_gust` (AoE Water MATK) toe.
- [x] **`WP-A28` (Hunter Blitz Beat):** Voeg `ro_cast_blitz_beat` (`1..5` hits DEF-negerende valk-schade op basis van DEX/INT) toe.
- [x] **`WP-A29` (Priest Kyrie Eleison & Magnificat; Monk Asura Strike):** Voeg `ro_cast_kyrie` (fysieke barrière in `ro_monster_attack`), `ro_cast_magnificat` (`2x` SP-regen snelheid) en `ro_cast_asura_strike` (`Guillotina Fist`) toe.
- [x] **`WP-A30` (Blacksmith Adrenaline Rush; Assassin Sonic Blow; Rogue Backstab):** Voeg `ro_cast_adrenaline_rush` (`-30%` atk cd met Axe/Mace), `ro_cast_sonic_blow` (Katar `300+50*lv%` + Stun) en `ro_cast_backstab` (`300+40*lv%` onfeilbare treffer) toe.

#### Cluster 5 (`WP-A31`..`WP-A35`): Wapenklassen, 35+ Nieuwe Wapens & Accessoire-Bonussen
- [x] **`WP-A31` (15 Wapenklassen & Size-Matrix):** Breid `ro_weapon_size_mod` uit met `WC_KATAR`, `WC_MACE`, `WC_BOOK`, `WC_KNUCKLE`, `WC_INSTRUMENT` en `WC_WHIP` conform `db/pre-re/size_fix.yml`.
- [x] **`WP-A32` (Katars, Knuckles & Maces + Katar Double Crit):** Voeg `Jur`, `Katar`, `Jamadhar`, `Waghnak`, `Knuckle Duster`, `Fist`, `Club`, `Mace`, `Flail`, `Chain`, `Sword Mace` toe en verdubbel `p->cri` voor Assassins met een Katar.
- [x] **`WP-A33` (Bogen, Staven & Boeken):** Voeg `Bow`, `Composite Bow`, `Great Bow`, `Crossbow`, `Arbalest`, `Hunter Bow`, `Rod`, `Wand`, `Staff`, `Arc Wand` (`+15%` MATK), `Book`, `Bible`, `Tablet` toe.
- [x] **`WP-A34` (2H Bijlen, Muziekinstrumenten & Zwepen):** Voeg `Axe`, `Battle Axe`, `Hammer`, `Buster`, `Two-Handed Axe`, `Violin`, `Mandolin`, `Lute`, `Guitar`, `Rope`, `Whip`, `Wire Whip` toe.
- [x] **`WP-A35` (Accessoires met Stat-Bonussen):** Voeg `Clip` (`+10 MaxSP`), `Ring` (`+2 STR`), `Glove` (`+2 DEX`), `Necklace` (`+2 VIT`), `Earring` (`+2 INT`), `Brooch` (`+2 AGI`), `Rosary` (`+2 LUK`) en `Belt` toe via `ro_item_stat_bonus`.

#### Cluster 6 (`WP-A36`..`WP-A40`): Hollgrehenn Equipment Refinement (`+1` t/m `+10`)
- [x] **`WP-A36` (Vlakke Wapen-Refine ATK):** Voeg `refine_weapon` en `ro_refine_weapon_atk` (`+2`/`+3`/`+5`/`+7` ATK per refine voor WLv 1..4) toe.
- [x] **`WP-A37` (Over-Upgrade Bonus boven Safe Limit):** Voeg `ro_refine_overupgrade_max` (`+3`/`+5`/`+8`/`+13` random max ATK per niveau boven `+7`/`+6`/`+5`/`+4`) toe in `ro_player_hit`.
- [x] **`WP-A38` (Pantser-Refine DEF):** Voeg `refine_armor` en `ro_refine_armor_def` toe in `ro_monster_attack`.
- [x] **`WP-A39` (Hollgrehenn Slagingskansen & Breuk bij Mislukking):** Voeg `ro_refine_success_rate` en `ro_refine_equip` toe conform `db/pre-re/refine.yml`.
- [x] **`WP-A40` (Refiner NPC Interactie):** Voeg `ro_npc_is_refiner` (`Hollgrehenn`, `Aragham`) toe aan `ro_tick`.

#### Cluster 7 (`WP-A41`..`WP-A45`): Monster Card Compounding Systeem
- [x] **`WP-A41` (10 Pre-Renewal Monsterkaarten):** Voeg `Poring`, `Fabre`, `Pupa`, `Lunatic`, `Rocker`, `Spore`, `Thief Bug`, `Andre`, `Hydra` en `Skeleton Worker` Cards toe.
- [x] **`WP-A42` (Card Compounding API):** Voeg `card_weapon`, `card_armor` en `ro_compound_card` (gekoppeld aan `ro_use_item`) toe.
- [x] **`WP-A43` (Stat- & Pool-Bonussen van Kaarten):** Pas de stat-, MaxHP-, ATK-, CRI- en Perfect Dodge-bonussen van gecompounde kaarten toe in `ro_recalc_stats`.
- [x] **`WP-A44` (Racial & Size Schade-Kaarten in Combat):** Pas `Hydra Card` (`+20%` vs Demi-Human) en `Skeleton Worker Card` (`+15%` vs Medium) toe in `ro_player_hit`.
- [x] **`WP-A45` (Monster Card Drop Lookup):** Voeg `ro_mon_card_id(int mon_type)` toe.

#### Cluster 8 (`WP-A46`..`WP-A50`): Wings, ASPD Potions, Status Ailments & Zitten
- [x] **`WP-A46` (`Fly Wing` & `Butterfly Wing`):** Implementeer willekeurige kaart-teleportatie (`Fly Wing`) en terugkeer naar `save_map` (`Butterfly Wing`) in `ro_use_item`.
- [x] **`WP-A47` (ASPD Drankjes):** Implementeer `Concentration` (`-10%` cd), `Awakening` (`Lv 40+`, `-15%` cd) en `Berserk` (`Lv 85+`, `-20%` cd) Potions.
- [x] **`WP-A48` (`Blue Potion`, `Green Potion`, `Royal Jelly`, `Yggdrasil Berry` & `Seed`):** Implementeer SP-herstel, status-genezing en 50%/100% HP/SP-herstel in `ro_use_item`.
- [x] **`WP-A49` (Status Ailments `Poison`, `Stun`, `Blind`, `Curse`):** Implementeer status-timers, HP-drain en stat-penalties in `ro_tick` en `ro_recalc_stats`.
- [x] **`WP-A50` (`Sit` / `Stand` Toggle voor `2x` Regen):** Voeg `ro_toggle_sit` toe die het HP/SP-regeneratie-interval halveert tot de speler beweegt of vecht.

#### Cluster 9 (`WP-A51`..`WP-A55`): Kafra Opslag & Teleport, Looter AI, MVP Bosses & Stads-NPC's
- [x] **`WP-A51` (Kafra Opslag van 32 Vakjes):** Voeg `ro_storage_count`, `ro_storage_put` en `ro_storage_take` toe (uitgesloten van `ro_player_weight`).
- [x] **`WP-A52` (Kafra Steden-Teleport Service):** Voeg `ro_kafra_warp(w, dest_map, x, y, fee)` toe.
- [x] **`WP-A53` (`RO_MD_LOOTER` Monster AI):** Laat Looter-monsters zoals `Poring` grond-items oppakken in `loot_item` en weer droppen bij hun dood.
- [x] **`WP-A54` (MVP Boss Monsters & `+50%` Bonus EXP):** Voeg `ro_mon_is_boss` (`Osiris`, `Baphomet`, `Golden Thief Bug`) en `+50%` MVP Base/Job EXP toe.
- [x] **`WP-A55` (Healer & Culvert Guard Stads-NPC's):** Voeg `ro_npc_is_healer` en `ro_npc_is_culvert_guard` toe aan `ro_tick`.

#### Cluster 10 (`WP-A56`..`WP-A60`): Uitgebreide Verificatie-Suites & Documentatie
- [x] **`WP-A56` (`engine/test_jobs.c` voor Alle 21 Klassen):** Breid `test_jobs.c` uit van 64 naar 109 checks voor alle 21 jobs (`2-2` klassen & `Super Novice`).
- [x] **`WP-A57` (`engine/test_gameplay.c` voor Elementen, MATK & Alle Klassen-Skills):** Breid `test_gameplay.c` uit met tests voor `WP-A15` t/m `WP-A30`.
- [x] **`WP-A58` (`engine/test_regress.c` voor Wapens, Accessoires, Refinement & Kaarten):** Breid `test_regress.c` uit met tests voor `WP-A31` t/m `WP-A45`.
- [x] **`WP-A59` (`engine/test_regress.c` voor Wings, Potions, Ailments, Zitten, Opslag & Looter AI):** Breid `test_regress.c` uit met tests voor `WP-A46` t/m `WP-A55`.
- [x] **`WP-A60` (Documentatie, Bronnen & Worklog Sync):** Werk `docs/workpackages-plan.md`, `docs/worklog-track-a.md`, `docs/sources.md`, `docs/progress.md`, `CHANGELOG.md` en `AGENTS.md` bij.

---

## 3. De 10 Werkpakketten voor Track B (AI-2: Pipeline, Assets, UI, Render & Content)

### Fase 1: Dynamische Monster-Pipeline, 14-Map Audit & Job/Equip UI (`WP-B01` t/m `WP-B05`)

#### `WP-B01` — `TODO §2`: Dynamic Monster Pipeline Integration (`ro_mob_scan.py` -> `ro_assets.sh` & `ro_db.py`)
- **Doel:** Vervang de hardcoded lijst van 4 monsters (`Poring`, `Pupa`, `Lunatic`, `Drops`) door automatische detectie van alle monsters die op de geconverteerde maps voorkomen.
- **Taken:**
  1. Volg [`docs/integration-wp04.md`](integration-wp04.md) om `tools/ro_mob_scan.py` aan te roepen vanuit `tools/ro_assets.sh` en/of `tools/ro_db.py`.
  2. Zorg voor een veilige fallback naar de 4 standaardmonsters wanneer de rAthena `npc/` map niet aanwezig is (zodat CI zonder externe assets groen blijft).
  3. Voeg extra tests toe aan `tools/test_mob_scan.py` voor multi-map filtering over alle 14 Prontera/Izlude-maps.
- **Bestanden:** `tools/ro_assets.sh`, `tools/ro_db.py`, `tools/ro_mob_scan.py`, `tools/test_mob_scan.py`.

- **Huidige oplevering:** PIPE-032 is afgerond en gemerged in PR #98; zie de actuele kaart en het dossier `playtest-results/2026-11-20-pipe032/`. Koppeling zit in ro_db.py, dat al door ro_assets.sh wordt aangeroepen. Vier-mob-fallback is uitsluitend catalogusmetadata zonder fictieve spawns. De tien normale/-O conversietests en twintig byte-identieke synthetische uitvoerbestanden zijn afzonderlijk van echte bestaande content199/199 getoetst.

#### `WP-B02` — `TASK-04` Verificatie: 14-Map Content & Warp-Graph Audit (`test_content.c`)
- **Doel:** Breid `engine/test_content.c` uit zodat alle geconverteerde kaarten, hun onderlinge warp-verbindingen, NPC-voetposities en monster-spawns automatisch worden gevalideerd.
- **Taken:**
  1. Controleer in `engine/test_content.c` voor elke aanwezige `.rmap`/`.rinfo` in `assets/maps/` dat elke warp-bestemming wijst naar een geldige, beloopbare cel op de doelkaart.
  2. Controleer dat elk gespawned monster-ID in `.rinfo` een geldig entry heeft in `mobs.rdb` en een geldig `.rspr` bestand als die geconverteerd is.
  3. Houd de test tolerant (graceful skip / exit 77) wanneer optionele lokale `.grf`-assets niet aanwezig zijn in CI.
- **Bestanden:** `engine/test_content.c`.

#### `WP-B03` — `TASK-06/07` UI: HUD & Status-venster uitbreiden met Klasse, Job Level (`JLv`) & Uitrusting
- **Doel:** Maak de nieuwe velden uit Track A (`job_id`, `job_level`, `job_exp`, `job_exp_next`, `equip_weapon`, `equip_armor`) zichtbaar voor de speler in de HUD en het Status-tabblad.
- **Taken:**
  1. Toon in de HUD en/of het Status-venster (`engine/ui.c`, `engine/render.c`) de huidige klassenaam via `ro_job_name((RoJobId)p->job_id)` (bijv. `Novice`, `Swordman`, `Knight`), het `Job Lv` + Job EXP-voortgang en de gedragen wapen/pantser-namen (`ro_item_def(p->equip_weapon)->name`).
  2. Toon de job-level stat-bonussen (`+x` achter `STR`, `AGI`, `VIT`, `INT`, `DEX`, `LUK`) via `ro_job_bonus_stats`.
- **Opgeleverd (PR #80, engine + UI):** de HUD toont de klassenaam (`ro_job_name`) in plaats van een hardcoded `Novice`, en het Status-tabblad toont klasse, `Job Lv` + Job EXP-percentage, de zeven uitrustingsslots met hun refine-niveau, de gecompounde kaarten, de wapen-endow en de actieve status-effecten/sitting. De job-level stat-bonussen zaten al in de stats zelf (`ro_recalc_stats`); PR #94 heeft nu ook de zichtbare basiswaarde `(+jobbonus)` toegevoegd, met ruimte voor de statkosten en behoud van de Novice-opmaak. Dat bonusweergavepunt is afgerond, niet opnieuw implementeren.

- **Bestanden:** `engine/ui.h`, `engine/ui.c`, `engine/render.h`, `engine/render.c`.

#### `WP-B04` — `TASK-05/07` UI: Inventaris Equip/Unequip Weergave & Job Changer NPC Dialoog
- **Doel:** Geef visuele feedback in het Item-menu voor gedragen wapens/pantsers en toon een helder dialoogvenster bij de Job Changer NPC.
- **Taken:**
  1. Markeer uitgeruste wapens en pantsers in de inventarislijst (`[E]` badge of status-icoon) en laat de speler via het Item-menu uitrusting aantrekken (`ro_equip_item`) of uittrekken (`ro_unequip_item`).
  2. Voeg een compacte NPC-dialoog of keuzemenu toe voor de Job Changer NPC zodat de speler op Job Level 10 (of 40) visueel kan bevestigen om `Swordman` / `Knight` te worden.
- **Opgeleverd (PR #80):** uitgeruste items staan bovenaan het Items-tabblad met een `[E]`-markering en `A` trekt ze uit (`ro_unequip_item`); uitrusten gaat zoals voorheen met `A` op een inventarisregel. Een Job Changer NPC past niets meer direct toe: `ro_tick` zet `pending_job` en het bevestigingsvenster (`RO_UI_CONFIRM`, "Become a Knight? A yes / B no") roept pas daarna `ro_job_change` aan. Kafra-NPC's openen nu het opslagvenster (`RO_UI_STORAGE`, inventaris links / opslag rechts, `A` verplaatst één item).

- **Bestanden:** `engine/ui.h`, `engine/ui.c`, `engine/render.c`.

#### `WP-B05` — Golden Frames & Host UI Regression Suite (`test_ui.c` & `hostcheck.sh`)
- **Doel:** Borg alle nieuwe UI-, HUD- en content-functionaliteit van Track B met geautomatiseerde host-tests en bijgewerkte golden frames.
- **Taken:**
  1. Voeg in `engine/test_ui.c` en `tools/check_host_edges.py` testscenario's toe voor het Status-venster (met Job-naam en stat-bonussen), het uitrusten van een wapen/pantser en de Job Changer dialoog.
  2. Werk indien nodig `engine/test_ui_golden.h` bij via `RO_GOLDEN_UPDATE=1 bash build.sh ui` en draai `bash tools/hostcheck.sh`.
- **Bestanden:** `engine/test_ui.c`, `engine/test_ui_golden.h`, `tools/check_host_edges.py`.

---

### Fase 2: Klasse-Sprites, Ground Drops, Warp/Decor Rendering & Tweede Regio (`WP-B06` t/m `WP-B10`)

#### `WP-B06` — `TODO §2`: Player Job Body Sprites & Palette Staging (`Swordsman`, `Knight` & 1st Jobs)
- **Doel:** Laat het speler-personage op het scherm daadwerkelijk van uiterlijk veranderen na een Job Change van `Novice` naar `Swordman` of `Knight`.
- **Taken:**
  1. Breid `tools/ro_assets.sh` uit om de mannelijke/vrouwelijke body-sprites voor `Swordman` (`검사_남`) en `Knight` (`기사_남`) (en optioneel de overige 1e klassen) te extraheren en converteren naar `assets/sprites/`, inclusief hun `_p<n>` kleurenpaletten.
  2. Laat `engine/render.c` de body-sprite kiezen op basis van `w->player.job_id`, met een veilige fallback naar `novice_m_body` wanneer het sprite-bestand van die klasse niet geconverteerd is.
- **Bestanden:** `tools/ro_assets.sh`, `engine/render.h`, `engine/render.c`, `engine/test_ui.c`.

#### `WP-B07` — `TODO §2`: Item Ground Drop Sprites (`data\sprite\아이템`) & Headgear Overlay Layer
- **Doel:** Teken echte RO grond-sprites voor gevallen items en ondersteun een zichtbare headgear-laag bovenop het hoofd van de speler.
- **Taken:**
  1. Voeg in `tools/ro_assets.sh` en `engine/render.c` ondersteuning toe voor item ground sprites (of scherpe gecentreerde drop-schaduw + sprite) met fallback naar het 24×24 item-icoon.
  2. Voeg in `engine/render.c` een optionele headgear-laag toe boven `head` wanneer een hoofdbedekking (`Hat`, `Cap`, `Helm`) is uitgerust, binnen het 48 MB geheugenbudget.
- **Bestanden:** `tools/ro_assets.sh`, `engine/render.h`, `engine/render.c`.

#### `WP-B08` — `TODO §1 & §3`: Warp Entry Fade-Out/Fade-In & Portal-vs-Billboard Depth Clipping
- **Doel:** Los de twee openstaande warp-punten uit `TODO.md` sectie 3 op: vloeiende fade bij het betreden van een warp en correcte diepte-sortering van portals achter grote gebouwen/bomen.
- **Taken:**
  1. Zorg in `engine/render.c` dat een warp-portal die achter een ondoorzichtig gebouw- of boom-billboard ligt netjes wordt afgedekt of geditherd, net als entiteiten.
  2. Verfijn de warp-transitie in `engine/render.c` en voeg een regressiecheck toe in `engine/test_ui.c`.
- **Bestanden:** `engine/render.c`, `engine/test_ui.c`.

#### `WP-B09` — `TODO §1`: Interieur-Muren (`prt_in`) & Grote Gebouw-Billboards bij Camera-Rotatie
- **Actuele uitvoering:** VIS-033 volgens [VIS-033-WERKPAKKET.md](VIS-033-WERKPAKKET.md), negen delen met expliciete bron-, budget-, compatibiliteits- en hardwarecriteria. De oude korte omschrijving hieronder bepaalt geen automatische oorzaak voor ieder zwart vlak.
- **Doel:** Pak de zwarte wiggen in `prt_in` (`TODO §1`: gedropte muur-modellen) en de camera-oriëntatie van grote gebouwen aan in de decor-converter.
- **Taken:**
  1. Onderzoek en verfijn de `--exclude` filterlijst en muur-geometrie in `tools/ro_decor.py` zodat interieurs zoals `prt_in` geen zwarte gaten tonen waar muur-modellen horen.
  2. Voeg een content-auditcheck toe in `engine/test_content.c` die het aantal decor-types en instanties van `prt_in` en `prontera` bewaakt.
- **Bestanden:** `tools/ro_decor.py`, `engine/test_content.c`.

#### `WP-B10` — `CNT-011b`: Tweede Regio Pijplijn (`Geffen` / `Payon` / `Morocc`) & Volledig Track B Logboek
- **Doel:** Maak de asset-pijplijn klaar voor een tweede regio buiten de 14-map Prontera/Izlude-slice (kaart `CNT-011`) en sluit Track B af met een volledig logboek.
- **Taken:**
  1. Voeg in `tools/ro_assets.sh` en `BUILD.md` een configureerbaar regio-profiel (bijv. `--region prontera` standaard, `--region geffen` of `--region all`) toe zodat een tweede stad + omliggende velden/dungeons naadloos geconverteerd kunnen worden.
  2. Schrijf het volledige test- en opleverrapport in `docs/worklog-track-b.md` en werk `CHANGELOG.md` en `TODO.md` bij.
- **Bestanden:** `tools/ro_assets.sh`, `tools/ro_db.py`, `BUILD.md`, `TODO.md`, `CHANGELOG.md`, `docs/worklog-track-b.md`.

---

## 4. Vaste Rapportage-afspraak tussen Beide AI's

Elke AI rapporteert bij het afronden van een werkpakket exact volgens dit format in zijn eigen logboek (`docs/worklog-track-a.md` of `docs/worklog-track-b.md`) én in het PR-overzicht:

### 4.1 Technisch Verificatieblok (voor de andere AI & CI)
```markdown
### [WP-XX] — <Titel>
- **Status:** Afgerond / In uitvoering
- **Branch / PR:** `feat/...`
- **Aangeraakte bestanden:** (lijst van bestanden — moet 100% binnen het eigen spoor vallen)
- **Host-verificatie:**
  - `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test`: PASS/FAIL (aantal checks, 0 warnings)
  - `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test`: PASS/FAIL (aantal checks, 0 warnings)
  - Specifieke suite (`test_jobs` / `test_mob_scan` / `build.sh content` / `build.sh ui` / `hostcheck.sh`): PASS/FAIL
  - Device status: `NOT RUN (uitgesteld tot grote software-build)`
```

### 4.2 Verplichte Samenvatting voor Yoshi (in begrijpelijk Nederlands, conform `AGENTS.md`)
> **Klaar voor Yoshi:**
> - **Wat ik heb gebouwd/opgelost:** (1-2 simpele zinnen zonder C-jargon of git-hashes)
> - **Wat jij hiervan merkt in het spel:** (wat er merkbaar verandert voor de speler)
> - **Hoe je het kunt testen:** (concrete stappen op de PC)
> - **Volgende stap:** (welke `WP-Axx` / `WP-Bxx` hierna aan de beurt is)


## Concrete vervolgart-uitwerking — 20 november 2026

De [vijf nieuwe kaarten/plannen](VIJF-WERKPAKKETTEN.md) maken de resterende
WP-B06/WP-B07- en bestaande-slice-acceptatie uitvoerbaar: QA-036 integreert eerst
de open voorstellen, ART-037 levert jobbodies, ART-038 gronddrops, ART-039
headgear, QA-040 de gecombineerde veertien-kaarten-/stress-/kandidaatcontrole.
Dit vervangt geen kaartstatus en markeert oude roadmapcriteria niet automatisch
als voltooid. Eén actief bronpakket; renderer/staging uitsluitend na elkaar.
WP-B10/tweede regio blijft buiten deze serie. Downloads pas na latere opdracht.
