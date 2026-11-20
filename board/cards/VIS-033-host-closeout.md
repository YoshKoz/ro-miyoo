---
id: VIS-033
title: Resolve rotated large-building billboard limitations
milestone: M2
lane: evidence
priority: normal
status: backlog
owner: unclaimed
gate: automated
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
