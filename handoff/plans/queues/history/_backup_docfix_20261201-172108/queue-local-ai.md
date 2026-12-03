# Werkpakketten — G14 Lokale AI (Swift 1.5 27B IQ3_S-MTP + Gemma4 e4b)

**Eigenaar van dit bestand**: G14 Lokale AI (uitvoerketen ingericht en bewaakt door Codex).
**Werkdirectory**: `/home/g14/projects/ro-miyoo-codex` (geïsoleerde task-branch vanaf vastgelegde `TECH-BASE` SHA).
**Standaardmodellen**:
- **Primaire programmeur**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temperature=0`, `num_ctx=4096` of `8192`, `draft_num_predict=3`; ~59–62 tok/s op G14 RTX 5080).
- **Onafhankelijke reviewer**: `Gemma4 e4b` (beoordeelt de **daadwerkelijk toegepaste patch/diff**).

## KRITIEKE UITVOER- EN ACCEPTATIEREGELS (v2.2)
1. **`LOCAL_AI_REVIEW_COMPLETE` ≠ `TASK_DONE`**: een voltooide Swift/Gemma-aanroep is géén bewijs van een geslaagde taak! Een taak mag pas `DONE` worden wanneer de uitvoerketen aantoonbaar bewijst:
   - Patch veilig toegepast binnen exact de `Toegestane bestanden` (werkboom-check schoon).
   - Compilatie slaagt (indien C) én de regressietest aantoonbaar van **`FAIL → PASS`** gaat.
   - **Gemma4 e4b** de daadwerkelijk toegepaste diff heeft goedgekeurd.
   - Relevante project-regressietests groen zijn én een gecontroleerde lokale commit/checkpoint + log is opgeslagen (geen automatische push of merge).
2. **Proeftaak `LOC-01` eerst (`TECH-LOCAL-GATE`)**: **Geen nachtelijke of automatische reeks vrijgeven voordat deze volledige keten end-to-end is bewezen op `LOC-01`!**
3. **Strikt 1-voor-1 op de G14 GPU**: maximaal **1** `LOC-*` taak tegelijk op `IN_PROGRESS`. Voorbereiding mag alleen parallel bij disjuncte bestanden/afhankelijkheden; daadwerkelijke Swift+Gemma-aanroepen altijd sequentieel.
4. **Begrensde foutafhandeling**: max. looptijd (timeout) + max. **3 herstelpogingen**; daarna verplicht `BLOCKED` met diagnose en veilig doorgaan met een andere onafhankelijke `READY`-taak.
5. **Geen onnodige asset-wacht**: geen enkele van `LOC-01..LOC-08` hangt af van `g14-25map-candidate-02` (`TECH-ASSETS-02`); alleen een gecontroleerde integratie-SHA (`TECH-BASE`) is vereist!

---

## Overzichtstabel (Eerst keten bewijzen op `LOC-01`, daarna sequentieel 1-voor-1)

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| LOC-01 | W4/QA | Fix 14→25 map mismatch in `test_ro_db_pipeline.py` *(PROEFTAAK KETEN)* | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | N/A | N/A | N/A | NOT_RUN |
| LOC-02 | W7 | Boundary unit-tests Transcendent & Expanded jobs (21–38) | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | NOT_RUN | N/A | N/A | NOT_RUN |
| LOC-03 | W8 | v9 save-velden dumpen + truncation-tests in `ro_save_dump.py` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | N/A | N/A | N/A | NOT_RUN |
| LOC-04 | W3/Audio | Read-only BGM-dekkingsaudit (526 maps vs 208 lokale MP3's) | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | N/A | NOT_RUN | N/A | N/A |
| LOC-05 | W8 | Edge-case tests consumables, gewicht & stack in `test_items_systems.c` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | NOT_RUN | N/A | N/A | NOT_RUN |
| LOC-06 | W3 | 4 edge-case unit-tests voor dode/eenrichtings-warps in `test_region_gate.py` | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | N/A | N/A | N/A | N/A |
| LOC-07 | W7 | NULL-, schaal- en buffer-randgevallen in `engine/test_passives.c` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | NOT_RUN | N/A | N/A | NOT_RUN |
| LOC-08 | W5 | Implementeer 1 afgebakend NPC-VM commando (`copyarray` + test) | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | TODO | NOT_RUN | NOT_RUN | N/A | N/A | NOT_RUN |

---

## Volledige Taakkaarten

### LOC-01 — Fix 14→25 map mismatch in `tools/test_ro_db_pipeline.py` *(VERPLICHTE PROEFTAAK VOOR LOKALE KETEN)*
- **Taak-ID / Roadmapdoel**: `LOC-01` / W4 QA + eindbewijs volledige lokale uitvoerketen (`TECH-LOCAL-GATE`)
- **Verantwoordelijke AI**: G14 Lokale AI (begeleid door Codex)
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` (op daadwerkelijk toegepaste diff) + keten-verificatie
- **Baseline-SHA / Assetversie**: gecontroleerde integratie-SHA (`TECH-BASE`) / synthetische test-fixture (`N/A` — wacht NIET op `candidate-02`)
- **Technische afhankelijkheden**: `TECH-BASE` (gecontroleerde integratie-SHA beschikbaar)
- **Toegestane bestanden**: `tools/test_ro_db_pipeline.py`
- **Verwachte output**: Minimale patch zodat `test_fourteen_maps_have_deterministic_catalogue_and_amounts` niet langer faalt op `mob 2014 not in mob_db.yml` (zonder assertions af te zwakken) + volledig bewijs van de lokale uitvoerketen (patch-apply → `FAIL → PASS` → Gemma4 diff-approve → lokale commit/checkpoint).
- **Test- & acceptatiecriteria**: Baseline reproduceert exact `FAIL` → na patch geeft `python3 tools/test_ro_db_pipeline.py -v` 100% `OK` + Gemma4 keurt echte diff goed + checkpoint vastgelegd.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: Ontblokkeert `TECH-LOCAL-GATE` → daarna sequentieel `LOC-02`

