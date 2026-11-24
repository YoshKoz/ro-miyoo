# Yoshi + AI: één controleerbare fysieke playtest

Dit is de uitvoerhandleiding. Begin **iedere keer op actuele main bij [SAMENWERKING.md](SAMENWERKING.md)**, daarna AGENTS.md, OPENSTAAND.md en de betrokken kaarten. Gebruik geen oude chat als taakbron. De AI begeleidt, verzamelt en analyseert; **Yoshi bedient en observeert de echte Miyoo**. Vraag hem één korte opdracht tegelijk, noteer zijn antwoord en tijdstip, en vraag door bij onduidelijkheid. Geen ontbrekende waarneming invullen of screenshot/SSH-invoer als fysieke knopdruk presenteren.

## Wie doet wat, zonder overlap?

| Werk | Eigenaar en grens |
|---|---|
| QA-035 voorbereiding | Codex bouwt/test de hostkit; geen game-runtime gewijzigd. Lees de kaart voor actuele review/Done-status. |
| PKG-034 actuele ARM-package | AI op de **bestaande gepinde SDK-host**, na zichtbare reservering in #92. Alleen bouwen/bewijs; fixes vragen een eigen claim. |
| QA-001 shops, QA-002/ENG-012 camera/geheugen, QA-003 beelden | Eén aangewezen apparaat-AI volgens device-harness-hardening.md, met benoemde package en executor-session. Niet gelijktijdig met Yoshi's hand-play. |
| DEV-004/005/006 en P01–P06 | Yoshi doet hand-play; zijn AI begeleidt en maakt een resultaten-PR. Geen automatische Done of milestone-sluiting. |
| Fouten herstellen | Andere branch, één concrete eigenaar/bestandslijst. Nieuwe binary = nieuw dossier; oude FAIL behouden. |
| Gedeelde instructies/changelog/BOARD | Alleen de benoemde integrator; de uitvoerder levert een voorstel in eigen kaart/PR. |

**Labels:** M01–M06 uit oudere handleidingen worden nu consequent P01–P06 genoemd. De oudere DEV-005-kaart noemt save/reload “M04”; dat is **P05**, niet de winkeltest P04. Taak-ID's blijven hetzelfde; pas oude bewijsbestanden niet achteraf aan.

## 1. Bouw- en privacyvoorwaarde

Er is een hostgeteste bronbasis, maar in de huidige Codex-WSL ontbreekt de effectieve Miyoo-compiler/sysroot/SDL. Dus hier geen nieuwe ARM-ZIP, geen apparaat-PASS en geen release. Volg PKG-034 op de bestaande SDK-host; download/herinstalleer niet automatisch. Geen oude `3caeda0`-binary als huidige kandidaat gebruiken. Oude uitslagen blijven alleen historisch bewijs.

- Gebruik een eigen **schone** checkout van de gekozen volledige commit; werk niet in Yoshi's vuile primaire repository. Noteer bron/tree, compiler, bestaande SDK-pins, SDL/backend, ELF-attributen/interpreter/NEEDED en library closure, commando's, tijden, exitcodes en complete uitvoer.
- Bouw `arm` en `package` volgens BUILD.md met `RO_VERSION` exact de volledige broncommit. Geen `all` met impliciete extra stappen. Stage in een nieuwe buildmap met geverifieerde eigen assets; geen stale overschrijvingen in een bestaande kit.
- Houd de private ZIP, assets, routegeometrie en alle saves buiten Git. Verifieer werkelijke assets/fallbacks; een geslaagde DB-load bewijst geen goede sprites/audio. Ken de open VIS-033/class-/drop-art-backlog vóór het testen.
- Maak een **aparte lege test-appmap op de SD** met de benoemde package. Controleer vooraf dat die map nieuw is en geen persoonlijke saves bevat. Behoud launcher, libs en config bytegelijk. Laat Yoshi weten welke test-app hij opent. Verwijder of herstel geen save in de gewone app. Geen apparaatkopie/SSH zolang de aangewezen apparaatfase niet is hervat en toestemming ontbreekt.
- Maak uitsluitend gecontroleerde kopieën naar die nieuwe testomgeving; controleer SHA-256 voor/na. De kit deployt niets en wijzigt geen appbestand.

## 2. Private kit voorbereiden (op een Linux-host)

Onderstaande variabelen zijn door de uitvoerende AI te vullen **absolute paden**, geen direct uitvoerbare placeholders. KIT en EXPORT zijn nieuwe directories buiten de repository. Gebruik bestaande dependencies; deze kit vereist alleen Python-standaardbibliotheek en de bestaande C-compiler.

