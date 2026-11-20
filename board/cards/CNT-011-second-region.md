---
id: CNT-011
title: Add a second map region beyond the three-map slice
milestone: M5
lane: content
priority: low
status: blocked
owner: unclaimed
gate: automated
depends-on: [CNT-010]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
blocked-by: verified owned second-region inputs and a declared region selection
updated: 2026-11-20
---

## Goal

Extend the world past Prontera, the field and the shop interior, with the
content checks and travel tests that the slice already uses.

## Acceptance criteria

- [ ] Map chosen and its external assets documented in BUILD.md
- [ ] Warp and collision routes tested both directions
- [ ] Monsters, drops and NPCs added behind the existing content checks
- [ ] Repeated map travel still passes without growing memory

## Touch points

- `tools/` converters, `engine/` map loading
- `playtest-results/` for the new area

## Notes

- Do not commit Gravity assets. The user supplies their own.
- 2026-11-15: TASK-04 expanded the default conversion slice to 14 maps around Prontera/Izlude (prt_fild01..prt_fild08, izlude, izlude_in, prt_church, prt_castle). Adding a second region outside the Prontera area remains backlog.

## Overdracht 20 november 2026

Tweede regio ontbreekt in de geverifieerde lokale invoerset. De huidige 14 kaarten zijn getest; een tweede stad/velden vragen eigen lawful clientinputs plus pinned rAthena en bidirectionele routes/soak. Dit is geen herstel van de reeds werkende 14-map-slice.
