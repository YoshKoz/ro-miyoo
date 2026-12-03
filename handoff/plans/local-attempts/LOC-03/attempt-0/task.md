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
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-04`

