# RO Miyoo playtest (build @VERSION@)

Technische test op de Miyoo Mini Plus (Onion OS). Deze ronde gaat over één
vraag: haalt de nieuwe 2D-tekenroute (zonder SwiftShader) 30 fps of meer?
Er zit geen Ragnarok Online-speldata in; alle beelden zijn testpatronen.

## Installeren
1. Zet de Miyoo uit en stop de SD-kaart in je pc.
2. Kopieer de map `App` uit deze zip naar de root van de SD-kaart
   (samenvoegen, bestaande bestanden overschrijven). Je krijgt `App/ROMiyoo` en `App/ROBench`.
3. Werp de kaart uit, plaats hem terug en start de Miyoo.

## Wat te testen
1. **RO Bench** (Apps > RO Bench, ongeveer 2 minuten, niets aanraken).
   - Eerst ca. 55 s de nieuwe 2D-route: gekleurde blokken, daarna een
     testscène met grond, bolletjes (monsters) en een balk bovenin.
   - Daarna ca. 45 s de oude GL-route ter vergelijking (traag, dat is verwacht).
   - Het scherm keert vanzelf terug naar Apps.
2. Kijk tijdens de testscène even of het beeld vloeiend beweegt en goed op
   zijn kop staat (tekst en balk bovenin, niet onderin).
3. RO Miyoo (het spel) is ongewijzigd ten opzichte van de vorige test en
   hoeft niet opnieuw getest te worden.

Via ssh kan ook: `cd /mnt/SDCARD/App/ROBench && ./launch.sh`.

## Terugsturen
- `App/ROBench/results.txt`
- `App/ROBench/bench_log.txt`
- Notitie: zag de testscène er goed uit (niet gespiegeld of zwart)?

## Besturing (RO Miyoo, ter info)
| Knop | Actie |
|---|---|
| D-pad | lopen |
| A | dichtstbijzijnde monster aanvallen (vasthouden = blijven aanvallen) |
| B | potion drinken (eerst rood, dan geel) |
| START (of MENU) | pauze |
| SELECT | opslaan en afsluiten |