```sh
REPO=/absolute/path/to/clean/ro-miyoo
ASSETS="$REPO/assets"
KIT=/absolute/private/path/to/NEW-candidate-kit
cd "$REPO"
bash build.sh playtest-fixtures
python3 tools/playtest_kit.py init --repo "$REPO" --assets "$ASSETS" \
  --helper "$REPO/build/playtest_fixture" --out "$KIT"
```

`init` weigert een vuile bron en bestaande uitvoermap. Mislukt een stap, behoud de gedeeltelijke kit als diagnostiek; herstel de oorzaak en gebruik een nieuwe map. Alle tests beginnen NOT RUN, eigenaaracceptatie PENDING. Een DRAFT-kit mag nog niet aan Yoshi als gebruiksklaar worden gepresenteerd.

| Wegwerpsave | Doel / beperking |
|---|---|
| geen save (`new-character`) | Echte karakterkeuze/aanmaak vanaf slot 0 testen; **fresh.dat vervangt die UI-test niet**. |
| fresh.dat | Deterministische verse gamewereld op de echte startplek; normale voortgang apart testen. |
| shop-ready.dat | Gewonde Novice naast de echte Tool Dealer, 10.000 zeny, lege inventaris, 40 vrije punten. Dit is testvoortgang. |
| novice-job10.dat | Novice met jobniveau 10; eerste baanwissel fysiek bevestigen én annuleren. Base 60 is bewust versneld. |
| swordman-job40.dat | Via echte job-API gemaakte Swordman op jobniveau 40; tweede baanwissel testen. |
| knight.dat | Via echte job-API gemaakte Knight, Katana uitgerust, Bash niveau 10, middelen voor combat. |
| truncated.dat | Bewust afgekapt exemplaar van de gecontroleerde fresh-fixture; alleen in een **aparte nieuwe test-app**. Nooit een persoonlijke save afkappen. |

Elke geldige fixture wordt vóór en na save/load vergeleken. `fixtures.json` bevat feitelijke stats, prijzen, STR-kosten en Bash-SP. Gevorderde fixtures bewijzen geen normaal verdiende levels of volledige balans. De helper gebruikt echte core/load/save/job/equip-API's, geen handgeschreven saveformaat. Een weigering wegens ontbrekende echte DB/kaart/equipment is BLOCKED, geen fallback-PASS.

`ROUTE.md`, `routes.json` en `private-route-*.svg` geven de heen/terugroute: Prontera → veld → Prontera → juiste Tool Dealer → Prontera. SVG's zijn **schematische routes, geen spelbeelden**. Coördinaten zijn enginecellen (x oost, y zuid); RA-y = hoogte−1−engine-y. De planner gebruikt de echte spelersbotsingscontrole, vermijdt andere warpzones en kiest bereikbare triggercellen; het nominale poortcentrum kan geblokkeerd zijn. Loop niet op vaste seconden. Bij afwijkend fysiek gedrag stoppen/noteren, niet blind doorgaan.

## 3. De echte ARM-package binden

De kit maakt `build-record.template.json` met de echte bron/tree/assetidentiteit. Maak daarvan privé een nieuwe `build-record.json` en vul de lege meetvelden werkelijk in op de SDK-host; `bind` weigert lege waarden:

```json
{
  "commit": "FULL_SOURCE_COMMIT",
  "tree": "FULL_SOURCE_TREE",
  "clean": true,
  "asset_inventory_sha256": "VALUE_FROM_KIT_JSON",
  "ro_version": "FULL_SOURCE_COMMIT",
  "compiler": "exact compiler/version/flags",
  "sdk_pins": "pin file reference + effective SDK/sysroot/SDL identity",
  "commands": "exact command/cwd/environment/times/exits + raw build log references",
  "readelf": "ARMv7 attributes, hard-float ABI, interpreter and NEEDED + raw evidence references",
  "library_closure": "actual closure check result + raw log reference"
}
```

```sh
python3 tools/playtest_kit.py bind --kit "$KIT" --binary "$REPO/build/ro_miyoo" \
  --package "$REPO/build/ROMiyoo-playtest.zip" --build-record /private/build-record.json
```

