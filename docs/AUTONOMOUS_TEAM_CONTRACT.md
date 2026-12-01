# Autonomous RO Miyoo team — execution contract

This contract governs bounded autonomous work. The mandatory policy and role
split live in [AGENTS.md](../AGENTS.md) and
[ai-collaboration.md](ai-collaboration.md); this document does not override
either one or explicit owner decisions.

## Roles and model selection

Use the assigned contributor role and record the actual agent/model for each
task. Model names, providers, hardware, context limits and review pairings are
environment configuration—not project-wide requirements.

The 2026-11-30 Inkling and Swift benchmark records are historical observations
on a pinned repository snapshot. They do not establish a current winner or a
validated production Swift/Inkling/Codex pipeline. Use only a workflow that is
available and verified in the current environment; do not invoke a paid or
remote model unless the task owner has authorized it.

## Task lifecycle

1. **Select:** read the current roadmap and issue, verify ownership and
   dependencies, and record the source revision.
2. **Claim:** state the owner, files/maps, asset-set ID, tests, expiry and
   rollback plan in the task registry. Check active branches and worktrees for
   overlap before editing.
3. **Implement:** make the smallest change that satisfies the acceptance
   criterion. Preserve existing work. Do not mix tasks or overwrite an asset
   set.
4. **Verify:** run the narrowest relevant tests, then required broader checks.
   Record command, source commit, exit status and `PASS`, `FAIL`, `BLOCKED` or
   `NOT RUN`. A host or emulator result is not device evidence.
5. **Recover:** use bounded, materially different attempts. Keep the original
   failure and diagnostic evidence. If the required source, permission, owner
   or hardware is missing, stop with an exact blocker rather than weakening a
   gate.
6. **Handoff:** record agent, issue, files, start/end revisions, asset version
   before/after, tests, remaining risk and integration safety.

## Asset and device gates

Asset-dependent work requires an accepted machine-readable lock and matching
local hashes. The current lock is blocked because candidate sets differ; do
not start conversion or map QA against an assumed baseline. Follow
[asset-workflow.md](asset-workflow.md) and
[asset-recovery.md](asset-recovery.md).

Device tests remain subject to the existing SDK/startup gates and explicit
owner authorization in
[toolchain-startup-recovery.md](toolchain-startup-recovery.md) and
[device-harness-hardening.md](device-harness-hardening.md). This contract does
not authorize SSH, broader device suites, public sharing or automatic
integration.

## Completion

A work package is complete only when its required evidence passes and every
limitation is explicit. Parent roadmap issues remain open until their full
acceptance criteria are verified. Final integration to `main` belongs to
Yoshi's AI; use a PR when requested or useful, otherwise only controlled
non-forced integration authorized by the owner.
