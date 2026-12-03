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

