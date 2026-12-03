# RO-Miyoo G14 development handoff

This draft pull request transfers the G14 development record to YoshKoz. **Review and port individual changes. Avoid a blind merge or a wholesale replacement of upstream files.** The branch contains the local code, tests, recipes and work in progress as inspectable patches and standalone files. The engine at the branch root is Yoshi’s `main` at `8a7fa4f4658e3885206a35e8560d6be1a21b132f`.

## Start here

1. Read the [feature inventory and integration notes](handoff/DEVELOPMENT.md) for what exists, its evidence, and which upstream code to preserve when porting.
2. Use the [backlog and dependency order](handoff/BACKLOG.md) to choose work. The next independent ports are the host yaw matrix and the monster audit. The next real-world QA task is to select a reproducible candidate through upstream’s asset lock and rerun NPC placement, spawn and warp checks.
3. Find the original implementation in the [commit registry](handoff/commits.tsv), the [branch inventory](handoff/branches.tsv), the [worktree inventory](handoff/worktrees.tsv), the [dirty diffs](handoff/worktree-patches.tsv) or the [standalone file registry](handoff/external-files.tsv). Follow the [patch recovery instructions](handoff/SOURCE.md) to rebuild the original G14 code in a scratch checkout.
4. Check the [verification results](handoff/VERIFICATION.md), the [data and exclusions register](handoff/DATA.md), and the [3 December upstream audit](handoff/reports/audit-2026-12-03.md). The audit is a time-stamped snapshot. This handoff adds the dirty worktrees, external plans and the separate 526-map experiment.

## Existing pull requests

The existing work stays in [#226 (inventory)](https://github.com/YoshKoz/ro-miyoo/pull/226), [#227 (map IDs)](https://github.com/YoshKoz/ro-miyoo/pull/227), [#228 (yaw scheduler)](https://github.com/YoshKoz/ro-miyoo/pull/228), [#229 (job curves)](https://github.com/YoshKoz/ro-miyoo/pull/229), [#230 (region fixtures)](https://github.com/YoshKoz/ro-miyoo/pull/230), [#231 (save inspection)](https://github.com/YoshKoz/ro-miyoo/pull/231), [#232 (NPC menus)](https://github.com/YoshKoz/ro-miyoo/pull/232) and [#233 (world QA proposal)](https://github.com/YoshKoz/ro-miyoo/pull/233). All eight were open at the handoff check. Their upstream-adapted diffs live in those PRs. The corresponding historical G14 diffs let you reconstruct the local branch where later experiments were built.

## Reading the status labels

- **COMPLETE** means implemented and sufficiently verified for the stated scope.
- **IMPLEMENTED** means working code with remaining verification.
- **PARTIAL** means a usable subset or incomplete integration.
- **EXPERIMENTAL** means a prototype, research variant or discarded attempt.
- **PLANNED** means the work is still a plan.
- **BLOCKED** identifies a specific dependency or failing condition.

Test results use **PASS**, **FAIL**, **BLOCKED** and **NOT_RUN**. A feature status applies to the revision and scope in its evidence. Real-content host runs, synthetic fixtures, ARM/QEMU and physical Miyoo playtests have separate results.
