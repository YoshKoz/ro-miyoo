# VIS-033 — cameracontract en begrensde representatie

## Meting en keuze

De vijf benoemde checkpoints cathedral, weapon-door, field-gate, interior-tool en
interior-stair hebben 40 echte nulmetingframes via de game/save-API opgeleverd.
De aanblik blijft nu vast terwijl de grond draait. Bij trappen/wanden verschuift
daardoor de zichtbare architectuur ten opzichte van de vloer. Zwart buiten de
interieurvloer is apart gehouden. Originele frames blijven privé.

Een echte viermodellenpilot op 2 pixels/wereldunit maakt alle acht aanzichten:
wapenwinkel, kathedraal, veldpoort en interieurpomp. De meetwaarden worden in het
VIS-dossier geëxporteerd; dit is een prototype-resolutie, geen eindkwaliteitsoordeel.
Synthetische cardinaltests ontdekten tevens dat het oude afklemmen van een buiten
het bitmap vallend wereldanker decor verschoof. De bounds moeten de oorsprong
bevatten; het anker mag niet naar de geometrie worden verplaatst.

**Keuze:** vooraf gerasterde cameravarianten, één bestaande basistype-identiteit
met één of acht views. Geen realtime 3D: dat vraagt een nieuwe rasterizer,
clipping, texture-/geometriecache en veel groter regressiebereik. Alleen grondquads
zijn onvoldoende voor deuren/daken/asymmetrische modellen. Alleen grote gebouwen
variëren laat de bewezen interieurtrap-/muurproblemen bestaan.

Vlakke modellen houden één planview: de engine draait hun quad. Bestaande
ronde-boomprefixen houden één billboard (de bestaande rotatiesymmetrie-aanname,
geen claim dat elke bronboom exact symmetrisch is). Andere modellen en GND-wanden
krijgen acht views. Prefix/excludebeleid blijft voorlopig hetzelfde: deze taak
herstelt cameraweergave zonder onbewezen contentfamilies te activeren.

## Contract

- Instance-/node-/parenttransformaties komen vóór de camera, om hetzelfde
  wereldanker. Voor stap s is e'=cos(s)e+sin(s)n, n'=cos(s)n-sin(s)e; hoogte
  blijft verticaal. Dit is precies view.h met wereld-y naar het zuiden.
- Alle views van een type gebruiken dezelfde renderresolutie/instancefactor.
  Per-view bounds/anker mogen verschillen; wereldgrootte en grondplek niet.
- Richtingafhankelijke bitmaps krijgen een gemeenschappelijke verkleinfactor
  zodat iedere zijde maximaal 1024 px is: maximaal 2 MiB RGB565 per view.
  Ook éénviewtypes in RDE4 houden deze limiet; platte quads behouden hun
  wereldvoetafdruk wanneer de rasterresolutie afneemt.
  De kleinere rasterresolutie bij zeer grote modellen is een expliciete
  kwaliteitsafweging die Yoshi later op het apparaat moet beoordelen.
- Nieuw RDE4: header/type-/instanceaantallen zoals RDE3; per type u16 viewcount
  (1 of 8), gevolgd door viewcount bestaande 14-byte typerecords; daarna dezelfde
  14-byte instances. Eén typecap van 1024 blijft; geen 8192 basistypes.
  RDE3 blijft leesbaar en gebruikt één view. Geen savewijziging.
- Bestanden: éénviewtype `<type>.png`; achtviewtype `<type>-<yaw>.png`.
  Een ontbrekende/mismatched view geeft een expliciete fout, nooit een
  stilzwijgende legacyview die een verkeerde architectuuraanblik suggereert.
- Slechts één resident bitmap per basistype; bij ander aanzicht wordt die
  vervangen. De renderer houdt geen decor-textuurpointer vast na zijn drawcall.
  RDE4 gebruikt daarom een harde 6 MiB resident-RGB565-cachegrens en mag ook
  reeds getekende texturen verwijderen. RDE3 behoudt historisch zacht gedrag.
  Worst-case zichtbare sets kunnen herladen: geen gratis FPS-garantie.
- RDE4 metadata: maximaal 1024×8 records, onafhankelijk van het aantal
  instances. Geheugen voor metadata/cacheadministratie en tijdelijke PNGdecode
  telt naast de RGB565-limiet; 6 MiB is geen bewijs van totale RSS <48 MiB.

## Verificatie en grenzen

Voor publicatie: malformed-input-/legacy-/achtviewtests, as-/anker-/hoogtechecks,
zelfde 40 checkpoints voor/na, cachewissels/foutpaden, standaard- en directe
hostcheck, bestaande goldens zonder baselinewijziging, content en doelbuild.
Nieuwe assets komen in een aparte private map. De oude fysieke kandidaat en
bronassets blijven bytegelijk. Alle 14 kaarten moeten opnieuw converteren en
parsen voordat volledige stagingcompatibiliteit wordt geclaimd.

Apparaat-FPS, werkelijk peak-RAM, visuele kwaliteit en fysieke acceptatie blijven
NOT RUN. De oorspronkelijke VIS-kaart wordt hierdoor niet automatisch Done.
