# Project Miyoo lokaal — 3 echte RO-Miyoo-taken (Lead solo, V3: verified context + veilige verifier)

**Geen Reviewer, geen Codex, geen automatische GitHub-publicatie.**

Dit is een praktische vervolgtest op de 10/10 synthetische Inkling-proeven. Dit pakket bevat **geen repositorybroncode**; de runner gebruikt je eigen actuele lokale Git-commit van `~/projects/ro-miyoo-roadmap` en exporteert die driemaal naar aparte wegwerkkopieën. Niet-gecommitte wijzigingen uit je normale checkout worden niet meegenomen.

## De drie taken

1. **C99-engine:** overflow van MaxHP/MaxSP bij extreem hoge VIT/INT voorkomen, zonder normale spelberekening te wijzigen (`engine/ro_jobs.c`).
2. **Save-inspectie:** afgebroken `.dat`-saves moeten een leesbare fout geven in plaats van een crash (`tools/ro_save_dump.py`).
3. **Regiocontrole:** beschadigde `.rinfo`-NPC-data en een volledig geblokkeerde startkaart moeten een duidelijke fout opleveren (`tools/region_gate.py`).

Deze defecten zijn gekozen op basis van de bestaande repositorycode, niet uit de publieke issueplanning. Alleen als de oorspronkelijke bron daadwerkelijk voor de onafhankelijke test faalt, mag Inkling worden beoordeeld. Een al verholpen defect telt niet als succes.

## Starten op de G14

Vereisten: de al werkende llama.cpp-server met alias `inkling-test` op `127.0.0.1:8091`, Aider, rootless Podman met `ro-g14-verifier:step1`, de lokale repository onder `~/projects/ro-miyoo-roadmap`.

