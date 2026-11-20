---
id: QA-023
title: Missing explicit mob database returns BLOCKED
milestone: M2
lane: evidence
priority: normal
status: done
owner: codex
gate: automated
depends-on: []
evidence: [playtest-results/2026-11-19-batch-a/RESULTS.md, playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Explicit batch assignment from Yoshi, package QA-023: Missing explicit mob database returns BLOCKED. Implemented sequentially under one reserved owner, not in parallel.

## Acceptance criteria

- [x] Reproducing regression failed on the original scanner.
- [x] Focused regression passes after this package and existing tests remain covered by final batch validation.
- [x] Evidence separates expected RED from final PASS; no client assets or gameplay code changed.

## Touch points

- tools/ro_mob_scan.py
- tools/test_mob_scan.py
- This card, generated BOARD.md and playtest-results/2026-11-19-batch-a/

## Overdracht 20 november 2026

Werkelijk gemerged in PR #90; bewijs van de eigen kaart blijft behouden. Geen apparaatacceptatie geïmpliceerd.
