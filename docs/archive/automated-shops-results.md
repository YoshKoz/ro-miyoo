# Resultaten winkels en kaartbeelden

Status: NOT RUN. Dit is een invulsjabloon, geen testbewijs.

## Identiteit

- Commit / dirty-state / binary SHA256 / RO_VERSION:
- Host- en deviceomgeving / CPU-policy:
- Assetmanifestidentiteit / PR #23 wel of niet opgenomen:
- Savebackup / fixture / helper-versie:
- Bestaande geluidsbevestiging: eigenaarsverklaring YoshKoz bij PR #22;
  niet opnieuw getest en niet automatisch gemeten.

## Route en transacties

| ID | PASS / FAIL / BLOCKED / NOT RUN | Host/device en sessie/tijd | Verwacht → werkelijk | Bewijs |
|---|---|---|---|---|
| Toegangsroute + terugweg | NOT RUN | | | |
| S01 openen/sluiten | NOT RUN | | | |
| S02 twee aankopen | NOT RUN | | | |
| S03 potion | NOT RUN | | | |
| S04 verkoop | NOT RUN | | | |
| S05 te weinig zeny | NOT RUN | | | |
| S06 inventorygrens | NOT RUN | | | |
| S07 save/reload | NOT RUN | | | |

`transactions.csv` kolommen:
`id,session,tick_before,tick_after,action,item_id,price,zeny_before,zeny_after,count_before,count_after,hp_before,hp_after,max_hp,expected_delta,actual_delta,status,evidence`.
Voor overige inventorywijzigingen: expliciete volledige voor/na-vergelijking.

## Kijkpunten

| Kaart/object + coördinaat | Bron | Conversie | Pakket | Runtime | Zichtbaar frame | Open defect |
|---|---|---|---|---|---|---|
| Prontera gebouw | | | | | | |
| Prontera bankje (indien in bron) | | | | | | |
| prt_fild08 boomgroep | | | | | | |
| prt_in NPC/vloer/decor | | | | | | |

`map-coverage.csv`: kaart, object-ID/type, locatie, bron aanwezig,
conversiestatus, packaged-file/hash, runtimestatus, frame/tijd,
interactie indien relevant, verdict, reden/defect-ID.

## Metingen, fouten en besluit

- Exacte commando's, exitcodes en testcounts:
- Actieve intervallen fps-range / worst frame / RSS-HWM / perf-prof:
- Defecten met reproductie, oorzaak, fixcommit en retest:
- Automatisch uitgevoerd versus menselijke observatie:
- Ontbrekende velden/bewijs en gerichte volgende test:
- Volgende kleine kaart-/interactie-uitbreiding, pas na afronding ronde A:

Uitkomst kan gedeeltelijk zijn: een geslaagde fixture-transactietest maakt
een mislukte looproute niet geslaagd; aanwezige decorbestanden bewijzen niet
dat bankjes of gebouwen zichtbaar zijn.
