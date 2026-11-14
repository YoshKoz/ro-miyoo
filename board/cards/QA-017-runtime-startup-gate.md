---
id: QA-017
title: Prove the real Miyoo video backend before any gameplay run
milestone: M0
lane: evidence
priority: high
status: backlog
owner: unclaimed
gate: automated
depends-on: [PKG-007]
evidence: []
updated: 2026-11-15
---

## Goal

Execute the runtime/startup phase in `docs/toolchain-startup-recovery.md`.
Identity-only preflight must not imply DEVICE_READY. After host regressions,
at most one separately owner-authorized LAN attempt opens the real backend,
submits the first frame and exits cleanly.

## Acceptance criteria

- [ ] Missing/wrong backend fails even if binary and asset identity match
- [ ] SDL initialization/window/texture/first-frame failures cannot yield STARTUP_OK
- [ ] Timeout, stale logs, missing cleanup and changed candidate invalidate readiness
- [ ] Target logs identify actual runtime/selected backend, first frame and clean exit
- [ ] Named exclusive LAN appointment and complete safe raw logs/process evidence recorded
- [ ] No shops, matrix, soak, feature expansion or automatic retry performed

## Touch points

- `engine/main.c` runtime/startup telemetry, minimal SDL probe
- `tools/devtest.py`, evidence gates, guarded device helpers and regressions
- `docs/toolchain-startup-recovery.md`, versioned result dossier

## Notes

- No cloud device work. No dummy/offscreen fallback, borrowed SDL, personal
  saves, broad kills, reboot, unapproved merge or implicit monitoring.
- Remain incomplete without the target attempt; host mocks alone cannot finish.
- Stop and report after one target attempt, including success. Later gameplay
  requires review and a separate explicit go-ahead.

- 2026-11-15 host part delivered (no claim: the board still blocks on PKG-007
  review, and forcing that guard would defeat it). `tools/device/sdlprobe.c`,
  `tools/startup_gate.py`, `tools/test_startup_gate.py` and `tools/devtest.py
  startup` implement IDENTITY_OK / RUNTIME_COMPATIBLE / STARTUP_OK with 24 host
  regressions (good mock passes, 15+ negatives refused). DEVICE_READY is
  impossible without all three.
- **Device: NOT RUN.** The Miyoo is unreachable (`.41`, ARP INCOMPLETE), so the
  single authorised target attempt has not been used. The device path of
  `startup_run.sh` is shellcheck-clean but never executed on hardware; treat it
  as unproven until the one attempt runs and its raw logs are attached.
