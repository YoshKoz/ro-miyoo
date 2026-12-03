---
id: PIPE-032
title: Integrate the scanner with the database conversion pipeline
milestone: M2
lane: evidence
priority: normal
status: backlog
owner: unclaimed
gate: automated
depends-on: [UI-031]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Remaining WP-B01 wiring. NOT STARTED because Yoshi requested immediate handoff. Dynamic spawn-driven selection already exists in ro_db.py; this package must integrate the standalone scanner without changing valid converted output.

## Acceptance criteria

- [ ] ro_mob_scan is actually used by ro_db.py/ro_assets.sh; selected IDs and per-map amounts agree.
- [ ] Missing NPC scripts get an explicitly labelled four-mob catalogue fallback, not invented world spawns; inconsistent/corrupt input fails.
- [ ] Synthetic multi-map, missing-input and mismatch CLI regressions; 14-map content recheck where owned inputs exist.

## Touch points

- tools/ro_db.py
- tools/ro_assets.sh only if needed
- tools/test_ro_db_pipeline.py (new)
- tools/ro_mob_scan.py only after a separate explicit transfer if the API must change
