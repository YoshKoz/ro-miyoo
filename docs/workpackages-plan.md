# AI Werkpakketten & Afstemmingsplan (10 Werkpakketten)

Dit document stemt het werk af tussen **Track A (Engine Core, Jobs, Combat & Saves)** en **Track B (Asset Pipeline, Rendering, UI & Content/Host-Tests)** zodat beide AI-sessies (of één sessie die ze na elkaar afwerkt) **nul overlap** hebben in bestanden en op een eenduidige manier rapporteren.

---

## 1. Bestandsafbakening (Geen Merge-Conflicten)

| Track | Verantwoordelijke domeinen | Primaire bestanden |
|---|---|---|
| **Track A (WP-A1 t/m WP-A5)** | Klassen (`ro_jobs`), `RoPlayer` stats/HP/SP, Job Change NPC-regels, Class Skills, Equipment-logica, Save v6 + Core/Headless tests | `engine/core.h`, `engine/core.c`, `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c` |
| **Track B (WP-B1 t/m WP-B5)** | Monster-spawn scanner (`ro_mob_scan.py`), Item/Equip DB (`ro_db.py`), Sprites/SFX pipeline (`ro_assets.sh`), UI/Menu voor Job & Equip, Host/UI/Content-suites | `tools/ro_mob_scan.py`, `tools/test_mob_scan.py`, `tools/ro_assets.sh`, `tools/ro_db.py`, `engine/ui.h`, `engine/ui.c`, `engine/render.h`, `engine/render.c`, `engine/test_ui.c`, `engine/test_content.c` |

