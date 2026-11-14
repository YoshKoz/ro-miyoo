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
updated: 2026-11-13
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
