---
id: QA-002
title: Record all eight camera-angle device timings
milestone: M1
lane: evidence
priority: normal
status: blocked
owner: unclaimed
gate: automated
depends-on: [PKG-007, QA-017]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
blocked-by: named current package and reachable Miyoo; device phase remains deferred
updated: 2026-11-20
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
- `docs/archive/execute-shop-yaw-results.md` - the assignment that asks for these timings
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

- 2026-11-15 device round: `prt_fild08` x 8 yaw angles measured on binary
  `023a19dc...e01540` in one run (`run-6a4c58708e-pvo8_yj6`): 57.5-59.6 fps,
  peak HWM 19.0 MiB, turned views submit 130-272 ground cells per frame and yaw 0
  correctly reports the copied cache chunk. Data:
  `playtest-results/2026-11-13-expanded-harness/2ec179f/`. The `prontera` and
  `prt_in` angles are still **NOT RUN**, so the card stays open.

## Overdracht 20 november 2026

Hostshop- en contentcontroles PASS zijn aanvullend bewijs. Deze kaart vraagt echte apparaatmetingen; die zijn NIET uitgevoerd. Gebruik de benoemde actuele package en docs/device-harness-hardening.md; geen oude installed helper of herhaalde blinde startupretries.
