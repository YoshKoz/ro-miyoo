---
id: DOC-015
title: Agree acceptance criteria for issue #31 before closing anything
milestone: M5
lane: docs
priority: high
status: blocked
owner: YoshKoz
gate: none
depends-on: []
blocked-by: owner decision on issue #31
evidence: []
updated: 2026-11-14
---

## Goal

Settle what counts as done for issue #31, so merged PRs stop being treated as
evidence by accident.

## Acceptance criteria

- [ ] Each claim in issue #31 matched to a card or a recorded result
- [ ] Remaining gaps listed as cards rather than prose in the issue
- [ ] The PR template rule about `Closes`/`Fixes` #31 updated to match
- [ ] Issue closed only after those cards are done

## Touch points

- `.github/pull_request_template.md`
- `board/`

## Notes

- The PR template already asks reviewers not to use `Closes`/`Fixes` for #31 until its criteria are reviewed.
