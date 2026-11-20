---
id: VIS-033
title: Resolve rotated large-building billboard limitations
milestone: M2
lane: evidence
priority: normal
status: claimed
owner: codex-vis033-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Remaining WP-B09 / TODO section 1. A single prerendered building view is not an all-angle geometry solution. Nine QA-003 host samples and raw logs are indexed in this dossier. This is a known remaining limitation, not a newly proven regression in the screenshot fix.

## Acceptance criteria

- [ ] Compare private source models/placements and real frames at all eight yaw angles; distinguish intentional dithering/out-of-room void from misplaced geometry.
- [ ] Choose a bounded representation/fallback and test synthetic camera geometry.
- [ ] Repeat affected viewpoints; measure actual Miyoo memory/performance before claiming <48 MB.

## Touch points

- tools/ro_decor.py
- engine/render.c
- engine/test_content.c
- relevant synthetic decor tests

## Groot uitvoeringspakket — expliciete opdracht 20 november

Zie [docs/VIS-033-WERKPAKKET.md](../../docs/VIS-033-WERKPAKKET.md): negen delen
A–I, één eigenaar/branch, concrete acceptatie en bestandsgrenzen. Basis main
4d9a5a1da3f732d01ca74cbbbff5c4befd469603; branch feat/vis033-camera-decor;
werkmap /home/g14-user1/vis033-camera-decor. Claim en integratorbevestiging:
https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7036523838.

- [x] Eerste broninventaris: 14 manifesten/274 unieke modellen, geen ontbrekende bronverwijzingen.
- [x] Eerste technische nulmeting: 24 defaultspawnbeelden met exit0, oorspronkelijke frames privé.
- [ ] Benoemde probleemcheckpoints en visueel beoordeelde basis vastgelegd.
- [ ] Begrensd representatie-/budgetbesluit vastgelegd.
- [ ] Converter/formaat/renderer/cache met legacycompatibiliteit geïmplementeerd.
- [ ] Originele synthetische regressies en foutpaden plus echte A/B-matrix geslaagd.
- [ ] Native/ARM/package/kit-eindcontrole en bronreview voltooid.
- [ ] Nieuw apparaat-/fysiek bewijs beoordeeld, resterende limieten expliciet.

De oorspronkelijke acceptatiecriteria hierboven zijn nog niet voltooid.
Hostbaseline is geen visuele/renderer-/Miyoo-PASS. Yoshi's bestaande kandidaat
blijft apart; nieuwe clientbeelden/geometry blijven privé, alleen tekstbewijs
wordt gepubliceerd. Deze kaart blijft Claimed tijdens het uitvoeringspakket.
