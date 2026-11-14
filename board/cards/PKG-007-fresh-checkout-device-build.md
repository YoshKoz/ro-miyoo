---
id: PKG-007
title: Restore and reproduce the pinned Miyoo SDK before any gameplay test
milestone: M0
lane: packaging
priority: high
status: claimed
owner: pi-local-01a1d92a
gate: automated
claimed-at: 2026-11-14
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Execute only the HOST phase in `docs/toolchain-startup-recovery.md`.
Restore the pinned Miyoo SDL build, record all external inputs and reproduce
the ARM package. No device access or gameplay tests in this phase.

## Acceptance criteria

- [ ] Actual compiler/sysroot/SDL/dependency provenance and checksums recorded
- [ ] First missing input/configure error fixed or precisely reported with full logs
- [ ] Pinned Miyoo backend and link inputs verified, no borrowed application SDL
- [ ] SDK/probe rebuilt from pinned inputs in a second empty own build directory
- [ ] Clean committed candidate and package manifest delivered; host regressions green

## Touch points

- `BUILD.md`, `toolchain/`, `build.sh`, dependency lock/manifests
- Only minimal required API compatibility with a targeted regression

## Notes

- Stop after the host result. QA-017 owns runtime-gate implementation and
  the separately authorized single target-start. Do not skip to shops.
