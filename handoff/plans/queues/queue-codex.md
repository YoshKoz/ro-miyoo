<!-- CDX-RECONCILED-START -->
**Actuele status 2026-12-02:** hieronder is de uitvoerstatus gereconcilieerd met de gezamenlijke codebasis `0902d20d6bd977d5455e17b4702507cc636d6972`. De kop en oorspronkelijke taakkaarten hieronder beschrijven het historische PARKED-plan; de overzichtstabel is bijgewerkt. `TESTED` is geen release-signoff. Voor CDX-02/03/04 zie [G14 Aider](queue-g14-aider-20261202.md). De fysieke Miyoo blijft NOT_RUN.
<!-- CDX-RECONCILED-END -->

# Werkpakketten — Codex (Alle 7 `CDX-*` Taken Geparkeerd — Focus op Lokale Uitvoerketen)

> **HUIDIGE STATUS (v2.2)**:
> - Alle **7 `CDX-01..CDX-07` werkpakketten blijven bestaan** met status **`PARKED`** (ze worden niet verwijderd en voorlopig niet zelfstandig door Codex afgewerkt).
> - **Huidige hoofdtaak van Codex**: de lokale AI-uitvoerketen rond `tools/ro_local_ai_review_gate.py` betrouwbaar afmaken (echte patch-toepassing, compilatie, `FAIL → PASS` regressietest, Gemma4-goedkeuring op de toegepaste diff, timeout, max. 3 pogingen, werkboom-check, checkpoint/commit, veilig hervatten) en deze **eerst end-to-end bewijzen met `LOC-01`**.
> - Andere AI-lanes zijn **niet** kunstmatig geblokkeerd op deze geparkeerde `CDX-*` taken: zij hangen uitsluitend aan hun werkelijke technische voorwaarden (`TECH-BASE`, `TECH-ASSETS-02`, `TECH-CODE(...)`, `TECH-HW-LOGS`).

**Werkdirectory**: `/home/g14/projects/ro-miyoo-codex` (branch `ai/codex`).

---

## Overzichtstabel (7 Geparkeerde Codex-Werkpakketten)

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| CDX-01 | Integratie | Onafhankelijke validatie `8111cac` + `0bde33a` | Codex (`high`) | Antigravity + Eigenaar | TESTED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-02 | W3/Assets | Asset-rebuild `g14-25map-candidate-02` → 600/600 content PASS | Codex (`medium`) | Antigravity + Eigenaar | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-03 | M1/QA | Onafhankelijke QA-verificatie complete Prontera E2E gameplaylus | Codex (`medium`) | Antigravity | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-04 | MAP-02 | Host 16-yaw render- & visuele QA-matrix op alle 25 maps | Codex (`medium`) | Antigravity | BLOCKED | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| CDX-05 | MOB-01/W4 | Monster-spawn, sprite & loot-audit op 25-map set (57 soorten) | Codex (`medium`) | Gemma4 e4b / Antigravity | TESTED | PASS | PASS | PASS | NOT_RUN | NOT_RUN |
| CDX-06 | W6 | Regressietests echte `.rnpc` questketens (Kafra, Refine, Guild, Prontera) | Codex (`medium`) | Antigravity | TESTED | PASS | PASS | PASS | N/A | NOT_RUN |
| CDX-07 | W2/W9 | Fysieke Miyoo/RedOnion meetpakket & RAM/swap/cache/FPS runbook | Codex (`high`) | AG Opus High + Eigenaar | TESTED | PASS | PASS | N/A | N/A | NOT_RUN |

---

## Geparkeerde Taakkaarten (Ongewijzigd bewaard voor latere heractivatie)

