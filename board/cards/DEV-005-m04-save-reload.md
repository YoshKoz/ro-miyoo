---
id: DEV-005
title: M04 physical - complete the save and reload comparison
milestone: M3
lane: device
priority: high
status: blocked
owner: YoshKoz
gate: physical
depends-on: []
blocked-by: owner hand-play on the device
evidence: []
updated: 2026-11-14
---

## Goal

Close M04 by comparing a saved character against the same character after a
real quit and relaunch.

## Acceptance criteria

- [ ] Save made by hand, then quit through Onion
- [ ] Relaunch compared field by field: level, stats, inventory, zeny, position
- [ ] Differences recorded as defects, not reconciled by hand
- [ ] Unreadable-save handling checked once with a deliberately truncated file

## Touch points

- `packaging/PLAYTEST.md` - M04
- `engine/` save code, see `97adf68` for the earlier corrupt-save fix

## Notes

- Automated save tests already pass; this card is about the hand-played sequence only.
