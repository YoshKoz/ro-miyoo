# AI collaboration — RO Miyoo

This page defines the current role split and task coordination. The mandatory
rules are in [AGENTS.md](../AGENTS.md); autonomous execution details are in
[AUTONOMOUS_TEAM_CONTRACT.md](AUTONOMOUS_TEAM_CONTRACT.md).

## Roles

| Contributor | Responsibility |
|---|---|
| Yoshi's AI | Main development; owns the accepted game world and final integration to `main`. |
| Antigravity | Engine, gameplay, maps and assets within an explicitly assigned task. |
| G14 + Codex | Local development, independent verification, tests and targeted fixes. |

These are task roles, not fixed model names. Record the actual agent/model used
for each task. Historical benchmark results do not establish a current model
ranking or authorize a new tool, network path or device action. Do not invoke a
paid or remote model unless the task owner has authorized it.

## Task ownership and overlap

- GitHub Issues are the central task registry. Before work, verify the issue is
  open, its current owner, active branches/worktrees and open PRs.
- Claim the issue with the responsible AI, file/map scope, required asset-set
  ID, start commit, tests, blockers and an expiry time. Update or release a
  stale claim; a Markdown note alone is not a lock.
- Do not start when another agent owns overlapping files or maps, unless the
  owner explicitly agrees to an independent test. Stop and report **BLOCKED**
  on unclear ownership or conflicting asset hashes.
- Keep each task small and testable. Preserve existing map improvements; do not
  treat a new conversion as permission to replace an older output.

The proposed contribution-tracking workflow is described in [github-workflow.md](github-workflow.md) (issue #285, subject to owner approval). Issues are the task ledger; a PR is a reviewable, optionally used contribution to an issue. Authorized direct integration must be linked back to that issue. For cross-task questions, prefer Discussions when available.

## Handoff and integration

Each delivery records the agent, issue, files changed, start/end commit,
asset-set ID before/after, exact checks and results, open problems, and whether
the change is safe to integrate. Mark unavailable checks **NOT RUN**, never
PASS. See [the asset workflow](asset-workflow.md) for asset-specific evidence.

Yoshi's AI performs final integration to `main`. Use a focused PR when useful
or requested; a PR is not mandatory for every task. Controlled non-forced
direct integration is allowed only under the owner's authority. Never force
push or rewrite history.

## Historical agreements

The role claims and PR #143 coordination agreement from 2026-11-24 are
historical context, not current assignments or mandatory integration rules.
Re-check current issues and branches for every task; do not infer ownership
from an old PR, model name or document.
