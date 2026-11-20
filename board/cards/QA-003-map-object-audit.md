---
id: QA-003
title: Audit map objects for missing benches, trees and buildings
milestone: M2
lane: evidence
priority: normal
status: done
owner: unclaimed
gate: automated
depends-on: [PKG-007, QA-017]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md, playtest-results/2026-11-20-pr94-final/RESULTS.md]
updated: 2026-11-20
---

## Goal

Check three viewpoints per map for scenery that fails to load or draws in the
wrong place, and record what is missing instead of leaving it silent.

## Acceptance criteria

- [x] Three viewpoints checked per map in the three-map slice
- [x] Each missing or misplaced bench, tree or building listed with a screenshot or log reference
- [x] Findings filed as defects rather than edited into the results as passes
- [x] Comparison repeated after any scenery fix

## Touch points

- `tools/ro_decor.py` - decor conversion
- `engine/` map drawing
- `playtest-results/` - where the evidence goes

## Notes

- Outside the current SDK/startup-only assignment. Resume after recovery
  review and the explicit next-phase agreement, not as parallel feature work.

- The expanded runner deliberately leaves the visual-object gate BLOCKED.
  Positive counters do not complete this card. Keep real frames private and
  commit only reviewed findings, pipeline status and hashes.

- Silent asset omissions block a release; a documented gap is acceptable evidence.
- The assignment asks for one results/fix PR covering QA-001, QA-002 and
  QA-003. Claim them together under one owner if you run them as one pass.

## Overdracht 20 november 2026

Negen echte hostbeelden op vaste posities bekeken en na QA-030 herhaald. Hashes/logs staan in dit dossier; private beelden blijven lokaal. Bekende camera-billboardbeperking naar VIS-033; geen hele-kaart-objectvolledigheid of device-PASS.

## Definitieve acceptatie — 20 november 2026

PR #94 is werkelijk gemerged. Exacte eindronde: 35 gerichte uitvoeringen, GCC/Clang, echte UI32/32 en afzonderlijk acht synthetische goldens per compiler PASS; geen baselines veranderd. Dit is hostacceptatie van de kaart, geen Windows-/device-/releaseacceptatie. Merge: https://github.com/YoshKoz/ro-miyoo/pull/94. Bewijs: playtest-results/2026-11-20-pr94-final/RESULTS.md.
