# Gerepareerde testketen en grotere integratieronde

**PAUSED:** the active instruction is
[bounded SDK/startup recovery](toolchain-startup-recovery.md).
Do not execute shops or `expanded` until that recovery is accepted and
the owner explicitly releases the next phase. The instructions below remain
the later test plan, not current execution permission.

For current task ownership and the asset-set identity required by each
candidate, see [AGENTS.md](../AGENTS.md),
[AI collaboration](ai-collaboration.md) and
[the asset workflow](asset-workflow.md). This reference does not change the
device authorization or startup gates below.

Deze opdracht vervangt het open runner-herstelwerk uit PR #41. De code bevat
nu de oplossingen plus host-foutinjectietests; dit document claimt geen
Miyoo-uitvoering of bewezen correcte echte mapbeelden.

De gezamenlijke kandidaat bevat ook YoshKoz' PR42 (decor-/portal-/UI-code)
en PR43 (taakbord), met opgeloste bronconflicten. Hun oorspronkelijke commits
blijven behouden. Dit is een integratiebranch ter review, geen merge naar
upstream main. QA-016 volgt het herstelwerk; QA-001 t/m QA-003 blijven de
werkelijke shops-/camera-/objectopdrachten.

## Wat is gerepareerd

- **Exitcodes:** SSH-, driver-, keytap- en gamefouten worden doorgegeven.
  Eén plausibele laatste mapregel is nooit meer een route-PASS.
- **Winkelverwachtingen:** geen kwetsbare Bash-IFS/substrings meer. De volledige
  inventaris en exacte gelddelta worden vergeleken. S01 bewijst dat de shop
  daadwerkelijk open was; S03 meet het itemeffect vóór/na in een gepauzeerd
  Items-menu; S06 bewijst eerst dat de tas echt vol is.
- **Nieuwe bestanden:** een willekeurige, exclusief aangemaakte runmap met
  single-use cases, vers opgehaalde artefacten en een runmarker. Bestaande
  casepaden, ontbrekende logs, oude runmarkers en ongewijzigde saves falen.
- **Processen en locks:** de device-wrapper bezit de lock tot cleanup klaar
  is. Kindprocessen worden met PID én Linux-starttijd geregistreerd; alleen
  die processen worden gestopt. De oorspronkelijke MainUI wordt alleen
  hervat als deze wrapper hem pauzeerde. Een reeds gepauzeerde MainUI blokkeert.
- **Afbreken en hangen:** de hele case heeft één gedeelde deadline. De
  wrappers wachten op hun eigen processen; een vastloper of signaal geeft
  een niet-nuluitkomst. Als cleanup/ownership niet aantoonbaar is, blijft de
  lock staan en start de host geen volgende game.
- **Inputbinding:** rod vereist de vastgelegde eigen game-PID/starttijd;
  hij zoekt niet meer willekeurig een gameproces. Schrijffouten worden geen
  succes. De helpers geven bij afbreken hun bijgehouden toetsen vrij; de
  routeparser weigert onder meer powerkeys, shellcommando's en onbegrensde waits.
- **Camerabewijs:** exit 0, juiste run/map/yaw, doorlopende perf/prof-vensters,
  minimaal 60 actieve seconden, minstens 30 fps, geldige RSS én piek-HWM
  onder 48 MiB en positieve `ground_submits/frame` zijn vereist. Die nieuwe
  teller telt bij yaw 0 de niet-lege cellen van gekopieerde cachechunks:
  `cells/frame=0` kan daar legitiem zijn omdat niets opnieuw wordt gerasterd.
  Gedraaide views moeten óók positieve directe grondceltellers hebben.
  Een aparte rendererregressie controleert cachehits en lege chunks. Deze
  tellers bewijzen ingediende grond, niet de uiteindelijke visuele kwaliteit.
- **Kandidaatidentiteit:** binary, rod, keytap, asset-set ID, lock SHA-256 en
  alle assets worden met de lokale package vergeleken vóór en na cases. De game
  logt map/yaw per venster; de lock moet vóór de run op die host slagen.
  Een oude binary/tool zonder het nieuwe protocol wordt al vooraf geweigerd.

Niet veranderd: geen gamebalans aangepast om tests groen te maken, geen
equipment-WIP geïntegreerd, geen proprietary assets of persoonlijke saves
toegevoegd, geen audioserver-kills, reboot of automatische audio-restauratie.

## Eerst op de host

De actieve lokale Claude-sessie voert deze fase uit zonder Miyoo:

```sh
python3 tools/test_device_harness.py
python3 -O tools/test_device_harness.py
python3 tools/test_devtest_expectations.py
bash build.sh test
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
```

