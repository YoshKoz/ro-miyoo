---
id: CNT-010
title: Novice-to-Knight job progression and change-job rules
milestone: M5
lane: content
priority: low
status: backlog
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: 2026-11-15
---

## Goal

Make the first job path real: job change, skill access, stat and level gates
up to base level 99.

## Acceptance criteria

- [ ] Change-job requirements written down before implementation
- [ ] Job-specific stats and skill points implemented or listed as deferred
- [x] Save format extended without breaking existing saves (v5 with weapon_atk and armor_def, backwards-compatible with v2..v4 in TASK-05)
- [ ] Progress page updated with what is playable

## Touch points

- `engine/` stats, save format and menus
- `docs/progress.md`

## Notes

- This is the largest open content item; split it into cards rather than one large change.
- 2026-11-15: Save format v5 implemented in TASK-05 (adds equipped weapon ATK and armour DEF; loads v2-v4 cleanly). Job mechanics (TASK-06 / TASK-07) remain open in backlog.
