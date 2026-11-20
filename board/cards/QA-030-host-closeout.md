---
id: QA-030
title: Capture completed screenshots without removing realtime fade
milestone: M2
lane: evidence
priority: normal
status: review
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Capture completed screenshots without removing realtime fade. Reservation issue #92.

## Acceptance criteria

- [x] Original defect reproduced and preserved.
- [x] Relevant GCC/Clang host checks and refusal/regression checks pass.
- [ ] Successor reviews the final PR head and records the merge.

## Touch points

- build.sh; engine/main.c; engine/render.c; engine/render.h; tools/test_shot_transition.py; tools/hostcheck.sh (only the relevant subset per card).
