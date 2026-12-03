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
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=N/A` | Commit: `-`
- **Volgende taak**: `LOC-07`