Voer op de uitgeruste lokale host daarnaast `bash build.sh content` en
`bash build.sh ui` uit met de echte geconverteerde/staged data voor dezelfde
kandidaat. Exit 77 is NOT RUN, nooit PASS. De cloud-hostmeting met originele
fixtures vervangt deze twee echte-contentchecks niet.

De harness-tests gebruiken fake executables, gemockte SSH en lokale disposable
processen/inputbestanden. Er is geen echte SSH-, Miyoo- of clientassettoegang.
De tests controleren ook negatieve voorbeelden, niet alleen een happy path.

Beoordeel de nieuwe code tegen deze tests; een host-PASS is geen garantie dat
de wrappers al op de Miyoo/BusyBox-combinatie zijn beproefd. Voeg een
host-regressie toe als tijdens de volgende fase een nieuwe fout blijkt.

## Startup-gate (QA-017)

De preflight bewijst identiteit; deze gate bewijst de videobackend. Houd de
drie vragen gescheiden, want alleen de combinatie is `DEVICE_READY`:

- **IDENTITY_OK** — de geïnstalleerde bestanden zijn de gebouwde
  (`candidate.json`: binary-, helper- en assetmanifest-hashes).
- **RUNTIME_COMPATIBLE** — de runtime-SDL levert de Miyoo-backends en géén
  vervanger. `engine/main.c` print daarvoor `startup sdl=`, `startup
  video_drivers=` en `startup audio_drivers=`; `tools/startgate.py` weigert
  dummy/offscreen/X11/Wayland/KMSDRM en een ontbrekende `Mini`/`Miyoo Mini`.
- **STARTUP_OK** — die backend is geopend, het eerste frame is geüpload en
  gepresenteerd, de loop liep door en het proces sloot schoon af. Vereist
  `startup backend video=Mini`, `startup frame upload=1 copy=1 present=1`,
  `startup cleanup ok`, exitcode 0, een verse log en de minimale loopduur.

Audio is een aparte gate: tijdens een SSH-run houdt `MainUI` `/dev/mi_ao`, dus
de Miyoo-audiodriver opent dan legitiem niet. `startgate` rapporteert dat in de
reden maar blokkeert de videostartup er niet op (`require_audio=True` dwingt
het wel af, bijvoorbeeld vanaf de Onion-menu-router).

Eén poging per kandidaat:

```sh
python3 tools/devtest.py --dry-run startup          # alleen het plan, geen SSH
python3 tools/devtest.py startup \
    --executor-session <aangewezen-sessie> \
    --host miyoo --app /mnt/SDCARD/App/ROMiyoo-qa017 \
    --package build/ROMiyoo-playtest/App/ROMiyoo
```

`tools/device/startup_run.sh` gebruikt de bestaande guard (`session.sh`), een
nieuwe case-map en een eigen save met `--new`; het spel begrenst zichzelf met
`--run-ms`. De runner weigert een tweede poging op dezelfde binary-hash zolang
`startup-attempt.json` bestaat: een herkansing vereist een nieuwe kandidaat én
een nieuwe expliciete aanwijzing. Stop ook na succes; shops, matrix, route en
soak blijven dicht tot een afzonderlijk groen licht.

## Voorbereiding door de lokale uitvoerder

YoshKoz moet voor de actuele sessie precies één LAN-uitvoerder expliciet
aanwijzen. Hostbeschikbaarheid of deze PR is geen apparaatvrijgave. Geen
andere AI/game tegelijk; geen cloudagent gebruikt SSH naar de Miyoo.

Werk vanaf een schone, vastgelegde commit. Bouw de nieuwe ARM-game met de
bestaande toolchain en compileer ook de nieuwe rod/keytap tegen dezelfde bron:

```sh
: "${MIYOO_CROSS:?Gebruik de bestaande ARM-compilerprefix}"
"${MIYOO_CROSS}gcc" -std=gnu99 -O2 -Iengine \
  tools/device/rod.c engine/core.c engine/assets.c -lm -o /pad/naar/package/rod
"${MIYOO_CROSS}gcc" -std=gnu99 -O2 tools/device/keytap.c \
  -o /pad/naar/package/keytap
```

`MIYOO_CROSS` is de bestaande compilerprefix, niet een nieuwe SDK. De package
bevat `ro_miyoo`, `rod`, `keytap`, hun dependencies en `assets/`. Zorg dat de
geïnstalleerde kandidaat exact dezelfde bestanden bevat; de runner weigert
verschillen en installeert zelf geen nieuwe gamebinary.

De runner maakt verse testfixtures met de lokale package-data en de echte
save-API. Geen persoonlijke save is invoer. Fixtures en alle ruwe device-output
blijven standaard onder de gitignored `playtest-results/device-private/`.

