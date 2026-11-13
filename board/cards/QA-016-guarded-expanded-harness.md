---
id: QA-016
title: Review guarded harness and combined expanded-test candidate
milestone: M5
lane: evidence
priority: high
status: review
owner: Perplexity
pr: 44
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-13-expanded-harness/2537e74/RESULTS.md]
updated: 2026-11-13
---

## Goal

Integrate the known runner repairs with owner PR42/PR43 and provide one
versioned candidate for a larger real-content test. This is host validation,
not device acceptance and not authorization to merge upstream.

## Acceptance criteria

- [x] Strict exit/run/save/render gates pass the host fault-injection suite normally and under Python -O
- [x] Core and both-compiler real-UI synthetic integration pass on the combined candidate
- [x] Cached versus directly rasterised ground has a real-renderer regression
- [x] Board checks/tests remain enabled alongside all existing evidence tests
- [ ] Owner reviews the combined candidate and the preflight/shops/expanded handoff

## Touch points

- `tools/devtest.py`, `tools/device_evidence.py`, `tools/device/`, harness regressions
- `engine/` telemetry and synthetic renderer regression
- `docs/device-harness-hardening.md`, CI and shared agent instructions

## Notes

- Replaces the pending runner-fix assignment in PR41, preserving its evidence.
- The expanded plan is 24 map/yaw cases, S01-S07, full purchase/return route,
  cold route reload and a 30-minute static load-soak, with a separate visual gate.
- Exactly one explicitly owner-appointed LAN executor; no cloud device execution.
- Actual device/visual cards are not completed by this card's host evidence.
