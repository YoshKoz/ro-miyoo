# Project Miyoo lokaal — 3 echte RO-Miyoo-taken (Lead solo)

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
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-real3-solo-v1.zip -d "$HOME"
bash ~/miyoo-real3-solo-v1/start.sh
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
