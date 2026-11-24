# SAMENWERKING — verplichte startpagina voor iedere AI

Status: actief op main sinds PR #83. De versie op main en zichtbare reserveringen/PR-heads zijn leidend.

Dit is het enige startpunt voor samenwerking op YoshKoz/ro-miyoo. Lees het bij elke nieuwe taak, na onderbreking en vóór publicatie opnieuw vanaf de actuele GitHub-main. Een oude lokale kopie of chat is niet voldoende. Registreer de gelezen main-SHA in je overdracht. Lees daarna AGENTS.md, docs/process.md en de relevante taakbron in board/cards/. BOARD.md is alleen de gegenereerde weergave.

## Actuele uitvoering — 20 november 2026

Yoshi heeft hervatting en merge na review toegestaan. **PR #94 is na zijn definitieve eindronde gemerged; PIPE-032 is eveneens getest en gemerged via PR #98.** De zes PR94-kaarten en PIPE-032 staan Done. Bewijs: [PR94](../playtest-results/2026-11-20-pr94-final/RESULTS.md) en [PIPE-032](../playtest-results/2026-11-20-pipe032/RESULTS.md). De ruwe historische mislukkingen/NOT RUN-standen zijn behouden, niet omgeschreven als PASS.

**QA-035 is hostgeaccepteerd en gemerged via [PR #100](https://github.com/YoshKoz/ro-miyoo/pull/100)**; de kaart staat Done. Bewijs: [QA-035](../playtest-results/2026-11-20-qa035/RESULTS.md). Vijf echte game-API-fixtures, corrupt-save-testkopie, routehulpen, kandidaat-/runtimebinding en controleerbare bewijsworkflow zijn voorbereid en hostgetest. Dit levert geen ARM-build of fysieke PASS op.

**PKG-034 is afgerond en gemerged via [PR #102](https://github.com/YoshKoz/ro-miyoo/pull/102). De Miyoo-bouwomgeving werkt nu op deze WSL Ubuntu.** Officiële GCC8.2.1, gepinde Mini-SDL-keten, strikte ARM-gamebuild/package, 522 echte ARM-enginechecks onder QEMU en de echte playtestkitbinding zijn bewezen. De ZIP-UTF-8-fout is bij de schrijver hersteld; er zijn geen assets hernoemd of controles versoepeld. [Bewijs](../playtest-results/2026-11-20-pkg034/RESULTS.md).

**Pauze op eigenaarverzoek: eerst fysieke feedback en bronassets van Yoshi.** De vijf pakketten blijven exclusief bij Codex, maar er start nu geen nieuw art-/eindpakket. QA-036 is slechts gedeeltelijk uitgevoerd en staat BLOCKED; de eigen integratiebranch/testwijzigingen en ruwe fouten zijn behouden, PR105/106 nog niet gemerged. ART-037/038/039 wachten op Yoshi's echte SPR/ACT-bronnen; QA-040 blijft Backlog. Geen volledige gecombineerde test-PASS of nieuwe downloadupload.

**Feedbackroute:** Yoshi's AI volgt PLAYTEST-AI.md en publiceert één resultaten-PR met de geteste kandidaat/binaryhash, P01–P06-waarnemingen, ruwe log.txt/trace.jsonl/perf-prof, result.json, validatie en checksums; fouten als gelinkte issues met kaart/positie/yaw/handeling/tijd en zo mogelijk beoordeeld beeld. Ontbrekende logs/metingen expliciet NOT RUN. Ruwe saves/clientassets privé houden. Codex gebruikt deze resultaten bij hervatting samen met het bewaarde integratiewerk voor een volgende afzonderlijke kandidaat. Geen oude observaties naar een nieuwe binary overzetten.

**Exclusieve uitvoeringsopdracht aan Codex: QA-036, ART-037, ART-038, ART-039 en QA-040.** Yoshi heeft deze vijf pakketten bij de andere AI weggehaald en de daadwerkelijke uitvoering aan `codex-five-execution-20261120` gegeven. [Overdracht](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046442274). Andere AI start of wijzigt deze vijf pakketten niet; bewaar eventueel reeds begonnen werk en meld branch/head voor overdracht. Er is bij overdracht geen zichtbare andere uitvoeringsclaim aangetroffen; een extern proces is hiermee niet technisch gestopt.

QA-036 is de enige actieve claim, branch `feat/qa036-integration`, werkmap `/home/g14-user1/five-execution-20261120`, basis main `f5f3bbd2889122eca3ac073cba19acd79d32abe6`. ART-037/038/039 en QA-040 blijven Backlog met voorgangerdependency, eigenaar Codex. [Plan](archive/VIJF-WERKPAKKETTEN.md). Renderer/converter/shared docs strikt na elkaar; concrete bestandsclaims per pakket. Codex is integrator voor gedeelde status. PR105/106 eerst ongewijzigd reviewen/testen in eigen integratieomgeving; geen auteurswerk overschrijven.

Yoshi/device-AI kan onafhankelijk zijn oude eigen fysieke kandidaat testen met eigen bewijs. Nieuwe game-/kit-/referentiedownloads blijven lokaal; geen release-upload in deze ronde. Geen test-PASS uit alleen deze overdracht.

**VIS-033 hostimplementatie getest, bronreview via [PR #107](https://github.com/YoshKoz/ro-miyoo/pull/107).** Gebouwen/GND-wanden hebben cameravarianten met behouden wereldanker; RDE4 heeft één resident view per type en een harde 6MiB-decorcache. RDE3 blijft ondersteund. [Besluit](archive/vis033-decision.md), [werkpakket](archive/VIS-033-WERKPAKKET.md), [bewijs](../playtest-results/2026-11-20-vis033/implementation/RESULTS.md). GCC/Clang, 540 ARM/QEMU-checks, echte package/kitbinding, 14 kaarten/9202 view-PNGs en 40 legacy-bytevergelijkingen slagen. Apparaat-/fysieke acceptatie blijft NOT RUN; geen volledige VIS-Done of totale RAM/FPS-claim.

**Bestandsgrenzen:** eigenaar/integrator codex-vis033-20261120 houdt converter/renderer/shared docs gereserveerd tot PR107 daadwerkelijk is gemerged. Daarna is deze bronclaim vrij; de kaart blijft BLOCKED op nieuw apparaatbewijs. Andere uitvoerders reserveren eigen exacte bestanden vóór bewerking. PR105 (Windows-save) en PR106 (UI) zijn afzonderlijk; de VIS-tests bewijzen niet hun gecombineerde kandidaat.

**Yoshi/device-AI houdt de oude benoemde 4d9a5a1d-kandidaat apart.** Het bestaande pakket, de gebonden kit en controlesommen staan op de [private prerelease](https://github.com/YoshKoz/ro-miyoo/releases/tag/playtest-20261120-4d9a5a1d), met expliciete eigenaarstoestemming. De oorspronkelijke hashes zijn opnieuw gelijk bevonden. Een nieuwe VIS-kandidaat met eigen kit/checkpoints is lokaal gereed; upload van extra referentiebeelden/checkpoint-saves wacht op afzonderlijke expliciete toestemming na automatische afwijzing. Niet blind het lopende testpakket vervangen; nieuwe observaties horen bij de nieuwe binary/assets. Privéclientdata blijft buiten Git-bronhistorie; private release-overdracht alleen binnen expliciete eigenaarstoestemming.

**SDK blijft beschikbaar.** SDK: `/home/g14-user1/toolchains/ro-miyoo/20261120/env.sh`; bron dit in **dezelfde terminalopdracht/sessie** als de bouwstap. [BUILD.md](../BUILD.md) beschrijft plan/install/verify en herhaalbare controles. Geen Docker, globale CC/PATH/startupwijziging of modelconfig nodig. De oude meldingen “SDK ontbreekt / eerst andere bouwmachine” zijn historisch; niet opnieuw installeren wanneer verify slaagt.

**Volgende eigenaar: aangewezen device-AI en Yoshi**, met eigen zichtbare reservering. Lees [PLAYTEST-AI.md](PLAYTEST-AI.md): benoemde actuele package/kit -> device-preflight/shops/24 camera's -> Yoshi's hand-play/save/corrupt-save/vijf Onion-cycli. Geen gelijktijdige executors op dezelfde app. Host-/ARM-ISA-PASS is geen apparaat-/audio-/FPS-/RAM-/fysieke PASS.

De opvolger reserveert vóór uitvoering zijn eigen kaart/branch/werkmap en exacte bewijsbestanden in #92. Daarna afzonderlijke apparaat-AI voor preflight/shops/24 camera's en Yoshi voor hand-play, save/corrupt-save en vijf Onion-cycli. **Niet gelijktijdig op dezelfde test-app werken.** Gedeelde docs/changelog/BOARD blijven bij één opnieuw benoemde integrator; een uitvoerder levert daarvoor een voorstel in zijn eigen PR. VIS-033/class-/drop-art/regio en Windows #84 blijven aparte taken.

Lees [OPENSTAAND.md](archive/OPENSTAAND.md) voor commando's, eigenaren en restpunten. Meld eerst een concrete AI/sessie, branch/head, werkmap en exacte bestanden in [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92). Gedeelde instructies/changelog/BOARD hebben één benoemde integrator, geen gelijktijdige onafhankelijke schrijvers. De PIPE-032-, QA-035-, PKG-034- en VIS-033-hostbronclaims zijn afgerond; voor volgende bronclaims gelden de nieuwe kaarten hierboven. Dat heft geen eventuele apart geregistreerde claim van een andere AI op.

De historische Qwen-voorstellen uit #93 om QA-019 of PR #86 opnieuw te starten zijn achterhaald. De Windowsmeting daar is alleen een nieuw gemelde claim totdat de raw logs zijn gevalideerd; dat vervolg leeft in #84. Raadpleeg actuele main/kaarten/claims vóór een oude overdracht.

## 1. Eén expliciete eigenaar per taak én bestand

De Track A/B-bestandsdomeinen uit docs/archive/workpackages-plan.md blijven de technische basis. Deze pagina bepaalt de coördinatie bij overlap en gedeelde bestanden; ze geeft geen toestemming om veiligheids- of projecteisen te omzeilen. Bij tegenstrijdige instructies: stop het betrokken werk en vraag Yoshi om een besluit. Kies niet zelf de ruimste bevoegdheid.

- Track A: core/jobs/combat/save en hun toegewezen tests.
- Track B: pipeline/assets/render/UI/content en hun toegewezen tests.
- Een nieuwe, niet toegewezen bestandsnaam is NIET automatisch vrij.
- Wijzig nooit een bestand van het andere spoor zonder een expliciete, gedeeld vastgelegde overdracht. Een vereiste API- of savewijziging wordt eerst bij de eigenaar aangevraagd.
- Geen brede wildcardtoestemming zoals `docs/*`. Een taak heeft een uitgeschreven bestandslijst.

## 2. Eerst een zichtbare reservering, dan pas implementatie

Gebruik het bestaande bord; maak geen tweede onafhankelijke takenlijst. Per taak moeten kaart/gekoppelde PR of issue gezamenlijk het volgende bevatten:

```
taak-ID; doel; eigenaar (concrete AI/sessie); status;
basis-main-SHA; eigen branch en werkdirectory;
exclusieve wijzigingsbestanden; verboden bestanden;
afhankelijkheden; acceptatiecriteria; verplichte tests;
link naar reserveringsbevestiging; overdracht/bewijs
```

1. Lees de actuele Ready/Claimed/In review-kaarten en open PR's. Een geclaimde taak of gereserveerd bestand is bezet, ook op een andere branch.
2. Gebruik `python3 tools/board.py claim <ID> --owner <naam>` voor een startbare kaart. Publiceer de reservering voor de andere AI. Een alleen lokale claim op je eigen branch is onvoldoende.
3. Eén door Yoshi aangewezen coördinator controleert of de bestandslijst overlapt met actief werk en bevestigt de reservering zichtbaar op GitHub. Bij twijfel/wachten: BLOCKED, geen implementatie. Dit is een menselijk gecontroleerde reservering, geen atomair technisch slot.
4. Is Ready leeg, kies geen willekeurige roadmaptaak. Een expliciete eigenaaropdracht mag als afzonderlijke analyse/herstelkaart worden geregistreerd; geef afhankelijkheden eerlijk aan.
5. Eén actieve implementatietaak en één eigen branch/werkdirectory per AI. Geen gelijktijdige bewerking van dezelfde checkout. Bewaar bestaande lokale wijzigingen.

Yoshi wijst de coördinator aan. Voor de expliciet opgedragen afronding is Codex integrator/testcoördinator volgens issue #85; de andere AI doet review/merge van deze samenwerkings-PR. Andere gameplaytaken blijven afzonderlijk te reserveren. Zolang geen coördinator/reservering bevestigd is, start geen overlappend werk.

## 3. Gedeelde bestanden: uitsluitend één integrator schrijft

Deze bestanden zijn gereserveerd voor de aangewezen integrator, met één taak tegelijk:

- README.md, CHANGELOG.md, AGENTS.md, TODO.md, CONTRIBUTING.md;
- docs/SAMENWERKING.md, docs/archive/workpackages-plan.md, docs/archive/instructions-track-b.md, docs/process.md;
- gedeelde build-/CI-profielen en bestanden buiten de expliciete Track A/B-toewijzing;
- BOARD.md: alleen genereren uit de gedeelde kaartstatus, nooit handmatig samenvoegen.

Een uitvoerende AI zet gewenste README/changelogwijzigingen als VOORSTEL in de eigen kaart/PR-beschrijving of exclusief eigen taaklog; die wijzigt de gedeelde bestanden niet zelf. De integrator verwerkt de voorstellen na elkaar tegen de actuele main-versie. Geen twee AI's voegen meer onafhankelijk bovenaan CHANGELOG.md toe.

Eigen spoorlogboeken blijven exclusief: docs/archive/worklog-track-a.md of docs/worklog-track-b.md. Als twee AI's binnen hetzelfde spoor werken, gebruiken ze aparte taaklogbestanden met taak-ID, na expliciete reservering.

## 4. Overdracht, actualiteit en integratie

Voor iedere overdracht: taak-ID, eigenaar, branch/head-SHA, gelezen main-SHA, exacte bestanden, diff, uitgevoerde commando's/exitcodes/logs, niet-uitgevoerde controles en volgende eigenaar. Markeer review/bewijs, niet automatisch Done.

Na een relevante main-wijziging of een wijziging aan een afhankelijkheid pauzeert de volgende publicatie. Vergelijk het verschil eerst in een eigen schone integratieomgeving; geen blind pull/reset in een vuile checkout. Herbevestig scope en lees deze pagina opnieuw.

De integrator maakt één gecombineerde kandidaat, lost gedeelde conflicten op en koppelt testbewijs aan de volledige treehash. Extra wijzigingen maken relevant bewijs opnieuw te beoordelen. De andere AI werkt niet gelijktijdig aan die kandidaat.

Yoshi blijft de mergebeslisser. Geen directe main-push, force-push of merge door een AI zonder expliciete eigenaarstoestemming. Een groene main-badge bewijst niets voor een andere kandidaat.

## 5. Eerlijk testen en afronden

PASS vereist daadwerkelijke uitvoering met passend resultaat. FAIL, BLOCKED, SKIPPED, NOT RUN en TIMEOUT blijven onderscheiden. Geen testclaim uit een modelantwoord als bewijs. Leg command/argv, cwd, omgeving, start/eind, exitcode en stdout/stderr vast; voorkom dat pipelines de oorspronkelijke exitcode verbergen.

Actions-budget is GitHub-runnergebruik, geen AI-tokens. De onderzochte budgetgeblokkeerde jobs van #81/#82 zijn niet gestart. Lokale equivalente verificatie mag apart bewijs opleveren; wijzig geen billing of vereiste checks automatisch.

Bestaande afspraak: fysieke Miyoo-tests worden uitgesteld tot de grote softwarematig geteste build. Host-acceptatie mag daarom apart worden beoordeeld; apparaatacceptatie blijft NOT RUN/BLOCKED en wordt niet als bewezen gepresenteerd. Start geen apparaatwerk of monitoring zonder opdracht.

Deze afspraken verminderen overlap, maar garanderen technisch geen nul conflicten. Ze worden nu door reservering, review en één integrator gehandhaafd, niet door een automatische filesystem-lock of CI-enforcer. Overtreding/overlap ontdekt: stop alleen het betrokken werk, behoud wijzigingen en laat de coördinator een overdracht vastleggen.

## 6. Afgeronde integratiehistorie

PR #81/#82 zijn gesloten als vervangen voorstellen; hun conflicten zijn opgelost via de schone integratie-PR #86, die is gemerged. Niet alsnog de oude PR-historie met uitgesloten clientinputs mergen. PR #88/#90/#91 zijn eveneens gemerged: QA-018..028 niet opnieuw uitvoeren als implementatietaken. PR #94 is nu na aanvullende exacte-head hostcontrole gemerged. De oude dossiers bewaren hun historische PASS/FAIL/NOT RUN-stand; actuele acceptatie staat in het nieuwere dossier, niet in een overschreven oud resultaat.

Actuele taken en claims komen uit de kaarten/BOARD, issue #92 en OPENSTAAND.md. Een merkbare main- of afhankelijkheidswijziging vereist herlezing en relevante hercontrole vóór publicatie. Het bord en de changelog worden na elk pakket bijgewerkt; alleen een werkelijk gemergede, geaccepteerde kaart gaat Done.

PKG-034 geaccepteerd via #102: volledige lokale SDK en actuele ARM-package bewezen;
23 finale groepen PASS incl. 522 ARM-ISA-checks. Zie eigen PKG-034-dossier.
Werkelijke merge bevestigd; kaart Done voor hostbouw, geen device-/fysieke acceptatie. De
SDK is nu hier aanwezig; oude afwezigheidsmetingen zijn uitsluitend historisch.