Download het ZIP-bestand naar je Windows Downloads-map. Plak in WSL:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-real3-solo-v3.zip -d "$HOME"
bash ~/miyoo-real3-solo-v3/start.sh
```

De uitvoer toont `RUN_LOG=...`. `tail -f <bestand>` toont voortgang. De rapportage staat in `~/miyoo-real3-runs/<run-id>/RESULTS.md`.

## Strenge beoordelingsregels

Voor **elke** taak:

- De oorspronkelijke repositorycode wordt vastgezet op één lokale commit SHA; elke taak krijgt een eigen schone export.
- De onafhankelijke testcase draait eerst in een rootless Podman-container zonder netwerk. De bestaande code **moet** falen, anders telt de taak niet.
- Inkling krijgt alleen de opdracht, `AGENTS.md` en het te wijzigen projectbestand, **niet** de onafhankelijke testcode.
- Aider moet het doelbestand daadwerkelijk wijzigen, zonder andere bestanden aan te passen. Maximaal één poging per taak, standaard 45 minuten. Grote bronbestanden gebruiken Aider `diff`, het kleinere save-inspectiebestand gebruikt de eerder beproefde `whole`-modus om binnen 8K context te blijven.
- De onafhankelijke test wordt opnieuw geïsoleerd uitgevoerd en moet slagen. Vervolgens moet de ongewijzigde repositorytestset (`bash build.sh test`) binnen Podman ook slagen. De oorspronkelijke projecttests worden vooraf eveneens gedraaid; bij een falende uitgangssituatie telt geen enkele taak als definitieve PASS.
- Zonder start- en eindmarkeringen, bij containeropruimfouten of bij timeouts is er nooit een PASS.

**Veiligheidsgrens:** de compilatie en repo-tests draaien geïsoleerd in Podman met `--network=none`, maar Aider zelf draait tijdens deze kwaliteitsmeting nog als gewone WSL-gebruiker. Hij krijgt geen Git-remote of project-credentials in zijn taakmap en mag geen shellcommando's uitvoeren; **dit is geen volledige agent-sandbox**. Gebruik dit niet als onbewaakte productieagent. Houd je gewone repository gesloten voor wijzigingen tijdens de test, en werk niet tegelijkertijd in de gegenereerde mappen.

Geen PR's, pushes, commits, merge, SD-kaart/device of originele werkboomwijzigingen. Resultaten blijven lokaal. De patchbestanden en logs kunnen private broncode bevatten: upload deze alleen doelgericht na inspectie.

## Bij twijfel of blokkade

De runner scoort `ALREADY_FIXED_OR_INVALID_BASELINE`, `INVALID_BASELINE_INFRA`, `AIDER_ERROR`, `ORACLE_FAIL`, `REGRESSION_FAIL` of `PASS` per taak. Een gedeeltelijke run heeft een tussentijds `RESULTS.md`. Gebruik de logs om de oorzaak te bepalen; repareer niet lukraak de testharness.


## V2: Beheersing van de vastgelopen ASan-test (2026-11-30)

De eerdere V1 produceerde 4 GB aan herhaalde `AddressSanitizer:DEADLYSIGNAL`-regels.
Ook een triviaal ASan-testprogramma bleef hangen in de rootless container. De twee
containers zijn daarna handmatig opgeruimd. Dit is een *omgevingprobleem totdat
het tegendeel bewezen is*, geen bewijs dat de drie bronbugs verholpen zijn.

V2 voorkomt herhaling met maximaal 512 KiB per verifier-log, een harde deadline,
een idle-deadline en expliciete Podman-containeropruiming. De Aider-loglimiet is
2 MiB. Bij het overschrijden van één limiet faalt de betreffende check **gesloten**.

De `auto`-modus draait eerst 12 korte ASan-smokes met `-fno-pie -no-pie` en
per-run timeout. Alleen bij twaalf successen gebruikt hij de volledige
ASan+UBSan-projecttestset (met non-PIE linking). Anders gebruikt hij transparant
alle bestaande projecttests met UBSan **zonder** AddressSanitizer. In dat geval
is de eindscore `PASS_UBSAN_ONLY`, **niet** de officiële `PASS`.
Er wordt geen repositorybestand gewijzigd om sanitizers te omzeilen.

Een positief resultaat onder UBSan is waardevol voor de Lead-meting, maar laat
geheugenfouten die alleen ASan detecteert onbeoordeeld. ASan moet later in een
betrouwbare host/sandbox afzonderlijk geverifieerd worden. De originele log van
4 GB wordt niet automatisch verwijderd (om bewijs te behouden); na inspectie
kan de gebruiker die desgewenst handmatig verwijderen.

Handmatige keuze (normaal niet nodig): `python3 ~/miyoo-real3-solo-v3/runner.py
--sanitizer-mode asan-nopie` of `--sanitizer-mode ubsan-only`.


## V3: context- en tokenlimieten (2026-11-30)

De V2-proef trof in Aider een request van **10.174 tokens**, terwijl llama.cpp met
`--ctx-size 8192` was gestart. Ook meldden de Aider-logs onbekende modelmetadata
(`... of 0`); de eerste twee taken leverden geen wijziging op. Dat is een
**integratieblokkade**, geen bewezen onvermogen van Inkling.

V3 vereist bij de preflight de **daadwerkelijke** slotcontext uit
`http://127.0.0.1:8091/props`: minimaal **16.384 tokens**. Bij 8.192 stopt het
script vóór de projecttests en modelaanroepen, met een heldere foutmelding.
Voor iedere taak krijgt Aider een eigen `aider-model-metadata.json` met
12.288 input- en 4.096 outputtokens, en `--reasoning-effort low`; Aider krijgt
ook `--no-browser` mee. De broncode, onafhankelijke oracles, scoringsregels en
repo-sanitisering zijn gelijk aan V2. Geen Reviewer of Codex.

### Voor het starten

1. Laat een eerdere V2-run volledig stoppen. Een actieve runner houdt het
   exclusieve lock vast; V3 start dan niet.
2. Stop de terminal met de oude llama.cpp-server met **Ctrl+C** (geen `killall`)
   en herstart met dezelfde bewezen instellingen, alleen `--ctx-size 16384`.
   De G14 heeft 16 GB VRAM; als het model niet kan laden, **niet** forceren.
3. Controleer `curl -fsS http://127.0.0.1:8091/health` en `/props`, daarna
   `bash ~/miyoo-real3-solo-v3/start.sh`.

Dit is een nieuwe, gecontroleerde configuratie. De V3-harnascontrole hier was
offline en zegt niets over echte prestaties of VRAM-gebruik op je G14.
