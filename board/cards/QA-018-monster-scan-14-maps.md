---
id: QA-018
title: WP-B01a fourteen-map scanner regression coverage
milestone: M2
lane: evidence
priority: normal
status: done
owner: codex
gate: automated
claimed-at: 2026-11-19
depends-on: []
evidence: [playtest-results/2026-11-19-qa-018/RESULTS.md, playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Validate the existing 14-map monster scanner with synthetic stdlib-only fixtures. This is the explicitly requested next analysis/test slice of WP-B01, not a gameplay change or completion of the entire pipeline work package. The board had no Ready item; issue #87 records the owner's follow-up instruction and Codex reservation.

## Acceptance criteria

- [x] Existing scanner tests remain unchanged and pass.
- [x] Independent fourteen-map/default filtering and outside-map exclusion are checked.
- [x] Cross-file/map aggregation and CLI/default behaviour have deterministic fixtures.
- [x] Normal and -O tests pass and GCC/Clang standard host suites remain green.
- [x] Production scanner/converter/game behaviour and client assets are unchanged; evidence distinguishes this from full WP-B01 integration.

## Touch points

- tools/test_mob_scan.py
- board/cards/QA-018-monster-scan-14-maps.md
- BOARD.md (generated)
- playtest-results/2026-11-19-qa-018/

## Notes

Owner dispatch/reservation: GitHub issue #87. Codex coordinates; no other active reservation for these paths found. New instructions read from main d48bb6969f89b4825537411124081ddfebc84938. No changes in the primary WSL/Windows repositories. A local model may propose tests; independent execution decides results. Full asset conversion and physical acceptance are NOT RUN in this test-only task.

## Overdracht 20 november 2026

Werkelijk gemerged in PR #88; bewijs van de eigen kaart blijft behouden. Geen apparaatacceptatie geïmpliceerd.
