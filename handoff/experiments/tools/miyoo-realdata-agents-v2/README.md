# RO-Miyoo — echte lokale data, Swift-coder + Inkling-reviewer + offline Podman (v2)

## Wat deze proef echt meet

Een volledig nieuwe **tweebestanden programmeeropdracht**, geen herhaling van de vijf geïnjecteerde bugs:
Swift 27B moet in `tools/mapcheck.py` en `tools/region_gate.py` gerichte, bruikbare kaart- en routefuncties toevoegen. Een onafhankelijke oracle test de implementatie zowel met zelfgebouwde randgevallen **als met echte, reeds lokaal geconverteerde RO-Miyoo `.rmap`/`.rinfo`-bestanden**. De bestaande repositorytest-suite draait voor en na de codewijziging met ASan/UBSan via rootless Podman zonder netwerk. Daarna beoordeelt Inkling de patch rechtstreeks via de llama.cpp-API, plus **drie kalibratiecontroles** (twee aantoonbaar foute codefragmenten en één correcte).

**Geen gamefeature-PR, geen gepubliceerde assets, geen automatische commits/merges.** De gegenereerde kaart-/routefunctionaliteit is een lokale oefenpatch en raakt Antigravity's checkout niet. De suite omvat meerdere afzonderlijke scenario's, maar is **één grote geïntegreerde featureopdracht**, geen vijf nieuwe onafhankelijke programmeertaken. Er is géén test op het fysieke apparaat.

## Belangrijk over echte RO-data

Deze chat heeft geen toegang tot jouw privé `data.grf`, `.rmap` of `.rinfo`. Daarom **weigert** de runner te beginnen zonder minimaal drie echte `.rmap`/`.rinfo`-paren met onderling bereikbare mapverbindingen en één fysiek begaanbare warp. Er worden geen nepkaarten als echte data geteld. De synthetische cases dienen uitsluitend als aanvullende edge-cases.

De echte data blijven op de G14. Podman krijgt uitsluitend `data/conv/maps` **read-only**, niet de ruwe `data.grf`, afbeeldingen, sprites of saves. Swift/Aider krijgt geen assetbestanden in de werkdirectory: alleen de relevante Python-bronbestanden en een specificatie. `verify.py` en de controles blijven buiten Aiders bereik. **Aider zelf draait nog als WSL-gebruiker, niet in een volledig afgeschermde container**; dit is een integratietest, geen bewijs van een veilige autonome agent voor onbetrouwbare instructies.

## Starten — één opdracht, automatisch achter elkaar

**Stop eerst de reeds draaiende Inkling- of Swift-server op poort 8091 met Ctrl+C in de serverterminal.** De runner weigert een bestaande gezonde server te vervangen en beëindigt uitsluitend de nieuwe serverprocessen die hij zélf start.

1. Download `miyoo-realdata-agents-v1.zip` en plaats het in `C:\Users\G14-user1\Downloads`.
2. In een WSL-terminal:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-realdata-agents-v2.zip -d "$HOME"

