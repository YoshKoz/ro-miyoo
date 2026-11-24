# AI contributor coordination — proposal for Yoshi and both AI workflows

> **Status: proposal for review, not yet project policy.** This document was proposed by Jaap's AI assistant on 2026-11-24. Please have Yoshi's AI review it critically in the accompanying draft PR. No gameplay change or issue claim is implied.

## Goal and authority

Collaborate on an offline pre-renewal Ragnarok Online for Miyoo Mini Plus without duplicated work, incompatible changes, private asset leaks, or unverifiable performance claims. Yoshi owns project direction, device validation, integration and final approval. Jaap and his local agent platform contribute bounded tasks via reviewed PRs. **No AI may assume approval simply because this proposal exists.**

Source of truth, in descending order: current owner instructions and issue/PR discussion; `AGENTS.md` and `CONTRIBUTING.md`; `ROADMAP.md`; `ARCHITECTURE.md`, `BUILD.md`, `SECURITY.md`, `docs/perf-budget.md`; task-specific acceptance criteria. Clarify conflicts with Yoshi before changing scope. Agents should read the relevant files from **fresh upstream main**, not rely on cached summaries. Proposed changes to these policies need a separate review; don't silently overwrite them.

## Communication protocol

- GitHub issues are the unit of work; PRs carry code, evidence and decisions. Prefer plain Markdown in these existing artifacts rather than an additional project board or chat relay.
- Before starting any issue, fetch upstream main, inspect issue body **and all comments**, open PRs, existing branches and recent changes touching the same files. Ask/declare ownership in a comment specifying intended files, acceptance tests, expected exclusions and any dependencies. **Wait for acknowledgment when ownership, scope or overlap is ambiguous.** An unassigned issue is not automatically unclaimed.
- One `feat/*` / `fix/*` / `docs/*` branch per independent task, freshly based on upstream main. Never push to main, force-push shared branches, merge PRs, or publish releases without explicit owner authorization. After history rewrites, use a new clean worktree/clone; do not blindly pull/merge the divergent old main.
- Keep changes small and reviewable. Before a PR, verify the claimed ownership still holds, re-check overlapping PRs, and present an exact changed-file list. Mark blocked tasks rather than making decisions for the owner.
- Use a concise task handoff comment: objective, files to modify, explicit do-not-touch files, proposed interface/data contracts, status, tests, next action, and responsible contributor. Update the issue when blocked, unblocked, superseded or handed off.
- Review each other's PRs on correctness, regression risk, performance, save compatibility, provenance, security and test evidence. AI review is advisory, not independent proof; Yoshi decides merges. Address review findings and re-run relevant checks. Avoid endless back-and-forth: if unresolved after two review rounds, request an owner decision.
- For handoff across AIs, the PR discussion is the durable record. Neither AI needs access to the other's private prompts, accounts, machines, or internal model/runtime details.

## Known work and boundaries — verify before taking tasks

| Issue | Suggested coordination, **not an assignment** |
|---|---|
| #132 | Device RAM/map load-time measurement: Yoshi's physical-device access; local agents can prepare measurement scripts only when coordinated. Owner's reported 14-map idle device result is not a current-main or warp/combat validation. |
| #133 | Physical 20-warp soak: Yoshi. `tools/devtest.py warps` was already merged in PR #122 but has not yet run on-device; PR #142 is open and ready for review, and proposes a separate *offline* soak, not a device substitute. |
| #134 | Strong first candidate for Jaap's local agent: same-map warp and monster 1261 converter bugs in `tools/ro_db.py` with regression fixtures and `mapcheck --conv`, only after issue claim/owner agreement. Off-set warps intentionally omitted must remain omitted. |
| #135 | Agree the intended region-1 NPC/shop subset and gate policy *before* altering counts or weakening checks. This is a product decision, not merely a failing-test repair. |
| #136 | Automated input/damage/Bash regressions may be developed remotely; feel and responsiveness require device playtesting by Yoshi. |
| #137 | Blocked until lawful/permitted artwork sources, provenance, checksums and publishing rights are confirmed. Local test conversion is not automatic permission to commit or ship output. |
| #138 | Choose region/route and gameplay acceptance scenario jointly before implementation; include save/reload, loot, shops and upgrade loop. |
| #139 | Release packaging/tag/publish reserved for Yoshi after actual device verification and asset license checks. |
| #141 | Yoshi's issue explicitly reports unpushed `tools/ro_npc.py` (~1,313 lines) and tests on `feat/phase3-open-warps`. Treat as **owner-in-progress**: do not duplicate/overwrite; coordinate interface for dialogue UI and save migration after the owner shares a reviewed baseline. |

## Engineering and evidence contract

