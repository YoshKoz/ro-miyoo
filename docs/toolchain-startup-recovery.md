# Afgebakende herstelopdracht: juiste SDK en één bewezen opstart

**Status 2026-12-01:** deze bestaande begrensde SDK/startup-opdracht blijft
actief; dit assetbeleid verleent geen apparaat-, LAN- of SSH-toestemming. De
asset baseline is afzonderlijk **BLOCKED** totdat
[`config/assets.lock.json`](../config/assets.lock.json) is accepted. Check
[AGENTS.md](../AGENTS.md), [AI collaboration](ai-collaboration.md) and
[the asset workflow](asset-workflow.md) for current ownership and provenance.
All authorization and startup gates below remain in force.

Dit is nu de enige uitvoeropdracht voor de actieve lokale projectsessie.
Lever uitgevoerde reparaties en bewijs terug, niet nog een planreview.
Het doel is beperkt: een reproduceerbare Miyoo-build die zijn echte
videobackend opent, één frame aanbiedt en schoon stopt.

## Waarom de grotere test is stilgezet

Het 9f50a1c-verslag
meldt dat de gedocumenteerde steward-SDK ontbreekt op de uitvoerhost.
De sysroot-SDL mist `SDL_GetTicks64`; een geleende runtime uit een andere
SD-app linkte wel maar startte niet: `SDL_Init: No available video device`.
Daarna zijn geen winkels getest. De huidige preflight bewijst identiteit en
fixtures, niet dat de videodriver functioneert.

Of de eerder werkende omgeving is verplaatst, niet meegenomen of niet bewaard,
is nog onbekend. Noem dat niet opgelost zonder het verschil te documenteren.

De later aangeleverde Git-zelfcheck beschrijft merges, fontdetectie,
NOT RUN-afhandeling, documentatie en ignore-regels. Dat is een codeaudit,
niet het antwoord op welke compiler/headers/libraries de nieuwe ARM-binary
daadwerkelijk hebben geproduceerd. Deze opdracht vraagt daarom geen
engine-rollback. De baseline is main `1584ecd`, of een expliciet vastgelegde
opvolger met uitsluitend noodzakelijke herstelwijzigingen.

## Scope en eigenaarschap

- **Hostfase PKG-007:** één lokale agent claimt de kaart met zijn werkelijke
  sessie-ID en meldt STARTED met broncommit, host en werkbranch. Geen Miyoo/SSH
  in deze fase. Perplexity blijft cloud-/host-only.
- **Startfase QA-017:** pas na een geslaagde hostfase en expliciete aanwijzing
  door YoshKoz van één actuele LAN-uitvoerder. Een generiek label zoals
  `YoshKoz-appointed-local-pi` is geen vervanging voor die bevestiging.
- **Toegestane wijzigingen:** SDK-/dependency-pinning, build-/packagechecks,
  minimale noodzakelijke API-compatibiliteit, runtime/startup-probe en hun
  regressies/documentatie.
- **Buiten scope:** shops S01-S07, 24 cameracases, route, soak, mapobjectaudit,
  nieuwe assets/features, equipment, jobclasses, gameplay/balans en CI- of
  repository-instellingen. Niet parallel aan dit herstel alsnog uitvoeren.
- **Verboden:** lenen van een willekeurige SDL-runtime uit een andere app,
  systeem-/andere-appbibliotheken vervangen, dummy/offscreen als targetsucces,
  reboot, brede kills, persoonlijke saves, bestaande installatie overschrijven,
  automatische merge of sluiting van #31.

## Hostfase: herstel de juiste bouwketen

### Vaststellen wat ontbreekt

Lees eerst `BUILD.md`, `docs/sources.md` en `toolchain/build-wsl.sh`.
Inventariseer alleen relevante project-/SDK-/eerdere buildmappen. Bewaar
eerdere werkende artefacten; verwijder of vervang ze niet.

Lever `environment.txt` en `inputs.sha256` met:

- Broncommit en schone tracked worktree; compilerprefix, compiler-/linker-,
  sysroot-, CMake- en buildtoolversies.
- Werkelijke SDL-broncommit, configure-opties, headers, statische libraries,
  MI-SDK/linkinputs en de herkomst van elk extern onderdeel.
- Beschikbare oudere succesvolle buildlogs/manifesten, of expliciet welke
  daarvan ontbreken. Geen credentials, gehele environmentdump of persoonlijke
  save-inhoud verzamelen.

Lever daarnaast een concrete vergelijking **laatst werkend versus nu**:
compiler/sysroot, SDL-header- en runtimeversie, backend-configuratie,
statische/dynamische libraries en resolved library-paden/hashes. Voeg de
daadwerkelijke compile-/linkcommando's toe en leg uit waarom van de
gedocumenteerde bouwroute werd afgeweken. Als de oude gegevens ontbreken,
is dat een onbekende, geen aangetoond identieke omgeving.

