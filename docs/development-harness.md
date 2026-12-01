# RO Miyoo development validation

The current accepted asset set is **BLOCKED**: local 14-map and 25-map
candidates disagree. Until the lock is accepted, run source-only/synthetic
checks; real-content validation and map work are **BLOCKED**.

Follow [AGENTS.md](../AGENTS.md), [AI collaboration](ai-collaboration.md) and
[asset workflow](asset-workflow.md). Use a clean, owned branch/worktree, fetch
the current remote status, then check issue owner, active branches/worktrees,
open PRs and overlapping files/maps.

```sh
git remote -v
git fetch origin
git status --short --branch
git worktree list
python3 tools/asset_manifest_check.py \
  --manifest config/assets.lock.json --asset-root /path/to/accepted/assets
python3 tools/test_dev_validate.py
python3 tools/dev_validate.py --mode host
```

The validator records HEAD, branch, whether the checkout has uncommitted work,
and the exact **local** `origin/main`. It never fetches. Verify the remote tip
separately when freshness matters. In a linked worktree, Git metadata lives in
the parent clone. Use an independent clone if that clone must stay untouched.

## Choose inputs and read the results

- **Host mode** (default) runs `bash build.sh test` with warnings treated as
  errors. With SDL2, SDL2_ttf and SDL2_mixer, it also runs
  `bash tools/hostcheck.sh` using generated fixtures and a local font. NPC
  converter, census, VM and save tests, plus release-guard regressions, already
  run inside the core suite. The report retains explicit optional decor skips.
- **Content mode** (`python3 tools/dev_validate.py --mode content`) also
  requires `bash build.sh content`, `bash build.sh ui` and
  `bash build.sh shops`. Select it only after staging the exact asset-set ID
  accepted in the lock, verified on this machine, per [BUILD.md](../BUILD.md)
  and [local-client-inputs.md](local-client-inputs.md). A GRF or rAthena
  checkout alone is insufficient. The validator checks the converter's default map list for `content` and the
  smaller route for `ui` and `shops`. It relies on the suites for deeper coverage. The caller confirms provenance.
  Keep raw sources, unaccepted outputs, personal saves and content logs private.
- **ARM** runs in either mode when the cross compiler, strip and SDL archives
  are detected. Source the SDK environment from BUILD.md before running.
  ARM compilation gives no runtime, memory or device evidence. For a release
  candidate, follow with `bash build.sh package-release`, which checks
  dependency closure and runs `python3 tools/release_guard.py
  build/ROMiyoo-release.zip`. Publish only an owner-approved release package.
- The validator uses existing entry points and leaves staging to the owner.
  Provide NumPy and Pillow in the Python environment for full decor coverage.
  If the existing test script falls back to uv, the validator defaults uv to
  offline operation. Populate its cache separately or explicitly use
  `UV_OFFLINE=0` when downloads are authorized. GitHub CI parity is available
  separately through `tools/local_ci.py`.

Reports are in a private, ignored `build/dev-validate-*` directory. Read
`summary.md` first, machine consumers can use `report.json`, and each executed
command has its own log. Hostcheck prints a separate fixture evidence path.
Open only the relevant log excerpt when diagnosing a failure. Avoid running
manual build commands concurrently with the validator in the same checkout.

| Result | Meaning |
| --- | --- |
| PASS | The command exited 0. Named optional skips inside a suite remain visible. |
| FAIL | The command ran and returned an unexpected nonzero exit. |
| NOT RUN | The mode excluded an optional check or its prerequisites were unavailable. |
| BLOCKED | A required prerequisite was missing or an execution blocker was detected. |

The validator returns 1 for any FAIL or any required check without PASS.
Content mode with missing inputs therefore returns 1 and reports BLOCKED.
An unavailable SDK is NOT RUN. Fix environment blockers before diagnosing
game code. Keep sanitizers enabled for the required host run.

| Acceptance area | Existing evidence and limits |
| --- | --- |
| Tutorial | Core tests cover individual mechanics. Verify the existing tutorial from a new save through arrival in Prontera on the real route. |
| NPC dialogue | `engine/test_npcvm.c` checks fixture pages, choices, rewards, cancellation and scripted warps. An authentic script chain still needs its own acceptance run. |
| Quest progression | The NPC VM suite round-trips permanent character/account variables. This alone does not complete an authentic multi-NPC quest. |
| Combat and shops | Core gameplay, synthetic SDL integration, staged content/UI and the staged shop route cover pieces of the outing. |
| Warps and save/reload | Hostcheck and the staged content/UI suites exercise trips and reloads. Use the documented device route for real hardware timing and controls. |

