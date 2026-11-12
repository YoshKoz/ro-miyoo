# RO Miyoo playtest (build @VERSION@)

Eerste test van het spel zelf met de nieuwe 2D-tekenroute (zonder SwiftShader).
Er zit geen Ragnarok Online-speldata in: veld, speler en monsters zijn
ingebouwde placeholder-graphics.

## Installeren
1. Zet de Miyoo uit en stop de SD-kaart in je pc.
2. Kopieer de map `App` uit deze zip naar de root van de SD-kaart
   (samenvoegen, bestaande bestanden overschrijven).
3. Werp de kaart uit, plaats hem terug en start de Miyoo.
4. Open **Apps** > **RO Miyoo**.

## Besturing
| Knop | Actie |
|---|---|
| D-pad | lopen |
| A | dichtstbijzijnde monster aanvallen (vasthouden = blijven aanvallen) |
| X | Bash |
| B | oppakken / potion drinken |
| START (of MENU) | pauze |
| SELECT | opslaan en afsluiten |

## Wat te testen (ca. 10 minuten)
1. Rondlopen en vechten, ook met meerdere monsters tegelijk in beeld.
   Rechtsboven staan fps en geheugen. Doel: 30 fps of meer.
2. Klopt het beeld: niet gespiegeld, niet op z'n kop, kleuren normaal, tekst leesbaar?
3. Reageren alle knoppen zoals in de tabel?
4. Savetest: druk SELECT, start opnieuw; level, zeny en potions moeten gelijk zijn.

## Terugsturen
- `App/ROMiyoo/log.txt` (fps en geheugen elke 10 seconden)
- Notities over beeld, knoppen, haperingen of crashes.
