---
id: VIS-033
title: Resolve rotated large-building billboard limitations
milestone: M2
lane: evidence
priority: normal
status: blocked
blocked-by: Miyoo hardware measurements and Yoshi visual acceptance of the new VIS-033 candidate
owner: codex-vis033-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md, playtest-results/2026-11-20-vis033/implementation/RESULTS.md]
updated: 2026-11-20
---

## Goal

Remaining WP-B09 / TODO section 1. A single prerendered building view is not an all-angle geometry solution. Nine QA-003 host samples and raw logs are indexed in this dossier. This is a known remaining limitation, not a newly proven regression in the screenshot fix.

## Acceptance criteria

- [x] Compare private source models/placements and real frames at all eight yaw angles; distinguish intentional dithering/out-of-room void from misplaced geometry.
- [x] Choose a bounded representation/fallback and test synthetic camera geometry.
- [ ] Repeat affected viewpoints; measure actual Miyoo memory/performance before claiming <48 MB.

## Touch points

- tools/ro_decor.py
- engine/render.c
- engine/test_content.c
- relevant synthetic decor tests

## Groot uitvoeringspakket — expliciete opdracht 20 november

Zie [docs/archive/VIS-033-WERKPAKKET.md](../../docs/archive/VIS-033-WERKPAKKET.md): negen delen
A–I, één eigenaar/branch, concrete acceptatie en bestandsgrenzen. Basis main
4d9a5a1da3f732d01ca74cbbbff5c4befd469603; branch feat/vis033-camera-decor;
werkmap /home/g14-user1/vis033-camera-decor. Claim en integratorbevestiging:
https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7036523838.

- [x] Eerste broninventaris: 14 manifesten/274 unieke modellen, geen ontbrekende bronverwijzingen.
- [x] Eerste technische nulmeting: 24 defaultspawnbeelden met exit0, oorspronkelijke frames privé.
- [x] Benoemde probleemcheckpoints en visueel beoordeelde basis vastgelegd.
- [x] Begrensd representatie-/budgetbesluit vastgelegd.
- [x] Converter/formaat/renderer/cache met legacycompatibiliteit geïmplementeerd.
- [x] Originele synthetische regressies en foutpaden plus echte A/B-matrix geslaagd.
- [x] Native/ARM/package/kit-eindcontrole en bronreview voltooid.
- [ ] Nieuw apparaat-/fysiek bewijs beoordeeld, resterende limieten expliciet.

Het derde oorspronkelijke criterium blijft open op daadwerkelijk Miyoo-RAM/performancebewijs. Hostfix en vijf gerichte locaties zijn getest via PR107; volledige visuele beoordeling van alle 14 kaarten is niet geclaimd.
Hostbaseline is geen visuele/renderer-/Miyoo-PASS. Yoshi's bestaande kandidaat
blijft apart; nieuwe clientbeelden/geometry blijven privé, alleen tekstbewijs
wordt gepubliceerd. Deze kaart blijft BLOCKED op apparaatacceptatie. Bronreservering loopt tot merge107; daarna claimt de device-AI eigen bewijs.
