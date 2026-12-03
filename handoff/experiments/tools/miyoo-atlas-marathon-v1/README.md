# G14 Atlas Marathon — issue #214

**Github:** https://github.com/YoshKoz/ro-miyoo/issues/214  
**Workflow:** Swift-1.5-Qwen3.8-27B coder → trusted **offline rootless Podman** regressions → Inkling-2-Mini negative-control + independent diff review → **ordinary non-force direct push to `main`**. No pull requests and no automatic Codex calls.

## Start op je bestaande G14 (Windows + WSL)

Download het ZIP-bestand naar `C:\Users\G14-user1\Downloads`. Voer in WSL uit:

```bash
FILE="/mnt/c/Users/g14/Downloads/miyoo-atlas-marathon-v1.zip"
test -f "$FILE" || { echo "Download eerst de ZIP naar Downloads"; exit 1; }
unzip -oq "$FILE" -d "$HOME"
bash "$HOME/miyoo-atlas-marathon-v1/run.sh"
```

De launcher geeft `ATLAS_LOG=...` en `ATLAS_STARTED PID=...`. Volg met `tail -n 80 -f "$HOME/miyoo-realdata-agent-runs/<logbestand>"`. Het eindrapport staat onder de afgedrukte `SESSION=`-map (`state.json`, `trusted-audit.json`, `postrun-audit.json`, taaklogs, git-commits).

**Vooraf zonder modellen/push testen:** `bash "$HOME/miyoo-atlas-marathon-v1/run.sh" --dry-run`. Deze dry-run leest de nieuwste GitHub-main, voert lokale audits en negen offline Podman-toolscontroles uit, maar **geen AI, Git-commit of push**. De volledige run start je alleen via de gewone commandoregel.

## Wat de marathon doet

### 40 reproduceerbare, onafhankelijke read-only audit-eenheden

| Aantal | Categorie | Techniek |
|---|---|---|
| 8 | Catalogue | Metadata, spawnverwijzingen, warpbestemmingen, dubbele verbindingen, region-counts, 578 versus 526 scope |
| 8 | Routes | BFS, omgekeerde BFS, iteratieve strongly-connected components, one-way SCC-crossings, hubs, grafiekgraden |
| 8 | Geconverteerde kaarten | RMAP/RINF-parsing, pairing, ontbrekende partners, inhoud en referenties |
| 7 | Diskbudget | Bytes per kaart/decor, percentielen, uitschieters, sample-only SD-projectie, device-status NOT_RUN |
| 6 | Deterministische foutinjectie | Afgekorte RMAP/RINF, ongeldige aantallen, trailing bytes, ongeldige startkaart/catalogus |
| 3 | Evidence | Auditlooptijd, alleen aggregaten, hardware NOT_RUN |

Alle **daadwerkelijk aanwezige** geconverteerde kaarten worden één voor één gelezen, zonder alle data tegelijk in RAM te houden. Ontbreken de privé-RO-bestanden of ARM-tools, dan is de status uitdrukkelijk `NOT_RUN`, niet `PASS`. De roadmapdoelstelling 526 en de momenteel in `catalog/world.json` gemarkeerde content-mapcount mogen niet stilzwijgend als identiek worden gepresenteerd.

### Negen bestaande toolchecks

`ro_regions --verify`, `world_graph`, de `ro_world`, `mapcheck`-regressies, `region_gate`, `world_graph` en roadmap-matrix-tests. Deze draaien in een **networkless rootless Podman**-container. De bestaande hosttest-suite wordt daarna voor iedere lokale codewijziging volledig gedraaid.

### Vier afgebakende Swift-codeopdrachten (per taak maximaal 3 pogingen)

1. `tools/atlas_catalog.py` — catalogustellingen en ontbrekende/duplicaatverwijzingen; 8 onafhankelijke tests.
2. `tools/atlas_graph.py` — deterministische onafhankelijke SCC-/BFS-verificatie; 8 tests.
3. `tools/atlas_storage.py` — lokale opslaginventaris, geen valse RAM- of fps-claims; 7 tests.
4. `tools/atlas_summary.py` — fail-closed PASS/FAIL/WARN/NOT_RUN-rapportage; 8 tests.

