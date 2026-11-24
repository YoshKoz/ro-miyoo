# VIS-033 — groot werkpakket cameragedraaide gebouwen en interieurs

## Opdracht, eigenaar en startpunt

Expliciete eigenaaropdracht: “Dan gaan wij dat doen. Maak een groot werkpakket voor jezelf zodat we lang bezig zijn.” Dit is één samenhangende Track B-taak met meerdere uitvoeringsdelen, geen vrijbrief voor andere roadmapfeatures. Doel is een onderbouwde verbetering, niet werk kunstmatig rekken.

- Eigenaar/integrator: `codex-vis033-20261120`.
- Basis-main: `4d9a5a1da3f732d01ca74cbbbff5c4befd469603`.
- Branch: `feat/vis033-camera-decor`.
- Eigen werkmap: `/home/g14-user1/vis033-camera-decor`.
- Zichtbare reservering en coördinatorbevestiging: [#92](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7036523838).
- Taakbron: [VIS-033-kaart](../../board/cards/VIS-033-host-closeout.md); BOARD is gegenereerd. Dit document is de uitwerking van dezelfde kaart, geen tweede onafhankelijke takenlijst.
- Herlees actuele main SAMENWERKING en #92 bij hervatten en vóór publicatie. Geen actieve overlappende claim/open PR gevonden bij de start.

## Resultaat dat we willen opleveren

Grote gebouwen, decor en relevante binnenmuren moeten bij 0,45,90,135,180,225,270,315 graden op hun juiste grondplek blijven staan en een passende aanblik hebben. Speler/NPC/portal mogen niet door verkeerde ankers of dieptesortering verdwijnen. De implementatie moet passen bij pure C99/software-rendering, 640×480 RGB565 en de bestaande Miyoo-limieten.

Een enkel zuidaanzicht als vrij naar de camera gericht plaatje is onvoldoende voor een asymmetrisch gebouw. De richtingafhankelijke representatie wordt pas definitief gekozen na de pilot en budgetanalyse. Acht vooraf gerenderde aanzichten zijn een kandidaat, geen al bewezen oplossing; vlakke gronddecoratie en geschikte ronde modellen hoeven geen acht kopieën te krijgen. Een volledige 3D-engine/OpenGL-port valt buiten deze taak.

## Actuele uitvoeringsstand — PR107

Hostimplementatie en gecontroleerde eigen kandidaat gereed. Zie [besluit](vis033-decision.md) en [volledig bewijs](../../playtest-results/2026-11-20-vis033/implementation/RESULTS.md). Vijf gerichte checkpoints×acht hoeken, 40/40 legacyframes gelijk; veertien kaarten/9202 verwezen PNGs; GCC/Clang/core/content/shops/UI/goldens; 540 ARMchecks, package en echte kitbinding. Deel I/apparaatacceptatie blijft open, kaart BLOCKED. Nieuwe uitgebreide downloadupload wacht op aparte expliciete toestemming na automatische afwijzing; oude kandidaat blijft apart.

## Wat bij de start daadwerkelijk is uitgevoerd

Broninventaris van alle **14** manifesten: **274 verschillende modelbestanden**, alle verwezen bronmodellen/textures/mapbestanden aanwezig, nul ontbrekende verwijzingen. De bestaande RSM-parser kan de geïnventariseerde modelverwijzingen inlezen. Dit bewijst beschikbaarheid en parseerbaarheid, geen perfecte visuele interpretatie/alle texture-resolutie.

Huidige drie kernkaarten:

| Kaart | Bronmodelnamen | RSW-instanties | Huidige decor-types / instanties |
|---|---:|---:|---:|
| prontera | 63 | 1304 | 249 / 1302 |
| prt_fild08 | 23 | 570 | 67 / 577 |
| prt_in | 85 | 528 | 284 / 637 |

Een echte native hostbuild met -Werror en **24 defaultspawnbeelden** (3 kaarten×8 hoeken, tick0, dummy SDL) zijn uitgevoerd. Alle captures slagen. Originele frames/broninventaris blijven privé; gehashte samenvatting en uitvoerbewijs staan in het eigen dossier.

**Dit is nog geen visuele PASS:** de centrale Prontera-startplek toont niet elk groot gebouw. De generieke interieurspawn zit bij een kamerrand en toont ook legitieme leegte buiten de vloer. Die zwartheid mag niet zonder onderzoek als ontbrekende muur worden bestempeld. Benoemde probleemlocaties en A/B-doelen worden in deel B toegevoegd. Oude beelden zijn geen bewijs van een fix.

## Uitvoering in negen inhoudelijke delen

### A — bronbasis en probleemcatalogus

**Status: inventaris en vijf concrete probleem-/negatieve controlelocaties uitgevoerd; geen volledige visuele catalogus van alle 14 kaarten geclaimd.**

1. Hash bronmanifesten, RSW/GND/GAT, gebruikte modellen/textures en bestaande RDE3-output privé; leg bronsha vast.
2. Per kaart: bestaande type-/plaatsingsaantallen, prefix-/exclude-redenen, unsupported modellen, ontbrekende textures en begrensde uitzonderingen.
3. Scheid verkeerde camera-aanblik, anker/hoogte/voetafdruk, dieptesortering, weggefilterd model en bedoelde buitenruimte. Geen brede “zwarte vlakken”-reparatie.
4. Kies concrete asymmetrische buitenmodellen, lange muren, één interieurhoek en negatieve controles (ronde boom/vlakke bloemen).

**Acceptatie:** herhaalbare inventaris en benoemde probleemgevallen met exact model/kaart/coördinaat, huidige uitkomst en verwacht gedrag. Niet alle huidige filters automatisch verwijderen.

### B — vaste nulmeting en controleerbare beeldmatrix

**Status: 24 oorspronkelijke captures plus 40 benoemde vóór-/40 na-/40 legacycontrolebeelden gereed; contactbladen van de gerichte gevallen beoordeeld.**

1. Maak veilige wegwerpfixtures/checkpoints bij gebouwen, een deuropening en binnenmuren. Geen persoonlijke save gebruiken of bewerken; waar nodig via echte game-API.
2. Minimaal drie kernkaarten×acht hoeken, aangevuld met de benoemde probleemlocaties; gelijk source/assets/font/positie/ticks/seed per A/B-paar.
3. Bewaar oorspronkelijke volledige frames, stderr/stdout, argv/cwd/omgeving, exit/tijden en hashes. Maak privé een contactblad en verschilbeelden; geen selectie die mislukkingen verbergt.
4. Onderscheid screenshotgedrag van realtimefade, hostmetingen van apparaatmetingen en bedoeld zwart buiten de kaart van ontbrekende geometrie.

**Acceptatie:** een tweede uitvoerder kan de matrix herhalen; er is werkelijk een zichtbaar probleemmodel in de relevante cases. Een ontbrekende case/frame is FAIL/NOT RUN, nooit stil PASS.

### C — representatiekeuze en begroting vóór implementatie

**Status: besluit en gemeten viermodellenpilot gereed; zie vis033-decision.md.**

1. Vergelijk richtingafhankelijke sprites met begrensde vlak-/muurrepresentaties en selectieve varianten. Gebruik originele asymmetrische synthetische geometrie én de eigen echte modellen.
2. Bereken PNG/diskkosten, grootste bitmap/anker, resident RGB565-bytes, metadata, zichtbare set, rotatiebelasting en cold/warm-cachegedrag.
3. Houd basis-types en aanzichten gescheiden waar dat type-explosie voorkomt. Geen blinde verhoging van 1024 naar 8192 types of de 6MiB-cache-instelling.
4. Controleer hoe de huidige cache zichtbaar decor boven het zachte budget toestaat; dat bestaande gedrag is **geen hard bewezen RAM-limiet**.
5. Bepaal behandeling van vlakke gronddecoratie, round-prefixmodellen, GND-wanden, niet-uniform/mirrored scale en hoge/oversized gebouwen.

**Acceptatie:** besluit in docs/vis033-decision.md met alternatieven, berekende grenzen, fallback en expliciete risico's. Alleen na deze keuze converter/renderercontract vastleggen. Host-RSS/berekening bewijst geen <48MiB op Miyoo.

### D — converter en deterministische aanzichtgeneratie

**Status: converter geïmplementeerd; tien synthetische tests normaal/-O; alle 14 kaarten geconverteerd.**

1. Implementeer de gekozen viewgeneratie in tools/ro_decor.py met expliciet cameracontract. Een view moet om hetzelfde wereldanker draaien; geen onbedoelde nieuwe recentering.
2. Behoud correcte RSM-node/parent/offsetmatrix/restpose en RSW-rotatie/scale/lift; voorkom spiegel- of 45°-richtingfouten.
3. Leg dimensies/ankers/schaal per aanzicht consistent vast. Een andere bitmapbegrenzing mag de wereldgrootte of grondplek niet veranderen.
4. Zet vlakke modellen éénmaal op het grondvlak; geen dubbele rotatie. Alleen geschikte modellen delen een aanzicht.
5. Rapporteer iedere skip en dekking; output is nieuw/privé en overschrijft geen huidige testassets. Geen volledig clientarchief opnieuw downloaden.

**Acceptatie:** synthetische as-/anker-/transformatieproeven en reproduceerbare geselecteerde echte modellen; camera0/legacygedrag waar beloofd behouden; alle gewijzigde bestanden/bytes verklaard.

### E — versiegebonden decorformaat en veilige loader

**Status: RDE4 geïmplementeerd en gevalideerd, RDE3 behouden; malformed-/truncatie-/wrap-/ankertests native en ARM.**

1. Houd bestaande RDE3-bestanden ondersteund; voer een nieuwe magic/version in voor onverenigbare viewmetadata. Geen ongeversioneerde betekeniswijziging.
2. Valideer aantallen, viewindex, afmetingen/ankers, flags, exacte lengtes, finite posities, schalen/lift en index-/allocatie-overflow.
3. Lees/serialiseer expliciet little-endian; test misvormde en afgekapt input op native én ARM.
4. Definieer een zichtbare, veilige fallback of expliciete weigering voor ontbrekende viewdata. Onleesbare nieuwe assets mogen niet ongemerkt als geslaagde volledige content gelden.
5. Geen saveformaat/job-/combatwijziging voor dit decorprobleem.

**Acceptatie:** positieve RDE3/nieuwe-formatfixtures en negatieve grens-/corruptietests. Oud Yoshi-pakket wordt niet met nieuwe metadata gemengd.

### F — renderer, camera, ankers en begrensde cache

**Status: geïmplementeerd; 784 cachechecks en 120 echte rotatiestanden met warme tweede frame, geen extra PNG-loads; apparaat-RAM/FPS nog NOT RUN.**

1. Selecteer het juiste aanzicht voor alle acht cam.yaw-waarden, inclusief wrap 7→0 en beide draairichtingen.
2. Gebruik dezelfde view voor textuur, screenbounds, voetanker, lift, schaal, zichtbaarheid, dithering en diepte. Geen viewafhankelijke verschuiving van het wereldanker.
3. Controleer speler/NPC-occlusie en portaldiepte met echte zichtbare pixels; geen rechthoek die alles transparant maakt.
4. Houd caches begrensd, laat herhaald draaien/reizen niet onbegrensd groeien en maak LRU-/oversized-/ontbrekende-viewgedrag toetsbaar. Geen allocatie voor ieder normaal frame; allocaties uitsluitend bij daadwerkelijk laden/vervangen van assets of kaartdata.
5. Leg koude/warme loads en berekende resident bytes vast. Respecteer bestaande doelgrenzen; niet compenseren met nieuwe GPU-/SDK-/modelinstellingen.

**Acceptatie:** originele assetvrije C-regressies, cache-/reload-/missing-filefoutpaden, stabiele ankers en geen bestaande RGB565/portal/NPC-regressie. Hardwarebudget blijft pas bewezen na deviceproef.

### G — interieurs, filterbeleid en volledige bestaande slice

**Status: 14 kaarten technisch geconverteerd/gevalideerd; historische filters behouden. Volledige visuele beoordeling van alle kaarten en eventuele filteruitbreiding niet geclaimd.**

1. Onderzoek prt_in-muren en gnd-wallruns bij alle hoeken, inclusief voor-/achterzijde, kamergrens en deur. Leg bedoelde buitenruimte vast als negatieve controle.
2. Herstel alleen onderbouwde ontbrekende modelgroepen. Izlude/kerk/kasteel krijgen een expliciet dekkingsrapport; niet onbeperkt alle families inschakelen.
3. Controleer de 14 bestaande kaarten op parser-/stagingcompatibiliteit en bekende contentcounts. Een geoptimaliseerde pilot van drie kaarten is geen claim dat alle 14 visueel correct zijn.
4. Maak kandidaat-assets volledig in een nieuwe private map; hashes en aantallen vóór/na. Bronassets en Yoshi's bestaande artefact blijven onveranderd.

**Acceptatie:** gecontroleerde filterwijzigingen, coverage per kaart en geen verzwegen ontbrekende bron-/viewdata. Geen uitbreiding naar een tweede regio of andere class/drop-art in deze taak.

### H — brede eindronde, doelbuild en aparte kandidaat

**Status: native/ARM/package/kit-eindronde gereed; 20 commandogroepen met expliciete raw-golden-exit2, aanvullende kitbinding PASS.**

- Converter-/matrix-/fouttests normaal en -O; bestaande regressies passend herhalen.
- GCC en Clang -Werror standaardtests, directe hostcheck, echte content/shops/UI, afzonderlijk alle acht oorspronkelijke synthetische goldens per compiler. Geen blinde baselineupdates; extra synthetische cases gebruiken oorspronkelijke eigen testbeelden.
- SDKverify, strikte ARM-gamebuild, relevante echte ARM-coretests via QEMU. SIMD-/layoutproblemen niet als toolruis wegzetten.
- Eigen private package, UTF-8/byte-/libraryclosurecontrole, source/tree/version en binary/ZIP/assetmanifest. Werkelijke kitbinding en nieuwe nul ingevulde fysieke resultaten.
- Herhaal probleemgerichte A/B-matrix en rotatie/reloadstress; registreer pieken en fouten, geen gunstige gemiddelden ter vervanging.

**Acceptatie:** één herleidbare kandidaat met volledige ruwe uitvoer/exitcodes. Productiewijzigingen pas publiceren na zelfreview en herlezing actuele main/claims. Bronwijziging na bewijs vereist relevante hercontrole.

### I — review, hardwareoverdracht en echte afsluiting

**Status: bronreview/PR107 en overdracht; fysiek bewijs NOT RUN, nieuwe uitgebreide upload wacht op toestemming.**

1. Integreer per afgerond samenhangend deel met duidelijke eigen PR-scope; behoud één actieve claim en schrijf gedeelde docs alleen als integrator.
2. Geef Yoshi/device-AI een **nieuwe benoemde kandidaat**, verwachte visuele verschillen en precieze hertestgevallen. Het bestaande 4d9a5a1d-pakket blijft geldig voor zijn eigen oude ronde.
3. Apparaat-AI meet drie kaarten×acht hoeken, koude/warmloads, FPS/framekosten en werkelijk peak RSS/HWM; Yoshi bevestigt beeld, zichtbaarheid, input en audio waar nodig.
4. Werkkaart onderscheidt hostvoortgang en deviceacceptatie. Geen volledige Done of <48MiB-/FPS-claim zonder het eigen fysieke/apparaatbewijs. Zo nodig hostdeel gemerged met expliciet resterend hardwareblok.
5. Bewaar oude data/format/kandidaat voor vergelijking en rollback; geen force/reset/clean op bestaande workspaces of saves. Bij defect nieuwe issue/reproductie/claim, oorspronkelijke FAIL blijft bestaan.

**Acceptatie:** reviewed bron en bewijs, duidelijk overgedragen open punten en uiteindelijke onderbouwde eigenaaracceptatie. GitHub Actions-budget blijft apart; geen ontbrekende CI als PASS presenteren.

## Bestandsgrenzen en samenwerking

Exclusief voor dit ene pakket (niet automatisch allemaal wijzigen):

- tools/ro_decor.py, tools/test_decor.py, tools/ro_assets.sh;
- nieuw tools/decor_view_matrix.py, tools/test_decor_view_matrix.py;
- engine/assets.c, engine/assets.h, engine/render.c, engine/render.h;
- engine/test_regress.c, engine/test_content.c, engine/test_ui.c, nieuw engine/test_decor_views.c;
- build.sh alleen voor gerichte testintegratie; SDK/ZIP-oplossing niet opnieuw verbouwen;
- docs/VIS-033-WERKPAKKET.md, nieuw docs/vis033-decision.md, docs/worklog-vis033.md;
- docs/workpackages-plan.md alleen WP-B09/VIS-033, plus integrator-owned SAMENWERKING, OPENSTAAND, progress, BUILD, TODO, CHANGELOG;
- eigen kaart, gegenereerd BOARD en eigen playtest-results/2026-11-20-vis033/ tekstbewijs.

Nieuwe noodzakelijke bestandsnaam vóór bewerking zichtbaar bijreserveren; geen wildcard voor andere code. **Buiten scope:** core/jobs/save/balans, tweede regio, class/headgear/drop-implementatie, AI-config, SDKinstallatie, persoonlijke saves, originele Windows-/primaire WSLrepo, device/SSH/deployment. Geen nieuwe dependencies zonder geldige autorisatie.

Yoshi's AI mag ondertussen uitsluitend eigen geclaimde device-/fysiek bewijs doen met zijn bestaande pakket; niet dezelfde renderer/converter/kaart/shared docs schrijven. Hetzelfde bestand betekent overleg/overdracht, niet “ander onderwerp dus vrij”. Eén integrator verwerkt voorstellen voor gedeelde changelog/BOARD achter elkaar.

## Vaste uitvoeringslus en stopcriteria

Per deel: relevante actuele instructies lezen -> eigen scope checken -> kleine hypothese en reproduceerbaar falend geval -> minimale implementatie -> doeltests -> passende native/ARM-regressies -> diff/privacycheck -> eigen log/kaart/status -> volgende open stap. Geen nieuwe toestemming voor iedere normale gereserveerde stap vragen. Geen lege drukte of ongerelateerde roadmapuitbreiding.

Bij ontbrekende input: preciseer model/texture/kaart en invloed, ga door met onafhankelijke originele synthetische tests. Bij botsende claim: alleen betrokken bestanden pauzeren en overdracht vastleggen. Bij integriteits-/testfout: niet doorpubliceren als PASS; behoud ruwe fout en herstel de oorzaak. Bij nieuwe main: eerst verschil/instructies beoordelen, geen blind pull/reset in een vuile checkout.

## Eerstvolgende concrete handeling

Rond bronreview/PR107 af en geef de benoemde nieuwe kandidaat aan de afzonderlijk geclaimde device-AI zodra de uitgebreide private upload is toegestaan. Meet alle vijf checkpoints×acht hoeken, rotatie/reload en echte apparaat-RAM/framekosten; Yoshi bevestigt zichtbaarheid en kwaliteit. Behoud het oudere fysieke pakket en zijn resultaten apart. De hostfix maakt VIS-033 niet automatisch Done.
