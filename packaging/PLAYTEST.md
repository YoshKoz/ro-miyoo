# RO Miyoo playtest (build @VERSION@)

Meetronde voor de tekentijd. Het spel is hetzelfde als PR #8 (2D-tekenroute,
zonder SwiftShader). Nieuw is één extra regel in `log.txt`: elke 10 seconden een
`prof`-regel met de tijd per beeld voor spellogica, grond, schaduwen, sprites,
HUD, tekst, kopiëren en wachten op het scherm. Doel: zien waarom de fps tijdens
gevechten van 59 naar ongeveer 34 zakt.

## Bouwen (met echte speldata)
Deze meting is alleen zinvol met de echte sprites en grond uit `data/conv`
(de omzetting van je eigen data.grf). Zonder `data/conv` draait het spel met
placeholder-graphics en zeggen de cijfers weinig.

    MIYOO_CROSS=... MIYOO_SYSROOT=... SDLC=... ./build.sh all

Controleer na het bouwen in de uitvoer van `assets` de regels
"RO sprites from data/conv" en "prt_fild08 from data/conv".

## Installeren
1. Zet de Miyoo uit en stop de SD-kaart in je pc.
2. Kopieer de map `App` uit `build/ROMiyoo-playtest.zip` naar de root van de
   SD-kaart (samenvoegen, bestaande bestanden overschrijven).
3. Werp de kaart uit, plaats hem terug en start de Miyoo.
4. Open **Apps** > **RO Miyoo** (dus via Onion, niet via ssh, zodat de
   omstandigheden gelijk zijn aan normaal spelen).

## Besturing
| Knop | Actie |
|---|---|
| D-pad | lopen |
| A | dichtstbijzijnde monster aanvallen (vasthouden = blijven aanvallen) |
| X | Bash |
| B | naast een NPC: praten (winkel); anders potion drinken. Oppakken gaat vanzelf: loop over een drop |
| START (of MENU) | menu (spel staat stil): Items (A = gebruiken) en Status (A = stat verhogen), links/rechts = tab, B = sluiten |
| SELECT | opslaan en afsluiten |

In de winkel: links/rechts = Kopen/Verkopen, A = 1 stuk, B = sluiten. Nieuwe spelers beginnen in Prontera;
de zuidpoort leidt naar het veld prt_fild08. De Tool Dealer (potions) staat binnen, in prt_in.

## Wat te testen (ca. 4 minuten)
Elke fase duurt minstens 60 seconden, zodat er per fase zes `prof`-regels zijn.
1. **Rustig (1 min):** alleen rondlopen, niet vechten.
2. **Gevecht (2 min):** vechten met zo veel mogelijk monsters tegelijk in beeld;
   gebruik ook Bash (X) een paar keer.
3. **Stilstaan (1 min):** midden tussen de monsters blijven staan zonder input.
4. Druk SELECT (opslaan en afsluiten).

Noteer per fase ongeveer de begintijd (bijvoorbeeld "gevecht vanaf 70 s"),
zodat de regels in het log aan een fase te koppelen zijn.

## Terugsturen
- `App/ROMiyoo/log.txt` in `playtest-results/<datum>-profile/`.
- Een `README.txt` met: build-hash, met of zonder `data/conv`, de begintijden
  per fase, en wat opviel (beeld, knoppen, haperingen).

## Hoe de `prof`-regel te lezen
- `busy` = spellogica + tekenen + kopiëren, zonder het wachten op het scherm.
- `busy>16.7ms=N/M`: N van de M beelden haalden één schermverversing (60 Hz)
  niet en wachtten op de volgende. Is N groot tijdens het gevecht, dan zit
  de oorzaak in het onderdeel dat dan het meest stijgt.
- `text_renders`: hoe vaak HUD-tekst opnieuw is opgebouwd (duur bij veel
  wisselende meldingen).
