# Actueel stappenplan en samenwerking

Stand 20 november 2026. Gelezen basis-main voor PKG-034 `9951140e532387350f3b1ad7bd9716ca7f2a64ab`. Vaste startpagina: [SAMENWERKING.md](SAMENWERKING.md). Taakstatus leeft in de [kaarten/BOARD](../BOARD.md); dit document geeft uitvoerroute en grenzen, geen tweede onafhankelijke takenlijst.

## Waar staan we richting een stabiele eerste Miyoo-versie?

1. **Hostbasis van de veertien-kaartenslice: geaccepteerd.** PR #86, #88, #90, #91 en nu [#94](https://github.com/YoshKoz/ro-miyoo/pull/94) zijn gemerged. Game/core/jobroute/save/content/UI zijn op Linux getest. De tien QA-pakketten en aanvullende hostreparaties zijn af; dit is geen volledige RO-port of apparaatacceptatie.
2. **PIPE-032: afgerond en gemerged in PR #98.** De bestaande spawn-afhankelijke monsterselectie is nu gekoppeld aan de standalone scanner, met hoeveelheids-/bereikcontrole en een gelabelde catalogusfallback bij volledig ontbrekende scripts. Geen fictieve wereldspawns. De Codex-bronclaim is afgerond; niet opnieuw implementeren.
3. **Daarna: resterende assets/camerapresentatie.** VIS-033/WP-B09 betreft grote gebouwbillboards bij gedraaide camera. WP-B06/WP-B07 betreft class-/headgear-/drop-art. Voor een tweede regio geldt CNT-011/WP-B10. Begin elk nieuw pakket met een concrete kaart/bestandsreservering en verifieer eigen broninputs; geen nieuwe Gravity-bestanden committen.
4. **Actuele targetbuild en installatiepakket.** Gebruik de vastgepinde bestaande Miyoo-toolchain en juiste SDL-backend op de daarvoor geschikte host. Deze WSL heeft nu de expliciet gevraagde lokale SDK; de echte ARM-build/package en kitbinding zijn getest. Gebruik env.sh/BUILD.md; dit is geen apparaat-PASS.
5. **Apparaatproeven.** QA-001 echte shops, QA-002/ENG-012 drie kaarten × acht hoeken en geheugen; daarna Yoshi's DEV-004/005/006 voor vechten, save/reload en vijf Onion-cycli. Apparaatwerk blijft uitgesteld totdat de aangewezen apparaatfase hervat en het doel bereikbaar is.
6. **Gevonden fouten herstellen en eindkandidaat accepteren.** Herhaal de getroffen routes op dezelfde benoemde build; behoud de ruwe mislukkingen. Voltooien op basis van bewijs, niet op pakket- of checkboxaantallen.

De eerdere 8–12-pakkettenraming was een schatting voor deze eerste stabiele slice, geen actuele resttelling of garantie voor alle RO-inhoud. Windows-savevraag en GitHub-Actions-budget blijven afzonderlijke restpunten.

## Laatste bewezen resultaat

[Definitief PR94-dossier](../playtest-results/2026-11-20-pr94-final/RESULTS.md): 35 gerichte uitvoeringen PASS op de uiteindelijke code. GCC/Clang -Werror standaard, 199/199 contentchecks, echte shops, directe hostcheck, echte UI32/32, normale/-O tooling/bord/inputtests, screenshotregressies en ShellCheck. De echte UI slaat goldens met echte maps bewust over; daarom zijn per compiler **apart alle acht synthetische goldens PASS**. Geen baselinewijziging.

De synthetische golden-only-run bewaart raw exit2/34 van36: alleen een shop-NPC en een echte-mapreis ontbreken in de synthetische dataset. Dat is geen volledige UI-PASS; daarvoor is de aparte echte UI32/32-run. De oude overdracht met eindronde NOT RUN blijft als historische meting bewaard; die eindronde is nu daadwerkelijk afgerond.

Host/dummy-SDL- en sanitizer-RAM zijn geen Miyoo-meting. Leakdetectie stond uit, dus geen leak-PASS. Geen nieuwe dependency/model-/Cline-/Ollama-/billinginstellingen veranderd. Primaire WSL-/Windowsrepo en bestaande persoonlijke wijzigingen zijn ongemoeid; werk in eigen actuele checkout/worktree.

