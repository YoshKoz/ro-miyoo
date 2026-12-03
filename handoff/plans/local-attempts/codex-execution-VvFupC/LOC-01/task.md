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

