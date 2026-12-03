# Werkpakketten — G14 Lokale AI (Swift 1.5 27B IQ3_S-MTP + Gemma4 e4b)

**Eigenaar van dit bestand**: G14 Lokale AI (uitvoerketen ingericht en bewaakt door Codex).
**Werkdirectory**: `/home/g14/projects/ro-miyoo-codex` (geïsoleerde task-branch vanaf vastgelegde `TECH-BASE` SHA).
**Standaardmodellen**:
- **Primaire programmeur**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temperature=0`, `num_ctx=4096` of `8192`, `draft_num_predict=3`; ~59–62 tok/s op G14 RTX 5080).
- **Onafhankelijke reviewer**: `Gemma4 e4b` (beoordeelt de **daadwerkelijk toegepaste patch/diff**).

## KRITIEKE UITVOER- EN ACCEPTATIEREGELS (v2.2)
1. **`LOCAL_AI_REVIEW_COMPLETE` ≠ `TASK_DONE`**: een voltooide Swift/Gemma-aanroep is géén bewijs van een geslaagde taak! Een taak mag pas `DONE` worden wanneer de uitvoerketen aantoonbaar bewijst:
   - Patch veilig toegepast binnen exact de `Toegestane bestanden` (werkboom-check schoon).
   - Compilatie slaagt (indien C). Bij een **bugfix** toont een reproducer `FAIL → PASS`; bij een **test-only** taak is betekenisvolle nieuwe dekking aangetoond en slagen alle relevante tests (geen kunstmatige FAIL vereist).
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
| LOC-01 | W4/QA | Fix 14→25 map mismatch in `test_ro_db_pipeline.py` *(PROEFTAAK KETEN)* | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | DONE | PASS | N/A | N/A | N/A | NOT_RUN |
| LOC-02 | W7 | Boundary unit-tests Transcendent & Expanded jobs (21–38) | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | DONE | PASS | PASS | N/A | N/A | NOT_RUN |
| LOC-03 | W8 | v9 save-velden dumpen + truncation-tests in `ro_save_dump.py` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | DONE | PASS | N/A | N/A | N/A | NOT_RUN |
| LOC-04 | W3/Audio | Read-only BGM-dekkingsaudit (526 maps vs 208 lokale MP3's) | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | DONE | PASS | N/A | PASS | N/A | N/A |
| LOC-05 | W8 | Edge-case tests consumables, gewicht & stack in `test_items_systems.c` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | DONE | PASS | PASS | N/A | N/A | NOT_RUN |
| LOC-06 | W3 | Nieuwe, nog niet afgedekte region-gate scenario's in `test_region_gate.py` | Swift 1.5 27B MTP (`think=false`, `ctx=4096`) | Gemma4 e4b + keten-gate | DONE | PASS | N/A | N/A | N/A | N/A |
| LOC-07 | W7 | NULL-, schaal- en buffer-randgevallen in `engine/test_passives.c` | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | DONE | PASS | PASS | N/A | N/A | NOT_RUN |
| LOC-08 | W5 | Implementeer 1 afgebakend NPC-VM commando (`copyarray` + test) | Swift 1.5 27B MTP (`think=false`, `ctx=8192`) | Gemma4 e4b + keten-gate | DONE | PASS | PASS | N/A | N/A | NOT_RUN |

---

De geverifieerde oplevering staat op `ai/loc-verified` (`be56bda4eb0a3fca6a2ca86032ca4cedef9f8135`). LOC-04 Assets=PASS betreft de read-only BGM-audit. De logboeken en controles staan in `/home/g14/.local/state/ro-miyoo-aider/codex-execution-VvFupC/PROGRESS.md`.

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
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `ed6dec1e498e8bdf358858ceef131c5a4ba4cd80` | Review: Gemma4 APPROVE
- **Volgende taak**: Ontblokkeert `TECH-LOCAL-GATE` → daarna sequentieel `LOC-02`

### LOC-02 — Boundary unit-tests Transcendent & Expanded jobs (IDs 21–38)
- **Taak-ID / Roadmapdoel**: `LOC-02` / W7 (`#165`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE` (na LOC-01 bewezen)
- **Toegestane bestanden**: `engine/test_jobs.c`
- **Verwachte output**: Nieuwe functie `test_trans_and_expanded_bounds()` met checks voor `max_job_lv` (70/50/99), MaxHP/MaxSP op Lv 1 & 99, VIT/INT 0 & 99 en overflow-grenzen.
- **Test- & acceptatiecriteria**: `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` (`ro_jobs` PASS) + `ARM_CORE_ONLY=1 bash build.sh armtest` PASS + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `17aed617020d879e8de174827870269e368ef615` | Review: Gemma4 APPROVE
- **Volgende taak**: `LOC-03`