## Huidige eigenaar en bestandsgrenzen

| Werk | Eigenaar / volgende actie | Exclusieve bestanden |
|---|---|---|
| PIPE-032 | **Done, PR #98**; bronclaim vrijgegeven | Geen actieve implementatie; regressies blijven verplicht bij wijzigingen |
| Gedeelde instructies/status | Codex is de bevestigde integrator voor actieve PKG-034; volgende uitvoerder reserveert eigen scope | SAMENWERKING.md, OPENSTAAND.md, progress.md, CHANGELOG.md, gegenereerd BOARD.md |
| Windows #84/#93 | Andere AI kan raw bewijs onderzoeken na zichtbare claim; eerst scope bevestigen | eigen bewijs/issue; eventuele core/savefix apart reserveren |
| VIS-033 / assets / regio | Nog geen implementatieclaim; na PIPE-032 expliciet reserveren | alleen de betreffende kaart/Track B-touchpoints |
| Apparaat-/fysiek werk | Aangewezen LAN/Miyoo-AI voor metingen; Yoshi voor hand-play | bestaande device-/playtestprocedures; geen overlap met actieve converterbestanden |

Claim één taak tegelijk. Meld concrete AI/sessie, basis/head, eigen branch/werkmap, exacte bestanden, tests en bewijs in kaart/issue. Nieuwe naam is niet automatisch vrij; gedeelde docs niet onafhankelijk op twee branches aanpassen. Na mainwijziging eerst herlezen/verschil beoordelen, nooit blind pull/reset in een vuile checkout.

## Herhaalbare hostcontrole

Gebruik bestaande dependencies; de private WSL-testomgeving is `/home/g14-user1/pr81-pr82-test-tools/`. Geen stilzwijgende installaties/downloads. Werk op een eigen actuele branch:

```sh
CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
python3 -O tools/test_shot_transition.py
python3 tools/board.py check
```

Voor echte content: `python3 tools/check_local_client_inputs.py`; 77 betekent ontbrekende invoer. Stager plant standaard alleen; uitsluitend expliciet --apply kopieert geverifieerde ontbrekende invoer zonder overschrijven. Bestaande private pack: `/home/g14-user1/pr81-pr82-local-client-inputs`. Geen clientbytes in Git.

De bekende eigen font is via `FONT="$PWD/data/raw/fonts/malgun.ttf" bash build.sh assets` te gebruiken zonder nieuwe subsetterinstallatie. Daarna content, shops en ui. De offline-terugval kan DejaVu kiezen, wat fontgevoelige beelden verandert; geen golden-baselines blind verversen. De acht synthetische goldens afzonderlijk uitvoeren zoals het gecontroleerde script in het PR94-dossier; een realcontent-UI-run alleen bewijst die niet.

## Externe restpunten: precies wat nodig is

- **Windows:** #93 meldt een latere UCRT64 GCC16.2-meting met 26 fouten/errno17. Eerst de onderliggende raw logs/commits/CRT verifiëren en #84 actualiseren; de modeltekst alleen is geen bewezen verklaring van alle fouten. Herhaal geen voldoende gedocumenteerde proef onnodig. Een veilige Windows-savefix behoudt de bestaande geldige save bij falende vervanging en krijgt een afzonderlijke Track A-reservering.
- **Miyoo:** benoemde actuele package+binaryhash, juiste Mini-backend en bereikbare host. Gebruik docs/device-harness-hardening.md: preflight → shops → expanded, met echte executor-session. Geen killall, blind retries of persoonlijke saves herstellen. Oude apparaatmetingen horen bij oude builds.
- **Yoshi:** hand-play volgens packaging/PLAYTEST.md en docs/physical-closeout.md; een AI vult geen fysieke observaties in. Eerder bevestigde audio niet onnodig opnieuw opvragen.
- **Actions:** beschikbaar runnerbudget, daarna actuele workflows laten uitvoeren. Geen billingwijziging/checkbypass; lokale PASS en ontbrekende CI apart melden. Actions-budget is geen AI-tokenteller.

