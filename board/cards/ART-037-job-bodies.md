---
id: ART-037
title: Zichtbare job-sprites met stabiele hoofdankers en paletten
milestone: M2
lane: rendering
priority: normal
status: blocked
owner: codex-five-execution-20261120
blocked-by: Required SPR/ACT client sources are with Yoshi; owner deferred this work pending physical feedback
gate: automated
depends-on: [QA-036]
evidence: []
updated: 2026-11-20
---

## Goal

De engine kent jobs, maar de speler kan nog de Novice-body tonen. Werk het bestaande WP-B06 uit zonder jobregels, saves of karaktergeslacht te veranderen.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/archive/VIJF-WERKPAKKETTEN.md).
Planningbasis `d25b75ab311ca39a458b39f338736d699b103371`. Dit is een uitvoeringskaart, geen implementatiebewijs.

## Acceptance criteria

- [ ] Bronmapping voor de drie pilotjobs geverifieerd en echte Swordman/Knight-bodies beschikbaar en zichtbaar.
- [ ] Body en hoofd houden een aantoonbaar stabiel anker in actie-/cameratests; preview gebruikt dezelfde selector.
- [ ] Paletten/ontbrekende of onbekende jobs hebben een geteste zichtbare veilige fallback; geen oude savewijziging.
- [ ] Caches en laadkosten zijn begrensd en gemeten, met expliciete resterende Miyoo-RAM/FPS-gates.
- [ ] Geen jobregels/core/save/UIbaseline ongemerkt aangepast; volledige host-/ARM-eindronde en eigen overdracht vastgelegd.

## Touch points

- tools/ro_player_art.py (nieuw)
- tools/test_ro_player_art.py (nieuw)
- tools/ro_convert.py (alleen benodigde sprite-/ankerconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_player_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art037.md (nieuw)
- playtest-results/2026-11-20-art037/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.

Exclusief aan Codex toegewezen op expliciete eigenaaropdracht; andere AI voert dit pakket niet uit. Status Backlog blijft tot de voorganger Done is.