Het tool controleert ELF32/ARM/hard-float-markering, source/tree/stempel, ZIP-binary en alle assets, launcher/libs/config. **Dat bewijst geen ARMv7-instructies, library-compatibiliteit of bronherkomst**; review het echte build/readelf/closure-bewijs. Voeg die kleine ruwe tekstlogs via de afzonderlijke PKG-034-bewijs-PR toe. Bind nooit een hostbinary of een verzonnen receipt. ZIP en assets blijven privé. De geïnstalleerde test-app moet exact bij de binding passen, inclusief libs/launcher. Verander de testconfig niet stilzwijgend.

## 4. Per start één sessie: eerst registreren, dan Yoshi laten spelen

De AI vult APP met de gemounte/gesynchroniseerde **nieuwe test-app**, niet de normale app. Bij kopie naar de PC moet de AI bron/destination SHA controleren; noteer hoe begin/capture bij hetzelfde device horen. Bij voorkeur SD na nette afsluiting lezen. Geen persoonsnamen/mountpaden/secrets publiceren.

```sh
python3 tools/playtest_kit.py begin --kit "$KIT" --app "$APP" \
  --session yoshi-01 --fixture new-character
# Yoshi start via Onion, speelt de afgesproken fase en sluit met SELECT af.
python3 tools/playtest_kit.py capture --kit "$KIT" --session yoshi-01 --save save.dat
```

`begin` is read-only voor de app. Het legt de oude logidentiteit en apphashes vast. Voor een fixture moet de reeds gecontroleerd geplaatste save exact matchen; andere slots/tmp/bad saves worden geweigerd. `resume` accepteert alleen een save uit een eerder vastgelegde wegwerpsessie. `begin` kopieert geen fixture en schrijft geen save. Gebruik voor iedere fixture een nieuwe test-app; overschrijf geen bestaande save om te wisselen.

`capture` schrijft alleen nieuwe kitbestanden, kopieert **ongewijzigde ruwe** log/trace en expliciet opgegeven save, en vergelijkt SHA vóór/na. Ook foutlogs blijven behouden. Bij waarschuwing: geen succesclaim; oorzaak/FAIL registreren, nieuwe sessie voor een herhaling. Een gedeeltelijke capture blijft staan, geen automatische cleanup. De validator bekijkt ook niet-aangehaalde captures: een mislukte sessie kan niet worden verstopt door alleen een latere PASS te citeren. Bewaar bij een nieuwe kandidaat of formele hertest ook het oude foutdossier en verwijs ernaar. Bevestig eerst dat het spel echt is afgesloten; kopieer vóór iedere volgende start. De launcher bewaart oplopend genummerde logs/traces; er is **geen actuele limiet van drie**. Vertrouw niet op rotatie als vervanging voor capture.

De AI houdt tijdens elke fase een tabel bij: sessie, begin/eindseconden, exacte opdracht aan Yoshi, zijn waarneming, kaart/plek, gebruikte fixture, defecttijdstip. Tijd begint bij gamestart; koppel aan de ruwe perf/prof-vensters. Niets “PASS” maken omdat het commando exit 0 gaf.

## 5. Yoshi begeleiden — eerst basis, dan verdieping

Gebruik [de korte kaart](../packaging/PLAYTEST.md) en [de acceptatiecriteria](physical-closeout.md). Begin met **één** instructie, bijvoorbeeld: “Loop nu omhoog en terug. Reageert het meteen en blijft de speler zichtbaar?” Noteer het antwoord, geef pas daarna de volgende opdracht. Vraag geen identieke al bewezen luistertest opnieuw; nieuwe ontbrekende audio/Onionwaarnemingen wel precies vastleggen.

Basisronde circa 15–20 minuten, exclusief verzamelen/herstarts:

| ID | Opdracht | Vastleggen |
|---|---|---|
| P01 | Karakter maken; vier richtingen, A vasthouden, X, B, L/R, START/MENU en SELECT in geschikte situatie. | Effect per knop, echte/fallback sprites, HUD, oriëntatie, inputvertraging; Yoshi's bevestiging. |
| P02 | Volg de berekende route heen/terug, controleer muren, decor en deur. | Kaart/cellen/tracevolgorde, werkelijk gehoorde muziekwissels, speler/NPC zichtbaar voor/achter decor, eventuele warp-bounce. |
| P03 | Met Knight in veld **150 seconden** actief lopen/vechten, meerdere monsters zichtbaar, Bash, loot, dichte bomen. | Begin/eind, werkelijk zichtbare aantallen, haperingtijden, hit/Bash/death-audio indien nog onbewezen; originele perf én prof. 150 s geeft ruimte voor warm-up + ≥120 s meetvensters; geen menu/idle als combat tellen. |
| P04 | Shop-fixture: koop 2, drink 1 terwijl gewond, verkoop 1; verhoog STR één keer. | Vóór/na **iedere** actie zeny, item-ID/aantal, HP/maxHP, stats/vrije punten, werkelijke prijs/kosten. Menu/pauze en per ongeluk activeren testen. Regen/loopbeweging/andere acties verstoren de controle: benoemen en herhalen. |
| P05 | Save+SELECT, Onion terug; herstart, vergelijk direct **zonder lopen**; sluit weer af. | Exact map/positie, base/job/EXP, geld, inventaris/storage, 6 stats/punten, equipment/refine/cards/paletten/respawn; HP/SP apart. Geen afwijking wegredeneren. |
| P06 | Na reload opnieuw lopen/vechten/menu/SELECT. Maak totaal minstens **5 afzonderlijke start/exitcycli**. | Per cyclus ruwe log/trace + fysieke terugkeer naar Onion/foutmodus; audiorenewal alleen waar niet eerder gedekt. |

Verdieping: registreer ieder geval apart als PASS/FAIL/BLOCKED/NOT RUN; dit is **geen automatische sluiting** van andere kaarten:

| Geval | Voorwaarde / fysieke controle |
|---|---|
| V01 karakterkeuze | Nieuwe slot 0, bestaande slot, annuleren; geen dubbel ingevoerde knop of verkeerde preview. Slots alleen in eigen wegwerp-app. |
| V02 eerste/ tweede job | novice-job10 / swordman-job40: echte changer vinden, aanbod annuleren (niets verandert), accepteren (juiste job/reset joblevel, stats/HP/SP), save/reload. Ontbrekende changer/brondata = BLOCKED + precieze naam/plek. |
| V03 equipment | Knight: Katana zichtbaar in Status; via Items uitdoen/aandoen, voor/na ATK/equipment en slotinhoud, save/reload; ontbrekende class/weapon-art expliciet als fallback noteren. |
| V04 opslag/respawn | Echte Kafra: item heen/terug, exacte aantallen/geld, savepoint en heal. Dood/respawn alleen wegwerpspeler, controleer plek/voortgang/inventaris. |
| V05 weigeringen | Onvoldoende zeny / volle inventaris / onvoldoende statpunten: geen halve transactie, duplicatie of verlies. Bereid elk geval met een afzonderlijk toegestane fixture/API-route; ontbrekende fixture = NOT RUN, geen savebytes editen. |
| V06 slecht savebestand | Alleen truncated-fixture in een aparte nieuwe app: fallback/waarschuwing/quarantaine, origineel hash en alle nieuwe bad/tmp-bestanden privé bewaren. Geen persoonlijke save herstellen/weggooien; eventuele crash afzonderlijk dossier. Start dit geval met `begin --fixture truncated.dat`; capture na exit ook de nieuwe save. De kit bewaart de na-exit-hashes van bad/tmp/slots, maar hun bytes blijven op het apparaat/privé. Verwachte loadweigering is alleen voor dit benoemde foutgeval toegestaan; een crash/ongeldige exit blijft FAIL. De ro_load-helperweigering is slechts hostbewijs. |
| V07 overige services/skills | Alleen werkelijk aanwezige NPC's/gear/materialen: refinement/cards/ailments/storage/flee/andere jobs. Per mechaniek voorwaarde/verwachting bepalen uit huidige code/tests; zonder die kennis BLOCKED, niet ter plekke waarden verzinnen. |
| V08 kaartgrenzen | 14 kaarten, alle gekoppelde uitgangen, kerk/kasteel/Izlude; actuele route-assets vereist. Nieuw veld/mobs/audio/art versus placeholders apart. Basisronde met drie kaarten bewijst niet alle 14. |
| V09 camera | **3 kaarten × 8 hoeken = 24 gevallen** via bestaande aangewezen executor; juiste hash, ≥60 s actief na warm-up, originele perf/prof, fps/HWM/framekosten. Volg QA-002/ENG-012; niet uit basisronde afleiden. |
| V10 duurtest | 10 minuten echte gevarieerde reis/combat/menu, geheugenverloop na warm-up, stabiele audio; geen idle als drukke combat aanmerken. Apps/Onion terug en opnieuw starten. |