Na elk pakket: actueel head/mergebewijs, wat veranderde, daadwerkelijke tests, resterende punten en volgende eigenaar opnemen in kaart, changelog en deze overdracht. Status Review vóór merge, Done ná acceptatie/merge. De andere AI leest altijd eerst SAMENWERKING.md op main en de actuele reserveringen in #92.

## PIPE-032 acceptatie en volgende bouwactie

Zie [PIPE-032-dossier](../playtest-results/2026-11-20-pipe032/RESULTS.md). Tien tests normaal/-O, twintig byte-identieke oude/nieuwe outputs voor veertien synthetische kaarten en bestaande content199/199 plus strikte hostchecks zijn PASS. De volledige oorspronkelijke client/rAthena-herconversie is niet uitgevoerd; dat niet verwarren met de echte preconverted-contentrecheck. Regressiecommando's: `/usr/bin/python3 tools/test_ro_db_pipeline.py` en dezelfde met `-O`, met reeds aanwezige PyYAML. Geen nieuwe venv/modelconfig of dependencyinstallatie.

PIPE-032 is gemerged in PR #98. **Volgende hoofdactie: PKG-034**: bouw actuele main op een host met bestaande vastgepinde Miyoo-SDK/SDL; de oude preflight zonder SDK is historisch: op nieuw eigenaarverzoek is de omgeving nu hier geïnstalleerd en getest (zie PKG-034-dossier). De SDK niet opnieuw herstellen op een host waar PKG-007 hem al heeft bewezen; wel de huidige bronbuild en packagehash opnieuw vastleggen. Geen deployment/release of fysieke waarneming uit een hostbuild afleiden. VIS-033 en verdere class-/drop-art/regio blijven apart te reserveren.

## PKG-034: exacte overdracht aan de bestaande SDK-bouwmachine

Er staat nu een grote hostgeteste build. De volgende validatiestap is de actuele ARM-build, voordat prestaties/gedrag op hardware worden afgetekend. Bekende grafische/art-backlog blijft apart zichtbaar; die is niet door een hostcheck verdwenen.

1. Lees actuele main en kaart PKG-034; gebruik een eigen schone checkout. Nooit de primaire vuile WSL-/Windowsrepo resetten/cleanen of blind overschrijven.
2. Op de bestaande SDK-host: controleer `MIYOO_CROSS` (compilerprefix), `MIYOO_SYSROOT` en `SDLC` tegen BUILD.md/toolchain/pins.sh. Hier waren de ingestelde paden niet beschikbaar; `wsl.exe --list --quiet` vond alleen Ubuntu. Dat bewijst geen afwezigheid op andere computers. Herhaal geen oude SDK-herstelopdracht op een host waar hij al werkt.
3. Als die prerequisites daar bestaan: laat de coördinator de kaart Ready zetten en claim met echte sessienaam; publiceer basis-main, branch/werkmap en bestandsgrenzen in #92. Bouw met de bestaande procedure `bash build.sh arm`; inspecteer `build/ro_miyoo` met file/readelf en leg SHA-256, ELF/ABI, bron/tree, font en libraries vast. Gebruik vervolgens de bestaande packageprocedure uit BUILD.md; geen tag/release/clientbestanden publiceren en geen SDK stilzwijgend downloaden/installeren.
4. Lever de benoemde package en manifest aan de aangewezen device-uitvoerder. Die doet in de hervatte apparaatfase preflight → shops → expanded volgens docs/device-harness-hardening.md. Yoshi doet de fysieke DEV-004/005/006-checks. Geen host-/QEMU-/ELF-PASS als apparaat-PASS presenteren.
5. Na iedere vervolgtaak: echte resultaten en resterende fouten noteren, één integrator werkt kaart/BOARD/changelog/startinstructies bij. Alleen na daadwerkelijke review/merge Done. Geen gelijktijdige wijzigingen in dezelfde gedeelde bestanden.

Codex voert de expliciet geclaimde PKG-034-opdracht uit; de lokale SDK werkt en de finale controle is geslaagd, nu review vóór Done; VIS-033 blijft backlog, class-/headgear-/drop-art en tweede regio zijn niet voltooid. Windows raw-bewijsvalidatie kan apart zonder overlap met renderer/converter, na zichtbare reservering.

