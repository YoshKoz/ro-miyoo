# SAMENWERKING — verplichte startpagina voor iedere AI

Status: actief op main sinds PR #83. De versie op main en zichtbare reserveringen/PR-heads zijn leidend.

Dit is het enige startpunt voor samenwerking op YoshKoz/ro-miyoo. Lees het bij elke nieuwe taak, na onderbreking en vóór publicatie opnieuw vanaf de actuele GitHub-main. Een oude lokale kopie of chat is niet voldoende. Registreer de gelezen main-SHA in je overdracht. Lees daarna AGENTS.md, docs/process.md en de relevante taakbron in board/cards/. BOARD.md is alleen de gegenereerde weergave.

## Actuele uitvoering — 20 november 2026

Yoshi heeft hervatting en merge na review toegestaan. **PR #94 is na zijn definitieve eindronde gemerged; PIPE-032 is eveneens getest en gemerged via PR #98.** De zes PR94-kaarten en PIPE-032 staan Done. Bewijs: [PR94](../playtest-results/2026-11-20-pr94-final/RESULTS.md) en [PIPE-032](../playtest-results/2026-11-20-pipe032/RESULTS.md). De ruwe historische mislukkingen/NOT RUN-standen zijn behouden, niet omgeschreven als PASS.

**QA-035 is hostgeaccepteerd en gemerged via [PR #100](https://github.com/YoshKoz/ro-miyoo/pull/100)**; de kaart staat Done. Bewijs: [QA-035](../playtest-results/2026-11-20-qa035/RESULTS.md). Vijf echte game-API-fixtures, corrupt-save-testkopie, routehulpen, kandidaat-/runtimebinding en controleerbare bewijsworkflow zijn voorbereid en hostgetest. Dit levert geen ARM-build of fysieke PASS op.

**Nieuwe expliciete eigenaaropdracht: PKG-034, lokale SDK-opbouw en actuele ARM-package.** Codex `codex-pkg034-wsl-20261120` is integrator/uitvoerder, branch `feat/pkg034-wsl-sdk`, werkmap `/home/g14-user1/pkg034-wsl-build`. Exacte reserveringen in #92: comments 7034780444, 7035004447 en 7035244347. Dit heft voor deze taak de oude beperking tot een andere bestaande SDK-host op: de eigenaar heeft de noodzakelijke downloads/installatie nu uitdrukkelijk gevraagd. Geen andere AI wijzigt de gereserveerde bootstrap-/build-/gedeelde-docsbestanden tegelijk.

De SDK en gepinde SDL-keten zijn nu daadwerkelijk lokaal gebouwd; de initiële strikte ARM-gamebuild slaagt. De definitieve package/eindcontrole en review volgen vóór Done. Lees [BUILD.md](../BUILD.md) voor de nieuwe gebruikersmap/activatie; geen oude /tmp- of /opt-default als effectief geïnstalleerde omgeving aannemen. **Yoshi's AI leest daarna [PLAYTEST-AI.md](PLAYTEST-AI.md)**; targetbouw is geen fysieke of apparaat-PASS.

De opvolger reserveert vóór uitvoering zijn eigen kaart/branch/werkmap en exacte bewijsbestanden in #92. Daarna afzonderlijke apparaat-AI voor preflight/shops/24 camera's en Yoshi voor hand-play, save/corrupt-save en vijf Onion-cycli. **Niet gelijktijdig op dezelfde test-app werken.** Gedeelde docs/changelog/BOARD blijven bij één opnieuw benoemde integrator; een uitvoerder levert daarvoor een voorstel in zijn eigen PR. VIS-033/class-/drop-art/regio en Windows #84 blijven aparte taken.

Lees [OPENSTAAND.md](OPENSTAAND.md) voor commando's, eigenaren en restpunten. Meld eerst een concrete AI/sessie, branch/head, werkmap en exacte bestanden in [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92). Gedeelde instructies/changelog/BOARD hebben één benoemde integrator, geen gelijktijdige onafhankelijke schrijvers. De PIPE-032- en QA-035-bronclaims zijn afgerond; PKG-034 is de nieuwe exclusieve claim hierboven. Dat heft geen eventuele apart geregistreerde claim van een andere AI op.

De historische Qwen-voorstellen uit #93 om QA-019 of PR #86 opnieuw te starten zijn achterhaald. De Windowsmeting daar is alleen een nieuw gemelde claim totdat de raw logs zijn gevalideerd; dat vervolg leeft in #84. Raadpleeg actuele main/kaarten/claims vóór een oude overdracht.

## 1. Eén expliciete eigenaar per taak én bestand

De Track A/B-bestandsdomeinen uit docs/workpackages-plan.md blijven de technische basis. Deze pagina bepaalt de coördinatie bij overlap en gedeelde bestanden; ze geeft geen toestemming om veiligheids- of projecteisen te omzeilen. Bij tegenstrijdige instructies: stop het betrokken werk en vraag Yoshi om een besluit. Kies niet zelf de ruimste bevoegdheid.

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
- docs/SAMENWERKING.md, docs/workpackages-plan.md, docs/instructions-track-b.md, docs/process.md;
- gedeelde build-/CI-profielen en bestanden buiten de expliciete Track A/B-toewijzing;
- BOARD.md: alleen genereren uit de gedeelde kaartstatus, nooit handmatig samenvoegen.

Een uitvoerende AI zet gewenste README/changelogwijzigingen als VOORSTEL in de eigen kaart/PR-beschrijving of exclusief eigen taaklog; die wijzigt de gedeelde bestanden niet zelf. De integrator verwerkt de voorstellen na elkaar tegen de actuele main-versie. Geen twee AI's voegen meer onafhankelijk bovenaan CHANGELOG.md toe.

Eigen spoorlogboeken blijven exclusief: docs/worklog-track-a.md of docs/worklog-track-b.md. Als twee AI's binnen hetzelfde spoor werken, gebruiken ze aparte taaklogbestanden met taak-ID, na expliciete reservering.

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

PKG-034 reviewstand: volledige lokale SDK en actuele ARM-package bewezen;
23 finale groepen PASS incl. 522 ARM-ISA-checks. Zie eigen PKG-034-dossier.
Nog geen Done vóór werkelijke merge, geen device-/fysieke acceptatie. De
SDK is nu hier aanwezig; oude afwezigheidsmetingen zijn uitsluitend historisch.
