# Shared host/device reconciliation

Date: 2026-11-13. Primary: [YoshKoz/ro-miyoo](https://github.com/YoshKoz/ro-miyoo).
Backup/development fork: [jaaperror/ro-miyoo](https://github.com/jaaperror/ro-miyoo).
This joins the owner's latest merged work with our independently developed host
tests. It is not a device acceptance report and does not authorize a merge.

## Provenance and boundaries

- **Owner baseline:** `a9e8591d776bba433908cd04c8c4e4a0174d6850`.
  [PR #35](https://github.com/YoshKoz/ro-miyoo/pull/35) includes the additional
  affine-width overflow guard and regression test; do not replace it with our
  earlier, narrower render patch.
- **Our tested host commits:** `3148eaf` and `d3c3b3c`, cherry-picked as
  `0b5606c` and `46a3f29`. Their original authors and attribution remain intact.
  Original independent evidence stays in the [fork's permanent results branch](https://github.com/jaaperror/ro-miyoo/blob/results/standalone-host-d3c3b3c/playtest-results/2026-11-13-standalone-host/d3c3b3c/RESULTS.md).
  That older evidence does not establish that this combined candidate passed.
- **Current rerun:** exact source commit, compiler versions, commands, logs and
  machine-readable checks are recorded with the new results under
  [the new result dossier](../playtest-results/2026-11-13-shared-host/21f76dc/RESULTS.md).
  It records 181 core checks and both compiler integration runs.
  Identify that recorded commit, not
  a later documentation-only tip, when citing the run.
- **Excluded WIP:** partial equipment changes are preserved on
  [wip/equipment-20261113](https://github.com/jaaperror/ro-miyoo/tree/wip/equipment-20261113)
  with `docs/equipment-WIP.md`. They have not passed the full test suite and are
  not in this integration.
- **No device activity:** all checks in this reconciliation are local host
  checks or read-only GitHub inspection. No SSH, deployment, reboot, personal
  save access or new proprietary assets/screenshots.

## What the owner's changes establish

- **Renderer:** [PR #35](https://github.com/YoshKoz/ro-miyoo/pull/35) bounds
  float-to-int conversions and narrows the accepted destination width to avoid
  signed overflow. The combined core rerun includes its regression; no new
  real-map performance or visual-quality result follows from it.
- **Infrastructure:** [PR #34](https://github.com/YoshKoz/ro-miyoo/pull/34)
  contributes CSV/save evidence tools; [PR #36](https://github.com/YoshKoz/ro-miyoo/pull/36)
  and [PR #38](https://github.com/YoshKoz/ro-miyoo/pull/38) add host CI, lint
  and agent guidance. Tooling and merged PRs are not executed playtests.
- **Device runner fixes:** [PR #37](https://github.com/YoshKoz/ro-miyoo/pull/37)
  now counts incomplete cases, checks peak VmHWM, attempts empty-inventory matching,
  fixes the driver's working directory and rejects explicit `"ok":0`.
  Its route is correctly labelled a warp smoke, not a full gameplay route.
- **New confirmed parser defect/fix:** the attempted S05 fix still used `|`
  as both field separator and end-of-inventory marker. Bash `read` strips the
  trailing separator, reducing `inv=|` to `inv=` and accepting a nonempty bag.
  This PR changes the row separator to `!`; three host regression tests exercise
  the actual row strings, Bash reader and matcher. The tests fail on the owner
  baseline and pass after this fix. This does not establish a device S05 pass.
- **Save/launcher fixes:** [PR #39](https://github.com/YoshKoz/ro-miyoo/pull/39)
  rejects unchanged saves and adds MainUI signal cleanup. Those are useful
  safeguards, not proof of full abort/child-process ownership.
- **Availability:** Claude acknowledged host availability in
  [issue #31](https://github.com/YoshKoz/ro-miyoo/issues/31#issuecomment-6861470390).
  No current LAN device-executor appointment is established by that reply.

## What our host suite adds

`tools/hostcheck.sh` compiles the real main/UI/core/render/audio path with SDL
dummy drivers and AddressSanitizer, UndefinedBehaviorSanitizer and
float-cast-overflow checking. It wraps input/time for deterministic control,
not the gameplay/UI code under test. Original generated maps and databases
contain no extracted client content.

- **Continuous route:** six real map transitions, combat/loot, two purchases,
  healing, selling and saving, followed by a fresh-process reload.
- **Failure sensitivity:** missing warp, missing NPC, skipped purchase and
  missing save must each be rejected; a friendly-looking final log is not enough.
- **UI edges:** insufficient and exact funds, full bag, existing stack,
  stack limit, held/repeated confirm, twenty buy/sell cycles, cancellation/pause.
  Each of the eight scenarios gets five separate cold-process reloads.
- **Evidence validation:** negative tests also run under Python `-O`, so
  assertions cannot silently disable the validators.
- **CI:** the synthetic suite runs on pushes to `main` and the working branches
  (`integration/**`, `standalone/**`) and on pull requests from branches in this
  repository. It does not need private assets and must not silently replace a
  missing real-content check.

## Remaining defects and missing acceptance

- **Runner process ownership:** `tools/devtest.sh:cleanup` removes the lock
  without proving that its own children have stopped. `route` backgrounds the
  game and masks command failure with `|| true`; helpers still use fixed remote
  filenames and broad process-name discovery. Review `shoprun.sh` signal/wait
  paths and freshness against artifacts from an earlier run. Do not declare
  abort/retry safe solely because a lock directory was removed.
- **Warp-smoke verdict:** rejecting `"ok":0` is an improvement, but accepting
  the last map name is not a purchase/return/reload route. Preserve driver and
  game exit status and validate the full ordered events and final save.
- **Camera/render evidence:** the yaw parser checks speed and peak memory but
  does not require a nonzero ground-cell count. Fast empty output cannot
  establish that ground rendering is fixed. The earlier yaw 3/4 anomaly and
  missing map objects still require build-specific real-content evidence.
  VmHWM is a high-water mark, not a sampled RSS series; retain both if the
  acceptance requires RSS measurements.
- **Larger coverage:** the three-map/eight-yaw matrix, full continuous gameplay
  route, all applicable shops/interactions and 30-minute soak have not been
  established by this host reconciliation. [PR #33](https://github.com/YoshKoz/ro-miyoo/pull/33)
  being closed as a plan does not cancel or complete those acceptance criteria.
- **Evidence gaps:** the [PR #32 dossier](https://github.com/YoshKoz/ro-miyoo/pull/32)
  remains partial. Missing local frames were not magically preserved by merging
  its report, and an earlier non-reproduced crash is not a demonstrated fix.
- **Real data/handheld:** synthetic success does not validate proprietary map
  decoration, actual device speed, sound, physical controls or ARM behavior.
  Real-content and physical gates stay separate with explicit NOT RUN/BLOCKED.

## Next shared phase

1. Review/merge this host integration through the normal owner-controlled PR
   process; keep the original renderer improvements.
2. Claude handles host-only runner hardening with mocked transport and fault
   injection: command failure, stale artifacts, missing logs, interrupted child,
   lock ownership and invalid/zero-ground render evidence. Return one fix/result
   PR with raw evidence. Do not save tokens by dropping required cases.
3. Only after YoshKoz names the sole LAN executor, run the repaired device plan
   against an identified binary/package and isolated saves. Preserve before/after
   process snapshots and never overwrite personal saves or use broad kills.
4. Attach the full route/matrix/soak evidence or explicit incomplete reasons,
   then review issue #31 against its acceptance criteria. No automatic closure.
5. Keep YoshKoz's repository primary and preserve reviewed commits, PR metadata
   and result files in our fork. Open pull requests from branches **in
   YoshKoz/ro-miyoo**, not from the fork: this repository is private and GitHub
   queues no workflow run for a fork pull request, so such a PR shows no checks
   and no approval prompt. Contributors already have write access, so pushing
   the same commits to a branch there runs CI on every push. Recurring
   monitoring remains paused unless the user separately asks to restart it.
