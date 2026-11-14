# RO Miyoo integratietest (build @VERSION@)

Eén testronde van ongeveer 20 minuten voor de gecombineerde build: content
(prontera, prt_fild08, prt_in), menu en winkel, bomen/gebouwen en geluid.
Volledig plan: `docs/integration-playtest.md`. Resultaten: kopie van
`docs/integration-results-template.md`.

Markeer elk punt als PASS, FAIL of NIET GEDAAN. Alleen wat je zelf op het
scherm ziet, hoort of met de knoppen doet telt hier. Een automatische test
of een via ssh ingespoten knop is geen vervanging.

## Vooraf

- Bewaar de vorige `save.dat` buiten de app-map voordat je hem uit de app-map
  verwijdert. Deze ronde start met een **nieuwe speler** (geen `save.dat`).
- Noteer: volumeknop-stand, batterij %, en de buildnaam in `log.txt`
- De app start met `--trace trace.jsonl`: elke zichtbare gebeurtenis (loot, schade, level-up, winkel, warp,
  camerastap, save) staat er als één JSON-regel met tick, map, positie, level, HP/SP en zeny. Een eerdere sessie
  blijft als `trace.<n>.jsonl` naast `log.<n>.txt` bewaard, dus je hoeft niets met de hand te noteren.
  (eerste regel na `ro-miyoo`). Die moet `@VERSION@` zijn.
- Start altijd via **Apps > RO Miyoo**, met geluid aan. Niet overklokken.
- Noteer bij elke fase ongeveer de **begintijd in seconden** sinds de start
  (stopwatch op je telefoon). Het log schrijft elke 10 s een `perf`-regel;
  zo zijn die aan een fase te koppelen.

## Besturing

| Knop | Actie |
|---|---|
| D-pad | lopen |
| A | dichtstbijzijnde monster aanvallen (vasthouden = blijven aanvallen) |
| X | Bash (kost 8 SP) |
| B | naast een NPC: winkel openen; anders potion drinken |
| L / R | camera draaien in stappen van 45° |
| START of MENU | menu (spel staat stil): Items en Status, links/rechts = tab, A = kiezen, B = sluiten |
| SELECT | opslaan en afsluiten |

Winkel: links/rechts = Kopen/Verkopen, op/neer = artikel, A = 1 stuk, B = sluiten.

## Route vanaf een nieuwe speler

- **Start:** midden in Prontera.
- **Naar het veld:** volg de straten naar de zuidpoort. Die leidt naar
  prt_fild08. Muziek moet wisselen.
- **Terug naar de stad:** ga terug door de noordelijke ingang van het veld.
- **Naar de Tool Dealer:** de winkel ligt ten noordwesten van de startplek.
  Zoek binnen (prt_in) de Tool Dealer. Andere deuren in de stad leiden ook
  naar prt_in; alleen die kaartnaam bevestigt dus niet dat je goed zit.

Na het laden van een save begin je op je opgeslagen plek. Loop in korte
stukken en kijk waar je staat: muren en hoeken maken vaste looptijden
onbetrouwbaar.

## Fasen

| ID | Duur | Wat doen | Wat controleren |
|---|---|---|---|
| M01 | 2 min | Start. Loop alle vier de richtingen, druk elke knop één keer. | Echte RO-speler en monsters (geen gekleurde blokjes of namen als vervanging). Kleuren goed, beeld niet op z'n kop. HUD leesbaar. Elke knop doet wat in de tabel staat. |
| M02 | 4 min | Stad → veld → stad → binnen (Tool Dealer) → stad. Herhaal als er tijd over is. | Elke in- en uitgang werkt. Nergens vast komen te zitten. Geen heen-en-weer flitsen tussen twee kaarten. Muziek wisselt mee. Bomen en gebouwen zichtbaar; speler zichtbaar ervoor/erachter. |
| M03 | 5 min | In het veld: vecht met **zoveel mogelijk monsters tegelijk** in beeld. Loop door dichte bomen. Bash (X) vaak. Raap drops op. | Vloeiend of haperend? A ingedrukt houden blijft aanvallen? Geluid bij slaan, raken, Bash, monster dood. Noteer momenten van haperen (tijd). |
| M04 | 4 min | Ga naar de Tool Dealer. Noteer zeny en aantal Red Potions. Koop **2 Red Potion** (50 z per stuk). Laat je raken, drink er één via het menu. Verkoop **1 Red Potion** (25 z). Zet 1 statuspunt in STR. | Zeny eerst **−100**, daarna **+25**. Aantal potions klopt na elke stap. HP stijgt na drinken. STR +1, statuspunten omlaag. Spel staat echt stil in menu en winkel (monsters bewegen niet). Menu openen/sluiten koopt of gebruikt niets per ongeluk. |
| M05 | 2 min | Schrijf op: kaart, plek, level, EXP-balk, zeny, potions, STR. Druk **SELECT**. | Onion-menu komt terug, mét geluid. Start RO Miyoo opnieuw: alles wat je opschreef is gelijk, je staat op dezelfde plek. |
| M06 | 3 min | Kort: lopen, vechten, menu openen. Druk dan SELECT. | Werkt zoals voor het opslaan. Onion-menu en geluid komen weer terug. |

## Als het misgaat

- Crash, vastlopen of zwart scherm: noteer de tijd en laat het weten.
  Bij een nieuwe start bewaart `launch.sh` maximaal drie vorige logs als
  `log.1.txt` tot en met `log.3.txt`. Bewaar die voordat je vaker herstart.
- Bij elke fout: wat deed je, waar was je, welke tijd, gebeurt het opnieuw?

## Terugsturen

Na de test worden `App/ROMiyoo/log.txt` en de `log.<n>.txt` van eerdere starts
via ssh opgehaald.
Geef per fase PASS/FAIL/NIET GEDAAN, de begintijden en wat opviel.
