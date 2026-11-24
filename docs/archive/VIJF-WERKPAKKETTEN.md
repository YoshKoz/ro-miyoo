# Vijf grote vervolgpakketten — uitvoering vóór de volgende downloadoverdracht

Eigenaaropdracht: vijf grote werkpakketten maken en de plannen direct pushen; eerst meer werk, downloads later. Dit document werkt **de vijf nieuwe kaarten** uit, geen tweede onafhankelijk statusbord. Actuele status/eigenaar komt uitsluitend uit board/cards en BOARD. Geen implementatie is met deze planning als PASS of Done aangemerkt.

Basis-main: `d25b75ab311ca39a458b39f338736d699b103371`. Planning/integrator: `codex-five-packages-20261120`. Eigen branch `docs/five-packages-20261120`, werkmap `/home/g14-user1/five-packages-20261120`. [Zichtbare documentatiereservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Lees bij iedere hervatting eerst actuele [SAMENWERKING](../SAMENWERKING.md), AGENTS en de eigen kaart.

## Waar we beginnen

VIS-033-hostfix staat op main via PR107; werkelijke apparaatacceptatie blijft open. PR105 (Windows-save) en PR106 (HUD) zijn bij deze planning nog open. Gelezen heads: PR105 `041195e07b710f0ccd9bd3bb1c145ba57c854827`, PR106 `d0840fcb6c8a727a3aeb46f4a2afac2f7a42ff53`. Hoofd-/bestandsgrenzen bij uitvoering opnieuw lezen; geen aangeleverde testclaims blind overnemen. De bestaande SDK, dependencies en lokale privéinputs blijven uitgangspunt; niets nieuws installeren/downloaden.

Yoshi/device-AI blijft op zijn oorspronkelijke benoemde 4d9a-kandidaat testen. De nieuwe VIS-ZIP/kit en referenties blijven lokaal bewaard. **Nu geen nieuwe releaseassets uploaden**, ook niet om de eerdere automatische afwijzing te omzeilen. Bron-/plannen-/tekstbewijs pushen is wel opgedragen. De latere bundel krijgt één nieuwe kandidaatidentiteit; oude resultaten worden niet stil naar een nieuwe build overgezet.

## Volgorde, eigenaarschap en overlap

| Volgorde | Kaart | Levert op | Vooraf klaar |
|---|---|---|---|
| 1 | [QA-036](../../board/cards/QA-036-combined-candidate.md) | Gezamenlijke kandidaat van Windows-save, HUD en camerafix | geen; begin met read-only PRreview |
| 2 | [ART-037](../../board/cards/ART-037-job-bodies.md) | Zichtbare job-sprites met stabiele hoofdankers en paletten | QA-036 |
| 3 | [ART-038](../../board/cards/ART-038-ground-drops.md) | Echte grond-sprites voor drops met veilige itemfallback | ART-037 |
| 4 | [ART-039](../../board/cards/ART-039-headgear.md) | Headgear zichtbaar op de speler met correcte laagankers | ART-038 |
| 5 | [QA-040](../../board/cards/QA-040-full-slice-closeout.md) | Veertien-kaarten-eindronde en één herleidbare overdrachtskandidaat | ART-039 |

Er is één actief implementatiepakket per AI. QA-036 is startbaar als read-only review/testvoorbereiding; de vier volgende kaarten staan Backlog met de voorganger als afhankelijkheid. Ze zijn **niet allemaal tegelijk geclaimd**. Exclusieve uitvoerder is nu codex-five-execution-20261120 op expliciete eigenaaroverdracht; andere AI start deze vijf pakketten niet. Alleen QA-036 is actief geclaimd. Een andere AI neemt geen pakket over zonder zichtbare overdracht.

ART-037/038/039 delen renderer, assetparser en staging: **strikt na elkaar**, elk vanaf de geaccepteerde voorganger. QA-040 volgt daarna. De fysieke AI werkt onafhankelijk aan eigen apparaatbewijs op een benoemde oude app; zij schrijft niet aan de bron-/shared docs van het actieve pakket. Codex verwerkt als integrator gedeelde instructies/changelog/BOARD achtereenvolgens. Geen gelijktijdige golden-/renderer-/changelogwijzigingen door twee AI's.

PR105 bezit nu core.c/test_headless.c; PR106 bezit main.c/ui.c/test_ui_golden.h. QA-036 leest/test deze voorstellen maar bewerkt hun bestanden/branches niet zonder concrete auteurs-/coördinatoroverdracht. Eventuele conflictoplossing krijgt eerst exacte bestandsreservering. Nooit `git reset`, `clean`, force-push of overschrijven van werk van anderen.

Bij ontbrekende echte spritebron: lever een exacte lijst met ontbrekende SPR/ACT-/palette-/mappingparen en lokaal gezochte paden. Markeer het betrokken artdeel BLOCKED. Werk wel aan onafhankelijke originele synthetische parser-/cachetests; alleen fallback bewijst geen voltooide gevraagde echte art. Geen nieuwe regio, balance/skills/saveformaat, geslachtskeuze, AI-config of ARM-SDKinstallatie in deze serie.

## Gemeenschappelijke afrondlus

1. Lees main/claims en kaart; registreer concrete sessie, branch, basis/head, eigen werkmap en exacte bron-/bewijsbestanden in issue92. De bestandenlijsten hieronder zijn **voorgestelde toekomstige scope**, geen huidige brede bronclaim.
2. Reproduceer het ontbrekende gedrag met controleerbare fixture; voer een kleine implementatie uit; behoud de originele foutuitvoer.
3. Draai gerichte tests plus passende host-/ARMregressies. Leg argv/cwd/env/start/eind/exit/stdout/stderr en bron-/assethashes vast. Geen tests verzinnen, geen baselines blind bijwerken.
4. Review exacte diff/head. Werk eigen log en via de integrator gedeelde status/changelog bij; push één samenhangende PR. Review is geen test; ontbrekende CI is geen CI-PASS.
5. Na geaccepteerde merge: kaart Done alleen wanneer alle **hostcriteria van die kaart** bewezen zijn. Bestaande fysieke kaarten blijven apart open. Claim daarna pas de opvolger. Bij echte blocker: exacte oorzaak/volgende actie zichtbaar, geen groene kaart uit alleen een plan.

Gedeelde integratorbestanden per afronding: docs/SAMENWERKING.md, docs/OPENSTAAND.md, docs/progress.md, docs/workpackages-plan.md alleen relevante WP-B-sectie, CHANGELOG.md, de eigen kaart en gegenereerd BOARD.md. Nieuwe noodzakelijke bestandsnaam vooraf zichtbaar bijreserveren; geen `engine/*` of `docs/*`-toestemming.

## 1. QA-036 — Gezamenlijke kandidaat van Windows-save, HUD en camerafix

Voorkom dat afzonderlijk geslaagde PRs als een gezamenlijk geteste game worden behandeld. PR105 en PR106 staan nog open; VIS-033 is via PR107 gemerged.

**Benodigde invoer en startcontrole:** Actuele main, exacte heads van PR105 en PR106, auteursbewijs en bestaande host-/ARM-SDK. Bij start opnieuw opvragen; de hieronder vastgelegde heads zijn een startmeting, geen blijvende pin.

**Uitvoering:**

1. Lees beide volledige diffs en het oorspronkelijke bewijs. Leg scope, actuele heads en testdekking vast; wijs een test toe aan elke wijziging. De review is zelfreview door Codex, tenzij een andere concrete reviewer daadwerkelijk meedoet.
2. Bouw in een eigen integratiewerkmap de kandidaat met beide voorstellen op actuele main. Bewaar elke conflict-/testfout. Geen reset/clean in auteursworkspaces en geen commits aan hun branches.
3. Controleer Linux-savebehoud bij mislukte vervanging en HUDwaarden/tabstaten/fallback zonder UI-bitmaps, samen met RDE3/RDE4-cameraweergave. Nieuwe regressies komen in eigen testbestanden.
4. Beoordeel PR106-goldens tegen de oude en nieuwe UI in dezelfde synthetische fixture. Alleen verklaarde UIverschillen accepteren; geen nieuwe baselines genereren om fouten weg te krijgen.
5. Valideer PR105 op echte Windows/CRT als de bestaande omgeving dat kan. Anders Windows expliciet BLOCKED melden en issue84 open laten; Linux/QEMU telt nooit als Windowsbewijs. Dit afzonderlijke Windowsgate blokkeert niet automatisch de bewezen Linux-hostdeelacceptatie.
6. Review en integreer alleen aanvaardbare exacte PRheads onder bestaande eigenaarautorisatie; bij echte fout terug naar de betreffende auteur met minimale reproductie. Test na iedere gewijzigde head de relevante controles opnieuw. Eindig met een vastgelegde gezamenlijke main/tree en bronhashes.

**Voorgestelde exclusieve bestanden bij daadwerkelijke claim:**

- tools/test_candidate_matrix.py (nieuw)
- engine/test_candidate_integration.c (nieuw)
- build.sh (alleen testintegratie)
- docs/worklog-qa036.md (nieuw)
- playtest-results/2026-11-20-qa036/ (alleen tekstbewijs)

**Verplichte controles:**

- GCC en Clang: EXTRA_CFLAGS=-Werror bash build.sh test; directe tools/hostcheck.sh; content/shops/UI met bestaande geverifieerde assets.
- Acht synthetische goldens per compiler apart van echte UI32/32. Raw exit/fouten van de synthetische-only proef behouden en apart interpreteren.
- SDKverify; strikte ARM-build; ARM_CORE_ONLY=1 bash build.sh armtest. Windowsproef alleen als werkelijk op Windows uitgevoerd.
- Diff-/bronhash-/kandidaatidentiteitscontrole; aantoonbaar ongewijzigde oude testrelease en geen nieuw downloadpublicatie.

**Acceptatie:** de vijf concrete criteria staan in de bijbehorende kaart. Niet-onderbouwde echte art, ontbrekende frames, verborgen testfouten of onbeperkte cachegroei blokkeren afronding. Apparaatacceptatie blijft afzonderlijk.

## 2. ART-037 — Zichtbare job-sprites met stabiele hoofdankers en paletten

De engine kent jobs, maar de speler kan nog de Novice-body tonen. Werk het bestaande WP-B06 uit zonder jobregels, saves of karaktergeslacht te veranderen.

**Benodigde invoer en startcontrole:** Eigen lokale SPR/ACT-/palettebron, bestaande Novice-body/head en actuele job_id/palettevelden. Verifieer eerst beschikbare exacte bronparen voor Swordman en Knight; geen bestandsnamen of assetbeschikbaarheid verzinnen.

**Uitvoering:**

1. Maak een bron-/mappingcatalogus met hashes, SPR/ACT-paren, acties/richtingen en beschikbare paletten. Primaire pilots: bestaande mannelijke Novice, Swordman en Knight; overige jobs krijgen een expliciet verklaarde fallback.
2. Definieer en test een kleine versiegebonden job->body-index. Controleer onbekende IDs, begrensde namen/paden, afgekapt input en ontbrekende sprites. Houd oude Novice-assets leesbaar.
3. Stage alleen de afgesproken bodies/acties en beschikbare palettevarianten in een nieuwe private assetmap. Behoud originele .act-ankers en maak texture-/residentkosten meetbaar.
4. Selecteer de body op bestaand player.job_id en ververs bij job-/palettewissel. Pas dezelfde selectie toe in de bestaande previewroute; geen UI-selector of opgeslagen nieuw veld toevoegen.
5. Test body/head-aansluiting bij idle/walk/attack en alle acht camerahoeken. Vervang/free caches bij wisselen; geen vooraf geladen atlas voor elke job/palette.
6. Bewijs de echte jobwissel via bestaande game-API-fixtures en behoud save/load/aanwezige wijzigingen. Ontbreekt vereiste Swordman/Knight-invoer, rapporteer exacte ontbrekende paren en BLOCKED; synthetische tests of fallback zijn geen voltooide echte art.

**Voorgestelde exclusieve bestanden bij daadwerkelijke claim:**

- tools/ro_player_art.py (nieuw)
- tools/test_ro_player_art.py (nieuw)
- tools/ro_convert.py (alleen benodigde sprite-/ankerconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_player_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art037.md (nieuw)
- playtest-results/2026-11-20-art037/ (alleen tekstbewijs)

**Verplichte controles:**

- Originele synthetische actie-/richting-/anker-/palettefixtures; parser- en converterweigeringen normaal en -O.
- Echte Novice->Swordman->Knight-API-route; elke body × relevante acties × acht camera-aanzichten met vaste positie/frame.
- Herhaald job/palette/map wisselen: residentbytes, loads/frees en ontbrekende-artfallback; geen blijvende groei.
- GCC/Clang standaard/directe hostcheck/content/shops/UI/goldens; strikte ARM-build en relevante ARM-regressies.

**Acceptatie:** de vijf concrete criteria staan in de bijbehorende kaart. Niet-onderbouwde echte art, ontbrekende frames, verborgen testfouten of onbeperkte cachegroei blokkeren afronding. Apparaatacceptatie blijft afzonderlijk.

## 3. ART-038 — Echte grond-sprites voor drops met veilige itemfallback

Werk het gronditemdeel van WP-B07 af: items op de grond horen echte dropsprites te tonen, terwijl inventaris-/winkeliconen intact blijven.

**Benodigde invoer en startcontrole:** Huidige itemcatalogus van de veertien kaarten, eigen lokale item-SPR/ACTbron en bestaande iconen. Verifieer item-ID->bronmapping uit aanwezige brondata; geen koppeling op een gegokte zichtbare naam.

**Uitvoering:**

1. Inventariseer precies de items die in de huidige slice werkelijk kunnen droppen. Kies een benoemde set met potion, consumable, equipment en onbekend-/ontbrekend-artnegatief geval; geen volledige 20.964-spritesextractie.
2. Definieer een begrensde item-ID->grondart-index met stabiel grondanker. Versieer nieuwe metadata indien nodig en valideer elk record en bestandspad.
3. Converteer/stage alleen benodigde bronnen privé. Houd winkel-/inventarisiconen en hun LRU ongewijzigd; grondart krijgt eigen begrensde lifecycle.
4. Teken drops in de bestaande entiteitdiepte met juiste schaal/grondcontact en alle camerahoeken. Test speler/NPC/gebouw-/portaloverlap en overlappende meerdere drops.
5. Bij ontbrekende art blijft het bestaande 24x24-icoon zichtbaar; geen onzichtbare, onbereikbare of gewijzigde pickup-hitbox. Geen lootkansen, itemstats of despawnregels wijzigen.
6. Voer echte drop->pickup->inventarisproeven via bestaande game-API uit en stress veel verschillende IDs/reizen. Bewaar fouten, cache-/pakketgroei en volledige eindronde.

**Voorgestelde exclusieve bestanden bij daadwerkelijke claim:**

- tools/ro_item_art.py (nieuw)
- tools/test_ro_item_art.py (nieuw)
- tools/ro_convert.py (alleen benodigde spriteconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_ground_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art038.md (nieuw)
- playtest-results/2026-11-20-art038/ (alleen tekstbewijs)

**Verplichte controles:**

- Synthetische bekende/ontbrekende/ongeldige ID, anker/richting en corrupt metadata; Python normaal/-O.
- Vaste real-game drop/pickup-fixtures op drie kernkaarten, acht camerahoeken en overlapgevallen.
- Veel verschillende item-IDs en herhaalde kaartwissels; residentcache groeit niet onbeperkt en bestaande iconen blijven correct.
- GCC/Clang standaard/hostcheck/content/shops/UI/goldens, strikte ARM-build en relevante QEMU-tests.

**Acceptatie:** de vijf concrete criteria staan in de bijbehorende kaart. Niet-onderbouwde echte art, ontbrekende frames, verborgen testfouten of onbeperkte cachegroei blokkeren afronding. Apparaatacceptatie blijft afzonderlijk.

## 4. ART-039 — Headgear zichtbaar op de speler met correcte laagankers

Rond het headgeardeel van WP-B07 af: gedragen Hat/Cap/Helm moet op de speler te zien zijn, zonder een nieuw uitrustings- of savesysteem te bouwen.

**Benodigde invoer en startcontrole:** Bestaand equip_head, de geteste body-/headankers uit ART-037 en eigen geverifieerde headgear-SPR/ACT-/viewmapping. Alleen werkelijk in de slice equippable items meenemen.

**Uitvoering:**

1. Verifieer item-ID/view-ID/SPR/ACT-koppeling voor aanwezige pilotheadgear (Hat/Cap/Helm waar werkelijk beschikbaar). Rapporteer ontbrekende IDs expliciet, niet als willekeurig ander hoedje.
2. Definieer hoe .act-attachmentankers op de bestaande body/headactie aansluiten; bewijs camera-/actiegroepmapping met originele synthetische lagen en echte bronnen.
3. Stage benodigde varianten en teken de headgearlaag in dezelfde entitydraw als lichaam en hoofd. Bewaak vóór/achter-overlap en bestaande speler-/NPC-dithering.
4. Ververs/free de overlay bij equip/unequip, job, palette en kaartwissel; geen atlas voor alle mogelijke headgear tegelijk.
5. Gebruik dezelfde weergavekeuze in de preview. Geen nieuwe headgear-UI of geslacht/save-/equipmentregel toevoegen. Ontbrekende art valt terug op de bestaande bare-headweergave met verklaarde dekking.
6. Test equip/unequip/save/reload met de echte game-API, alle acht richtingen en ondersteunde bodyacties. Lever exacte beelden, grenzen en nieuwe bron-/assetidentiteit.

**Voorgestelde exclusieve bestanden bij daadwerkelijke claim:**

- tools/ro_player_art.py
- tools/test_ro_player_art.py
- tools/ro_convert.py (alleen attachment-/spriteconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_headgear_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art039.md (nieuw)
- playtest-results/2026-11-20-art039/ (alleen tekstbewijs)

**Verplichte controles:**

- Originele asymmetrische laag-/ankerfixtures; ontbrekende en afgekapt metadata; converter normaal/-O.
- Equip/unequip/save/reload voor pilotheadgear op Novice/Swordman/Knight, relevante acties en alle acht camera-aanzichten.
- Body/head/headgear-overlap en decor-dithering; ontbrekende art en cachewisselstress.
- GCC/Clang standaard/hostcheck/content/shops/UI/goldens, strikte ARM-build en relevante QEMU-regressies.

**Acceptatie:** de vijf concrete criteria staan in de bijbehorende kaart. Niet-onderbouwde echte art, ontbrekende frames, verborgen testfouten of onbeperkte cachegroei blokkeren afronding. Apparaatacceptatie blijft afzonderlijk.

## 5. QA-040 — Veertien-kaarten-eindronde en één herleidbare overdrachtskandidaat

Maak van de vijf rondes één sterk onderbouwde kandidaat, met echte dekking/risicos voor de andere AI in plaats van losse pakketclaims. Dit bouwt voort op QA-035, PKG-034 en VIS-033 en voert afgerond werk niet opnieuw als implementatie op.

**Benodigde invoer en startcontrole:** De daadwerkelijk geaccepteerde gezamenlijke main na QA-036/ART-037/038/039, complete privébron-/assetmanifesten en huidige SDK. Yoshi-resultaten van oude builds zijn referentie, geen bewijs voor deze nieuwe kandidaat.

**Uitvoering:**

1. Bevries bron/tree/compiler/assets/parameters voor één eindkandidaat. Controleer alle veertien maps op dekking, graph/spawns/NPC-/decor-/artverwijzingen en expliciete prefix/excludegevolgen. Geen nieuwe regio.
2. Maak minimaal één betekenisvol benoemd checkpoint per kaart × acht hoeken (minimaal112 frames), plus de vijf VIS-checkpoints en job/drop/headgear-overlapgevallen. Defaultspawnbeelden zonder zichtbaar doel zijn onvoldoende.
3. Onderscheid bedoelde buitenruimte, camerafout, ontbrekende bron en filterkeuze. Meld ontbrekende Izlude-/castlefamilies met model/kaart/reden; herstel binnen de bestaande slice pas na expliciete exacte bronbestandsreservering, niet alle families blind aanzetten.
4. Draai herhaalde heen/terugreizen, job/palette/equip/drop- en camerawissels; meet cold/warmloads, cachepieken, fouttellers en host-RSS. Lever alle pieken en oorspronkelijke mislukkingen, geen gunstig gemiddelde.
5. Voer de volledige passende GCC/Clang/hostcheck/content/shops/UI/golden/ARM/package/closure/Unicode-eindronde uit. Een productiewijziging na de freeze maakt relevant bewijs opnieuw nodig; tests draaien op de werkelijke geïntegreerde tree.
6. Maak één nieuwe lokale ZIP + gebonden kit, controleer bij elkaar horende binary/package/assets/checkpoint-/referentiehashes en documenteer rollback/losse appinstallatie. Toon wat sinds de oude Yoshi-build is gewijzigd.
7. Geef de andere AI stap-voor-stap fysieke controles, bewijsuploadregels en opengevallen. Publiceer de downloadbundel pas na een latere expliciete opdracht; nu alleen bron/plannen/testtekst pushen. Vul geen fysieke PASS in.

**Voorgestelde exclusieve bestanden bij daadwerkelijke claim:**

- tools/slice_acceptance.py (nieuw)
- tools/test_slice_acceptance.py (nieuw)
- tools/decor_view_matrix.py
- tools/test_decor_view_matrix.py
- engine/test_content.c
- engine/test_art_stress.c (nieuw)
- engine/render.c (alleen benodigde meet-/foutherstelhooks na claim)
- engine/render.h (idem)
- tools/playtest_kit.py (alleen nieuwe kandidaat-/referentiebinding)
- tools/test_playtest_kit.py
- build.sh (gerichte testintegratie)
- docs/worklog-qa040.md (nieuw)
- playtest-results/2026-11-20-qa040/ (alleen tekstbewijs)

**Verplichte controles:**

- Alle14 map-/verwijzings-/formatvalidaties; minimaal112 betekenisvolle kaart×yawcaptures, extra VIS-/artoverlapcases en herhaalbaarheid.
- GCC/Clang -Werror standaardsuites, directe hostcheck, echte content/shops/UI en alle acht originele synthetische goldens apart per compiler; tooling normaal/-O.
- SDKverify, strikte ARM-gamebuild, echte relevante QEMU-tests; pakketlibraryclosure, Unicode/byte-roundtrip en echte kitbinding met weigering bij gemixte kandidaat.
- Rotatie-/kaart-/artwisselstress met eigen fixtures; hostmetingen onderscheiden van device-FPS/totale peak-RAM. Device en hand-play blijven aparte gates.

**Acceptatie:** de vijf concrete criteria staan in de bijbehorende kaart. Niet-onderbouwde echte art, ontbrekende frames, verborgen testfouten of onbeperkte cachegroei blokkeren afronding. Apparaatacceptatie blijft afzonderlijk.

## Eindoverdracht na pakket vijf

De andere AI krijgt één heldere vergelijking oud -> nieuw, exacte kandidaat-/binary-/ZIP-/asset-/kitidentiteit, complete commandologs en bron/PRlinks. De downloadbundel blijft lokaal tot een latere uploadopdracht. Voor elk open punt: kaart-ID, concrete waarneming/fout, benodigde handeling, huidige eigenaar en volgende uitvoerder. Benoem visuele kwaliteitsrisicos, ontbrekende art/families en werkelijke hardwaremetingen apart.

Geen belofte dat hiermee heel Ragnarok af is: deze serie versterkt de bestaande veertien-kaartenslice, zichtbare uitrusting/klasserepresentatie en bewijsbasis. Werkelijke Miyoo-speelbaarheid, performance, audio en Yoshi's hand-play bepalen de fysieke eindacceptatie.
