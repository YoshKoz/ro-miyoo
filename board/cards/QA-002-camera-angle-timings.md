---
id: QA-002
title: Record all eight camera-angle device timings
milestone: M1
lane: evidence
priority: normal
status: backlog
owner: unclaimed
gate: automated
depends-on: [PKG-007, QA-017]
evidence: []
updated: 2026-11-14
---

## Goal

Time all eight camera angles on the device, so yaw-driven drawing cost is a
measured number instead of an assumption.

## Acceptance criteria

- [ ] All eight angles timed on one identified binary sha256
- [ ] Frame time and resident memory recorded per angle
- [ ] Any angle slower than the 30 fps target called out as a defect
- [ ] Raw `log.txt` kept beside the results

## Touch points

- `bench/` - existing device benchmarks
- `docs/execute-shop-yaw-results.md` - the assignment that asks for these timings
- `docs/integration-playtest.md` - how to identify the build

## Notes

- PAUSED pending the bounded SDK/startup recovery and explicit gameplay
  resumption. Do not launch camera cases to diagnose a missing video backend.

- `docs/device-harness-hardening.md` expands this to three maps/eight angles.
  Distinguish cached nonempty ground submissions from rerasterised cells;
  missing/zero render evidence is not a timing PASS.

- Report the binary hash and package with the numbers; a timing without a build is not evidence.
- The assignment asks for one results/fix PR covering QA-001, QA-002 and
  QA-003. Claim them together under one owner if you run them as one pass.