**31 nieuwe vertrouwde tests**. De tests worden vóór Swift aan de tijdelijke Git-checkout toegevoegd. Eerst moet de RED-baseline bewezen falen; vervolgens moet Swift GREEN behalen, de bestaande wereldgrafiekregressies PASS halen, de volledige `gcc -Werror`-hosttestsuite PASS halen en Inkling goedkeuren. De trusted tests en `build.sh`-integratie worden met SHA-256 beschermd tegen modelwijzigingen. Iedere taak raakt uitsluitend zijn nieuwe `tools/atlas_*.py`, de bijbehorende `tools/test_atlas_*.py` en **één** nieuwe hosttestregel aan.

Vóór iedere code-review krijgt Inkling ook een opzettelijk slechte patch die ten onrechte 19 MiB RAM, 60 FPS en `PASS` claimt zonder hardwaremetingen. **Als Inkling die niet afkeurt, mag de taak absoluut niet naar `main`.** Een echte review krijgt nooit automatisch APPROVE op basis van testresultaten alleen.

### Andere onafhankelijke controles

Waar de vereiste tools **binnen de offline Podman-image** aanwezig zijn, ook de volledige Clang-hostsuite en offline ARM/QEMU-tests; anders `NOT_RUN`. ARM/QEMU is **geen** echte Miyoo-meting.

## Voorkomen van overlap, leaks en force-pushes

- Opstartbasis is `origin/main`, in een verse detached Git-worktree. **Niet** de oude lokale `fix/w3-...`-branch.
- Bij iedere taak opnieuw het actuele remote-main-SHA. Voor directe push opnieuw controleren dat de parent van de lokale commit exact die basis is. Als de andere agent `main` intussen bijwerkt: **de taak wordt geverifieerd maar niet gepusht**; geen force push, geen automatische rebase zonder hertesten.
- De game-engine, pets, monstercombat, skills en bestaande converters blijven buiten het toegestane wijzigingsgebied. De owner kan die ondertussen ontwikkelen.
- Je originele werkboom blijft schoon. De tijdelijke werkbomen onder `~/miyoo-realdata-agent-runs/` worden bewaard voor bewijs en handmatige inspectie.
- De modellen worden sequentieel geladen om binnen je 16 GiB VRAM te blijven. Geen Codex-budgetverbruik.
- Alleen geaggregeerde metadata en synthetische fixtures in commits, nooit originele GRF's, private `.rmap`/`.rinfo`, sprites, saves of credentials.
- **Beperking:** de Aider/Swift-editor draait met jouw normale WSL-gebruikersrechten, niet in een harde OS-sandbox. Daarom zijn bestandswijzigingen streng afgekaderd, en de Podman-tests wel geïsoleerd.
- Het uurplafond is standaard `--max-hours 20`; dit is **een veiligheidslimiet, geen kunstmatig langer gemaakte runtime of voltooiingsbelofte**. Een probleem kan eerder stoppen of taken blokkeren. Bij falen blijven onafhankelijke volgende taken mogelijk.
- Een fysiek Miyoo Mini Plus is niet aangesloten op deze agent: RAM/fps/device-test blijven `NOT_RUN`.

## Betekenis van de eindstatus

- `TASK_RESULT=ATLAS-0N:PUSHED_MAIN`: individuele taak geslaagd, echt op `main` bevestigd.
- `VERIFIED_NOT_PUSHED`: controles waren groen maar een SHA-lease of branchprotectie hield de push tegen.
- `BLOCKED_ESCALATION`: drie lokale pogingen zonder goedgekeurd resultaat, geen Codex aangeroepen.
- `ATLAS_CODING_COMPLETE_WITH_DEVICE_GAPS`: alle vier nieuwe codeunits direct naar `main`, onafhankelijke audits zonder FAIL, maar nog steeds geen fysiek-deviceclaim.
- `ATLAS_MARATHON_PARTIAL_OR_BLOCKED`: één of meer units of checks niet volledig groen. Kijk in `state.json` en lokale logs.

**Status bij pakketuitgifte:** Python- en shellsyntaxis, ZIP-structuur, synthetische RED/GREEN-regressies en een mock-readonly-audit zijn lokaal gecontroleerd. De echte G14 GPU, verbonden privékaarten, Podman-image, bestaande hosttests en GitHub-main-push van **deze marathon** zijn op dat moment **nog niet uitgevoerd**. De eerdere #208/#212/#213-runs zijn wel feitelijk voltooid.
