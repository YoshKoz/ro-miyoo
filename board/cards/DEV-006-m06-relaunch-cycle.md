---
id: DEV-006
title: M06 physical - repeated launch and quit through Onion
milestone: M6
lane: device
priority: normal
status: blocked
owner: YoshKoz
gate: physical
depends-on: []
blocked-by: owner hand-play on the device
evidence: []
updated: 2026-11-14
---

## Goal

Launch and quit several times in a row and confirm Onion returns cleanly every
time, with no leftover process, black screen or lost save.

## Acceptance criteria

- [ ] At least five launch/quit cycles recorded
- [ ] Each cycle notes the return to Onion or the failure mode
- [ ] `log.txt` rotation checked so the last session survives
- [ ] Sound audibility noted once per cycle if not already covered by PR #22

## Touch points

- `packaging/launch.sh` - launcher and cleanup
- `packaging/PLAYTEST.md` - M06

## Notes

- Sound was already confirmed by listening at PR #22; do not ask for that test again.