## Current controlled integration procedure

1. Claim the issue with owner, files/maps, asset-set ID, start commit, expected
   checks and a stale-claim expiry. Do not start overlapping work.
2. Verify assets with the lock checker before a real-content task. A missing,
   stale or conflicting version means **BLOCKED**; do not regenerate into an
   existing directory.
3. Run focused local tests, then the host validator. Content and device checks
   are separate and must be marked **NOT RUN** when their inputs/authorization
   are absent.
4. Record the issue, source revision, exact asset ID before/after, files,
   commands/results and remaining blockers. Yoshi's AI owns final integration;
   use a PR when useful or requested, otherwise only owner-authorized,
   non-forced direct integration.

The LAB-001 model/session observations are historical. See
[the benchmark report](g14-inkling-real-code-benchmark-20261130.md); model and
provider selection is configurable, not a required task policy.

## Historical work-package proposal

The table below is a proposal snapshot, not current task ownership or status.
Refresh the GitHub issues, branches and asset lock before selecting any item.

| Order and objective | Dependencies and file scope | Acceptance and completion | Inputs |
| --- | --- | --- | --- |
| 1. W5 [#163](https://github.com/YoshKoz/ro-miyoo/issues/163) — Run one existing pre-renewal scripted NPC on a staged Prontera map. | Review #172 first and consume its local-call fix if needed. Scope: `tools/ro_npc.py`, `tools/test_ro_npc.py`, `engine/npcvm.c`, `engine/test_npcvm.c`, limited to the selected NPC's unsupported behavior. | Run the host validator, test the authentic NPC's supported dialogue branches with staged data, and record script provenance and any remaining unsupported command. Done when the selected branches match the source script. | Original inputs and matching rAthena scripts required. Physical Miyoo optional. |
| 2. W6 [#164](https://github.com/YoshKoz/ro-miyoo/issues/164) — Resume and finish one authentic short quest after relaunch. | Depends on W5 and existing save v9 support (#149). Scope: `engine/npcvm.c`, `engine/core.c` save/load, `engine/test_npcvm.c`. | Host validator plus start, save, relaunch, finish and relaunch again on the staged quest. Done when quest state survives and the completion reward cannot be collected twice. | Original inputs and matching quest scripts required. Physical Miyoo optional. |
| 3. N3 [#138](https://github.com/YoshKoz/ro-miyoo/issues/138) — Verify the existing Prontera field outing from new character to return and reload. | Coordinate with W5/W6 if the route needs their NPC/quest steps. Review #171/#173/#177 for Bash coverage and #174/#175 for travel and respawn. Scope: `engine/test_content.c`, `engine/test_ui.c` and the existing device route checklist. | Host and content modes, then play the existing tutorial, leave Prontera for its field, fight, loot, sell, upgrade, return, save and reload at the expected position. Done with recorded route and device results. | Original assets and physical Miyoo required for full acceptance. |
| 4. W2 [#160](https://github.com/YoshKoz/ro-miyoo/issues/160) — Establish a measured baseline for the existing map set. | Can start alongside the earlier packages. Review #175 before changing any respawn assertions. Scope: `build.sh` soak target, `engine/test_warp_soak.c`, `tools/devtest.py` warp evidence. | Verify host soak and ARM build. Record onboard peak RSS, load times and storage on the existing route including the densest map. Done with repeatable measurements against ROADMAP.md and explicit budget failures. | Original assets and physical Miyoo required. |
| 5. W3 [#161](https://github.com/YoshKoz/ro-miyoo/issues/161) — Add one contiguous authentic map group reached by an existing warp. | Start after W2 measures sufficient headroom. Build on merged #169 and check #174 if the route involves warp presentation. Scope: `tools/ro_assets.sh` map selection and `tools/mapcheck.py` / `tools/region_gate.py` only for a demonstrated gate issue. | Convert and stage locally, run mapcheck, region_gate and content mode, then measure an out-and-back trip on the device. Done when the connected group loads, authentic warps and return spawns resolve, and W2 budgets hold. | Original assets, matching rAthena and physical Miyoo required. |

One owner decision remains. W7 [#165](https://github.com/YoshKoz/ro-miyoo/issues/165)
lists transcendent and expanded jobs while AGENTS.md limits scope to Novice and
the original first and second jobs. Preserve both roadmap entries for owner review.
