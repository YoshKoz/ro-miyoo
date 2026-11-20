---
id: UI-031
title: Show job-stat bonuses in the Status window
milestone: M2
lane: evidence
priority: normal
status: review
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Complete the local WP-B03 bonus-display gap, preserving base stats and Novice layout.

## Acceptance criteria

- [x] Missing bonus labels reproduced RED; 24/24 UI tests GREEN, all original 17 preserved.
- [x] Final GCC and Clang standard suites -Werror PASS.
- [ ] Full SDL/hostcheck/content/shops/golden review on this exact final head, then merge.

## Touch points

- engine/ui.c
- engine/test_ui_windows.c
