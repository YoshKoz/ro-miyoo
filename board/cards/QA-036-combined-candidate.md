---
id: QA-036
title: Gezamenlijke kandidaat van Windows-save, HUD en camerafix
milestone: M6
lane: evidence
priority: high
status: blocked
owner: codex-five-execution-20261120
blocked-by: Owner requested pause pending physical playtest feedback; joint verification is incomplete
gate: automated
claimed-at: 2026-11-20
depends-on: []
evidence: []
updated: 2026-11-20
---

## Goal

Voorkom dat afzonderlijk geslaagde PRs als een gezamenlijk geteste game worden behandeld. PR105 en PR106 staan nog open; VIS-033 is via PR107 gemerged.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/archive/VIJF-WERKPAKKETTEN.md).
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
- docs/archive/worklog-qa036.md (nieuw)
- playtest-results/2026-11-20-qa036/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.

Pauze op eigenaarverzoek. PR105/106 in eigen branch ongewijzigd gecombineerd. GCC standaard/hostcheck/content/shops en de echte UI32/32 uitgevoerd; de buitenste UI-shellrun faalde tijdens gelijktijdige testscriptbewerking. bash -n slaagt nu, maar de bevroren volledige eindronde is NIET voltooid. Nieuwe eigen integratietest heeft drie falende savefixturechecks en blijft ongeaccepteerd lokaal WIP. Geen merge/code-PASS geclaimd. Ruwe logs blijven privé onder /home/g14-user1/five-private/qa036.