## QA-035 — huidige playtestvoorbereiding

Afgerond via PR #100: Codex heeft een private-kitworkflow geleverd met native wegwerpsaves,
actuele routes/prijzen, sessie-/build-/launcher/lib-identiteiten, onveranderde captures,
statevergelijkingen en beperkte GitHub-export. Uitvoering en grenzen staan in
[PLAYTEST-AI.md](PLAYTEST-AI.md); status Done en testbewijs in de QA-035-kaart. Dit verandert
geen spelgedrag en levert hier geen ARM-build of fysieke PASS op.

Volgende AI: lees altijd eerst actuele SAMENWERKING en #92, dan PLAYTEST-AI.
PKG-034 bouwen op de bestaande SDK-host; eigen bewijsclaim, geen overlap met
andere actuele claims. Codex' bronclaim is afgerond. Daarna aangewezen device-AI voor preflight/shops/24
camera's en Yoshi voor P01–P06, corrupt-save-geval en vijf Onion-cycli. Een
basistest of mechanisch consistent dossier sluit niet alle overige kaarten.

QA-035-geaccepteerd via [PR #100](https://github.com/YoshKoz/ro-miyoo/pull/100): 35 brede + 11 gerichte hostuitvoeringen PASS, waaronder
36 nieuwe bewijstests normaal/-O en vijf native fixture-roundtrips per compiler.
Bewijs: [QA-035](../playtest-results/2026-11-20-qa035/RESULTS.md). Nieuwe fysieke
uitvoerhandleiding: [PLAYTEST-AI.md](PLAYTEST-AI.md). Kitvoorbereiding is hostwerk;
PKG-034 en apparaat-/fysieke kaarten blijven open. De werkelijke merge is bevestigd; de bronclaim is vrij. Een nieuwe integrator
wordt vóór gedeelde documentwijzigingen zichtbaar benoemd.

**Actuele bouwactie:** Codex rondt PKG-034 hier af; de volgende apparaat-AI
leest PLAYTEST-AI, bouwt actuele schone bron, maakt private kit en vult de
automatisch gegenereerde build-record.template.json met werkelijke metingen.
Binden -> afzonderlijke device-preflight -> Yoshi één fysieke opdracht tegelijk.
Publiceer ook mislukkingen/onvolledige resultaten in een eigen bewijs-PR;
verify-public exit 0 is mechanische consistentie, geen fysieke waarheid.

## Nieuwe opdracht: PKG-034 op deze WSL opbouwen

De eigenaar heeft nu alle benodigde lokale SDK-installatie toegestaan. De eerdere
beperking tot een andere bestaande SDK-host is voor deze nieuwe opdracht opgeheven.
Codex reserveert PKG-034/bootstrap/gedeelde docs volgens actuele SAMENWERKING/#92.
SDK-prefix: /home/g14-user1/toolchains/ro-miyoo/20261120; activeer env.sh en lees
BUILD.md. Officiële GCC8.2.1, volledige gepinde Mini-SDL en initiële strikte
ARM-gamebuild zijn daadwerkelijk gebouwd. Package/eindcontrole/review volgen;
kaart nog niet Done. Oude preflight-fouten blijven historisch bewijs.

Geen SDK opnieuw downloaden als verify op deze geïnstalleerde omgeving slaagt.
De normale compiler/PATH/startupbestanden en AI-config zijn niet vervangen.
Na acceptatie kan de aangewezen device-AI de benoemde actuele package gebruiken,
gevolgd door Yoshi's fysieke P01–P06. Geen apparaat-/audio-/FPS-/RAM-PASS uit
alleen compileren afleiden; geen deployment of device-start in deze SDK-taak.

PKG-034 reviewstand: volledige lokale SDK en actuele ARM-package bewezen;
23 finale groepen PASS incl. 522 ARM-ISA-checks. Zie eigen PKG-034-dossier.
Nog geen Done vóór werkelijke merge, geen device-/fysieke acceptatie. De
SDK is nu hier aanwezig; oude afwezigheidsmetingen zijn uitsluitend historisch.
