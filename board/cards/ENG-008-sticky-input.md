---
id: ENG-008
title: Reproduce the sticky input seen during external input injection
milestone: M3
lane: input
priority: normal
status: ready
owner: unclaimed
gate: automated
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Turn the reported sticky input from the interactive session into either a
reproducer or a recorded non-defect.

## Acceptance criteria

- [ ] Injected-input path documented: how the injection differs from the device
- [ ] Reproduction attempted with held and released buttons across a map change
- [ ] Outcome stated as defect with a reproducer, or as not reproducible on the device
- [ ] A regression test or a note that the harness cannot cover it

## Touch points

- `engine/` input handling and pause state

## Notes

- The report does not yet identify an engine defect; do not claim one before reproducing.
