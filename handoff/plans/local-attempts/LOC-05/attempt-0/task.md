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

