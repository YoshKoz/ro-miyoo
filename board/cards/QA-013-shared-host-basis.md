---
id: QA-013
title: Shared host test basis, evidence and S05 parser fix
milestone: M5
lane: evidence
priority: normal
status: done
owner: Perplexity
gate: automated
depends-on: []
pr: 44
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md]
updated: 2026-11-20
---

## Goal

Review the shared host basis originally supplied in PR #41, now included in
the combined guarded candidate with QA-016. Preserve the original evidence
and the demonstrated S05 false-green regression.

## Acceptance criteria

- [x] `./build.sh test` green on the PR
- [x] The S05 parser bug reproduced before the fix
- [x] Evidence files included and readable without external assets
- [x] The two shop cards (QA-001) can rely on this harness afterwards

## Touch points

- `tools/`, `docs/archive/automated-shops-results.md`

## Notes

- Merging this card's PR still does not by itself prove S01-S07 ran.
- The combined candidate supersedes the standalone PR41 delivery; do not
  merge an older runner to start a new device round.

## Overdracht 20 november 2026

PR #44 is al gemerged. Historisch S05-fout/fixbewijs in docs/archive/shared-host-reconciliation.md en 2537e74-dossier; actuele parser/harnesstests normaal/-O en directe hostcheck PASS. QA-001 blijft apparaatwerk.
