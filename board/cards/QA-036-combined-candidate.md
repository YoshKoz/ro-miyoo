---
id: QA-036
title: Gezamenlijke kandidaat van Windows-save, HUD en camerafix
milestone: M6
lane: evidence
priority: high
status: claimed
owner: codex-five-execution-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: []
evidence: []
updated: 2026-11-20
---

## Goal

Voorkom dat afzonderlijk geslaagde PRs als een gezamenlijk geteste game worden behandeld. PR105 en PR106 staan nog open; VIS-033 is via PR107 gemerged.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/VIJF-WERKPAKKETTEN.md).
Planningbasis `d25b75ab311ca39a458b39f338736d699b103371`. Dit is een uitvoeringskaart, geen implementatiebewijs.

## Acceptance criteria

- [ ] Actuele exacte PRheads, bron-/bestandsgrenzen en reviewbevindingen vastgelegd; geen auteurswerk overschreven.
- [ ] Eén daadwerkelijke gezamenlijke Linux-hostkandidaat getest met beide compilers, UI/content/goldens en ARM; geen drie losse groene uitslagen als gezamenlijk bewijs.
- [ ] Windowsresultaat apart onderbouwd of met concrete reden BLOCKED; issue84 niet zonder Windowsbewijs sluiten.
- [ ] Elke gevonden echte fout hersteld door de juiste eigenaar of expliciet als resterende blocker; geen mislukking weggefilterd.
- [ ] Geaccepteerde samenstelling en merge-/bronidentiteit gepubliceerd; fysieke acceptatie blijft apart.

## Touch points

- tools/test_candidate_matrix.py (nieuw)
- engine/test_candidate_integration.c (nieuw)
- build.sh (alleen testintegratie)
- docs/worklog-qa036.md (nieuw)
- playtest-results/2026-11-20-qa036/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.
