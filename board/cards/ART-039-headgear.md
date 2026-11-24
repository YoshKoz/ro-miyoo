---
id: ART-039
title: Headgear zichtbaar op de speler met correcte laagankers
milestone: M2
lane: rendering
priority: normal
status: blocked
owner: codex-five-execution-20261120
blocked-by: Required SPR/ACT client sources are with Yoshi; owner deferred this work pending physical feedback
gate: automated
depends-on: [ART-038]
evidence: []
updated: 2026-11-20
---

## Goal

Rond het headgeardeel van WP-B07 af: gedragen Hat/Cap/Helm moet op de speler te zien zijn, zonder een nieuw uitrustings- of savesysteem te bouwen.

Uitgewerkt plan: [VIJF-WERKPAKKETTEN](../../docs/archive/VIJF-WERKPAKKETTEN.md).
Planningbasis `d25b75ab311ca39a458b39f338736d699b103371`. Dit is een uitvoeringskaart, geen implementatiebewijs.

## Acceptance criteria

- [ ] Bronmapping en exacte pilotdekking geverifieerd; echte gedragen headgear aantoonbaar zichtbaar.
- [ ] Attachmentankers en laagvolgorde correct voor de benoemde bodies/acties/acht hoeken.
- [ ] Equip/unequip en save/reload werken zonder core/save-/equipmentregelwijziging.
- [ ] Preview, ontbrekende-artfallback en begrensde cachelifecycle getest.
- [ ] Native/ARMbewijs en privacy-/pakketcontrole gepubliceerd; fysieke kwaliteitsbevestiging blijft apart.

## Touch points

- tools/ro_player_art.py
- tools/test_ro_player_art.py
- tools/ro_convert.py (alleen attachment-/spriteconversie)
- tools/ro_assets.sh
- engine/assets.c
- engine/assets.h
- engine/render.c
- engine/render.h
- engine/test_headgear_art.c (nieuw)
- build.sh (gerichte bron-/testintegratie)
- docs/worklog-art039.md (nieuw)
- playtest-results/2026-11-20-art039/ (alleen tekstbewijs)

## Notes

[Planningreservering](https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7046253755). Concrete uitvoerder/branch/werkmap en actuele
basis worden pas bij daadwerkelijke start geclaimd en zichtbaar bevestigd.
Gedeelde docs/BOARD uitsluitend door de integrator. Geen nieuwe testdownloads
uploaden tijdens deze vijfpakkettenopdracht; latere publicatie apart besluiten.
Hostcriteria hierboven sluiten geen fysieke kaart automatisch.

Exclusief aan Codex toegewezen op expliciete eigenaaropdracht; andere AI voert dit pakket niet uit. Status Backlog blijft tot de voorganger Done is.