Gebruik de gedocumenteerde steward-SDL-bron `0631abc8` als uitgangspunt.
Een afwijking moet vooraf als concrete incompatibiliteit met bron/reden worden
vastgelegd; niet stilzwijgend een andere SDL selecteren.

### Bouwen zonder verborgen vervanging

1. Bouw in een nieuwe eigen workspace/prefix. Hergebruik geen onbekende
   `libSDL2.a` alleen omdat het bestand al bestaat; controleer zijn provenance.
   Behoud de oude werkende installatie en SDK als referentie.
2. Pin alle werkelijk gebruikte dependencies op versie/commit plus checksum,
   ook json-c. Een clone van bewegende HEAD is geen reproduceerbare input.
3. Los de eerste echte configure/buildfout gericht op. Bewaar volledig commando,
   stdout/stderr en exitcode. De eerdere json-c/CMake-fout is niet te beoordelen
   zonder dat log; raad geen oplossing op basis van alleen een samenvatting.
4. Geen identieke herhaalpoging zonder gewijzigde input of gerichte fix.
   Een noodzakelijke API-shim/backport krijgt een aparte kleine commit,
   verklaring en hostregressie; verander niet de gamelogica om te kunnen linken.
5. Controleer aan de gegenereerde SDL-configuratie en bron welke video- en
   audiobackends zijn ingebouwd. Leid de exacte target-backendnaam uit de
   gepinde port af, niet uit een gok of alleen de tekst "ARM".
6. Bouw de minimale SDL-probe, game en helpers met dezelfde vastgelegde SDK.
   Bewaar compiler/linkcommando's en linkermap of gelijkwaardig linkbewijs.
   Controleer ARM/hard-float/CPU-flags, dependencies en library-resolutie.

Een geslaagde compile/link is **BUILD_OK**, niet DEVICE_READY.

### Uitgangscriterium voor de hostfase

- Schone commit, volledige inputmanifesten en één geslaagde ARM-build met
  herleidbare Miyoo-SDL/backend.
- Minimaal de SDK/probe nogmaals kunnen bouwen uit de vastgelegde inputs in
  een lege eigen builddirectory, zonder onbekende cachelibs.
- Bestaande core-, harness-, board- en synthetische hostchecks blijven groen;
  exit 77 voor ontbrekende echte content blijft NOT RUN.
- Package-/binary-/runtime-/helperhashes liggen vast. De huidige volledige
  private content hoeft niet opnieuw geconverteerd te worden om alleen
  de videobackend te onderzoeken.

Bij een ontbrekende SDK-input: **BLOCKED**, met exacte bestandsnaam/versie,
welke stap hem gebruikt en wie de input moet aanleveren. Geen alternatieve
app-SDL gebruiken om alsnog een "werkende build" te kunnen melden.

## Startfase: herstel de ontbrekende runtime-gate

Voeg een afzonderlijke, begrensde startupfase toe; laat die niet eerst alle
shopfixtures, routecoördinaten of de grotere suite voorbereiden.

De gate onderscheidt ten minste:

- **IDENTITY_OK:** geïnstalleerde kandidaat correspondeert met het manifest.
- **RUNTIME_COMPATIBLE:** runtime-SDL-versie en werkelijk beschikbare
  videodrivers zijn uitgelezen; de uit de gepinde bron afgeleide
  Miyoo-backend is aanwezig.
- **STARTUP_OK:** die backend is daadwerkelijk geselecteerd/geïnitialiseerd,
  de eerste texture/frame-upload slaagt en de presentatiecall is bereikt;
  daarna schone exit en bewezen cleanup.

Alleen de volledige combinatie mag DEVICE_READY geven. Een passend bestand,
linksucces, driverlijst of zelf geprinte marker zonder succesvolle initialisatie
en framepad is niet voldoende. Geen PASS bij dummy/offscreen/X11-fallback.
Beschikbare driver is niet hetzelfde als geopende driver.

### Hostdeel van de gate (geimplementeerd)

De gate is host-implementeerbaar zonder device:

- `tools/device/sdlprobe.c` drukt de SDL-versie, de beschikbare videodrivers, de
  daadwerkelijk geopende driver en een geslaagde upload/present af; elke stap
  heeft een eigen exitcode.
- `tools/startup_gate.py` scheidt IDENTITY_OK, RUNTIME_COMPATIBLE en STARTUP_OK
  en geeft alleen bij de combinatie DEVICE_READY. Het weigert een driverlijst
  zonder de gepinde backend, een andere SDL-versie, een fallback-driver, een
  ontbrekend eerste frame, een niet-nul exit, een aflopende deadline, een
  verouderd log, ontbrekende cleanup en een tussentijds gewijzigde kandidaat.
