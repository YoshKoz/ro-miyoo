---
id: ARE-000
title: Short outcome, not a list of steps
milestone: M3
lane: engine
priority: normal
status: backlog
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: YYYY-MM-DD
---

## Goal

One paragraph: what changes for a player or for a reader of the evidence.

## Acceptance criteria

- [ ] A result someone else can check without asking you
- [ ] The evidence command or file this produces
- [ ] What would make this a FAIL rather than a pass

## Definition of done

A card is done when all five hold. `tools/board.py finish` refuses the first three.

- [ ] Every acceptance box is ticked with a result, not an intention
- [ ] The evidence path exists and someone else can re-run it
- [ ] Every result is labelled `host`, `device`, `NOT RUN` or `BLOCKED` with the reason
- [ ] A PR carries the card id and merged, or the card says why it stopped short
- [ ] `BOARD.md` was regenerated, not hand-edited

A merge is not a test, and a review is not evidence. Where the gate is `physical`, the owner's hand-play on the
device is the evidence; where it is `automated`, a check must be able to fail. See `docs/process.md`.

## Touch points

- `engine/` - the module this card is allowed to change
- `docs/` - where the result is recorded

## Notes

- Copy this file to `board/cards/<ID>-<slug>.md` and replace the id and title.
