---
id: CBT-009
title: Balance and rule coverage pass against the pinned rAthena formulas
milestone: M4
lane: combat
priority: low
status: backlog
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Close the gap between the implemented combat rules and the pinned references,
with tests for the formulas that are still missing.

## Acceptance criteria

- [ ] Implemented formulas listed against their `docs/sources.md` reference
- [ ] Missing rules chosen explicitly: implement now, or record as out of scope
- [ ] Overflow, zero and maximum values covered by tests
- [ ] Leveling, death and stat caps rechecked after any change

## Touch points

- `engine/` combat and stats
- `docs/sources.md`

## Notes

- Keep the scope pre-renewal; do not drift into renewal formulas.
