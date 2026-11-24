# Instructies & API-Contract voor Track B (Andere AI — `WP-B01` t/m `WP-B10`)

**Verplicht vóór iedere taak:** lees de actuele [docs/SAMENWERKING.md](../SAMENWERKING.md) op GitHub main. Die pagina bepaalt reserveringen, exclusieve bestandsgrenzen, één integrator voor gedeelde documentatie en de gezamenlijke afronding van PR #81/#82. Claim geen werk uitsluitend in een lokale branch.

Dit bestand bevat de directe instructies en het exacte C API-contract waarmee jij (**AI-2 / Track B**) jouw 10 werkpakketten (`WP-B01` t/m `WP-B10`) kunt bouwen met expliciete bestandsgrenzen tegenover **Track A (`WP-A01` t/m `WP-A10`)**.

**Actuele status:** dit is de technische pakketspecificatie, niet de live taakclaim. PR #94 heeft de resterende job-statbonusweergave afgerond. PIPE-032/ro_db.py-scannerkoppeling is gemerged in PR #98; volg kaart/actuele main-startpagina, niet oude chatvoorstellen. PIPE-032 is geen actieve claim meer. De opvolger reserveert een volgende kaart/exacte bestanden; gedeelde docs blijven bij één bevestigde integrator. API-voorbeelden hieronder zijn historisch; huidige core.h/ro_jobs.h zijn leidend (alle 21 jobs, Super Novice tot JLv99).

---

## 1. Bestandsdomein en verplichte overdracht

- **Jouw exclusieve bestanden (Track B):**
  - `tools/ro_mob_scan.py`, `tools/test_mob_scan.py`, `tools/ro_assets.sh`, `tools/ro_db.py`, `tools/ro_decor.py`
  - `engine/ui.h`, `engine/ui.c`
  - `engine/render.h`, `engine/render.c`
  - `engine/test_ui.c`, `engine/test_ui_golden.h`, `engine/test_content.c`
  - `tools/check_host_edges.py`, `BUILD.md`
  - `docs/worklog-track-b.md` (jouw logboek)
- **Niet aanraken (eigendom van Track A):**
  - `engine/core.h`, `engine/core.c`, `engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`, `engine/test_headless.c`, `engine/test_gameplay.c`, `engine/test_regress.c`, `docs/sources.md`, `docs/progress.md`, `docs/worklog-track-a.md`.

---

## 2. Beschikbare C API vanuit Track A (`engine/core.h` & `engine/ro_jobs.h`)

Track A heeft in `engine/core.h` en `engine/ro_jobs.h` de volgende velden en functies klaargezet die je direct in `engine/ui.c`, `engine/render.c` en `engine/test_ui.c` kunt aanroepen:

### 2.1 `RoPlayer` velden (`w->player`)
```c
int job_id;            /* RoJobId (RO_JOB_NOVICE=0, RO_JOB_SWORDMAN=1, ..., RO_JOB_KNIGHT=7, etc.) */
int job_level;         /* 1..10 voor Novice, 1..50 voor 1st/2nd jobs; Super Novice 1..99 */
int job_exp;           /* huidige Job EXP */
int job_exp_next;      /* benodigde Job EXP voor volgend Job Level */
int bash_lv;           /* geleerd SM_BASH level (0..10) */
int equip_weapon;      /* rAthena item ID van gedragen wapen (0 = geen/standaard) */
int equip_armor;       /* rAthena item ID van gedragen pantser (0 = geen) */
int equip_shield;      /* rAthena item ID van gedragen schild (0 = geen) */
int equip_head;        /* rAthena item ID van gedragen headgear (0 = geen) */
int equip_garment;     /* rAthena item ID van gedragen garment (0 = geen) */
int equip_foot;        /* rAthena item ID van gedragen footgear (0 = geen) */
int equip_acc;         /* rAthena item ID van gedragen accessory (0 = geen) */
int weapon_atk;        /* totale wapen-ATK */
int armor_def;         /* totale uitrusting-DEF */
int endure_t;          /* resterende ticks voor SM_ENDURE buff */
int magnum_t;          /* resterende ticks voor SM_MAGNUM fire-bonus buff */
int quicken_t;         /* resterende ticks voor KN_TWOHANDQUICKEN ASPD-buff */
```

