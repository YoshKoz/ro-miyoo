# RO Miyoo playtest (build @VERSION@)

Technische playtest van de engine op de Miyoo Mini Plus (Onion OS). Deze build
draait zonder Ragnarok Online-speldata: het veld, de speler en de monsters zijn
ingebouwde placeholder-graphics. Doel: snelheid, geheugen, stabiliteit en
besturing meten op het echte apparaat.

## Installeren
1. Zet de Miyoo uit en stop de SD-kaart in je pc.
2. Kopieer de map `App` uit deze zip naar de root van de SD-kaart
   (samenvoegen met de bestaande `App`-map). Je krijgt `App/ROMiyoo` en `App/ROBench`.
3. Werp de kaart uit, plaats hem terug en start de Miyoo.
4. Open **Apps** en start **RO Miyoo** of **RO Bench**.

## Besturing (RO Miyoo)
| Knop | Actie |
|---|---|
| D-pad | lopen |
| A | dichtstbijzijnde monster aanvallen (vasthouden = blijven aanvallen) |
| B | potion drinken (eerst rood, dan geel) |
| START (of MENU) | pauze |
| SELECT | opslaan en afsluiten |

Loop over een gevallen potion om hem op te pakken. Rechtsboven staan fps en geheugengebruik.

## Wat te testen
1. **Eerst RO Bench** (ca. 95 seconden; het scherm toont testpatronen en keert
   daarna vanzelf terug naar Apps). Resultaat: `App/ROBench/results.txt`.
2. **RO Miyoo, 10 minuten**: rondlopen, vechten tegen Porings, Lunatics en Fabres,
   potions oppakken en drinken. Let op de fps rechtsboven tijdens lopen en
   tijdens gevechten met meerdere monsters.
3. **Savetest**: druk SELECT en start RO Miyoo opnieuw; level, zeny en potions
   moeten gelijk zijn.
4. **Duurtest (optioneel)**: 30 minuten laten draaien en controleren dat het
   geheugengetal rechtsboven niet blijft oplopen.

## Terugsturen
- `App/ROBench/results.txt`
- `App/ROMiyoo/log.txt` (fps en geheugen elke 10 seconden, plus start- en exitinfo)
- Notities: startte het, haperingen of crashes, hoe voelde de besturing.

Valt RO Miyoo direct terug naar het menu, dan staat de reden in `log.txt`.
