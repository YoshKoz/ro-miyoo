---
id: ENG-012
title: RSW yaw for decor, warp portal sprite and menu chrome
milestone: M6
lane: rendering
priority: normal
status: review
owner: PR-42
gate: automated
depends-on: []
pr: 42
evidence: []
updated: 2026-11-14
---

## Goal

Land PR #42: draw decor with its RSW yaw, add the warp portal sprite and tidy
the client menu chrome and font.

## Acceptance criteria

- [ ] `./build.sh test` green on the PR
- [ ] Before and after screenshots or timings attached to the PR
- [ ] Memory still below the 48 MB target after the extra sprites
- [ ] No changes outside decor, portal and menu drawing

## Touch points

- `engine/` drawing and menu code, `tools/ro_decor.py`

## Notes

- This card tracks an open PR; it does not gate the physical release checklist.
