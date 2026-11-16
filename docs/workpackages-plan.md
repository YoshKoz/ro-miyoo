# Gecoördineerd 2x10 AI Werkpakketten- & Rapportageplan — RO Miyoo

Dit document regelt de werkverdeling, bestandsgrenzen (zodat er **nul merge-conflicten** ontstaan) en het vaste rapportageformat tussen de twee samenwerkende AI-agenten op `YoshKoz/ro-miyoo`.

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
- Elke AI logt zijn eigen voortgang en testbewijs in zijn eigen logbestand (`docs/worklog-track-a.md` resp. `docs/worklog-track-b.md`) en voegt bij zijn PR een eigen sectie toe bovenaan `CHANGELOG.md`.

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

#### `WP-A10` — `CNT-011a`: Kafra Save/Heal NPC Service, Multi-Map Travel Soak & Docs Sync ✅ *(Klaar in PR #71)*
- **Doel:** Voeg Kafra-interactie (Save Point vastleggen + HP/SP-service) toe en bewijs dat herhaald reizen over kaarten 0 bytes geheugengroei veroorzaakt.
- **Taken:**
  1. Herken `Kafra` NPC's in `ro_tick`: interactie met een Kafra NPC legt `w->save_map`, `w->save_x`, `w->save_y` vast op de huidige locatie en herstelt HP/SP.
  2. Voeg in `engine/test_regress.c` een multi-map warp- en Kafra-respawn-soaktest toe (100 opeenvolgende map-wissels zonder geheugenlekken).
  3. Werk `docs/progress.md` en `CHANGELOG.md` bij.
- **Bestanden:** `engine/core.h`, `engine/core.c`, `engine/test_regress.c`, `docs/progress.md`, `CHANGELOG.md`.

---

## 3. De 10 Werkpakketten voor Track B (AI-2: Pipeline, Assets, UI, Render & Content)

### Fase 1: Dynamische Monster-Pipeline, 14-Map Audit & Job/Equip UI (`WP-B01` t/m `WP-B05`)

#### `WP-B01` — `TODO §2`: Dynamic Monster Pipeline Integration (`ro_mob_scan.py` -> `ro_assets.sh` & `ro_db.py`)
- **Doel:** Vervang de hardcoded lijst van 4 monsters (`Poring`, `Pupa`, `Lunatic`, `Drops`) door automatische detectie van alle monsters die op de geconverteerde maps voorkomen.
- **Taken:**
  1. Volg [`docs/integration-wp04.md`](./integration-wp04.md) om `tools/ro_mob_scan.py` aan te roepen vanuit `tools/ro_assets.sh` en/of `tools/ro_db.py`.
  2. Zorg voor een veilige fallback naar de 4 standaardmonsters wanneer de rAthena `npc/` map niet aanwezig is (zodat CI zonder externe assets groen blijft).
  3. Voeg extra tests toe aan `tools/test_mob_scan.py` voor multi-map filtering over alle 14 Prontera/Izlude-maps.
- **Bestanden:** `tools/ro_assets.sh`, `tools/ro_db.py`, `tools/ro_mob_scan.py`, `tools/test_mob_scan.py`.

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
- **Bestanden:** `engine/ui.h`, `engine/ui.c`, `engine/render.h`, `engine/render.c`.

#### `WP-B04` — `TASK-05/07` UI: Inventaris Equip/Unequip Weergave & Job Changer NPC Dialoog
- **Doel:** Geef visuele feedback in het Item-menu voor gedragen wapens/pantsers en toon een helder dialoogvenster bij de Job Changer NPC.
- **Taken:**
  1. Markeer uitgeruste wapens en pantsers in de inventarislijst (`[E]` badge of status-icoon) en laat de speler via het Item-menu uitrusting aantrekken (`ro_equip_item`) of uittrekken (`ro_unequip_item`).
  2. Voeg een compacte NPC-dialoog of keuzemenu toe voor de Job Changer NPC zodat de speler op Job Level 10 (of 40) visueel kan bevestigen om `Swordman` / `Knight` te worden.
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