### CDX-01 — Onafhankelijke validatie `8111cac` + `0bde33a`
- **Status**: `PARKED` (Antigravity mag `TECH-BASE` voorbereiden; promotie naar `main` vereist akkoord eigenaar)
- **Taak-ID / Roadmapdoel**: `CDX-01` / Gedeelde ontwikkelbasis
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`high`) | **Reviewer**: Antigravity + Eigenaar
- **Technische voorwaarden**: geen
- **Verwachte output**: Onafhankelijke reproductie van `e9be294..8111cac` + `0bde33a` (incl. opschonen `M AGENTS.md` op `ai/codex`).
- **Bewijs**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`

### CDX-02 — Asset-rebuild `g14-25map-candidate-02` (doel: 600/600 content PASS)
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-02` / W3 (`#161`)
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`medium`) | **Reviewer**: Antigravity + Eigenaar
- **Technische voorwaarden**: `TECH-BASE` beschikbaar
- **Verwachte output**: Nieuwe immutable map `/home/g14/ro-miyoo-shared/versions/g14-25map-candidate-02/` met gefixte `ro_db.py`/`ro_npc.py` + 15 BGM's (`600/600 content PASS`, 0 B01-fouten).
- **Bewijs**: `Host=NOT_RUN | QEMU=N/A | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`

### CDX-03 — Onafhankelijke QA-verificatie complete Prontera E2E gameplaylus (M1)
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-03` / Mijlpaal M1 QA
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`medium`) | **Reviewer**: Antigravity
- **Technische voorwaarden**: `TECH-CODE(AG-NM-01)` + `TECH-ASSETS-02`
- **Verwachte output**: Onafhankelijke reproductie van de volledige M1-lus op echte assets.
- **Bewijs**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`

### CDX-04 — Host 16-yaw render- & visuele QA-matrix op alle 25 maps (`MAP-02`)
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-04` / W3 (`#161`, `MAP-02`)
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`medium`) | **Reviewer**: Antigravity
- **Technische voorwaarden**: `TECH-BASE` + `TECH-ASSETS-02`
- **Verwachte output**: 25 maps × 16 camerastappen (400 runs) + draw-ms, peak RSS en top-5 zwaarste maps.
- **Bewijs**: `Host=NOT_RUN | QEMU=N/A | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`

### CDX-05 — Monster-spawn, sprite & loot-audit op 25-map set (`MOB-01`)
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-05` / W4 (`#162`, `MOB-01`)
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`medium`) | **Reviewer**: Gemma4 e4b / Antigravity
- **Technische voorwaarden**: `TECH-BASE` + `TECH-ASSETS-02`
- **Verwachte output**: Volledige audit van alle 57 soorten tegen `catalog/world.json` & `db/pre-re/mob_db.yml` + regressietests in `engine/test_monsters.c`.
- **Bewijs**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`

### CDX-06 — Regressietests echte `.rnpc` questketens (`W6`)
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-06` / W6 (`#164`)
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`medium`) | **Reviewer**: Antigravity
- **Technische voorwaarden**: `TECH-BASE` + `TECH-ASSETS-02`
- **Verwachte output**: Echte-data `.rnpc` regressietests (Kafra, Hollgrehenn Refine, Vurewell, Swordman Guild, Prontera-quests + v9 reload) in `engine/test_quests.c`.
- **Bewijs**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=N/A | Miyoo=NOT_RUN`

### CDX-07 — Fysieke Miyoo Mini Plus / RedOnion meetpakket & runbook
- **Status**: `PARKED`
- **Taak-ID / Roadmapdoel**: `CDX-07` / W2 (`#160`) & Geheugenbudget-meting
- **Verantwoordelijke AI**: Codex | **Model & Reasoning**: `Codex` (`high`) | **Reviewer**: AG Opus High + Eigenaar
- **Technische voorwaarden**: `TECH-BASE` + `TECH-ASSETS-02`
- **Verwachte output**: ARMv7-testpakket + runbook voor echte `VmRSS`, `VmHWM`, `MemAvailable`, swap, page-cache, FPS en map-laadtijd op fysieke Miyoo onder RedOnion.
- **Bewijs**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN`
