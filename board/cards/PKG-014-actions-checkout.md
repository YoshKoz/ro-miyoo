---
id: PKG-014
title: Merge the actions/checkout 4 to 7 dependency bump
milestone: none
lane: ci
priority: low
status: review
owner: PR-40
gate: automated
depends-on: []
pr: 40
evidence: []
updated: 2026-11-14
---

## Goal

Land PR #40 after confirming the three workflows still pass on the new action.

## Acceptance criteria

- [ ] lint, host-tests and board checks green on the PR
- [ ] copilot-setup-steps still installs the host toolchain
- [ ] No behaviour change recorded beyond the version bump

## Touch points

- `.github/workflows/`, `.github/dependabot.yml`

## Notes

- Keep the dependabot config in step so the next bump is one PR, not three.
