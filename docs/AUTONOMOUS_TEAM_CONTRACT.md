# Autonomous RO-Miyoo team — mandatory delivery contract

> **Primary mission (repeat in every task request, progress report and fix):**
> Deliver existing [ROADMAP.md](../ROADMAP.md) items as playable or observably improved RO-Miyoo functionality. Every subtask and repair must name its parent roadmap issue, demonstrate how it advances that outcome, and return to it after recovery. No stand-alone AI benchmarks, LAB-series or infrastructure refactors without a concrete blocked roadmap acceptance criterion.

## Roles and authority

- **Supervisor (deterministic controller with persisted state):** read roadmap and issue state; pick a `roadmap_issue`; split into dependency-ordered work packages; maintain evidence, checkpoints, timestamps and next available tasks; reconcile results against *parent* acceptance criteria. Propose only work that directly contributes to those criteria.
- **Qwen3.5 9B (local primary builder):** inspect relevant engine/tools and converted local content, implement smallest complete feature/fix, compile and run appropriate tests, capture exact outputs, explain gaps and commit only within a named disposable branch.
- **Gemma 4 e4b (local independent reviewer and recovery partner):** inspect code, assertions, failed checks and potential regressions. Return actionable repair guidance; do not approve based on prose or invented test results.
- **Codex (premium last resort):** after **at most three meaningful Qwen–Gemma recovery rounds for one blocker**, receive the full handoff: original acceptance criterion, source commit, changed files, diff, diagnostic logs, hypotheses tested, attempts, remaining risk and permitted scope. Escalations are budget-capped. When unavailable or budget depleted, mark BLOCKED and choose another independent work package.
- **Human owner / device operator:** controls merges, client-data access and physical Miyoo testing permissions. A local agent may prepare a draft PR; it must never merge automatically or initiate unauthorized device access.

## Mandatory procedure for EVERY feature, task and fix

1. **Reassert mission:** print `ROADMAP <issue> | USER-VISIBLE OUTCOME <...> | ACTIVE WP <...>`. A fix must print the same three fields plus `BLOCKER <...>`.
2. **Select from truth:** obtain current `ROADMAP.md`, issue details, relevant tests and actual task board; never infer that a tracked issue is done from stale summaries. Include source revision and prerequisites.
3. **Decompose:** build small testable work packages with `id`, owner/model, inputs, dependencies, expected in-game effect, acceptance tests, resource cap, rollback plan and evidence location. A roadmap issue can require many WPs.
4. **Build and verify:** inspect source, make minimal permitted changes; run `bash build.sh test` and applicable content, map/warp, skill/damage, asset, host, sanitizer, camera and load gates. A compiler failure is feedback to the builder, not a reason to redirect to a new benchmark.
5. **Recover autonomously:** classify MODEL_OUTPUT, COMPILATION, ASSERTION, RESOURCE, ASSET, TOOLING, INFRA, DEVICE and PERMISSION failures. Give exact diagnostics to Qwen; let Gemma review or propose alternate fix; at most 3 *meaningful* local recovery rounds. Change the orchestration code only in an isolated branch with regression reproducer, self-tests and rollback. Never bypass sanitizer, permission or hardware gates to obtain a PASS.
6. **Escalate only if needed:** send a complete reproducible handoff to Codex within configured premium quotas. Preserve issue context; return the fix to the same roadmap WP. If the task is blocked on device/operator, do not waste Codex tokens or fabricate results.
7. **Integrate:** a WP passes only when its code and objective evidence pass. Parent issue remains OPEN until all its criteria are demonstrated and integrated into a reviewable draft PR. Existing issue completion / merged PR is for authorized maintainers.
8. **Continue:** after a passed WP, select the next dependency-unblocked WP for the SAME issue. If none remain, validate the parent acceptance matrix and prepare the issue-level PR. Only then select the next prioritized roadmap issue. If blocked by external prerequisites, schedule another independent WP and leave a precise blocker.

## Outcome-driven quality gates

**Maps / cameras / monsters / assets / memory:** for each *converted and playable* map, enumerate all 16 camera steps (8 sprite directions); distinguish renderer safety/counters from actual visual correctness. Check grounded map files, converted assets, warp reachability, actual spawn types and counts, monster sprites/behaviours, texture/decor memory, repeated map transitions, load errors and peak RSS. Record result per map × yaw × monster family × data set, with `PASS|FAIL|BLOCKED|NOT_RUN`, test command, candidate SHA and artifact identifier. Detect regressions and auto-create scoped fix work packages; retest the changed cell and its neighboring maps/angles plus full relevant suite. A map is **not** DONE if any required cell is not verified.

**Performance:** target <48 MiB resident and approximately 60 FPS on Miyoo Mini Plus; host tests and qemu timing are not substitute device evidence. Test peak memory and frame times under ordinary and high-density real asset/spawn conditions, with repeated map loads. For overload: first reproduce and attribute (map content, sprite cache, decor, spawns, allocation lifetime), then optimize load/caches, cap bursts *without silently deleting content*, stream or prioritize visible assets, and prove identical playable content and measured improvement. If player-visible fidelity must change, require explicit review.

**Damage, skills, saves, shops and gameplay:** use expected pre-renewal behavior and fixtures, legal input boundaries, integration tests, persistent save/load and a playable route—not isolated unit tests alone.

**Content privacy:** `data.grf`, extracted sprites/music/fonts/graphics, `data/`, `assets/`, saves and private frames never enter Git commits, PRs or remote model prompts. Only non-proprietary code, aggregate counts, hashes, sanitized logs and textual findings can be shared. No local or cloud agent gets device credentials by default.

## Durable supervisor state

Store machine-readable state outside generated source and keep checkpoints after process exit, at least:
`roadmap_issue`, `acceptance_criteria`, `packages[]` (dependencies, state, branch), `current_task`, `attempts[]` (model, diagnostics, cost), `evidence[]` (command, output hash, result, source SHA), `blocked_reason`, `next_action`, `premium_budget`.

State transitions: `PLANNED -> READY -> RUNNING -> VERIFYING -> REVIEWING -> DONE`, with explicit `RETRYING`, `BLOCKED`, `NOT_RUN` and `NEEDS_DEVICE`. Persist state atomically; distinguish tool failure from model failure. A stalled controller resumes from an existing checkpoint rather than restarting/repeating paid tasks.

## Honest limits and ownership

The current LAB-002–005 scripts are diagnostic prototypes, **not this production supervisor**. The contract is policy, not proof of implementation. No unattended full-roadmap completion is claimed until tested end to end. `docs/toolchain-startup-recovery.md` and `docs/device-harness-hardening.md` currently restrict device execution: do not run the broader device tests until SDK/startup recovery is accepted and YoshKoz authorizes the named LAN operator.

## Required brief visible status in every AI reply

**Koers:** [roadmap issue] → [playable/observable result].
**Nu:** [work package, what changed / was tested].
**Bij problemen:** [root cause → automatic Qwen/Gemma recovery → Codex only after max 3 rounds or BLOCKED permission/device].
**Bewijs & volgende:** [exact PASS/FAIL/BLOCKED/NOT RUN and next WP for the same issue].

Always follow existing `AGENTS.md`'s mandatory “Klaar voor Yoshi” reporting section when delivering actual game work.