bash ~/miyoo-realdata-agents-v2/start.sh
```

Dit start op de achtergrond één bestuurd proces: **Swift CUDA+MTP+Q8 op llama.cpp 16K → Swift/Aider code-edit → Podman onafhankelijke oracle + volledige test-suite → sluit uitsluitend de eigen Swift-server → Inkling op dezelfde llama.cpp-build met 16K → directe tokenbewuste JSON-review met kalibratiecontroles → eindrapport**. De modellen worden niet tegelijk in VRAM geladen.

De uitvoer toont `RUN_LOG=...`. Volg met `tail -f <dat pad>`; Ctrl+C stopt dan alleen het logvolgen, niet de runner. Start niet opnieuw zolang de runner draait.

### Als de geconverteerde data elders staan

De runner zoekt eerst in:

- `~/projects/ro-miyoo-roadmap/data/conv/maps`
- `~/src/ro-miyoo/data/conv/maps`

Staat je echte geconverteerde data op een andere plek, zet dan vóór het starten:

```bash
export RO_MIYOO_MAPS_DIR="/jouw/echte/pad/data/conv/maps"
```

Staat de repository zelf elders, kies een **aparte** checkout (niet Antigravity's actieve werkkopie):

```bash
export RO_MIYOO_REPO="$HOME/projects/ro-miyoo-roadmap"
```

## Validatie- en veiligheidsregels

- **Live lokale code**: twee verschillende productiebronbestanden worden gewijzigd in een tijdelijke Git-archive-snapshot; geen wijzigingen aan je bestaande checkout. Exacte scope en patch-SHA worden vastgelegd.
- **Data-acceptatie**: de echte `.rinfo`/`.rmap` worden in de oracle geparsed. De kaartgraaf moet kloppen; de fysieke route moet bestaande portalrecords volgen. Toegevoegde eenrichtingsroutes, onbereikbare maps, onbekende start en cycli worden getest.
- **Podman**: rootless, `--network=none`, alle volumes read-only, tmpfs-werkmap, cap-drop, memory/pid limieten. De onafhankelijke oracle is niet voor het model zichtbaar. Er is géén internettoegang in de verifier.
- **Sanitizers**: baseline en postpatch `bash build.sh test` met `EXTRA_CFLAGS='-fno-pie -no-pie'`; de suite bevat ASan/UBSan voor de C-tests. Er wordt géén ARM QEMU- of device-PASS geclaimd.
- **Token budget**: Swift/Aider krijgt twee volledig gescheiden editing-sessies, telkens één module, met nieuwe chatgeschiedenis. Metadata: 12.000 inputtokens / 3.072 outputtokens bij 16.384 servercontext. Dit zijn stuurwaarden, **Aider dwingt die grens niet zelf af**. Het log wordt daarom expliciet gecontroleerd op tokenlimiet-fouten, ook als Aider met exitcode 0 eindigt; de runner stopt dan met `AIDER_TOKEN_LIMIT`, nooit met een onterechte code-PASS. Het reviewerpad meet tokens met llama.cpp `/tokenize`, reserveert ruimte voor het chattemplate, heeft max. 8500 invoertokens en 2048 outputtokens en accepteert nooit `finish_reason=length`, invalid JSON of een incoherente beoordeling. Afgebroken of onvolledige reviews tellen niet als PASS.
- **Reviewer-betrouwbaarheid**: Inkling moet twee doelbewust slechte mini-patches **afkeuren met blokkade** en één goede mini-patch correct goedkeuren. Pas dan telt zijn inhoudelijke beoordeling van Swift. Dit is een kleine controle, **geen bewijs van reviewkwaliteit in alle code**.
- **Geen PR-publicatie**: het resultaat is een lokale, controleerbare kandidaatpatch die je zelf kunt vergelijken of later opnieuw laten testen; Yoshi krijgt geen automatische pull request.

## v2 herstel van de vastgelopen Swift-run

De G14-v1-run eindigde met een Aider-tokenfout ondanks `AIDER_EXIT=0` en zonder codepatch. v2 repareert dit op drie manieren: één bronbestand per verse Aider-sessie, extra contextmarge, en een echte `AIDER_TOKEN_LIMIT`-status bij de bekende foutsignatuur. Een tweede module wordt pas gestart als de eerste daadwerkelijk is gewijzigd. **De oude v1-run wordt niet hervat of gewijzigd; v2 begint met een nieuwe geïsoleerde snapshot.** Het blijft mogelijk dat een model tegen zijn context- of generatiebudget botst. In dat geval stopt de runner correct en bewaren we de logs.

Offline runnerzelftests: `cd ~/miyoo-realdata-agents-v2 && python3 selftest_agent.py && python3 selftest.py`.

## Resultaten

Een run staat onder `~/miyoo-realdata-agent-runs/swift-<datum>-<id>/`. Belangrijke bestanden:

- `state.json` — exacte status en uitgevoerde controles
- `candidate.patch` — bronpatch, niet automatisch gepubliceerd
- `preflight.log` — echte RO-datacontrole
- `baseline.log` en `regression.log` — volledige bestaande suite
- `oracle.log` — onafhankelijk resultaat tegen echte maps en synthetische routes
- `reviewer_controls.json` — 3 betrouwbaarheidstests
- `inkling_review.json` — onafhankelijke, begrensde code-review
- `aider.log` en `aider-mapcheck.log` / `aider-region-gate.log` — aparte Aider-sessies en eventuele token/contextfouten, lokaal houden

Een geslaagde eindstatus heet `HOST_ACCEPTED_REVIEWED_DEVICE_NOT_RUN`. De exacte fysieke Miyoo-werking, speelbaarheid en FPS zijn **NOT RUN**. Als Swift zijn tests niet haalt, mag Inkling de patch wel beoordelen, maar kan de gezamenlijke status nooit geslaagd worden. Bij een mislukte reviewer-kalibratie is de reviewer **UNRELIABLE**, niet geslaagd.

### Beperkingen

De Python-scripts en synthetische referentiegegevens zijn hier op syntax en eigen fixturelogica gecontroleerd; **de volledige operatie op jouw WSL, echte privé-assets, Podman-image, bestaande tests en twee llama.cpp-modellen is hier niet uitgevoerd**. De eerste G14-run is de geldige validatie. De benchmark test een technische kaartanalysefunctie, **niet** de volledige game of automatische GitHub-taskselectie; dat bouwen we daarna.
