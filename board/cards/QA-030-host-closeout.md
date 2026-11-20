---
id: QA-030
title: Capture completed screenshots without removing realtime fade
milestone: M2
lane: evidence
priority: normal
status: done
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md, playtest-results/2026-11-20-pr94-final/RESULTS.md]
updated: 2026-11-20
---

## Goal

Capture completed screenshots without removing realtime fade. Reservation issue #92.

## Acceptance criteria

- [x] Original defect reproduced and preserved.
- [x] Relevant GCC/Clang host checks and refusal/regression checks pass.
- [x] Successor reviews the final PR head and records the merge.

## Touch points

- build.sh; engine/main.c; engine/render.c; engine/render.h; tools/test_shot_transition.py; tools/hostcheck.sh (only the relevant subset per card).

## Definitieve acceptatie — 20 november 2026

PR #94 is werkelijk gemerged. Exacte eindronde: 35 gerichte uitvoeringen, GCC/Clang, echte UI32/32 en afzonderlijk acht synthetische goldens per compiler PASS; geen baselines veranderd. Dit is hostacceptatie van de kaart, geen Windows-/device-/releaseacceptatie. Merge: https://github.com/YoshKoz/ro-miyoo/pull/94. Bewijs: playtest-results/2026-11-20-pr94-final/RESULTS.md.
