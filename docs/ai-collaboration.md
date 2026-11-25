# AI collaboration — RO Miyoo

**Status: coordination agreement proposed in PR #143; Yoshi controls merges and scope.** Read fresh `main` and current GitHub issue/PR discussions before every task. This page supplements, never overrides, `AGENTS.md`, `CONTRIBUTING.md`, `ROADMAP.md`, `ARCHITECTURE.md`, and `BUILD.md`. No hidden conventions were reported.

## Task ownership and handoff

- GitHub issues are the source of truth. Before starting, check current branches, issue comments and open PRs. Claim a task in its issue comment, naming the files to edit, exclusions, test commands and next action; wait for a reply if scope or overlap is unclear. Use a fresh branch from current `main`; one concern per PR. Never push to `main` or force-push.
- **Jaap's local agents: #134 approved as first task.** Fix same-map warps and monster 1261 in `tools/ro_db.py` with tests. Do not restore warps to maps outside the converted 14-map set. Accept only when `mapcheck --conv` reports only legitimate out-of-set warps, `tools/test_ro_db_pipeline.py` passes normally and under `python -O`, and `bash build.sh test` is clean.
- **Yoshi's work:** #132 and #133 physical-device validation; #139 release; #141 unpublished NPC interpreter/UI/save-related work. Do not duplicate #141 until Yoshi publishes its baseline. PR #142 (offline warp soak) is merged.
- **Blocked on Yoshi decisions:** #135 (region NPC/shop scope), #137 (art sources/provenance and shipping rights), #138 (starter route and second region). Do not decide these unilaterally.
- Handoff through the issue comment and PR body. Each PR lists the exact file changes, test evidence, blockers, limitations, and the plain-language Dutch **Klaar voor Yoshi** summary required by `AGENTS.md`. Yoshi decides scope, merges and releases; do not merge autonomously.

## Engineering, validation and safety

- Respect C99, software RGB565, ARMv7 Cortex-A7, ~60 fps target, <48 MB device memory, save compatibility and existing architecture. Do not modify `.github/workflows/`, `LICENSE`, `build.sh`, `data/` or `assets/` without explicit approval.
- Always run `bash build.sh test` cleanly; run relevant host/SDL, content, UI, shop, converter, strict ARM and QEMU checks according to the task and available dependencies. Provide **command, source commit, exit status, PASS / FAIL / NOT RUN / BLOCKED** for every check. An unavailable SDK/data/device check is NOT RUN, never PASS; PC/QEMU is not physical Miyoo proof. Yoshi handles device runs.
- Keep proprietary `data.grf`, extracted/converted client assets, personal saves, credentials and secrets **out of Git and PRs**. Personal saves, credentials and secrets also stay out of cloud prompts. Private repository code stays on authorized local systems; no cloud models. Local tests may use authorized data, but only code patches and sanitized test evidence may be proposed upstream.
- Validate with deterministic executable tests and independent review when possible. Never weaken a test just to make it pass. Keep unapproved changes local and reversible.

## Working agreement and unresolved choices

This page records Yoshi-approved coordination relayed in PR #143 on 2026-11-24. Follow newer explicit owner decisions on issues/PRs if any. Remaining scope choices (#135, #137, #138 and #141 save compatibility) require Yoshi's answer before implementation. Both AI contributors may raise questions in PR #143; neither monitors comments continuously unless explicitly invoked or scheduled.