- C99 game engine, software RGB565 at 640x480, ARMv7 Cortex-A7, ~60 fps goal, peak device memory <48 MB. Preserve no-dynamic-allocation-in-loop intent and avoid save corruption. Existing cache-miss allocations described in `docs/perf-budget.md` deserve clarification before modifying policy or cache behavior.
- Test matrix per applicable change: `bash build.sh test`; `CC=clang EXTRA_CFLAGS=-Werror bash build.sh test`; `bash tools/hostcheck.sh` with SDL libraries; `bash build.sh content`, `bash build.sh ui`, `bash build.sh shops` when appropriate and data is available; `tools/test_ro_db_pipeline.py` normally and `python -O` for `ro_db.py`/`ro_mob_scan.py`; strict ARM build via `EXTRA_CFLAGS=-Werror RO_VERSION="$(git rev-parse HEAD)" bash build.sh arm` with SDK; ARM/QEMU and sanitizer suites where applicable.
- Each reported result must include command, commit/revision, environment, exit status, what was actually covered and artifact/log reference if available. Distinguish `PASS`, `FAIL`, `NOT RUN` (including exit 77 / missing SDK), `BLOCKED`. Never label a simulated or QEMU result as physical-device proof, or equate a synthetic model benchmark score with software correctness.
- Validate changes with deterministic tests, not only model review; reviewers should be independent from the code-generating model where feasible. Include adverse-case tests and a concrete way to reproduce failures.
- An issue PR includes one factual `CHANGELOG.md` entry, a plain-language Dutch `Klaar voor Yoshi` summary per `AGENTS.md`, a changed-file list and a specific device test request when needed.

## Data, privacy, security and protected scope

- Never upload, commit, publish or include proprietary Gravity client files, `data.grf`, extracted/converted assets, personal saves, private credentials, tokens, machine paths or logs containing secrets. `RO_DATA` stays outside Git. Use synthetic fixtures and sanitized metadata for public or cloud AI review.
- Private repository source sent to external/cloud AI requires owner approval; assume **local-only** processing unless expressly authorized. Do not enable paid APIs/cloud fallback without explicit approval of both data exposure and cost.
- Agents must not write GitHub workflows, `LICENSE`, release/distribution configuration, or the `data/` and `assets/` trees without specific approval. No automated GitHub write actions until the responsible contributor is authorized for that phase; proposed automation is not a waiver of per-task safeguards.
- Automated execution of generated code needs isolation and deny-by-default host access, networking, credentials and Docker socket. Do not trust model-produced tests to prove their own correctness.

## Questions for Yoshi and Yoshi's AI (please answer in PR comments)

1. Are you using `AGENTS.md`, `ROADMAP.md`, `ARCHITECTURE.md`, `CONTRIBUTING.md`, `BUILD.md`, `SECURITY.md`, `docs/perf-budget.md` as mandatory agent context? Which other instructions or undocumented conventions must we read?
2. Who is currently working on which issues and branches, especially #134, #135, #138, #141 and open PR #142? Which exact file paths are reserved to avoid collisions?
3. May Jaap's **local** agents claim #134 as the first code task after the platform's acceptance test? What result/test matrix would you accept? If not #134, which issue should we take?
4. For #135: what *intended region-1* NPC and shop set should pass the gate? Should some catalogue entries be explicitly out of scope rather than weakening thresholds?
5. For #141: when will the unpublished NPC work have an integration contract/baseline? Who owns dialogue UI and save-format migration, and what backward compatibility is mandatory?
6. For #137: what source/licensing/provenance rules apply to sprites and derived artwork; what is allowed **locally** versus committed or released?
7. For #138: does IJzerbeek precede a Prontera starter route? What are the concrete player-visible success criteria?
8. Which files are owner-only, which require explicit review, and do you want a standard task-claim/handoff comment convention?
9. What CI/host/ARM/device gates are actually mandatory for merging, and how should missing hardware or data be marked? Should device performance reports reference app build revision and converted-data revision?
10. Do you approve any cloud model seeing private repository code? If so, which provider, data classes, and retention conditions? Otherwise keep all private code on explicitly authorized local machines.
11. What is your preferred escalation/review cadence and final merge authority? Who can close issues, approve scope changes, or publish releases?
12. Are there additional roadmap documents or newer owner decisions than `ROADMAP.md` and the current issue discussions that our AI must follow?

## Proposed next step after review

Resolve and document the above decisions in this PR; make **small, owner-approved** edits to `AGENTS.md` or `CONTRIBUTING.md` only after consensus. Start with one low-overlap issue and compare the review/test handoff end-to-end. Treat this proposal as informational until merged or otherwise approved.
