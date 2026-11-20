---
id: PKG-014
title: Merge the actions/checkout 4 to 7 dependency bump
milestone: none
lane: ci
priority: low
status: done
owner: PR-40
gate: automated
depends-on: []
pr: 40
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Land PR #40 after confirming the three workflows still pass on the new action.

## Acceptance criteria

- [x] Original PR lint/test/copilot-setup-steps checks succeeded; current board checks pass locally
- [x] copilot-setup-steps still installs the host toolchain
- [x] No behaviour change recorded beyond the version bump

## Touch points

- `.github/workflows/`, `.github/dependabot.yml`

## Notes

- Keep the dependabot config in step so the next bump is one PR, not three.

## Overdracht 20 november 2026

PR #40 is al gemerged. Originele checkruns lint/test/copilot-setup-steps success (historical-checks.json); huidige boardtests slagen lokaal. Geen actuele Actions-PASS geclaimd.
