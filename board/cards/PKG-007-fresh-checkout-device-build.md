---
id: PKG-007
title: Device build from a fresh checkout on a clean machine
milestone: M0
lane: packaging
priority: normal
status: backlog
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Find out exactly what a fresh checkout cannot reproduce on its own, and pin
those external inputs in BUILD.md.

## Acceptance criteria

- [ ] Build attempted on a clean machine with only documented inputs
- [ ] Every failing step recorded with its missing input
- [ ] BUILD.md updated with the real prerequisites and their sources
- [ ] Resulting zip launched once, or the missing step recorded

## Touch points

- `BUILD.md`, `toolchain/`, `build.sh`

## Notes

- The current answer is "not without external compiler, SDL libraries and assets"; this card replaces that with a step-by-step record.
