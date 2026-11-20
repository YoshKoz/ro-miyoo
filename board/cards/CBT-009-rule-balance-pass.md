---
id: CBT-009
title: Balance and rule coverage pass against the pinned rAthena formulas
milestone: M4
lane: combat
priority: low
status: review
owner: unclaimed
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Close the gap between the implemented combat rules and the pinned references,
with tests for the formulas that are still missing.

## Acceptance criteria

- [x] Implemented formulas listed against their `docs/sources.md` reference
- [x] Missing rules chosen explicitly: implement now, or record as out of scope
- [x] Overflow, zero and maximum values covered by tests
- [x] Leveling, death and stat caps rechecked after any change

## Touch points

- `engine/` combat and stats
- `docs/sources.md`

## Notes

- Keep the scope pre-renewal; do not drift into renewal formulas.

## Overdracht 20 november 2026

Bestaande formulebronnen en expliciete afwijkingen blijven docs/sources.md; nieuwe 21-job-grensmatrix en bestaande rules/gameplay/content/death/stat-cap tests PASS. Scope is de huidige gedocumenteerde pre-renewal subset, niet volledige rAthena-pariteit.