### LOC-03 — v9 save-velden dumpen + truncation-tests in `tools/ro_save_dump.py`
- **Taak-ID / Roadmapdoel**: `LOC-03` / W8 (`#166`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/ro_save_dump.py`, `tools/test_save_dump.py`
- **Verwachte output**: Ondersteuning voor het v9 NPC-variabelenblok in `ro_save_dump.py` + 2 nieuwe unit-tests (geldige v9 save + afgeknot v9 variabelenblok).
- **Test- & acceptatiecriteria**: `python3 tools/test_save_dump.py -v` 100% `OK` + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `14a85006614cef92797ebbff7789fcd2980c148a` | Review: Gemma4 APPROVE
- **Volgende taak**: `LOC-04`

### LOC-04 — Read-only BGM-dekkingsaudit (526 singleplayer-maps vs 208 lokale MP3's)
- **Taak-ID / Roadmapdoel**: `LOC-04` / W3 Audio-voorbereiding
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `catalog/world.json` + `/mnt/c/Users/g14/Documents/GitHub/BGM` + originele client-`mp3nametable.txt` (alle bronnen read-only; exact bronpad bij preflight vastleggen)
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/bgm_coverage.py` (nieuw)
- **Verwachte output**: Klein stdlib-script dat map→BGM-relaties uit de echte client-`mp3nametable.txt` koppelt aan de beoogde SP-maplijst en lokale MP3's; rapporteert unieke tracks, ontbrekende tracks, maps zonder mapping en ambigue koppelingen. Geen verzonnen of op bestandsnaam gegokte mapping.
- **Test- & acceptatiecriteria**: Bron-preflight slaagt (inclusief `mp3nametable.txt`), audit voltooid met exitcode `0`, alleen read-only invoer, reproduceerbare telling per map/track + ontbrekende/onbekende mappings + Gemma4 diff-approve. Ontbrekende verplichte bron of parsefout moet **niet-succes** opleveren (geen vals groene audit).
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=N/A | Miyoo=N/A` | Commit: `f180947ce4afcb115e4f12a07816f38cce076788` | Review: Gemma4 APPROVE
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
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `aa01f5f833bc9b0470b41f5230e4c632259a0f45` | Review: Gemma4 APPROVE
- **Volgende taak**: `LOC-06`

### LOC-06 — Ontbrekende regressietests voor `tools/region_gate.py`
- **Taak-ID / Roadmapdoel**: `LOC-06` / W3 (`#161`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=4096`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `tools/test_region_gate.py`
- **Verwachte output**: Inventariseer eerst de reeds bestaande region-gate-tests; voeg maximaal 4 aantoonbaar ontbrekende, inhoudelijk relevante edge-cases toe (bijvoorbeeld buiten-grenzen of lege map-dir, **alleen als nog niet getest**). Geen duplicaten van bestaande eenrichtingswarp/onbereikbare-kaarttests. Als er geen nieuw testgeval bestaat, rapporteer dat en vraag een vervangend concreet defectticket.
- **Test- & acceptatiecriteria**: `python3 tools/test_region_gate.py -v` 100% `OK` + Gemma4 diff-approve.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=N/A` | Commit: `ef132e755a7d42b614f280ddb53ecd952afbdf34` | Review: Gemma4 APPROVE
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
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `e8353e59d30eee6ffe46bdc2160c67661aab77e6` | Review: Gemma4 APPROVE
- **Volgende taak**: `LOC-08`

### LOC-08 — Implementeer één afgebakend NPC-VM commando: `copyarray` + regressietests
- **Taak-ID / Roadmapdoel**: `LOC-08` / W5 (`#163`)
- **Verantwoordelijke AI**: G14 Lokale AI
- **Model & Reasoningprofiel**: `Swift 1.5 27B IQ3_S-MTP` (`think=false`, `temp=0`, `num_ctx=8192`, `draft_num_predict=3`)
- **Reviewer**: `Gemma4 e4b` + keten-verificatie
- **Baseline-SHA / Assetversie**: `TECH-BASE` (incl. `25029d1`) / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE` (incl. `25029d1`), `TECH-LOCAL-GATE`
- **Toegestane bestanden**: `engine/npcvm.c`, `tools/ro_npc.py`, `tools/test_ro_npc.py`, `engine/test_npcvm.c` (max. 4; noodzakelijke C-runtimetest toegestaan)
- **Verwachte output**: Ondersteuning voor `copyarray dst[i], src[j], count;` in `tools/ro_npc.py` (`VM_COMMANDS` + compiler) en `engine/npcvm.c` (`C_COPYARRAY`), inclusief compiler- & echte C-VM-runtimetests voor numerieke/stringarrays, indexgrenzen, nul/ongeldige lengte en overlappende bron/doelbereiken; behoud bestaande NPC-VM-semantiek.
- **Test- & acceptatiecriteria**: `python3 tools/test_ro_npc.py -v` (compiler/commandregistratie PASS) + `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` (incl. nieuwe C-VM-runtimeregressie) PASS + waar relevant `ARM_CORE_ONLY=1 bash build.sh armtest` PASS + Gemma4 diff-approve op werkelijk toegepaste patch.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `43917d534cc708c71cc1358d9175c98a9c671317` | Review: Gemma4 APPROVE
- **Volgende taak**: `AG-NH-05`


<!-- AIDER-FIVE-START -->

### G14 Aider vijf nieuwe subtaken (status via receipts)

| ID | Roadmap | Titel | Model | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| G14-CTRL-01 | G14 | Herstel bewezen Aider-runnerfixes | Swift/Aider | Gemma4 | DONE | PASS | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-04A | G14 | Camera QA van acht naar zestien yawstappen | Swift/Aider | Gemma4 | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-05B | G14 | 15 ontbrekende Green Plants verklaren, read-only | Swift/Aider | Gemma4 | TESTED | PASS | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-02A | G14 | Candidate-02 opbouw, provenance en stagingcontrole | Swift/Aider | Gemma4 | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-03A | G14 | Ontbrekende Prontera E2E-regressies | Swift/Aider | Gemma4 | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |

Zie [actuele kaartbeschrijvingen](queue-g14-aider-20261202.md).
<!-- AIDER-FIVE-END -->