> **Afspraak:** `TASK-02b` (`WP-01`, NPC dithering & `.act` feet) is inmiddels gemerged in `main` (PR #68). Alle 10 onderstaande werkpakketten bouwen voort op `main` vanaf commit `f4f4885`.

---

## 2. De 5 Werkpakketten van Track A (Core, Jobs, Skills & Equipment)

### WP-A1 — Job System Foundation (`TASK-06` / `WP-04`)
- **Doel:** Koppel `engine/ro_jobs.h` en `engine/ro_jobs.c` aan `RoPlayer` in `engine/core.h` en `engine/core.c`.
- **Taken:**
  - Voeg `job_id` (`RO_JOB_NOVICE`, `RO_JOB_SWORDMAN`, `RO_JOB_KNIGHT`, ...), `job_exp` en `job_exp_next` toe aan `RoPlayer`.
  - Laat `ro_recalc_stats` de cumulatieve job-statbonussen (`ro_job_bonus_stats`) en pre-renewal `max_hp`/`max_sp` (`ro_job_calc_max_hp`, `ro_job_calc_max_sp`) gebruiken.
  - Bewaar `job_id` en `job_exp` in save-versie 6 (v2 t/m v5 saves blijven laden als `RO_JOB_NOVICE`).
- **Verificatie:** `bash build.sh test` (met GCC en Clang `-Werror`).

### WP-A2 — Job Change NPC & Promotieregels (`TASK-07`)
- **Doel:** Maak baanwissels mogelijk via `ro_job_change` en de Job Guider NPC (`npc_1_m_jobguider`).
- **Taken:**
  - Novice op `job_level >= 10` kan promoveren naar `RO_JOB_SWORDMAN` (of een andere 1st job), waarbij `job_level` naar 1 reset en HP/SP worden bijgevuld.
  - Swordman op `job_level >= 40` kan promoveren naar `RO_JOB_KNIGHT`.
- **Verificatie:** Unit-tests in `engine/test_jobs.c` en `engine/test_gameplay.c`.

### WP-A3 — Class Skills & Combat Balans (`CBT-009`)
- **Doel:** Breid de combat-engine uit met klasse-specifieke pre-renewal vaardigheden.
- **Taken:**
  - Passieve *Increase HP Recovery* voor Swordman/Knight.
  - Schaalbare *Bash* en actieve klasse-skill ondersteuning binnen de 48 MB / 0-malloc game-loop eis.
- **Verificatie:** Deterministische combat-checks in `engine/test_gameplay.c`.

### WP-A4 — Equipment Systeem (Wapens & Armors uit Inventory)
- **Doel:** Laat spelers daadwerkelijk wapens en armors uit hun tas aantrekken en wisselen (voortbouwend op `TASK-05`).
- **Taken:**
  - Ondersteun `RO_ITEM_WEAPON` en `RO_ITEM_ARMOR` in `ro_use_item` / `ro_equip_item` zodat `weapon_atk` en `armor_def` automatisch meeschalen met het gedragen item.
  - Bewaar geëquipte item-ID's veilig in de save-file met volledige v2–v5 backwards compatibility.
- **Verificatie:** Save-roundtrip en equip/unequip checks in `engine/test_headless.c`.

### WP-A5 — Core & Memory Soak-Test Harness
- **Doel:** End-to-end softwarematige soak-test van de volledige progressie zonder fysieke Miyoo.
- **Taken:**
  - Geautomatiseerde test die een speler van Novice Lv 1 → Job Lv 10 → Swordman → Job Lv 40 → Knight laat lopen, vechten, equippen, warpen en saven/herladen onder ASan/UBSan.
- **Verificatie:** 0 compiler warnings, 0 sanitizer-fouten, 0 dynamische allocaties in `ro_tick`.

---

## 3. De 5 Werkpakketten van Track B (Pipeline, Assets, UI & Host-Suites)

### WP-B1 — Dynamische Monster Spawn Pipeline (`WP-07`)
- **Doel:** Koppel `tools/ro_mob_scan.py` aan `tools/ro_assets.sh` en `tools/ro_db.py` (zie `docs/integration-wp07.md`).
- **Taken:**
  - Vervang vaste monsterlijsten door de output van `tools/ro_mob_scan.py` zodat elk monster op de 14 mappen van `TASK-04` automatisch wordt geëxtraheerd en geconverteerd.
- **Verificatie:** `python3 tools/test_mob_scan.py` en `bash -n tools/ro_assets.sh`.

### WP-B2 — Equipment & Job-NPC Data in `ro_db.py`
- **Doel:** Breid `tools/ro_db.py` uit zodat wapen-ATK, armor-DEF en de Job Guider NPC worden meegenomen in `items.rdb` en `.rinfo`.
- **Taken:**
  - Lees wapen-ATK en armor-DEF uit rAthena `item_db_equip.yml`.
  - Plaats een Job Guider NPC (`1_m_jobguider`) in Prontera / `prt_in` zodat baanwissel in-game bereikbaar is.
- **Verificatie:** Parser- en DB-checks in `engine/test_regress.c` en `engine/test_content.c`.

### WP-B3 — Job-Sprites, Ground Item-Sprites & Extra SFX in `ro_assets.sh`
- **Doel:** Stage de benodigde client-sprites voor classes en drops vanuit `data.grf`.
- **Taken:**
  - Voeg body-sprites voor Swordman/Knight (met veilige fallback naar `novice_m_body` in `engine/render.c` als het bestand ontbreekt) en extra combat-SFX toe aan `tools/ro_assets.sh`.
- **Verificatie:** `bash build.sh content` (wanneer gestaged) en fallback-test zonder extra sprites.

### WP-B4 — UI voor Job Status, Job Change & Equipment
- **Doel:** Toon de nieuwe klasse- en equipment-informatie in het menu (`engine/ui.c`, `engine/render.c`).
- **Taken:**
  - Toon de huidige Job-naam (`ro_job_name`), Job Level en stat-bonussen (`+STR`, etc.) in het Status-tabblad.
  - Gebruik de reeds geconverteerde `btn_job_on/off/dis.png` voor de Job Change actie / NPC-dialoog en toon geëquipte items in het Item-tabblad.
- **Verificatie:** `bash build.sh ui` en golden-frame update indien van toepassing.

### WP-B5 — Grote Softwarematige Host-, UI- & Content-Testsuite
- **Doel:** Voer een volledige softwarematige integratietest uit over alle systemen vóórdat er een fysieke Miyoo-build wordt gemaakt.
- **Taken:**
  - Breid `tools/hostcheck.sh`, `engine/test_ui.c` en `engine/test_content.c` uit met controles voor de nieuwe Job- en Equip-flows en leg een helder werklogboek vast.
- **Verificatie:** `bash build.sh test`, `bash tools/hostcheck.sh`, `bash build.sh ui`, `bash build.sh shops` en `bash build.sh content` groen in CI (`lint`, `host-tests`, `standalone-host`).

---

## 4. Hoe te Rapporteren (Standaard Rapportageprotocol)

Elke AI-sessie die een werkpakket (`WP-Ax` of `WP-Bx`) afrondt, levert **twee blokken** op in het PR-commentaar en in `CHANGELOG.md`:

1. **Technisch Verificatieblok (voor de andere AI & CI):**
   ```text
   Werkpakket: WP-XX (<titel>)
   Branch / PR: <branch-naam>
   Gewijzigde bestanden: <lijst>
   Host-checks:
     - EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test : PASS/FAIL (<aantal> checks)
     - EXTRA_CFLAGS=-Werror CC=clang bash build.sh test : PASS/FAIL (<aantal> checks)
     - python3 tools/test_mob_scan.py : PASS/FAIL
     - bash tools/hostcheck.sh : PASS / NOT RUN (reden)
   Device-checks: NOT RUN (wacht op gezamenlijke grote Miyoo-build)
   ```

2. **Nederlandstalige Samenvatting voor Yoshi (verplicht uit `AGENTS.md`):**
   > **Klaar voor Yoshi:**
   > - **Wat ik heb gebouwd/opgelost:** (1-2 simpele zinnen)
   > - **Wat jij hiervan merkt in het spel:** (bijv. "Je kunt nu van Novice naar Swordsman wisselen")
   > - **Hoe je het kunt testen:** (concrete stappen op de PC)
   > - **Volgende stap:** (welk `WP-XX` / `TASK-XX` hierna aan de beurt is)
