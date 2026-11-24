# Actueel stappenplan en samenwerking

Stand 20 november 2026. Gelezen basis-main voor PKG-034 `9951140e532387350f3b1ad7bd9716ca7f2a64ab`. Vaste startpagina: [SAMENWERKING.md](../SAMENWERKING.md). Taakstatus leeft in de [kaarten/BOARD](../../BOARD.md); dit document geeft uitvoerroute en grenzen, geen tweede onafhankelijke takenlijst.

## Eerstvolgende actie: fysieke feedback van Yoshi

Op eigenaarverzoek verdere uitvoering gepauzeerd. QA-036 deels getest, geen volledige gezamenlijke acceptatie; lokale WIP en fouten behouden. ART-037/038/039 missen de echte clientbronparen die Yoshi heeft. Eerst resultaten-PR volgens PLAYTEST-AI; daarna feedback en bestaand werk combineren tot een nieuwe kandidaat. Downloads blijven lokaal. Vijf pakketten blijven exclusief Codex, geen overlap door de andere AI.

## Nieuwe uitvoeringsserie vóór de volgende downloadoverdracht

[Vijf grote pakketten](VIJF-WERKPAKKETTEN.md): QA-036 gezamenlijke PRintegratie -> ART-037 jobbodies -> ART-038 gronddrops -> ART-039 headgear -> QA-040 volledige slice-/stress-/pakketronde. Kaarten/BOARD zijn de statusbron; de vijf pakketten zijn exclusief aan Codex toegewezen; alleen QA-036 is actief, de overige vier wachten op hun voorganger. Planning is geen gebouwde feature of geslaagde test. Gedeelde render-/stagingbestanden worden na elkaar geclaimd. Nieuwe testbundels blijven lokaal tot een latere uploadopdracht; oude fysieke test blijft apart.

## Waar staan we richting een stabiele eerste Miyoo-versie?

1. **Hostbasis van de veertien-kaartenslice: geaccepteerd.** PR #86, #88, #90, #91 en nu [#94](https://github.com/YoshKoz/ro-miyoo/pull/94) zijn gemerged. Game/core/jobroute/save/content/UI zijn op Linux getest. De tien QA-pakketten en aanvullende hostreparaties zijn af; dit is geen volledige RO-port of apparaatacceptatie.
2. **PIPE-032: afgerond en gemerged in PR #98.** De bestaande spawn-afhankelijke monsterselectie is nu gekoppeld aan de standalone scanner, met hoeveelheids-/bereikcontrole en een gelabelde catalogusfallback bij volledig ontbrekende scripts. Geen fictieve wereldspawns. De Codex-bronclaim is afgerond; niet opnieuw implementeren.
3. **Daarna: resterende assets/camerapresentatie.** VIS-033/WP-B09 betreft grote gebouwbillboards bij gedraaide camera. WP-B06/WP-B07 betreft class-/headgear-/drop-art. Voor een tweede regio geldt CNT-011/WP-B10. Begin elk nieuw pakket met een concrete kaart/bestandsreservering en verifieer eigen broninputs; geen nieuwe Gravity-bestanden committen.
4. **Actuele targetbuild en installatiepakket.** Gebruik de vastgepinde bestaande Miyoo-toolchain en juiste SDL-backend op de daarvoor geschikte host. Deze WSL heeft nu de expliciet gevraagde lokale SDK; de echte ARM-build/package en kitbinding zijn getest. Gebruik env.sh/BUILD.md; dit is geen apparaat-PASS.
5. **Apparaatproeven.** QA-001 echte shops, QA-002/ENG-012 drie kaarten × acht hoeken en geheugen; daarna Yoshi's DEV-004/005/006 voor vechten, save/reload en vijf Onion-cycli. Apparaatwerk blijft uitgesteld totdat de aangewezen apparaatfase hervat en het doel bereikbaar is.
6. **Gevonden fouten herstellen en eindkandidaat accepteren.** Herhaal de getroffen routes op dezelfde benoemde build; behoud de ruwe mislukkingen. Voltooien op basis van bewijs, niet op pakket- of checkboxaantallen.