### 2.2 Functies in `engine/ro_jobs.h` & `engine/core.h`
```c
const char *ro_job_name(RoJobId job_id);
RoJobStatBonus ro_job_bonus_stats(RoJobId job_id, int job_lv);
int ro_job_can_advance(RoJobId current_job, int current_job_lv, RoJobId target_job);
int ro_job_max_weight(RoJobId job_id, int base_str);

int ro_item_weapon_atk(int id);
int ro_item_weapon_lv(int id);
int ro_item_armor_def(int id);
int ro_item_equip_slot(int id);       /* RO_EQUIP_NONE=0, RO_EQUIP_WEAPON, RO_EQUIP_ARMOR, RO_EQUIP_SHIELD, RO_EQUIP_HEAD, RO_EQUIP_GARMENT, RO_EQUIP_FOOT, RO_EQUIP_ACC */
int ro_item_is_two_handed(int id);
int ro_job_can_equip(int job_id, int item_id);
int ro_equip_item(RoWorld *w, int id);
int ro_unequip_item(RoWorld *w, int slot);
int ro_player_weight(const RoPlayer *p);
int ro_player_max_weight(const RoPlayer *p);

int ro_npc_job_target(const RoNpc *npc, int current_job);
int ro_job_change(RoWorld *w, int target_job);
int ro_npc_is_kafra(const RoNpc *npc);
int ro_kafra_use(RoWorld *w);

int ro_mon_size(int mon_type);
int ro_weapon_size_mod(int weapon_id, int size);
int ro_player_atk_cd(const RoPlayer *p);
int ro_cast_magnum_break(RoWorld *w, int lv);
int ro_cast_endure(RoWorld *w, int lv);
int ro_cast_twohand_quicken(RoWorld *w, int lv);
```

---

## 3. Jouw 10 Werkpakketten (`WP-B01` t/m `WP-B10`)

Werk ze van boven naar beneden af en log elk pakket in `docs/worklog-track-b.md`:

1. **`WP-B01` (`TODO §2` — Dynamic Monster Pipeline Integration):**
   - Koppel `tools/ro_mob_scan.py` aan `tools/ro_assets.sh` en `tools/ro_db.py` (volg `docs/integration-wp04.md`) met veilige fallback naar de 4 standaardmonsters als de rAthena `npc/` map ontbreekt.
2. **`WP-B02` (`TASK-04` Verificatie — 14-Map Content & Warp-Graph Audit):**
   - Breid `engine/test_content.c` uit met controles op alle geconverteerde kaarten, wederzijdse warps, NPC-voetposities en monster-spawns (met exit 77 skip als lokale `.grf` assets ontbreken).
3. **`WP-B03` (`TASK-06/07` UI — HUD & Status-venster Klasse, `JLv` & Uitrusting):**
   - Toon `ro_job_name((RoJobId)p->job_id)`, `Job Lv`, Job EXP-voortgang, gedragen uitrusting en `+x` job-stat-bonussen (`ro_job_bonus_stats`) in `engine/ui.c` en `engine/render.c`.
4. **`WP-B04` (`TASK-05/07` UI — Inventaris Equip Badge `[E]` & Job Changer Dialoog):**
   - Markeer gedragen items in het Item-menu en voeg een compacte NPC-dialoog toe voor de Job Changer NPC.
5. **`WP-B05` (Golden Frames & Host UI Regression Suite):**
   - Breid `engine/test_ui.c` en `tools/check_host_edges.py` uit voor de nieuwe Job/Equip UI en update `engine/test_ui_golden.h` (`RO_GOLDEN_UPDATE=1 bash build.sh ui`).
6. **`WP-B06` (`TODO §2` — Player Job Body Sprites & Paletten):**
   - Stage `Swordsman` en `Knight` body-sprites in `tools/ro_assets.sh` en kies in `engine/render.c` de body-sprite op basis van `w->player.job_id` (met fallback naar `novice_m_body`).
7. **`WP-B07` (`TODO §2` — Item Ground Drop Sprites & Headgear Overlay Layer):**
   - Ondersteun item ground sprites en een optionele headgear-laag boven `head` in `tools/ro_assets.sh` en `engine/render.c`.
8. **`WP-B08` (`TODO §1 & §3` — Warp Entry Fade & Portal-vs-Billboard Depth Clipping):**
   - Zorg dat warp-portals achter gebouwen/bomen netjes worden geclipt/geditherd in `engine/render.c` en voeg een UI-test toe.
9. **`WP-B09` (`TODO §1` — Interieur-Muren `prt_in` & Gebouw-Billboards):**
   - Verfijn de muur- en model-filtering in `tools/ro_decor.py` zodat de zwarte wiggen in `prt_in` verdwijnen en bewaak dit in `engine/test_content.c`.
10. **`WP-B10` (`CNT-011b` — Tweede Regio Pijplijn & Volledig Track B Logboek):**
    - Voeg regio-profielen (`prontera`, `geffen`, `payon`) toe aan `tools/ro_assets.sh` + `BUILD.md` en rond `docs/worklog-track-b.md`, `TODO.md` en `CHANGELOG.md` af.

---

## 4. Verplichte Verificatie & Rapportage

Draai vóór je PR:
- `EXTRA_CFLAGS=-Werror CC=gcc bash build.sh test` (0 errors, 0 warnings)
- `EXTRA_CFLAGS=-Werror CC=clang bash build.sh test` (0 errors, 0 warnings)
- `bash tools/hostcheck.sh` & `bash build.sh ui` & `bash build.sh content`
- Sluit elk werkpakket in `docs/worklog-track-b.md` én je bericht aan de gebruiker af met het verplichte **"Klaar voor Yoshi:"** blok uit `AGENTS.md`.
