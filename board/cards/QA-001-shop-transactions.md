---
id: QA-001
title: Measure shop transactions S01-S07 and record the result
milestone: M5
lane: evidence
priority: high
status: blocked
owner: unclaimed
gate: automated
depends-on: [PKG-007, QA-017]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
blocked-by: named current package and reachable Miyoo; device phase remains deferred
updated: 2026-11-20
---

## Goal

Produce measured shop transactions S01-S07 for a named build, following the
pending assignment in `docs/archive/execute-shop-yaw-results.md`.

## Acceptance criteria

- [ ] `docs/archive/execute-shop-yaw-results.md` executed against a recorded commit
- [ ] S01-S07 recorded with expected and actual zeny, item and stack state
- [ ] Results written with `docs/archive/automated-shops-results.md` and stored under `playtest-results/`
- [ ] `./build.sh test` and `./build.sh content` run for the same commit

## Touch points

- `docs/archive/execute-shop-yaw-results.md` - the plan to execute
- `docs/archive/automated-shops-results.md` - result template
- `engine/` shop code - the behaviour under test

## Notes

- PAUSED by `docs/toolchain-startup-recovery.md`. Resume only after the SDK
  and real-backend startup evidence are accepted and the owner explicitly
  releases the gameplay phase. No repeated SDL-bootstrap failures as shop runs.

- The repaired executable procedure is `docs/device-harness-hardening.md`;
  review QA-016 and use the named combined candidate, not old installed helpers.

- Automated evidence does not need the physical M01-M06 checklist; keep the two separate.
- PR #24 supplied the plan. Merging it is not evidence that these tests ran.
- The assignment asks for one results/fix PR covering QA-001, QA-002 and
  QA-003. Claim them together under one owner if you run them as one pass.

- 2026-11-15 device round: S01-S07 **NOT RUN**. Every attempt failed with an
  empty `driver.jsonl` (`driver reply count differs from commands`). Cause found:
  BusyBox ash does not pass a function-call stdin redirection to a background
  child, so `rod` read EOF and exited 0. Fixed in `route_run.sh` (`9e16bf8`,
  regression test `59dec39`) and the device then dropped off the network before
  the fix could be exercised. No shop numbers exist yet; see
  `playtest-results/2026-11-13-expanded-harness/59dec39/SHOPS-BLOCKED.md`.

## Overdracht 20 november 2026

Hostshop- en contentcontroles PASS zijn aanvullend bewijs. Deze kaart vraagt echte apparaatmetingen; die zijn NIET uitgevoerd. Gebruik de benoemde actuele package en docs/device-harness-hardening.md; geen oude installed helper of herhaalde blinde startupretries.
