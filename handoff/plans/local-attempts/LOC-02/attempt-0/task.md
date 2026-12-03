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
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `LOC-03`

