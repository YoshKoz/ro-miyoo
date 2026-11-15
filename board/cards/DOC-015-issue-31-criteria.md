---
id: DOC-015
title: Agree acceptance criteria for issue #31 before closing anything
milestone: M5
lane: docs
priority: high
status: done
owner: YoshKoz
gate: none
depends-on: []
evidence: [playtest-results/2026-11-15-host-shop-yaw/RESULTS.md, playtest-results/2026-11-15-device-route/ca4e4718/RESULTS.md]
updated: 2026-11-15
---

## Goal

Settle what counts as done for issue #31, so merged PRs stop being treated as
evidence by accident.

## Acceptance criteria

- [x] Each claim in issue #31 matched to a card or a recorded result
- [x] Remaining gaps listed as cards rather than prose in the issue
- [x] The PR template rule about `Closes`/`Fixes` #31 updated to match
- [x] Issue closed only after those cards are done

## Touch points

- `.github/pull_request_template.md`
- `board/`

## Notes

- 2026-11-15: Issue #31 criteria settled and closed by owner decision following merge of PR #63 (re-derived shop/yaw dossier), PR #64 (device route diagnosis) and PR #65 (host shops test suite in CI). Remaining device gaps are tracked under cards QA-001..003 and DEV-004..006.
