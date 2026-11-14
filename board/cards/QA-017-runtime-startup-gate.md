---
id: QA-017
title: Prove the real Miyoo video backend before any gameplay run
milestone: M0
lane: evidence
priority: high
status: done
owner: YoshKoz-appointed-local-pi
gate: automated
claimed-at: 2026-11-14
depends-on: [PKG-007]
evidence: [playtest-results/2026-11-14-sdk-startup/45ecc2da/RESULTS.md, playtest-results/2026-11-14-startup-gate/2d5c3e14/RESULTS.md]
updated: 2026-11-14
---

## Goal

Execute the runtime/startup phase in `docs/toolchain-startup-recovery.md`.
Identity-only preflight must not imply DEVICE_READY. After host regressions,
at most one separately owner-authorized LAN attempt opens the real backend,
submits the first frame and exits cleanly.

## Acceptance criteria

- [x] Missing/wrong backend fails even if binary and asset identity match
- [x] SDL initialization/window/texture/first-frame failures cannot yield STARTUP_OK
- [x] Timeout, stale logs, missing cleanup and changed candidate invalidate readiness
- [x] Target logs identify actual runtime/selected backend, first frame and clean exit
- [x] Named exclusive LAN appointment and complete safe raw logs/process evidence recorded
- [x] No shops, matrix, soak, feature expansion or automatic retry performed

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

- 2026-11-14 target start: **PASS** on candidate `45ecc2da…` (`run-d3f0eb1e0a-d4q6vbkv`).
  Probe: SDL 2.0.20, driver `Mini` opened, renderer `Miyoo Mini`, frame 1. Game:
  `first frame: present=1 driver=Mini t=97ms`, 5 s, 58.7 fps, exit 0, cleanup OK,
  candidate hash unchanged. Two earlier attempts failed on staging mistakes of
  mine (missing `lib/`, undefined `HERE`), each fixed only after an explicit
  follow-up from YoshKoz; neither reached SDL_Init. No shops/matrix/soak ran.
  Full `ps` pairs stay private; a filtered excerpt is published.
- Not proven here: audio (`MI_AO_SetPubAttr … 0xa0052009`), visual quality,
  longer runs, other maps.

Evidence: `playtest-results/2026-11-14-startup-gate/2d5c3e14/` — DEVICE_READY on 2026-11-14
(video `Mini`, renderer `Miyoo Mini`, first frame presented, 5 s loop at 58.2 fps, exit 0).
Audio is a separate gate and was NOT RUN under SSH (MainUI holds `/dev/mi_ao`).
The first verdict was wrong because of two parser defects (ANSI at line start, renderer name with a
space); they are fixed and the same log was re-judged offline — no second target start.

Evidence: `playtest-results/2026-11-14-startup-gate/2d5c3e14/` — DEVICE_READY on 2026-11-14 (video `Mini`,
renderer `Miyoo Mini`, first frame presented, 5 s loop at 58.2 fps, exit 0, cleanup proof). Audio is a separate gate
and was NOT RUN under SSH (MainUI holds `/dev/mi_ao`). The gate's first verdict was wrong through two parser defects
(MI SDK colour codes at line start, renderer name with a space); both are fixed with regressions and the same log was
re-judged offline — no second target start.
