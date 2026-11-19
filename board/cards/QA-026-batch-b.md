---
id: QA-026
title: Stream SHA-256 checks with bounded memory
milestone: M2
lane: evidence
priority: normal
status: review
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-19-batch-b/RESULTS.md]
updated: 2026-11-19
---

## Goal

Explicit owner batch assignment, sequential package QA-026. Reservation issue #89. Stream SHA-256 checks with bounded memory.

## Acceptance criteria

- [x] Original defect reproduced, or missing new capability recorded honestly.
- [x] Focused regressions pass; final collection tests cover integration.
- [x] Existing inputs preserved; no engine, asset or model configuration changes.

## Touch points

- tools/check_local_client_inputs.py, tools/test_local_client_inputs.py, tools/stage_local_client_inputs.py, tools/test_stage_local_client_inputs.py, tools/board.py, tools/test_board.py, board/README.md
- This card, generated BOARD.md and playtest-results/2026-11-19-batch-b/
