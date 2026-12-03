# G14 Aider: vijf lokale werkpakketten

**Bijgewerkt:** 2026-12-02T13:17:09+00:00 · **Gezamenlijke startcommit:** `0902d20d6bd977d5455e17b4702507cc636d6972`

Deze status komt uit lokale uitvoerreceipts, niet uitsluitend uit AI-tekst. `DONE` geldt alleen voor de afgegrensde subtaak; voor CDX-02/03/04/05 zijn asset-/visuele-/fysieke acceptatie afzonderlijk nodig.

| ID | Taak | Status | Laatste bewijs |
|---|---|---|---|
| G14-CTRL-01 | Herstel bewezen Aider-runnerfixes | DONE | 37e3d9d2e331e9ed76fc213784604bb463fc1cad |
| CDX-04A | Camera QA van acht naar zestien yawstappen | BLOCKED | 37e3d9d2e331e9ed76fc213784604bb463fc1cad |
| CDX-05B | 15 ontbrekende Green Plants verklaren, read-only | TESTED | fadca2ebc5e83c8e7ccfc75206afef084c5f857a |
| CDX-02A | Candidate-02 opbouw, provenance en stagingcontrole | BLOCKED | fadca2ebc5e83c8e7ccfc75206afef084c5f857a |
| CDX-03A | Ontbrekende Prontera E2E-regressies | BLOCKED | fadca2ebc5e83c8e7ccfc75206afef084c5f857a |

### G14-CTRL-01 — Herstel bewezen Aider-runnerfixes
- Status: **DONE**
- Model: **Aider + Swift 27B**, reviewer **Gemma4 e4b**
- Scope: `tools/ro_loc_aider.py`, `tools/ro_loc_queue.py`
- Commit: `37e3d9d2e331e9ed76fc213784604bb463fc1cad`
- Notitie: no extra asset step

### CDX-04A — Camera QA van acht naar zestien yawstappen
- Status: **BLOCKED**
- Model: **Aider + Swift 27B**, reviewer **Gemma4 e4b**
- Scope: `tools/decor_view_matrix.py`, `tools/test_decor_view_matrix.py`
- Commit: `37e3d9d2e331e9ed76fc213784604bb463fc1cad`
- Notitie: Aider returned without producing a code or test patch

### CDX-05B — 15 ontbrekende Green Plants verklaren, read-only
- Status: **TESTED**
- Model: **Aider + Swift 27B**, reviewer **Gemma4 e4b**
- Scope: `tools/ro_monster_audit.py`, `tools/test_ro_monster_audit.py`
- Commit: `fadca2ebc5e83c8e7ccfc75206afef084c5f857a`
- Notitie: RATHENA_DIR or RO_DATA/rathena unavailable; source-vs-runtime diagnostic needs real rAthena

### CDX-02A — Candidate-02 opbouw, provenance en stagingcontrole
- Status: **BLOCKED**
- Model: **Aider + Swift 27B**, reviewer **Gemma4 e4b**
- Scope: `tools/asset_audit.py`, `tools/test_asset_audit.py`
- Commit: `fadca2ebc5e83c8e7ccfc75206afef084c5f857a`
- Notitie: Aider returned without producing a code or test patch

### CDX-03A — Ontbrekende Prontera E2E-regressies
- Status: **BLOCKED**
- Model: **Aider + Swift 27B**, reviewer **Gemma4 e4b**
- Scope: `tools/playtest_kit.py`, `tools/test_playtest_kit.py`
- Commit: `fadca2ebc5e83c8e7ccfc75206afef084c5f857a`
- Notitie: Aider returned without producing a code or test patch
