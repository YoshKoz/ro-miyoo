# W2 / W3 / W4 — speelbare kaarten, monsters en apparaatbudget

**Koers (herhaal bij elk werkpakket en elke fix):**
[ROADMAP.md](../ROADMAP.md) W2 [#160](https://github.com/YoshKoz/ro-miyoo/issues/160), W3 [#161](https://github.com/YoshKoz/ro-miyoo/issues/161), W4 [#162](https://github.com/YoshKoz/ro-miyoo/issues/162) → méér werkelijk speelbare en betrouwbare kaarten, met correcte 16 camera-posities, monsters, assets en maximaal 48 MiB RAM op het apparaat. Bouw, test en herstel de kleinste blokkerende werkpakketten; ga daarna door met hetzelfde overkoepelende item. Zie [AUTONOMOUS_TEAM_CONTRACT.md](AUTONOMOUS_TEAM_CONTRACT.md).

**Current asset gate:** map delivery requires one accepted asset-set ID from
[`config/assets.lock.json`](../config/assets.lock.json), verified on the
machine running the test. The present lock is **BLOCKED** because the 14-map
and 25-map candidates disagree on overlapping outputs. Preserve all candidates;
do not convert, stage or claim map coverage until the conflict is resolved.
See [AGENTS.md](../AGENTS.md), [asset workflow](asset-workflow.md) and
[development environment](development-environment.md).

## Gecontroleerde bronstatus

- `ROADMAP.md` noemt **25 maps** als huidige eerste regio, 526 als doelbereik; het bestaande `catalog/world.json` bevat een bredere catalogus van **578 contentmaps**. Niet stilzwijgend verwarren: het ene is de geplande speelbare scope, het andere de totale broncatalogus. Ook bevatten issuebeschrijvingen oudere voortgangstellingen; opnieuw inventariseren is het eerste WP.
- Huidige bestaande tools: `tools/mapcheck.py` controleert converteroutput tegenover catalogus, `tools/region_gate.py` controleert bereikbaarheid en terugkeerwegen, `tools/perf_snapshot.sh` meet host-perf voor map×yaw-cellen, `tools/devtest.py` doet specifieke apparatenproeven, `bash build.sh test` voert unit/regressies uit.
- `docs/perf-budget.md` toont historische hostmetingen op drie maps en **8 van 16** discrete camerastappen op één veld op het apparaat, niet alle kaarten of alle mogelijke posities. De metingen hebben geen ID van de huidige geaccepteerde asset-set en zijn daarom niet aan deze set gekoppeld. `tools/perf_snapshot.sh` heeft een *catastrofale rooktestdrempel* van 200 MB op de host: dat is geen bewijs van de <48 MiB Miyoo-eis. Exporteer nooit een host-PASS als `device=PASS`.
- De repo heeft een **actieve SDK/startup-recovery gate** (`docs/toolchain-startup-recovery.md`, `docs/device-harness-hardening.md`): geen ongeautoriseerde device-/LAN-test, SSH, shops of uitgebreide device-matrix zolang die fase niet expliciet vrijgegeven is.

## Van roadmap naar werkelijk afgeronde inhoud

| WP | Bovenliggend | Opdracht / afbakening | Vereist bewijs en besluit |
|---|---|---|---|
| MAP-01 | W3 #161 + W4 #162 | Inventariseer momenteel geconverteerde kaarten, ontbrekende warps en spawnregels. Start bij Prontera en verbonden regio; vergelijk echte lokale set, geen oude cijfers. | `roadmap_map_matrix.py`, `mapcheck.py --conv`, `region_gate.py`; exact ontbrekende items per kaart; open kleine fixes |
| MAP-02 | W3 #161 | Valideer iedere geconverteerde kaart met alle **16** camerastappen, kaartobjecten, grond, warps, render/cache; controleer draaiing van monsters en decor. | Hostmap×yaw-matrix met mapnaam, bron-SHA, assets-hash, exitcode, renderer/perf-log en zichtbare frames waar lokaal toegestaan. Pixel- of visuele QA voor bomen, gebouwen, positie/occlusie; counters alleen zijn onvoldoende |
| MOB-01 | W4 #162 | Voor elke kaart: controleer werkelijke spawns tegen catalogus, alle gebruikte monster-IDs, sprite-/actie-/richtingvarianten, AI/aanval/dood/loot. | Per-ID aantal verwacht/werkelijk, runtime-gedrag, eerste falende case, fix en regressietest |
| AST-01 | W2 #160 + W3 #161 | Voor elke kaart: laad pad via bron → converter → package → runtime. Detecteer ontbrekende/trage decor- en monsterassets; controleer cache-misses en geheugenvrijgave bij wissel. | Asset-checks per map met hashes (geen private bytes), werkelijke runtime-/cache-misslogs; `NOT_RUN` als data ontbreken |
| MEM-01 | W2 #160 | Test gewone en hoge spawndichtheid, assetpiek tijdens eerste load, langzame turns, herhaalde warps/loads en lange veldsoak. | Peak resident RAM, warm/cold laadtijd, FPS per map×yaw en piek; op **Miyoo** <48 MiB en rond 60 FPS voor device-PASS; host-/qemu-getallen apart |
| FIX-xx | Oorspronkelijk W2/W3/W4 | Reproduceer iedere ontdekte afwijking; label oorzaak: converter, loader, buffer, cache, renderer, spawnregels, content of hardware. Repareer de kleinst aantoonbare oorzaak en hertest. | Reproducer+regressietest, relevante matrix-cellen opnieuw bewezen; geen stille verwijdering van spawns/zichtbare assets om performance groen te maken |
| REG-01 | W2/W3/W4 | Integreer fixes per verbonden regio, test reizen terug/heen, camera, gevecht, opslag en herstart; lever concept-PR op. | Alle verplichte checks PASSED met exacte kandidaat, of expliciet `NEEDS_DEVICE`; geen claim dat de overkoepelende issue klaar is zolang nog maps/monsters openstaan |

**Voorbeeld bij geheugenoverschrijding:** rapporteer welke kaart, hoek en spawndichtheid boven budget komt. Check afzonderlijk RAM tijdens grond- en monsterasset-load, piek aantal monsters, decor-cache, gedeelde textures, vrijgave bij warp en steady-state lekken. De toegewezen bouwer maakt eerst een reproducer en profiler; daarna volgt een gerichte streaming/LRU-/load-aanpassing. Een onafhankelijke reviewer controleert beeldkwaliteit en ontbrekende objecten; hertest worst-case en standaardmap. Escaleer volgens de actuele contractafspraken. Zonder expliciete productbeslissing mag niets speelbaars worden weggelaten.

## Start concrete inventarisatie — veilig op G14

Gebruik de lokale clientdata uitsluitend op de host. Het script doet **geen gameplaytest** en commit geen bestanden. Werk op een aparte branch/worktree van de actuele, door de eigenaar gekozen basis.

```bash
python3 tools/test_roadmap_map_matrix.py
python3 tools/roadmap_map_matrix.py \
  --catalog catalog/world.json --conv data/conv \
  --out /tmp/ro-map-audit-queue.json

python3 tools/mapcheck.py --conv data/conv --json /tmp/ro-mapcheck.json
# Voor een bekende bereikbare regiogroep, nadat lokale conversie bestaat:
python3 tools/region_gate.py --maps-dir data/conv/maps \
  --start prontera prontera prt_fild08 prt_in \
  --out /tmp/ro-region-gate.json
```

Als `data/conv` niet bestaat, niet doen alsof de volledige mapset is getest: gebruik tijdelijk `--map prontera --map prt_fild08 --map prt_in` voor een **NOT_RUN-planning**, of configureer het toegestane `RO_DATA` pad voor lokale conversie. De eerste uitvoer van de matrix bewijst alleen dat de lijst is opgezet. Een eventuele `region_gate` FAIL kan een fout of een bewust beperkte testregio zijn; onderzoek de reden per warp.

## Instructie aan de lokale supervisor

```text
KOERS: Kies een bestaand RO-Miyoo-roadmap-item W2/#160, W3/#161 of W4/#162
waarvan de huidige acceptatiecriteria nog niet zijn bewezen.
EINDDOEL: een nieuwe werkelijk speelbare/merkbaar verbeterde regio, met correcte
16 camera-standen, asset-/monsterwerking en binnen Miyoo-geheugenbudget.
Lees eerst AGENTS.md en de huidige team-/assetworkflow. Noteer broncommit,
asset-set ID, bekende data- en devicegrenzen en de eerste kleine WP-dependencies.
Voer MAP-01 uit en maak voor elk gevonden defect een eigen aan dit item
gekoppeld werkpakket. Laat de toegewezen bouwer bouwen en testen; laat een
onafhankelijke reviewer diff en runtimebewijs beoordelen. Gebruik alleen de
actueel toegestane, begrensde herstel- en escalatieroute.
Bij ontbrekend SDK/device: markeer NEEDS_DEVICE, pak een onafhankelijke
host-verifieerbare W2/W3/W4 taak. Geen apparatenactie zonder toestemming.
Maak PR's van voltooide inhoudelijke work packages, integreer eerst het hele
bovenliggende acceptatiedossier en ga pas dan naar het volgende roadmap-item.
Elke fix meldt expliciet welk speelbaar probleem hij oplost, welk bewijs hij
heeft en wat de volgende WP voor hetzelfde doel is.
```

## Wat betekent `DONE`?

- Een individuele **map in de ingeplande regio** is pas aantoonbaar gevalideerd wanneer vereiste asset-, monster-, camera-, warp-, laad- en performancetests bewijs hebben; private frames blijven lokaal.
- Een **regionale deeloplevering** mag een reviewbare draft PR opleveren met het werkelijk afgedekte gebied en resterende blokkades, ook voordat *alle 526* kaarten voltooid zijn.
- **W2, W3 en W4 als complete roadmap-items** blijven open zolang de hele scope en devicecriteria nog niet zijn gehaald. Een gedeeltelijk groen resultaat is geen 'heel spel PASS'.