### LOC-02 — Boundary unit-tests Transcendent & Expanded jobs (IDs 21–38)
- **Taak-ID / Roadmapdoel**: `LOC-02` / W7 (`#165`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE` (na `LOC-01` bewezen)
- **Toegestane bestanden**: `engine/test_jobs.c`
- **Verwachte output**: Nieuwe functie `test_trans_and_expanded_bounds()` met checks voor `max_job_lv` (70/50/99), MaxHP/MaxSP op Lv 1 & 99, VIT/INT 0 & 99 en overflow-grenzen.
- **Test- & acceptatiecriteria**: `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` (`ro_jobs` PASS) + `ARM_CORE_ONLY=1 bash build.sh armtest` PASS + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-03`

### LOC-03 — v9 save-velden dumpen + truncation-tests in `tools/ro_save_dump.py`
- **Taak-ID / Roadmapdoel**: `LOC-03` / W8 (`#166`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/ro_save_dump.py`, `tools/test_ro_save_dump.py`
- **Verwachte output**: Ondersteuning voor het v9 NPC-variabelenblok in `ro_save_dump.py` + 2 nieuwe unit-tests (geldige v9 save + afgeknot v9 variabelenblok).
- **Test- & acceptatiecriteria**: `python3 tools/test_ro_save_dump.py -v` 100% `OK` + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-04`

### LOC-04 — Read-only BGM-dekkingsaudit (526 singleplayer-maps vs 208 lokale MP3's)
- **Taak-ID / Roadmapdoel**: `LOC-04` / W3 Audio-voorbereiding
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `catalog/world.json` + `/mnt/c/Users/g14/Documents/GitHub/BGM` (read-only)
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/bgm_coverage.py` (nieuw)
- **Verwachte output**: Klein stdlib-script dat exact rapporteert hoeveel unieke BGM-tracks voor de 526 SP-maps al lokaal aanwezig zijn en welke exact ontbreken.
- **Test- & acceptatiecriteria**: Draait foutloos met exitcode `0`, wijzigt geen bronbestanden, toont heldere telling + ontbrekende lijst + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=NOT_RUN | Visueel=N/A | Miyoo=N/A` | Commit: `-`
- **Volgende taak**: `LOC-05` (voedt `AG-NM-02`)

### LOC-05 — Edge-case tests consumables, gewicht & stack in `engine/test_items_systems.c`
- **Taak-ID / Roadmapdoel**: `LOC-05` / W8 (`#166`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `engine/test_items_systems.c`
- **Verwachte output**: Extra checks voor ongeldige item-ID's (`-1`, `0`, `99999`), potion bij volle HP/SP, `RO_MAX_STACK` grens, en veilig `ro_use_item` op leeg slot.
- **Test- & acceptatiecriteria**: `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` (`ro_items_sys` PASS onder ASan/UBSan) + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-06`

### LOC-06 — 4 edge-case unit-tests voor `tools/region_gate.py`
- **Taak-ID / Roadmapdoel**: `LOC-06` / W3 (`#161`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/test_region_gate.py`
- **Verwachte output**: 4 nieuwe unittests (eenrichtings-warp, warp buiten grenzen, losse onbereikbare kaart, lege map-dir zonder traceback).
- **Test- & acceptatiecriteria**: `python3 tools/test_region_gate.py -v` 100% `OK` + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=N/A` | Commit: `-`
- **Volgende taak**: `LOC-07`

### LOC-07 — NULL-, schaal- en buffer-randgevallen in `engine/test_passives.c`
- **Taak-ID / Roadmapdoel**: `LOC-07` / W7 (`#165`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` (moet commit `8111cac` met `engine/test_passives.c` bevatten) / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE` (incl. `8111cac`), `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `engine/test_passives.c`
- **Verwachte output**: Checks voor `NULL`-input op alle `ro_passive_*`, ongeldig `job_id` (`-1`, `999`), monotone schaling op JLv `1/25/50`, en `ro_passive_summary` met buffer `n=0/1/12`.
- **Test- & acceptatiecriteria**: `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` + `ARM_CORE_ONLY=1 bash build.sh armtest` (`ro_passives` PASS) + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-08`

### LOC-08 — Implementeer één afgebakend NPC-VM commando: `copyarray` + regressietests
- **Taak-ID / Roadmapdoel**: `LOC-08` / W5 (`#163`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` (incl. `25029d1`) / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE` (incl. `25029d1`), `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `engine/npcvm.c`, `tools/ro_npc.py`, `tools/test_ro_npc.py` (max. 3 bestanden!)
- **Verwachte output**: Ondersteuning voor `copyarray dst[i], src[j], count;` in `tools/ro_npc.py` (`VM_COMMANDS` + compiler) en `engine/npcvm.c` (`C_COPYARRAY`), inclusief compiler- & runtime-check.
- **Test- & acceptatiecriteria**: `python3 tools/test_ro_npc.py -v` (`EngineAgrees.test_commands` PASS) + `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` PASS + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `AG-NH-05`
