---
id: QA-003
title: Audit map objects for missing benches, trees and buildings
milestone: M2
lane: evidence
priority: normal
status: ready
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Check three viewpoints per map for scenery that fails to load or draws in the
wrong place, and record what is missing instead of leaving it silent.

## Acceptance criteria

- [ ] Three viewpoints checked per map in the three-map slice
- [ ] Each missing or misplaced bench, tree or building listed with a screenshot or log reference
- [ ] Findings filed as defects rather than edited into the results as passes
- [ ] Comparison repeated after any scenery fix

## Touch points

- `tools/ro_decor.py` - decor conversion
- `engine/` map drawing
- `playtest-results/` - where the evidence goes

## Notes

- Silent asset omissions block a release; a documented gap is acceptable evidence.
