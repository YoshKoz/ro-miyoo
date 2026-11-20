# VIS-033 — eigen uitvoeringslog

## Start en deel A/B-nulmeting, 20 november 2026

- Status: groot werkpakket opgesteld; broninventaris uitgevoerd en eerste technische 24-framebasis vastgelegd. Rendererfix NOT RUN.
- Eigenaar codex-vis033-20261120; branch feat/vis033-camera-decor; basis 4d9a5a1da3f732d01ca74cbbbff5c4befd469603; claim #92/7036523838.
- Werkpakket/volledige bestandsgrenzen: docs/VIS-033-WERKPAKKET.md. Eén WIP, geen andere gameplayfeatures.
- Daadwerkelijk: alle 14 manifesten en hun model-/texture-/mapverwijzingen aanwezig; 274 unieke modellen parseerbaar. Privéhashlijst vastgelegd; geen originele bronbytes veranderd.
- Daadwerkelijk: GCC -Werror-hostbuild en 24 dummy-SDL-defaultspawncaptures exit0 (3×8, tick0). Geen apparaat/FPS/RAM/audio/physical-claim. Geen productiespelcode aangepast.
- Beeldinspectie: centrale Prontera-case laat geen volledig groot gebouw zien; generieke prt_in-spawn toont ook legitieme buitenruimte. Uitbreiden met specifieke landmarks vóór het architectuurbesluit; zwart niet automatisch als bug aanmerken.
- Privéframes/contactbladen: /home/g14-user1/vis033-private/20261120/baseline-4d9a5a1d. Publiek samengevat in eigen bewijsdossier, geen raw assets/saves/frames gecommit.
- Volgende stap: gerichte probleemcheckpoints en asymmetrische synthetische vergelijkingscase, dan C-besluit over representatie/budget. Bestaande oorspronkelijke cardacceptatie blijft open.

## Uitvoering cameraviews — vervolg 20 november

Actuele main/SAMENWERKING opnieuw gelezen bij hervatting; open PR105/106 hebben
andere bestanden. PR106 noemt expliciet dat render.c bij VIS-033 blijft.
Vijf benoemde real-game checkpoints en 40 oorspronkelijke beelden gemaakt via
nieuwe native save-API-helper en herhaalbare tools/decor_view_matrix.py.
Representatie-/geheugenbesluit staat in vis033-decision.md.

Geïmplementeerd: acht cameraviews na de volledige modeltransformatie, gedeelde
rasterfactor, behouden oorsprongsanker, één view voor vlakke/ronde types,
RDE4 met legacy-RDE3-loader, correcte per-view culling/draw en een harde 6MiB
RDE4-cache met één resident view per type. Geen core/save/job/UI-code gewijzigd.
Alle 14 kaarten geconverteerd in een afzonderlijke private kandidaat: 9202
verwezen view-PNGs, allemaal metadata-gecontroleerd en met Pillow geverifieerd.
PNG-data voor alle decorviews samen: 475842220 bytes; disktoename wordt expliciet
geaccepteerd voor deze kandidaat, geen achtvoudige resident-geheugenclaim.

40 oude frames blijven bytegelijk met nieuwe renderer + oude RDE3-assets.
Met nieuwe assets veranderen 38/40 frames; gerichte contactbladen handmatig
bekeken, geen ontbrekende-/mismatched-decorwaarschuwing in die captures.
Dit is gerichte hostbeoordeling, geen volledige 14-kaarten-visuele acceptatie.
Drie rotatiecycli per checkpoint (120 camerastanden totaal) tonen nul extra
PNG-loads op de tweede ongewijzigde frame; hoogste gemeten resident RGB565
2984626 bytes. Dit is decorcache, geen totale apparaat-RSS of FPS.

Voorlopig GCC/Clang standaard/directe hostcheck/cachetests PASS. Ankercardinaltest
vond eerst een echte fout: buitenliggend anker werd afgeknepen; bounds bevatten
nu de oorsprong. Een losse sanitizeruitvoering zonder bestaande ASAN_OPTIONS
faalde op LeakSanitizer/ptrace in deze omgeving. Dat is geen geheugenlekrapport;
de expliciete eindronde gebruikt zoals eerder detect_leaks=0, met ASan/UBSan
actief. Ruwe testuitvoer/foutcontext wordt in het eigen dossier behouden.
Volledige bevroren-bron-eindronde, ARM/package en nieuwe kitbinding volgen.
Fysieke acceptatie blijft NOT RUN, VIS-033 blijft Claimed.


## Bevroren-bron-eindronde en review

Bron 3fc6955: 20 commandogroepen, 18 exit0 en twee expliciete raw-golden-exit2
met 8/8 goldenchecks per compiler; echte UI apart 32/32. 540 ARM-enginechecks,
SDKverify, strikte ARM-build/package en aanvullende echte kitbinding PASS.
Metadata en alle 9202 verwezen PNGs van 14 kaarten geverifieerd, ook de echte
RMAP-grenzen via de C-parser. Ruwe uitvoer en bronhashes in implementation/.
Zelfreview: geen productiecodewijzigingen na deze bevroren bron; geen baseline-
updates, core/save/main/UI- of andere PR-bestanden gewijzigd. VIS blijft BLOCKED
op echt apparaatbewijs. PR107 draagt de geteste hostfix plus tekstbewijs/docs.
Automatische review weigerde uitsluitend de nieuwe uitgebreide release-upload
(referentiebeelden/checkpoint-saves niet afzonderlijk geautoriseerd); lokale
ZIP/kit/bundel worden behouden, geen uploadomweg of bestaande releasewijziging.
Na merge107 wordt de bronclaim vrijgegeven; device-AI reserveert eigen bewijs.
