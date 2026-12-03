# Source recovery and provenance

The handoff is an archive on top of current upstream. Use a disposable checkout for recovered engine trees. The archive has the actual text changes and their original parent order, including both source sides of locally distinct tracks.

## Locate a revision

- [Commit registry](commits.tsv) records exact SHA, all parents, source, disposition, patch or upstream location, and the original subject. A verified GitHub commit object already carries that content. Equivalent upstream changes reference the corresponding upstream SHA. Identical local diffs share one patch file.
- [Branches](branches.tsv) and [worktrees](worktrees.tsv) cover the December clone, earlier linked worktrees and independent development and test clones. Shared copies preserve their original refs. Git reflogs and surviving dangling commits were inspected along with branch tips.
- [Dirty patches](worktree-patches.tsv) record base SHA and layer. Apply the index patch first, then the working-tree patch if listed. [External files](external-files.tsv) record previously untracked source, separate experiments, original planning cards and summarized evidence. The index includes both transferred files and duplicates accounted for by their canonical path.
- [December audit](reports/audit-2026-12-03.md) is the original narrower review, retained for context. Its branch/commit counts cover the named main clone on that date. This handoff additionally scans older clones, worktrees, private run checkouts and their surviving Git objects.

## Rebuild a known G14 source tree

With the handoff checked out in a full Git clone that has the upstream December history, run either example from the root. Both destinations must be new paths.

```sh
python3 handoff/recover.py 0902d20 /tmp/ro-g14-integrated
python3 handoff/recover.py 3ced486 /tmp/ro-g14-antigravity
```

`0902d20` reconciles Antigravity’s feature track, LOC, the content fixes and CDX-05/06/07. Its first-parent merge patch already includes the reconciled second-parent changes. `3ced486` includes the alternate CDX-05 `--real` audit and the extended 400-frame matrix. Other useful tips are `f8ff068` (new placement and overlay work), `c6b4b31` (16-yaw checkpoint recovery), `fadca2e` (plant audit), `be56bda` (verified LOC) and `e7d3e45` (local Aider queue).

The recovery tool uses a temporary Git index and writes an engine tree without changing the source checkout. It starts at the first upstream or archived GitHub ancestor and applies the first-parent changes in order. Fetch a recorded upstream GitHub commit by full SHA if it is required for an older archived tree. Historical snapshots whose only representation is a patch-equivalent change can be reviewed using the referenced upstream object. The tool reports the exact reconstruction limit for those snapshots.

For upstream contribution, start a separate branch on current upstream. Inspect the individual patch and its base dependencies. Reimplement the smallest compatible change, using upstream CI, asset gate, quest/save and co-op behavior. Review merges using the original code and tests. The handoff branch itself intentionally adds the archive rather than overlaying either historical engine.

## Experimental tools and older reports

[Experiment directories](experiments) preserve source for local runners, staged attempts and candidate patches. Some helpers contain G14-local defaults or service entry points. Run them in a scratch directory with explicit inputs and your own local configuration. Live configs and service state are outside the archive. Reports with original paths or old status labels describe the historical run. Current status and blockers are in the [backlog](BACKLOG.md).

Archived shell scripts use `.sh.txt` so upstream's repository-wide shell linter continues to check the live scripts. To use a historical tool, copy its directory into scratch space, restore `.sh` names there, and review hard-coded paths before execution.

```sh
cp -R handoff/experiments/tools/night-run /tmp/ro-night-replay
find /tmp/ro-night-replay -type f -name '*.sh.txt' -exec sh -c '
  for file do
    mv "$file" "${file%.txt}"
    chmod +x "${file%.txt}"
  done
' sh {} +
```
