---
id: ENG-008
title: Reproduce the sticky input seen during external input injection
milestone: M3
lane: input
priority: normal
status: done
owner: pi-local
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-14-eng-008-hold/RESULTS.md]
updated: 2026-11-14
---

## Goal

Turn the reported sticky input from the interactive session into either a
reproducer or a recorded non-defect.

## Acceptance criteria

- [x] Injected-input path documented: how the injection differs from the device
- [x] Reproduction attempted with held and released buttons across a map change
- [x] Outcome stated as defect with a reproducer, or as not reproducible on the device
- [x] A regression test or a note that the harness cannot cover it

## Touch points

- `engine/` input handling and pause state

## Notes

- The report does not yet identify an engine defect; do not claim one before reproducing.
- **Outcome: reproduced on the host, engine-side mechanism identified, device step NOT RUN.** Movement is read from
  `SDL_GetKeyboardState` (level state) with no hold timeout, no focus-loss handler and no reset on a warp, so a
  press whose release never arrives keeps the player walking across map changes. Evidence:
  `playtest-results/2026-11-14-eng-008-hold/` (120 px of un-released walking in the new map, 0 px after a real
  release).
- **Injection path** (`docs/archive/input-injection.md`): `keytap`/`rod` write `EV_KEY` records straight to
  `/dev/input/event0` — the device's only input node (`soc:gpio_keys`) — so injection is the same kernel and SDL
  path as hardware. The real difference is that the injector is a separate process: it releases its key on
  `SIGTERM`/`SIGINT`/`SIGHUP`, but `SIGKILL`, an OOM kill, a case deadline or a killed process group leave the key
  down.
- **Coverage**: `engine/test_input_hold.c` + `tools/check_input_hold.py`, run by `tools/hostcheck.sh`. The gate
  refuses a run where the reproducer stops reproducing or a real release still drifts, so the mechanism cannot
  silently vanish from the suite. `NOT RUN` on device: killing a real injector mid-hold needs an appointed device
  executor.
- **Not fixed here.** A lost release has no recovery by design; the card only asked for a reproducer. Follow-ups,
  each needing an owner decision: clear held movement keys on `SDL_WINDOWEVENT_FOCUS_LOST`; make the harness refuse
  to reuse a session after a killed injector; consider edge-state movement only after a hand-play comparison.
- **Merged in #58** (2026-11-14), so the card is `done`; the reproducer runs in `tools/hostcheck.sh` from then on.