Als de game vastloopt, zwart blijft of save wordt geweigerd: tijd/handeling/plek noteren en rauwe fout bewaren. Geen killall of blinde herstarts. Gebruik de bestaande begrensde device-preflightprocedure; een ontbrekende backend niet met 24 camera-opstarts proberen te diagnosticeren.

## 6. Getallen en snapshots zonder projectwijziging

Maak na gecontroleerde acties een save via SELECT en capture; zo nodig één actie per sessie. Dat levert exacte checkpointbestanden zonder runtimepatch. Bij gebruik van potion **vóór** extra regen meten; de readback bij exit kan het onderscheid niet bewijzen. Bevestig de actie met Yoshi en de trace, en rapporteer timingambiguïteit.

```sh
mkdir "$KIT/states"
python3 tools/playtest_kit.py snapshot --kit "$KIT" --helper "$REPO/build/playtest_fixture" \
  --assets "$ASSETS" --save "$KIT/fixtures/shop-ready.dat" --out "$KIT/states/shop-before.json"
# Voor de volgende snapshot: de daadwerkelijk gecapturede save gebruiken.
python3 tools/playtest_kit.py snapshot --kit "$KIT" --helper "$REPO/build/playtest_fixture" \
  --assets "$ASSETS" --save "$KIT/sessions/yoshi-shop-buy/raw/save.dat" --out "$KIT/states/shop-buy.json"
python3 tools/playtest_kit.py compare --action buy2 --before "$KIT/states/shop-before.json" \
  --after "$KIT/states/shop-buy.json" --out "$KIT/buy2-comparison.json"
```

Andere acties: `use1`, `sell1`, `str1`, `reload`. De inspector moet exact dezelfde helper/assetidentiteit gebruiken. Alleen bekende fixtures/gecapturede wegwerpsaves mogen als bron. Ruwe saves blijven privé. Comparisons controleren numerieke playerstate, **geen monsterwereld/tick/RNG/timerpersistentie of fysiek waargenomen oorzaak**. Voor `reload` vergelijken vóór bewegen; camera of HP/SP-regen mag geen positie-/geld-/itemafwijking verbergen.

Vul in result.json `state_checks` voor **alle vijf** acties, bijvoorbeeld:

```json
"state_checks": {
  "buy2": {"before": "states/shop-before.json", "after": "states/shop-buy.json"}
}
```

Dit fragment is geen volledig resultaat. Gebruik per andere actie de juiste opeenvolgende snapshots; registreer tussenliggende extra acties als verstoring. `restart_sessions` bevat vijf unieke IDs, `restart_observations` per ID `{ "physical_confirmed": true, "return_to_onion": true, "observation": "Yoshi's actual observation" }`. P01–P06 verwijzen via `evidence` naar relatieve bestaande bestanden; zet `physical_confirmed` alleen op true na Yoshi's echte bevestiging. Neem per defect verwachte/werkelijke uitkomst, reproduceerstappen, frequentie, tijd/logreferentie en herteststatus op. `owner_signoff` blijft PENDING tot Yoshi werkelijk accepteert; FAIL nooit wissen.

## 7. Beelden en privacy

Bewaar originelen privé. Vraag Yoshi toestemming voor de **specifieke** GitHub-afbeelding. Alleen het spelbeeld, geen gezicht/stem/privéomgeving; geen losse client-assets. Optioneel enkele schone PNG-frames (640×480 of 480×640, RGB/RGBA zonder tekst/EXIF/metadata):

```sh
python3 tools/playtest_kit.py attach --kit "$KIT" --png /private/approved-frame.png \
  --id field-combat --reviewed-by Yoshi --caption "Exact session/time/visible workload confirmed by Yoshi"
```

Voeg `media/field-combat.json` toe aan de lijst `media` in result.json en het PNG-pad aan de relevante `evidence`. Het tool controleert formaat/CRC/hash, **geen visuele juistheid of daadwerkelijke toestemming**; de AI moet die vastleggen. Geen automatisch beeld/video-upload. Clips kunnen na expliciete inhoudsreview als private GitHub-attachment worden gedeeld met SHA/tijd/URL in observatie; niet ongemerkt grote media of clientpakketten committen.

## 8. Valideren, onafhankelijk controleren, dan GitHub

```sh
python3 tools/playtest_kit.py validate --kit "$KIT"
python3 tools/playtest_kit.py export --kit "$KIT" --out "$EXPORT"
python3 tools/playtest_kit.py verify-public --out "$EXPORT"
```

