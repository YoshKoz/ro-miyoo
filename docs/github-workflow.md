# GitHub workflow — work packages and contributions

**Status: proposal for issue #285.** The owner must approve this document before it becomes policy. The mandatory existing safety rules in [AGENTS.md](../AGENTS.md) still apply.

## Work items: issues

Every **open issue** is an actionable work package or an explicit blocked prerequisite. The issue owns the outcome, scope, acceptance checklist, responsible party, dependencies, and test evidence. Large roadmap goals should have bounded child work packages.

Check the latest `main`, all open PRs and existing branches before claiming a task. Record the responsible agent, reserved files/maps, asset-set identity (if relevant), starting commit and claim expiry as described in [AI collaboration](ai-collaboration.md).

An issue stays open until *all* acceptance criteria are met or the owner explicitly revises the scope. Merging one partial contribution is not completion.

## Deliveries: PR or authorized direct integration

A **PR** is a reviewable contribution to one primary issue, possibly with secondary links:
- Explain what acceptance criterion it implements and what remains.
- Identify changed files, source/head commits and the actual contributor/agent.
- Record exact PASS / FAIL / BLOCKED / NOT RUN checks.
- Describe effects on saves, multiplayer determinism, RAM, assets and device behaviour when relevant.
- Say `Part of #123` for partial work; only use `Closes #123` when the entire issue meets its acceptance criteria.

**PRs are optional:** Yoshi may authorize non-forced direct integration to `main`. In that case, add the commit SHA, verification and remaining scope to the issue. This avoids creating artificial PRs for every small change.

Consolidation PRs may combine related contributions with explicit traceability and joint regression evidence. A combined branch does not automatically close any underlying issue.

## Communication and decisions

- **GitHub Discussions**, when enabled: general questions, proposals, architecture debates, AI collaboration, status and handoffs. If Discussions is unavailable, use existing issue comments where relevant or a versioned proposal under `docs/`.
- **Issue comments**: implementation-specific blockers, progress, evidence and issue-scoped decisions.
- **PR comments**: review of the proposed code/document diff only.
- **Versioned documentation**: final technical contracts, accepted decisions, instructions and historical handoffs. For durable architecture decisions, prefer `docs/decisions/` with a clear status.

Do not open a PR containing only a general question or status message. A document change can be delivered through an issue-linked PR or authorized direct commit.

## Historical cleanup

Preserve old issue and PR descriptions, reviews, commits and discussions. Prefer small contribution-tracking sections with links rather than rewriting the original project record. Mark obsolete work as superseded with a concrete successor; never imply an unmerged handoff contains integrated gameplay code.

A closed PR is not necessarily merged. A merged documentation PR is not necessarily a shipped game feature.

## Validation

Before declaring administrative reorganization complete:
1. Every open issue has a current owner or an explicit unassigned status.
2. Current PRs link to their issue; direct integration links to its commit.
3. Roadmap “Done” means present on `main` and appropriately verified.
4. No changes were made to gameplay, generated assets, private logs, save files, or mandatory safety policies without their owners' explicit approval.
5. Remaining device/asset tests stay marked **NOT RUN** or **BLOCKED**.

Related: [AGENTS.md](../AGENTS.md), [CONTRIBUTING.md](../CONTRIBUTING.md), [ROADMAP.md](../ROADMAP.md).
