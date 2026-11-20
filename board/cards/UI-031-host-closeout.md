---
id: UI-031
title: Show job-stat bonuses in the Status window
milestone: M2
lane: evidence
priority: normal
status: done
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md, playtest-results/2026-11-20-pr94-final/RESULTS.md]
updated: 2026-11-20
---

## Goal

Complete the local WP-B03 bonus-display gap, preserving base stats and Novice layout.

## Acceptance criteria

- [x] Missing bonus labels reproduced RED; 24/24 UI tests GREEN, all original 17 preserved.
- [x] Final GCC and Clang standard suites -Werror PASS.
- [x] Full SDL/hostcheck/content/shops/golden review on this exact final head, then merge.

## Touch points

- engine/ui.c
- engine/test_ui_windows.c

## Definitieve acceptatie — 20 november 2026

PR #94 is werkelijk gemerged. Exacte eindronde: 35 gerichte uitvoeringen, GCC/Clang, echte UI32/32 en afzonderlijk acht synthetische goldens per compiler PASS; geen baselines veranderd. Dit is hostacceptatie van de kaart, geen Windows-/device-/releaseacceptatie. Merge: https://github.com/YoshKoz/ro-miyoo/pull/94. Bewijs: playtest-results/2026-11-20-pr94-final/RESULTS.md.