Exit **0** = mechanisch consistent, **nog menselijke review nodig**; **1** = FAIL/ongeldig; **77** = BLOCKED/onvolledig. Geen fysieke PASS op basis van een exitcode. De oude `check_physical_evidence.py` blijft alleen voor het oude losse result-schema; exit 0 daar betekent uitsluitend structureel compleet en kan functionele FAIL bevatten. Niet op het nieuwe kit-result.json toepassen.

Export is bewust ook mogelijk bij FAIL/BLOCKED: publiceer bruikbare fouten, wacht niet tot alles groen is. Het tool kopieert een beperkte lijst rapporten/logs/traces, genormaliseerde snapshots en expliciet goedgekeurde PNG's. Geen ZIP, raw saves, assets, private kaartgeometrie, compilertool of willekeurige bestanden. Lokale apppaden in begin-enveloppen worden expliciet genormaliseerd; de originele beginhash blijft gemarkeerd behouden. Ruwe logs/traces veranderen **niet**. Controleer desondanks iedere export op privé-inhoud; tekst kan ook gevoelige gegevens bevatten. Checksums zijn niet ondertekend en bewijzen geen eerlijke tester of bronherkomst.

**GitHub-procedure voor Yoshi's AI:**

1. Herlees actuele main/SAMENWERKING en #92; reserveer één eigen resultatenkaart/branch en **alleen** `playtest-results/<datum>-physical-<candidate>/...`. Gedeelde docs/kaarten gaan als voorstel naar integrator. Geen gameplayfix in dezelfde bewijs-PR.
2. Kopieer uitsluitend de beoordeelde export naar die nieuwe map in een eigen schone werkcheckout. Noteer exact welke kandidaat het betreft; nooit “laatste build” als identiteit.
3. Run `verify-public` opnieuw **op die GitHub-dossiermap**, bewaar uitvoer/exit. FAIL/77 blijft zichtbaar in de PR; het uploaden van een failure is toegestaan. Een tweede reviewer voert dezelfde controle uit op de gepubliceerde bestanden en leest de oorspronkelijke log-/traceregels.
4. Bekijk `git status --short`, `git diff --check`, `git diff --stat` en alle toegevoegde namen. Geen `.dat`, `.grf`, ZIP, assets, secrets of andere bestaande wijzigingen meenemen. Stage uitsluitend de exacte nieuwe dossiermap; **geen `git add .`**, reset/clean of force-push.
5. PR-titel: `physical: <candidate> — PASS / FAIL / BLOCKED` met de **werkelijke inhoudelijke status**. Body: tester/device/config, bron/binary/packagehash, sessies, bewijslinks, echte P01–P06-uitslagen, mechanische uitkomst, defecten, niet-uitgevoerde V-/camera-/duurtests, voorstel voor specifieke kaarten en volgende eigenaar. Claim geen Actions-PASS wanneer het budget de run niet liet starten.
6. Maak per aangetoonde bug een gelinkte issue na deduplicatie, met minimaal voorbeeld, verwacht/werkelijk gedrag en ruwe tijd/buildreferentie. Geen ongeteste modelhypothese als bewezen oorzaak. Onderliggende mislukking behouden, fix apart reserveren, nieuwe kandidaat apart hertesten.
7. Alleen Yoshi/benoemde integrator besluit acceptatie/merge en verplaatst kaarten na review. Sluit DEV-005 niet zonder corrupt-save-apparaatgeval, DEV-006 niet zonder vijf fysieke cycli, QA-002 niet zonder alle 24 gevallen. Een geaccepteerde basisronde is geen volledige game-/releaseacceptatie.

**Herbruikbare opdracht aan de andere AI:**

> Lees actuele main docs/SAMENWERKING.md, AGENTS.md, docs/archive/OPENSTAAND.md en docs/PLAYTEST-AI.md. Meld gelezen main en zichtbare reservering in #92. Controleer PKG-034 en de kandidaatkit; begin geen fysieke proef zonder echte gebonden ARM-package. Werk alleen aan je geclaimde bewijsdossier. Geef Yoshi één fysieke opdracht tegelijk, noteer zijn echte observatie, behoud iedere oorspronkelijke fout en capture per exit. Gebruik de kit voor snapshots, numerieke vergelijkingen en allowlisted export. Controleer de export en publiceer één eerlijke resultaten-PR met alle resterende tests en volgende eigenaren. Wijzig geen game/instructies van een andere claim, persoonlijke saves of AI-instellingen. Een mechanische PASS vervangt Yoshi's waarneming niet.
