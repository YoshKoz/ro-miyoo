---
id: ART-038
title: Echte grond-sprites voor drops met veilige itemfallback
milestone: M2
lane: rendering
priority: normal
status: blocked
owner: codex-five-execution-20261120
blocked-by: Required SPR/ACT client sources are with Yoshi; owner deferred this work pending physical feedback
gate: automated
depends-on: [ART-037]
evidence: []
updated: 2026-11-20
---

## Goal

Werk het gronditemdeel van WP-B07 af: items op de grond horen echte dropsprites te tonen, terwijl inventaris-/winkeliconen intact blijven.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/archive/VIJF-WERKPAKKETTEN.md).
Planningbasis `d25b75ab311ca39a458b39f338736d699b103371`. Dit is een uitvoeringskaart, geen implementatiebewijs.

## Acceptance criteria

- [ ] Geverifieerde echte grondart voor de benoemde actuele-slice-itemset; per overig item een expliciete dekking/fallback.
- [ ] Drops blijven zichtbaar, correct op de grond en opraapbaar; geen wijziging aan loot/pickup/stat-/savelogica.
- [ ] Inventaris-/winkeliconen ongewijzigd; geteste fallback bij ontbrekende en corrupte art.
- [ ] Alle camerahoeken, overlap, cachelimieten en kaartwissels met echte uitvoering gecontroleerd.
- [ ] Native/ARMbewijs, privéassetmanifest en pakketkosten herleidbaar gepubliceerd; geen device-PASS afgeleid.

## Touch points

- tools/ro_item_art.py (nieuw)
- tools/test_ro_item_art.py (nieuw)
- tools/ro_convert.py (alleen benodigde spriteconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_ground_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art038.md (nieuw)
- playtest-results/2026-11-20-art038/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.

Exclusief aan Codex toegewezen op expliciete eigenaaropdracht; andere AI voert dit pakket niet uit. Status Backlog blijft tot de voorganger Done is.
