# RO Miyoo integratietest (build @VERSION@)

Eén testronde van ongeveer 20 minuten voor de gecombineerde build: content
(prontera, prt_fild08, prt_in), menu en winkel, bomen/gebouwen en geluid.
Volledig plan: `docs/integration-playtest.md`. Resultaten: kopie van
`docs/integration-results-template.md`.

Markeer elk punt als PASS, FAIL of NIET GEDAAN. Alleen wat je zelf op het
scherm ziet, hoort of met de knoppen doet telt hier. Een automatische test
of een via ssh ingespoten knop is geen vervanging.

## Vooraf

- De vorige `save.dat` is al bewaard buiten de app-map. Deze ronde start
  met een **nieuwe speler** (geen `save.dat`).
- Noteer: volumeknop-stand, batterij %, en de buildnaam in `log.txt`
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
| START of MENU | menu (spel staat stil): Items en Status, links/rechts = tab, A = kiezen, B = sluiten |
| SELECT | opslaan en afsluiten |

Winkel: links/rechts = Kopen/Verkopen, op/neer = artikel, A = 1 stuk, B = sluiten.

## Route (gecontroleerd op de echte kaarten)

- **Start:** midden in Prontera.
- **Naar het veld:** vanaf de start **recht naar beneden** lopen (ca. 35 s).
  Je komt door de zuidpoort in prt_fild08. Muziek moet wisselen.
- **Terug naar de stad:** in het veld **recht naar boven** lopen.
- **Naar de Tool Dealer:** vanaf de start ca. 30 vakjes **omhoog** en
  22 vakjes **naar links** (eerst schuin linksboven, dan omhoog, dan links).
  De deur is een klein vak. Binnen (prt_in) staat de Tool Dealer
  4 vakjes linksboven de ingang. Naar buiten: **3 vakjes naar rechts**.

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
  Bij een nieuwe start bewaart `launch.sh` het vorige log als `log.<n>.txt`,
  dus er gaat niets verloren.
- Bij elke fout: wat deed je, waar was je, welke tijd, gebeurt het opnieuw?

## Terugsturen

Na de test worden `App/ROMiyoo/log.txt` en de `log.<n>.txt` van eerdere starts
via ssh opgehaald.
Geef per fase PASS/FAIL, de begintijden en wat opviel.
