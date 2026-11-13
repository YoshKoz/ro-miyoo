---
id: QA-003
title: Audit map objects for missing benches, trees and buildings
milestone: M2
lane: evidence
priority: normal
status: backlog
owner: unclaimed
gate: automated
depends-on: [PKG-007, QA-017]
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

- Outside the current SDK/startup-only assignment. Resume after recovery
  review and the explicit next-phase agreement, not as parallel feature work.

- The expanded runner deliberately leaves the visual-object gate BLOCKED.
  Positive counters do not complete this card. Keep real frames private and
  commit only reviewed findings, pipeline status and hashes.

- Silent asset omissions block a release; a documented gap is acceptable evidence.
- The assignment asks for one results/fix PR covering QA-001, QA-002 and
  QA-003. Claim them together under one owner if you run them as one pass.
