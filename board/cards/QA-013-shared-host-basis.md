---
id: QA-013
title: Shared host test basis, evidence and S05 parser fix
milestone: M5
lane: evidence
priority: normal
status: review
owner: PR-41
gate: automated
depends-on: []
pr: 41
evidence: []
updated: 2026-11-14
---

## Goal

Land PR #41: one shared host test basis, recorded evidence, and the S05
parser fix so shop results cannot silently disagree.

## Acceptance criteria

- [ ] `./build.sh test` green on the PR
- [ ] The S05 parser bug reproduced before the fix
- [ ] Evidence files included and readable without external assets
- [ ] The two shop cards (QA-001) can rely on this harness afterwards

## Touch points

- `tools/`, `docs/automated-shops-results.md`

## Notes

- Merging this card's PR still does not by itself prove S01-S07 ran.