De eerdere 8–12-pakkettenraming was een schatting voor deze eerste stabiele slice, geen actuele resttelling of garantie voor alle RO-inhoud. Windows-savevraag en GitHub-Actions-budget blijven afzonderlijke restpunten.

## VIS-033 — nieuw hostresultaat en overdracht

[PR107](https://github.com/YoshKoz/ro-miyoo/pull/107) implementeert cameragerichte gebouwen/muren en een begrensde RDE4-cache; RDE3 blijft werken. [Eigen bewijs](../../playtest-results/2026-11-20-vis033/implementation/RESULTS.md): GCC/Clang standaard/hostcheck/content/shops/UI32, afzonderlijk acht goldens per compiler, 540 ARMchecks, echte package/kitbinding en alle 14 kaarten/9202 view-PNGs. Vijf vaste checkpoints×acht hoeken voor/na; 40/40 legacyframes bytegelijk. Hoogste gemeten host-decorcache 2984626 bytes, geen totale Miyoo-RAM-claim. Nieuw pakket circa 534MiB, fysiek NOT RUN. VIS blijft BLOCKED op apparaatacceptatie.

Oud testpakket/kit: [private release](https://github.com/YoshKoz/ro-miyoo/releases/tag/playtest-20261120-4d9a5a1d), ongewijzigd. Nieuwe kandidaat/kit/checkpoint-/beeldbundel is lokaal gereed; extra private upload wacht op afzonderlijke expliciete toestemming na automatische afwijzing. Rond oude en nieuwe apparaatproeven apart af. Na merge107 is Codex' bronclaim vrij; device-AI claimt eigen bewijs, geen gedeelde bron/docs tegelijk wijzigen.

## Eerder bewezen resultaat

[Definitief PR94-dossier](../../playtest-results/2026-11-20-pr94-final/RESULTS.md): 35 gerichte uitvoeringen PASS op de uiteindelijke code. GCC/Clang -Werror standaard, 199/199 contentchecks, echte shops, directe hostcheck, echte UI32/32, normale/-O tooling/bord/inputtests, screenshotregressies en ShellCheck. De echte UI slaat goldens met echte maps bewust over; daarom zijn per compiler **apart alle acht synthetische goldens PASS**. Geen baselinewijziging.

De synthetische golden-only-run bewaart raw exit2/34 van36: alleen een shop-NPC en een echte-mapreis ontbreken in de synthetische dataset. Dat is geen volledige UI-PASS; daarvoor is de aparte echte UI32/32-run. De oude overdracht met eindronde NOT RUN blijft als historische meting bewaard; die eindronde is nu daadwerkelijk afgerond.

Host/dummy-SDL- en sanitizer-RAM zijn geen Miyoo-meting. Leakdetectie stond uit, dus geen leak-PASS. Geen nieuwe dependency/model-/Cline-/Ollama-/billinginstellingen veranderd. Primaire WSL-/Windowsrepo en bestaande persoonlijke wijzigingen zijn ongemoeid; werk in eigen actuele checkout/worktree.

## Huidige eigenaar en bestandsgrenzen

| Werk | Eigenaar / volgende actie | Exclusieve bestanden |
|---|---|---|
| PIPE-032 | **Done, PR #98**; bronclaim vrijgegeven | Geen actieve implementatie; regressies blijven verplicht bij wijzigingen |
| Gedeelde instructies/status | PKG-034 afgerond; volgende integrator/uitvoerder reserveert expliciet eigen bestanden | SAMENWERKING.md, OPENSTAAND.md, progress.md, CHANGELOG.md, gegenereerd BOARD.md |
| Windows #84/#93 | Andere AI kan raw bewijs onderzoeken na zichtbare claim; eerst scope bevestigen | eigen bewijs/issue; eventuele core/savefix apart reserveren |
| VIS-033 | Hostfix getest via PR107; bronclaim bij Codex tot merge, daarna apparaatbewijs met Yoshi/device-AI | zie VIS-033-WERKPAKKET; geen overlap met PR105/106 |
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

## Afgeronde converter- en SDK-bouwacties

PIPE-032 is Done via #98; converterregressies blijven verplicht bij wijzigingen.
PKG-034 is Done via #102: deze WSL heeft nu de officiële gepinde compiler/SDL,
werkende strikte ARM-build/package, 522 ARM-corecontroles en echte kitbinding.
Gebruik de reeds geïnstalleerde SDK, niet opnieuw het historische herstelplan.

1. Lees actuele main/SAMENWERKING en BUILD.md; gebruik een eigen schone checkout.
   Behoud bestaande primaire Windows-/WSL-wijzigingen; geen blind reset/clean.
2. Source `/home/g14-user1/toolchains/ro-miyoo/20261120/env.sh` in dezelfde
   terminalopdracht/sessie en voer de gedocumenteerde SDKverify uit. Zo staan
   MIYOO_CROSS, MIYOO_SYSROOT en SDLC op hun werkelijke lokale paden.
3. Voor een nieuwe geclaimde bronwijziging: native GCC/Clang tests/hostcheck,
   waar relevant ARM_CORE_ONLY-tests, strikte ARM-build en private package;
   bron/tree/versie, ELF/closure en hashes vastleggen. Hergebruik geen oud
   kandidaatbewijs voor een andere binary; geen clientassets/ZIP in Git-bronhistorie; private release-overdracht uitsluitend met expliciete eigenaarstoestemming.
4. De aangewezen device-AI reserveert eigen bewijs en volgt PLAYTEST-AI en
   device-harness-hardening: benoemde kandidaat -> preflight -> shops/camera.
   Yoshi doet daarna de fysieke P01–P06, corrupt-save-geval en vijf Onion-cycli.
5. Na ieder nieuw pakket één integrator voor gedeelde docs/kaart/BOARD/changelog;
   geen gelijktijdige uitvoerders of edits op dezelfde app/bestanden.

VIS-033 blijft backlog; class-/headgear-/drop-art, tweede regio, Windows #84
raw-bewijs en fysieke gates zijn niet door SDK-opbouw opgelost.

## QA-035 — huidige playtestvoorbereiding

Afgerond via PR #100: Codex heeft een private-kitworkflow geleverd met native wegwerpsaves,
actuele routes/prijzen, sessie-/build-/launcher/lib-identiteiten, onveranderde captures,
statevergelijkingen en beperkte GitHub-export. Uitvoering en grenzen staan in
[PLAYTEST-AI.md](../PLAYTEST-AI.md); status Done en testbewijs in de QA-035-kaart. Dit verandert
geen spelgedrag en levert hier geen ARM-build of fysieke PASS op.

Volgende AI: lees altijd eerst actuele SAMENWERKING en #92, dan PLAYTEST-AI.
PKG-034 is afgerond op deze WSL; de volgende uitvoerder reserveert eigen
apparaat-/fysiek bewijs zonder overlap met andere actuele claims. Codex' bronclaim is afgerond. Daarna aangewezen device-AI voor preflight/shops/24
camera's en Yoshi voor P01–P06, corrupt-save-geval en vijf Onion-cycli. Een
basistest of mechanisch consistent dossier sluit niet alle overige kaarten.

QA-035-geaccepteerd via [PR #100](https://github.com/YoshKoz/ro-miyoo/pull/100): 35 brede + 11 gerichte hostuitvoeringen PASS, waaronder
36 nieuwe bewijstests normaal/-O en vijf native fixture-roundtrips per compiler.
Bewijs: [QA-035](../../playtest-results/2026-11-20-qa035/RESULTS.md). Nieuwe fysieke
uitvoerhandleiding: [PLAYTEST-AI.md](../PLAYTEST-AI.md). Kitvoorbereiding is hostwerk;
PKG-034 is inmiddels Done via #102; apparaat-/fysieke kaarten blijven open. De werkelijke merge is bevestigd; de bronclaim is vrij. Een nieuwe integrator
wordt vóór gedeelde documentwijzigingen zichtbaar benoemd.

**Actuele volgende actie:** de aangewezen apparaat-AI
leest PLAYTEST-AI, bouwt actuele schone bron, maakt private kit en vult de
automatisch gegenereerde build-record.template.json met werkelijke metingen.
Binden -> afzonderlijke device-preflight -> Yoshi één fysieke opdracht tegelijk.
Publiceer ook mislukkingen/onvolledige resultaten in een eigen bewijs-PR;
verify-public exit 0 is mechanische consistentie, geen fysieke waarheid.

## Afgerond: PKG-034 op deze WSL opgebouwd

De eigenaar heeft nu alle benodigde lokale SDK-installatie toegestaan. De eerdere
beperking tot een andere bestaande SDK-host is voor deze nieuwe opdracht opgeheven.
Codex heeft PKG-034/bootstrap/gedeelde docs gereserveerd en afgerond volgens SAMENWERKING/#92.
SDK-prefix: /home/g14-user1/toolchains/ro-miyoo/20261120; activeer env.sh en lees
BUILD.md. Officiële GCC8.2.1, volledige gepinde Mini-SDL en initiële strikte
ARM-gamebuild zijn daadwerkelijk gebouwd. Package/eindcontrole/review voltooid via #102;
kaart Done als host-/ARM-ISA-voorbereiding. Oude preflight-fouten blijven historisch bewijs.

Geen SDK opnieuw downloaden als verify op deze geïnstalleerde omgeving slaagt.
De normale compiler/PATH/startupbestanden en AI-config zijn niet vervangen.
Na acceptatie kan de aangewezen device-AI de benoemde actuele package gebruiken,
gevolgd door Yoshi's fysieke P01–P06. Geen apparaat-/audio-/FPS-/RAM-PASS uit
alleen compileren afleiden; geen deployment of device-start in deze SDK-taak.

PKG-034 geaccepteerd via #102: volledige lokale SDK en actuele ARM-package bewezen;
23 finale groepen PASS incl. 522 ARM-ISA-checks. Zie eigen PKG-034-dossier.
Werkelijke merge bevestigd; kaart Done voor hostbouw, geen device-/fysieke acceptatie. De
SDK is nu hier aanwezig; oude afwezigheidsmetingen zijn uitsluitend historisch.

## Volgende stap na geaccepteerde lokale SDK

Geen andere SDK-machine of herinstallatie nodig: source het lokale env.sh en
verify volgens BUILD.md. PKG-034 is Done via #102; bord 27 Done, 7 Blocked,
1 Backlog op deze stand, geen actieve Codex-implementatieclaim. De aangewezen
device-AI gebruikt de benoemde nieuwe package/binary/kit, reserveert eigen
bewijsbestanden en volgt PLAYTEST-AI. Daarna Yoshi's fysieke hand-play.
VIS-033/art/regio en Windows #84 blijven aparte taken; geen nieuwe stage gate
of fysieke kaart gesloten. Een uitvoerder wijzigt gedeelde docs alleen als
opnieuw benoemde integrator, anders voorstel in eigen bewijs-PR.

## Actief groot VIS-033-pakket

Expliciete eigenaaropdracht: [VIS-033-WERKPAKKET.md](VIS-033-WERKPAKKET.md),
negen delen A–I, eigenaar/integrator codex-vis033-20261120. Eén branch/kaart,
geen gelijktijdige edits met de apparaat-AI. Broninventaris14/274/geen ontbrekende
verwijzingen en eerste 24 defaultspawncaptures uitgevoerd. Gerichte landmarks,
representatiekeuze en implementatie blijven open; geen fictieve renderer-PASS.
Bestaande SDK en Yoshi's oude kandidaat behouden; nieuwe code/assets/pakket
krijgen later een eigen identiteit en bewijs. Actuele claim staat in #92.
