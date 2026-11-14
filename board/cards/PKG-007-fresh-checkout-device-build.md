---
id: PKG-007
title: Restore and reproduce the pinned Miyoo SDK before any gameplay test
milestone: M0
lane: packaging
priority: high
status: review
owner: pi-local-01a1d92a
gate: automated
claimed-at: 2026-11-14
depends-on: []
evidence: [playtest-results/2026-11-14-host-build/c1e5423/RESULTS.md]
updated: 2026-11-14
---

## Goal

Execute only the HOST phase in `docs/toolchain-startup-recovery.md`.
Restore the pinned Miyoo SDL build, record all external inputs and reproduce
the ARM package. No device access or gameplay tests in this phase.

## Acceptance criteria

- [x] Actual compiler/sysroot/SDL/dependency provenance and checksums recorded
- [x] First missing input/configure error fixed or precisely reported with full logs
- [x] Pinned Miyoo backend and link inputs verified, no borrowed application SDL
- [x] SDK/probe rebuilt from pinned inputs in a second empty own build directory
- [x] Clean committed candidate and package manifest delivered; host regressions green

Evidence: `playtest-results/2026-11-14-host-build/c1e5423/` (candidate `c1e5423`, host only).
The runtime gate stays with QA-017; `DEVICE_READY` is NOT RUN.

## Touch points

- `BUILD.md`, `toolchain/`, `build.sh`, dependency lock/manifests
- Only minimal required API compatibility with a targeted regression

## Notes

- Stop after the host result. QA-017 owns runtime-gate implementation and
  the separately authorized single target-start. Do not skip to shops.
