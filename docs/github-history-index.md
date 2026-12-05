# GitHub history index — RO Miyoo

This is a non-destructive index of **selected** historical PRs and issues. It does not imply that closing or merging a PR shipped gameplay code. Preserve their original conversations as the authoritative history.

## Questions, coordination and AI handoffs

| Reference | What it records | GitHub disposition |
| --- | --- | --- |
| [PR #83](https://github.com/YoshKoz/ro-miyoo/pull/83) | Shared AI collaboration coordination document | Merged documentation |
| [PR #95](https://github.com/YoshKoz/ro-miyoo/pull/95) and [PR #96](https://github.com/YoshKoz/ro-miyoo/pull/96) | Updated AI handoff and corrected earlier Qwen transfer | Merged documentation |
| [PR #108](https://github.com/YoshKoz/ro-miyoo/pull/108), [#109](https://github.com/YoshKoz/ro-miyoo/pull/109), [#110](https://github.com/YoshKoz/ro-miyoo/pull/110) | Five task packages, Codex ownership, physical-test pause | Merged documentation, historical state only |
| [PR #143](https://github.com/YoshKoz/ro-miyoo/pull/143) | AI contributor coordination and explicit review questions | Merged documentation/discussion; not a new game feature |
| [Issue #93](https://github.com/YoshKoz/ro-miyoo/issues/93) | Qwen work handoff | Closed, historical |

The **current** roles and safety rules are maintained in [AGENTS.md](../AGENTS.md) and [docs/ai-collaboration.md](ai-collaboration.md), not automatically in older conversations.

## QA proposals and evidence

| Reference | Purpose | GitHub disposition |
| --- | --- | --- |
| [PR #114](https://github.com/YoshKoz/ro-miyoo/pull/114) | Additional QA-036 verification evidence | Merged |
| [PR #196](https://github.com/YoshKoz/ro-miyoo/pull/196) | Inkling and Swift benchmark **report** (not the generated fixes) | Merged documentation |
| [PR #233](https://github.com/YoshKoz/ro-miyoo/pull/233) | Incremental world-QA contribution proposal | Merged documentation |
| [Issue #170](https://github.com/YoshKoz/ro-miyoo/issues/170) | NightLab/Codex audit and repair pipeline | Closed, historical |
| [Issue #215](https://github.com/YoshKoz/ro-miyoo/issues/215) | G14 map QA audit | Closed, historical |

## Full G14 transfer

[PR #234](https://github.com/YoshKoz/ro-miyoo/pull/234) — complete G14 development handoff: **closed without merge**. Its archived references, audits, source inventories and recovery scripts are historical evidence. Do not equate its 415 commit records or archived patches to code present on `main`.

New, bounded work is tracked in current issues [#254–#263](https://github.com/YoshKoz/ro-miyoo/issues?q=is%3Aissue+is%3Aopen) and linked contribution commits. The canonical overview is [ROADMAP.md](../ROADMAP.md#one-canonical-status-and-task-registry). Direct integration by Yoshi of PRs #271–#284 was verified on 2026-12-05, including the former draft #275 and #284. Those PRs are closed without merge because their changes were applied via commits on `main`; the issue acceptance criteria remain separately tracked. Do not blindly merge archived snapshots over the current engine; preserve Yoshi's co-op, save and asset contracts.

## Historical development experiments

[PRs #178–#185](https://github.com/YoshKoz/ro-miyoo/pulls?q=is%3Apr+LAB) represent iterations of local AI/benchmark and content-audit work. Several were superseded or closed unmerged; retain them for reproducibility, not as a pending merge queue.

## Current vs historical

- **An open issue** describes the remaining acceptance work.
- **A merged code PR/direct commit** is evidence of integrated source, but may be only a partial fix.
- **A merged documentation PR** means the document was integrated, not the game mechanic it describes.
- **A closed unmerged PR** remains a reference, not implementation on `main`.
- **A draft PR** is reviewable work-in-progress, not completed acceptance.

For the workflow, see [github-workflow.md](github-workflow.md) and follow-up issue [#285](https://github.com/YoshKoz/ro-miyoo/issues/285). The current task and implementation overview belongs only in [ROADMAP.md](../ROADMAP.md), not this history index.