## Gecontroleerde hervatting

Bekijk het plan eerst; dit doet geen SSH en retourneert bewust exit 3:

```sh
bash tools/devtest.sh --dry-run expanded
```

Daarna alleen op de expliciet aangewezen lokale LAN-host:

```sh
bash tools/devtest.sh preflight \
  --package /absoluut/pad/naar/package \
  --executor-session "YoshKoz-bevestigde-sessie"
bash tools/devtest.sh shops \
  --package /absoluut/pad/naar/package \
  --executor-session "YoshKoz-bevestigde-sessie"
```

Gebruik eerst de begrensde shops-fase om de nieuwe wrappers/driver op deze
doelomgeving te beproeven. Bij onduidelijke cleanup: stop, controleer de
opgegeven owner/PID/starttijden en proceslijsten. Geen `killall`, blinde
lockverwijdering, persoonlijke saves herstellen of automatische retrylus.

Na een geslaagde shops-fase mag dezelfde benoemde uitvoerder één grotere
ronde proberen:

```sh
bash tools/devtest.sh expanded \
  --package /absoluut/pad/naar/package \
  --executor-session "YoshKoz-bevestigde-sessie"
```

## Omvang van de grotere ronde

- **24 cameracases:** Prontera, prt_fild08 en prt_in, elk yaw 0–7. Iedere hoek
  start met dezelfde eigen fixture voor die map, met minimaal 60 s actieve
  meetvensters na warm-up. Een mapwissel, bijvoorbeeld door doodgaan, faalt
  de mapgebonden camerameting.
- **S01–S07 via echte input/UI:** openen/sluiten, twee aankopen, itemgebruik,
  verkoop, te weinig geld, volle tas en een aparte koude herstart van S02.
  Itemprijs en shopindex komen uit de huidige package, niet uit oude logs.
- **Volledige route plus koude herstart:** routeplanning gebruikt de
  verpakte warpbestemmingen en Tool Dealer-positie, niet gegokte constanten.
  De route loopt daadwerkelijk stad → interieur → twee afzonderlijk gemeten
  aankopen → stad → opslaan → afsluiten → nieuwe game. De validator verlangt
  geordende checkpoints, beide transacties en dezelfde opgeslagen eindstaat.
  Een aangepaste route kan via `--route bestand.json`; de stappen worden
  gecontroleerd en bij het dossier bewaard.
- **30-minutenduurtest:** een afzonderlijke veld/render-belastingstest
  (1820 s totaal, minimaal 1800 s actieve vensters), met RSS/HWM, fps,
  grondtellers en schone exit. Dit is een statische load-soak, niet het
  bewijs van dertig minuten gevarieerde UI-interacties.
- **Visuele objectaudit apart:** counters bewijzen geen correcte bomen,
  gebouwen of bankjes. De runner zet dit daarom BLOCKED, nooit automatisch
  PASS. Onderzoek lokaal per relevant object bron → conversie → package →
  runtime/frame, en lever tekstuele bevindingen met hashes terug. Private
  frames mogen niet in Git worden gecommit.

Na een gewone assertionfout met bewezen cleanup gaan onafhankelijke cases
door. Bij onduidelijke transport-/cleanup-/kandidaatidentiteit stopt de batch;
resterende gevallen krijgen NOT RUN. De totale ronde wordt nooit PASS
zolang verplichte cases BLOCKED/NOT RUN zijn.

## Oplevering door de andere kant

Lever één nieuwe resultaten-/fix-PR, geen nieuwe planreview. Het unieke dossier
bevat automatisch `RESULTS.md`, `results.json`, `transactions.csv`, `yaw.csv`,
exacte commando's, snapshots, exitcodes, kandidaatidentiteit en proceslijsten.
CSV's bevatten alleen succesvol gevalideerde metingen; bij gefaalde cases
blijven reden en ruwe logs leidend.

Neem alleen veilige logs/JSON/CSV, bron-/binary-/assethashes en het
resultatenverslag over naar een gedeelde Git-dossiermap binnen de private
repo. Geen binary/assets, private frames, fonts of savebestanden kopiëren.
Bewaar dezelfde commit/resultaten ook in onze fork.

Meld per defect: eerste falende stap, verwachte/werkelijke uitkomst,
reproducer, oorzaak/fix of concrete blocker. Minder tests uitvoeren om tokens
te besparen is geen acceptabele reden voor ontbrekend bewijs. #31 blijft
open tot de inhoudelijke criteria zijn beoordeeld. Periodieke monitoring
blijft gepauzeerd; deze opdracht herstart hem niet.
