# G14 Atlas Marathon v3 — autonome herstel-supervisor

**Project:** `YoshKoz/ro-miyoo`, GitHub issue #214.  
**Doel:** eenmalige installatie van een *herbruikbare* supervisor in WSL. Deze start de bestaande Atlas-taakrunner opnieuw bij herstelbare problemen, geeft Swift de foutgeschiedenis van vorige runs mee, en blijft zelfstandig doorwerken zolang er vertrouwde checks zijn.

## Installatie / start

Download `miyoo-atlas-marathon-v3.zip` naar Windows Downloads, pak uit onder `$HOME` en controleer eerst de supervisor zonder modellen:

```bash
FILE=/mnt/c/Users/g14/Downloads/miyoo-atlas-marathon-v3.zip
unzip -oq "$FILE" -d "$HOME"
bash "$HOME/miyoo-atlas-marathon-v3/run.sh" --selftest
```

Voor de **daadwerkelijke herstelrun** voor de drie nog niet gepubliceerde taken:

```bash
bash "$HOME/miyoo-atlas-marathon-v3/run.sh" \
  --only ATLAS-01 ATLAS-02 ATLAS-04 --max-hours 20 --max-rounds 3
```

Dit levert `SUPERVISOR_STARTED PID=...` en `SUPERVISOR_LOG=...`. Volg met het afgedrukte monitor-commando. Per herstart meldt de supervisor `SUPERVISOR_RUN=ATLAS-... LOG=...`; daarin staan de echte Swift-, Podman- en Inkling-stappen. Alle sessies bewaren hun eigen `state.json` en logs onder `~/miyoo-realdata-agent-runs/`.

## Wat herstelt v3 zonder menselijke tussenkomst?

- **Code werkt niet / tests rood:** de bestaande runner geeft Swift de testoutput en Inkling's inhoudelijke blocking findings als feedback, maximaal drie pogingen binnen één run.
- **Na drie codepogingen nog geblokkeerd:** supervisor begint (binnen totaal drie onafhankelijke rondes) opnieuw vanaf de nieuwste `main`, met een beknopte diagnose en uitkomsten uit de vorige sessie in Swifts prompt.
- **Whitespace op lege regels:** runner normaliseert dat in alleen het modelgeschreven bronbestand; bij overige formatting issues laat hij Swift de fout herstellen.
- **Leeg/ongeldig Inkling-antwoord:** bestaande runner mag twee format-herpogingen doen. Bij opnieuw onbetrouwbaar resultaat mag de supervisor eenmaal een nieuwe, volledig geteste taakrun starten. Geen verzonnen goedkeuring.
- **`main` inmiddels door andere AI bijgewerkt:** oude commit wordt **niet** geforceerd gepusht. Een volgende zelfstandige ronde begint vanaf een verse `origin/main`, met alle tests opnieuw.
- **Taak al op `main` aangetroffen:** direct overslaan; geen dubbele module of commit.

## Wat mag Swift NIET repareren?

De onafhankelijke controleketen wordt niet aan Swift als schrijfbaar bestand aangeboden. Swift mag per taak uitsluitend de **eigen nieuwe** `tools/atlas_*.py`-bron aanpassen. De vooraf ingestelde regressietest, de hosttestregistratie en de runner/supervisor blijven onveranderlijk gedurende die run.

Er volgt **geen automatische push** bij een onbetrouwbare review, niet-afwijsbare negatieve controle, mislukte real-data-gate, gewijzigde tests, extra bestanden of geblokkeerde Podman-infrastructuur. Die gevallen worden in de lokale status als `BLOCKED` beschreven. Het model krijgt niet de opdracht om de veiligheidscontroles uit te schakelen.

## Autonomie en grenzen

- Code: **Swift-1.5-Qwen3.8-27B** op je G14.
- Review: **Inkling-2-Mini** (apart geladen binnen 16 GiB VRAM), met bewust defecte negatieve controle.
- Checks: synthetische RED→GREEN, netwerkloze rootless Podman, GCC `-Werror` volledige host-suite, readonly lokale RO-maps, optionele Clang / ARM indien beschikbaar.
- Git: alleen **non-force fast-forward naar `main`** na alle gates, geen PR en geen automatische Codex.
- Tijd: maximum 20 uur voor de complete supervisorrun; maximum 3 rondes per taak. Een blokkade wordt gerapporteerd, niet stilzwijgend overgeslagen als PASS.
- De G14 voert de modelprocessen uit met normale WSL-rechten. Offline sandboxing geldt voor tests, niet voor de editor zelf. Daarom blijft de pad- en hashcontrole belangrijk.
- Deze supervisie geldt voor taken die al in een **vertrouwd takenmanifest** staan. Het is géén onbeperkte agent die zelfstandig onbekende toekomstige enginefeatures implementeert. Nieuw werk vereist een vooraf afgebakende taak en onafhankelijke testcriteria.
- De supervisor kan **standaardcodeproblemen en bekende orkestratieproblemen** herstellen. Een nieuw defect in de runner zelf wordt niet door dezelfde agent ongecontroleerd in productie aangepast; dat vergt een apart gevalideerd herstelproces.

## Geverifieerd vóór uitgifte

- Python-syntaxis van supervisor en aangepaste runner.
- Shellsyntax voor de launcher.
- 16 unittestcases voor onder meer doorgeven van foutinformatie, het stoppen bij trust-boundary-schendingen, gesimuleerde herstelrondes en herhaald reviewerfalen.
- ZIP-integriteit en het feit dat bestaande trusted tests/negatieve controles in het pakket aanwezig blijven.

**Niet geverifieerd hier:** echt G14 GPU-gebruik, nieuwe Swift/Inkling-uitvoering, Podman-volledige host-suite op deze v3-code, en toekomstige rechtstreekse GitHub-pushes. Dat moet na lokale start uit logs blijken.
