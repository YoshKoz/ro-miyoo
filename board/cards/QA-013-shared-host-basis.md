---
id: QA-013
title: Shared host test basis, evidence and S05 parser fix
milestone: M5
lane: evidence
priority: normal
status: review
owner: Perplexity
pr: 44
gate: automated
depends-on: []
evidence: []
updated: 2026-11-14
---

## Goal

Review the shared host basis originally supplied in PR #41, now included in
the combined guarded candidate with QA-016. Preserve the original evidence
and the demonstrated S05 false-green regression.

## Acceptance criteria

- [ ] `./build.sh test` green on the PR
- [ ] The S05 parser bug reproduced before the fix
- [ ] Evidence files included and readable without external assets
- [ ] The two shop cards (QA-001) can rely on this harness afterwards

## Touch points

- `tools/`, `docs/automated-shops-results.md`

## Notes

- Merging this card's PR still does not by itself prove S01-S07 ran.
- The combined candidate supersedes the standalone PR41 delivery; do not
  merge an older runner to start a new device round.