- `tools/test_startup_gate.py` dekt die negatieven met mocks, inclusief een
  goede mock-start die moet slagen (ook onder `python3 -O`).
- `tools/devtest.py startup` is de ene begrensde start: probe, daarna vijf
  seconden spel met een eigen save, harde deadline, `ps` voor/na. De fase faalt
  op de gate, niet op een zelfgeprinte READY-marker.

Het device-deel blijft NOT RUN tot de eigenaar precies een LAN-uitvoerder
aanwijst en het apparaat bereikbaar is.

### Verplichte hostregressies

- Identiteit correct maar target-backend ontbreekt: weigeren vóór shops.
- Backend aanwezig maar `SDL_Init`/venster/texture mislukt: geen STARTUP_OK.
- Fout bij eerste upload of geen eerste presentatie: geen STARTUP_OK.
- Exit niet nul, timeout, ontbrekend/verouderd log, ontbrekende cleanup:
  afkeuren; geen automatische volgende game.
- Een READY-marker alleen is onvoldoende; verkeerde actuele backend faalt.
- Goede mock-start slaagt; gewijzigde binary/runtime/probe/configuratie maakt
  eerder startupbewijs ongeldig.
- Bestaande harness-tests blijven normaal en onder Python `-O` groen.

### Eén gecontroleerde targetpoging

Pas na de hostcriteria en YoshKoz' bevestigde exclusieve LAN-uitvoerder:

1. Verifieer een idle device en gebruik de bestaande guard/lock/childownership-
   regels. Geen losse launcher die deze omzeilt.
2. Stage in een nieuwe eigen kandidaatmap. De bestaande app, libraries en
   persoonlijke `save.dat` blijven onaangeraakt.
3. Gebruik een eigen verse save en minimale originele testfixture. Synthetische
   data mag hier: dit bewijst runtime/opstart, niet echte Ragnarok-content.
4. Print runtime-/driver-/identiteitsgegevens, open de echte target-backend,
   bied minstens één frame aan en stop na circa vijf seconden actieve loop.
   Gebruik daarnaast een afzonderlijke harde deadline inclusief laden en
   cleanup; leg die vooraf vast.
5. Bewaar game-/probe-/launcherlogs, exitcodes en `ps` vóór/na. Geen screenshot
   nodig voor deze gate; fysieke beeldkwaliteit en audio zijn geen claims.

**Maximaal één target-startpoging in deze herstelronde.**
Bij de eerste mislukking: stop, publiceer de eerste falende stap met het
ruwe log, oorzaak of exacte blocker. Niet daarna S01-S07 starten en dezelfde
bootstrapfout zevenmaal herhalen. Een nieuwe targetpoging na een fix vereist
een nieuwe geïdentificeerde kandidaat en expliciete vervolgafspraak.

Ook na succes stoppen: geen shops, matrix of duurtest automatisch starten.
Lever eerst het startupbewijs ter review; de grotere ronde krijgt daarna
een afzonderlijk expliciet groen licht.

## Oplevering en rapportage

Eén herstel-/resultaat-PR met implementatie, gerichte regressies en
`playtest-results/<datum>-sdk-startup/<candidate>/RESULTS.md`.
Het pakket bevat alleen veilige tekst/JSON/CSV en hashes:

- De eerste oorzaak, exacte fixcommits en een reproduceerbaar bouwrecept.
- `environment.txt`, input-/packagechecksums en volledige configure/buildlogs,
  inclusief de eerder ontbrekende CMake-fout als die nog beschikbaar is.
- Runtime-/startupdata, volledige targetlogs indien uitgevoerd, exitcodes en
  proces-/cleanupbewijs. Geen verslag zonder onderliggende ruwe logs.
- Per gate HOST/DEVICE/PASS/FAIL/NOT RUN/BLOCKED; een niet-uitgevoerde fase
  wordt niet als geslaagd beschreven.
- Wat nog ontbreekt en de precies benodigde eigenaarshandeling.

Geen SDK-binaries, proprietary assets, fonts, private frames of saves in Git.
Bewaar de code en veilige bewijsdata ook in de archieffork.
Claims over de eerdere devicepoging blijven uitvoerdersrapportage zolang
de bijbehorende ruwe logs niet beschikbaar zijn.

PKG-007 is pas gereed met reproduceerbare buildinputs en bewijs.
QA-017 is pas gereed met de runtime-regressies én de ene bewezen target-start;
zonder devicevrijgave blijft die kaart BLOCKED/NOT RUN. QA-001/002/003 blijven
backlog tot beide kaarten en de expliciete hervattingsafspraak rond zijn.
Geen monitoring hervatten, geen autorisatie-/repo-instellingen veranderen,
geen main-merge uitvoeren en #31 niet sluiten onder deze opdracht.
