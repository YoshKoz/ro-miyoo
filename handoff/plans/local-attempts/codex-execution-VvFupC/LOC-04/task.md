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
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=N/A | Assets=NOT_RUN | Visueel=N/A | Miyoo=N/A` | Commit: `-`
- **Volgende taak**: `LOC-05` (voedt `AG-NM-02`)

