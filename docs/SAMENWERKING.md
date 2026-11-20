# SAMENWERKING — verplichte startpagina voor iedere AI

Status: actief op main sinds PR #83. De versie op main en zichtbare reserveringen/PR-heads zijn leidend.

Dit is het enige startpunt voor samenwerking op YoshKoz/ro-miyoo. Lees het bij elke nieuwe taak, na onderbreking en vóór publicatie opnieuw vanaf de actuele GitHub-main. Een oude lokale kopie of chat is niet voldoende. Registreer de gelezen main-SHA in je overdracht. Lees daarna AGENTS.md, docs/process.md en de relevante taakbron in board/cards/. BOARD.md is alleen de gegenereerde weergave.

## Actuele overdracht — 20 november 2026

**Lees nu [docs/OPENSTAAND.md](OPENSTAAND.md)**. Yoshi vroeg versneld af te ronden en over te dragen. Eerst [PR #94](https://github.com/YoshKoz/ro-miyoo/pull/94) op exact head `285ec1a4bd3a5559df70af94013a4f83ebfd5d8a` afreviewen/testen; die PR blijft draft. Daarna PIPE-032, asset-/camerawerk en de benoemde apparaat-/Windows-punten volgens de overdracht. De bron- en teststanden vóór/na de laatste UI-wijziging zijn apart vastgelegd; niet alle eindcontroles zijn al uitgevoerd. PR #88/#90/#91 zijn gemerged. Nieuwe kandidaatkaarten zijn nog review.

Opvolger: meld in [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92) wie de review/volgende kaart overneemt. Codex start na deze overdracht geen nieuwe implementatie. De bestaande afspraken hieronder blijven gelden; historische momentopnamen overrulen deze actuele overdracht niet.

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

## 6. PR #81 en #82 — één gezamenlijke afronding

Beide PR's missen volledig testbewijs. #81 is de functionele basis; #82 levert documentatie/beelden. Ze zijn niet vrij om door twee AI's tegelijk opnieuw te worden geïmplementeerd.

| Werk | Verantwoordelijkheid | Parallel toegestaan? |
|---|---|---|
| #81 converter/render/content en decor-tests | Bevestigde Track B-eigenaar/PR-auteur; respecteer bestaande uitzonderingen voor o.a. assets-parser en regressietest via expliciete overdracht | Alleen naast aantoonbaar disjunct werk |
| Windows-savefouten vergelijken op main/#81 | Bevestigde Track A-eigenaar; eerst analyse, geen onbewezen rename-fix | Ja, in eigen checkout, zonder #81-bestanden te wijzigen |
| #82 README/galerij en gedeelde conflicten | Eén aangewezen integrator; andere AI levert alleen voorstellen | Niet parallel met andere gedeelde documentatiewijzigingen |
| Gecombineerde kandidaat, FULL-bewijs en afrondadvies | Dezelfde integrator | Eén kandidaat tegelijk; mergebesluit bij Yoshi |

Volgorde:

1. Bevestig concrete eigenaars, reserveringen en actuele PR-heads op GitHub. Geen impliciete claim door deze tabel.
2. Vergelijk Windows-savefouten in schone main/#81-checkouts; label baselinefout en regressie afzonderlijk. Geen oude saves verwijderen om een test groen te krijgen.
3. Maak een integratiekandidaat van #81+#82. Behoud één galerij, beide changelogbijdragen en consistente informatie over veertien kaarten. Leg base/head-SHA's en treehash vast.
4. Voer één volledige hostronde uit: GCC/Clang -Werror, decor-tests expliciet, Python/lint/bord, verse assets, host/smoke, content alle kaarten, shops, echte UI en synthetische goldens. Bewaar de oorspronkelijke hostcheck-uitkomst; de externe _DEFAULT_SOURCE-wrapper is een afzonderlijke terugvalrun. Ontbrekende dependencies of exit 77 mogen verplichte dekking niet groen maken. Geen stilzwijgende downloads.
5. Houd fysiek bewijs afzonderlijk en uitgesteld. Vermeld resterende apparaatrisico's; geen device-PASS uit hosttests.
6. Na eigenaarreview de schone vervangende integratie-PR aftekenen; #81/#82 niet alsnog afzonderlijk mergen. Vergelijk uiteindelijke bronboom en expliciete private-inputvoorwaarden met het testbewijs. Geen fysieke/Windows/CI-goedkeuring claimen die niet is uitgevoerd.

Historische uitvoerstand (vervangen door de actuele overdracht bovenaan): zie issue #85 en de vervangende integratie-PR #86. #81/#82 zijn bewaard als vervangen voorstellen; hun conflicten waren opgelost, maar hun oude historie bevat uitgesloten clientinputs. De nieuwe integratiecommit is rechtstreeks op main gebaseerd, zonder die historie als ouder. Geen main-merge uitgevoerd. Lees de actuele taakregistratie/heads in plaats van op deze momentopname te vertrouwen.
