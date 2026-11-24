# Vervolgopdracht: lever testresultaten, niet alleen een review

## Waarom deze vervolg-PR

PR #24 is gemerged, maar bij het schrijven van deze opdracht ontbreekt een
nieuw winkel-/mapdossier. Camera-rotatie (#26) zat al in main toen #24 landde;
art-polish (#27) kwam daarna. De gedraaide camera gebruikt geen
grondchunkcache: de hosttests uit #26 bewijzen geen Miyoo-frametijd.

Voer onderstaande beperkte ronde uit op een vastgelegde huidige kandidaat.
Geen nieuwe features toevoegen. De vorige 3caeda0-metingen zijn alleen
baseline, niet het bewijs voor de nieuwe renderer.

## Eerst uitvoeringsomgeving, dan testen

Gebruik de bestaande omgeving met SDL2, toolchain, eigen geconverteerde assets
en toegang tot de Miyoo. Een lege PR-reviewomgeving kan dit niet uitvoeren:
meld in dat geval concreet welke toegang/dependency ontbreekt en draag dit
aan YoshKoz over. Geen “gereviewd” rapporteren als “uitgevoerd”, geen
autorisaties/allowlists aanpassen. De shoproute mag de transactietest niet
blijven blokkeren.

## Werkpakket, in deze volgorde

1. **Winkels:** voer S01–S07 uit `docs/automated-shop-map-next.md` uit. Toon per
   transactie exacte zeny/count/HP-delta's, item-ID, prijs en sessietijd.
   Gebruik een expliciete test-save naast de Tool Dealer als de normale route
   weer mislukt; houd de route dan apart BLOCKED. Transacties via echte UI
   testen, niet state patchen om een PASS te produceren. Randgevallen mogen
   op host met echte content; label host/device.
2. **Miyoo-camera:** test yaw 0 t/m 7 op dezelfde veldlocatie met dezelfde
   save/monsters en assets, minimaal 60 s per hoek. Herstel dezelfde
   disposable save vóór elke run, zonder progressie van de tester te wissen.
   Houd CPU-policy en launcher gelijk. Gebruik `--yaw <0-7>` of betrouwbare
   camera-input; vermeld de werkelijk gebruikte methode. Een gedraaide hoek
   slaat alleen de grondchunkcache over en rastert elke cel via
   `ground_rotated()`; lege of effen grond op yaw≠0 is dus een defect, geen
   verwacht gedrag.
3. Bewaar elk volledig log als aparte sessie. Rapporteer per yaw alle
   10 s-regels: `fps` en `worst_frame` uit `perf`, plus `draw`/`ground`/
   `copy`/`present` en `busy_max` uit `prof`; uit `perf` ook `VmRSS` en het
   piek-`VmHWM`. `worst_frame` en de `prof`-tellers resetten per venster,
   `VmHWM` is de piek sinds de start. Scheid laden/warm-up van de actieve
   meetfase; verleng de run met `--run-ms` als daardoor minder dan 60 s
   actieve meting overblijft.
   Vergelijk met yaw 0; target >=30 fps per actief interval en <48 MiB RSS.
   Een mislukte hoek is een defect, niet een reden om alleen yaw 0 te melden.
4. **Mapbeeld:** voer de drie bestaande kijkpunten uit: Prontera gebouw +
   bankje als het in brondata zit, veldboomgroep, Tool Dealer/interieur.
   Registreer bron → conversie → pakket → runtime → gerenderd frame.
   Gebruik nieuw geconverteerde assets voor #27; bewijs of de geïnstalleerde
   versie daarvan afkomstig is. Ontbrekende gebouwen/bankjes expliciet als
   defect/unsupported noteren, niet alleen het aantal aanwezige bestanden.
5. Neem een frame per camerahoek op dezelfde plaats, plus enkele frames van
   bovenstaande kijkpunten. Bij ontbreken van device-capture: hostframes
   apart labelen; geen fysieke schermvalidatie claimen.

Fysiek geluid is door YoshKoz bevestigd. Vraag diezelfde luistertest niet
opnieuw; geautomatiseerde resultaten mogen zonder nieuwe fysieke tester.

## Vereiste oplevering

Lever één resultaten-/fix-PR naar main, met
`playtest-results/<datum>-shop-yaw/<candidate>/`. Deze map vervangt het pad
`playtest-results/<datum>-shops-map/` uit `docs/automated-shop-map-next.md`;
maak geen twee dossiers voor dezelfde ronde.

- `RESULTS.md`: shopuitslag, uitslag alle acht hoeken, mapobjecten, fouten,
  expliciete blockers, bewijslabel host/device/eigenaarsverklaring.
- `transactions.csv` met S01–S07 en exacte voor/na-getallen; verwijs naar
  reeds bestaande hostbewijzen voor een ongewijzigd randgeval indien geldig.
- `yaw.csv`: hoek, sessie, actief tijdvenster, fps-min/max, worst_frame_ms,
  VmRSS_kB/VmHWM_kB, ground/draw/copy/present_ms en verdict.
- Ruwe logs, screenshots, build/binary-hash, assetidentiteit en testexitcodes.
- `map-coverage.csv` voor de gekozen objecten en hun pipeline-status.

Gebruik het resultaattemplate uit `docs/automated-shops-results.md`. Geen
proprietary bronassets of persoonlijke saves committen. Reageer bij deze PR
met de concrete dossierlink en samenvatting.

Als iets niet uitgevoerd kan worden, lever de overige resultaten wel op,
plus een exacte blocker en benodigde vervolghandeling. Geen volledige PASS
zonder het bewijs. Daarna pas een volgende kleine map-/interactie-uitbreiding.
