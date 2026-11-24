---
id: QA-040
title: Veertien-kaarten-eindronde en één herleidbare overdrachtskandidaat
milestone: M6
lane: evidence
priority: normal
status: backlog
owner: codex-five-execution-20261120
gate: automated
depends-on: [ART-039]
evidence: []
updated: 2026-11-20
---

## Goal

Maak van de vijf rondes één sterk onderbouwde kandidaat, met echte dekking/risicos voor de andere AI in plaats van losse pakketclaims. Dit bouwt voort op QA-035, PKG-034 en VIS-033 en voert afgerond werk niet opnieuw als implementatie op.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/archive/VIJF-WERKPAKKETTEN.md).
Planningbasis `d25b75ab311ca39a458b39f338736d699b103371`. Dit is een uitvoeringskaart, geen implementatiebewijs.

## Acceptance criteria

- [ ] Werkelijke geïntegreerde bron/tree en volledige asset-/binary-/ZIPidentiteit vastgelegd; geen losse PRbewijzen samengevoegd tot fictieve gecombineerde PASS.
- [ ] Alle14 kaarten technisch geverifieerd en minimaal112 bruikbare yawframes plus relevante art-/VIS-cases bewaard; ontbrekende dekking expliciet.
- [ ] Stress, foutpaden en volledige passende native/ARM/package-eindronde geslaagd of concreet FAIL/BLOCKED gerapporteerd; geen open ernstige hostfout als afgerond markeren.
- [ ] Eén nieuwe lokale kit/package met gecontroleerde binding en uitvoerbare instructies voor apparaat-AI/Yoshi; persoonlijke saves en oude kandidaat intact.
- [ ] Open echte Miyoo-RAM/FPS/beeld/audio-/hand-playpunten staan bij hun bestaande kaarten met volgende actie; geen afgeronde fysieke acceptatie gesuggereerd en geen downloadupload zonder latere opdracht.

## Touch points

- tools/slice_acceptance.py (nieuw)
- tools/test_slice_acceptance.py (nieuw)
- tools/decor_view_matrix.py
- tools/test_decor_view_matrix.py
- engine/test_content.c
- engine/test_art_stress.c (nieuw)
- engine/render.c (alleen benodigde meet-/foutherstelhooks na claim)
- engine/render.h (idem)
- tools/playtest_kit.py (alleen nieuwe kandidaat-/referentiebinding)
- tools/test_playtest_kit.py
- build.sh (gerichte testintegratie)
- docs/worklog-qa040.md (nieuw)
- playtest-results/2026-11-20-qa040/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.

Exclusief aan Codex toegewezen op expliciete eigenaaropdracht; andere AI voert dit pakket niet uit. Status Backlog blijft tot de voorganger Done is.
