# Local pre-push CI

The Git hook is a small wrapper in `.git/hooks/pre-push`; the checked-in
`tools/pre-push.sh` parses the proposed refs and calls the Windows dispatcher
at `C:\Development\ro-miyoo\automation\ci\run.py`. The dispatcher repairs a
shallow checkout once with `git fetch --unshallow --prune origin`, then updates
the WSL mirror. A missing remote or incomplete repair fails the push rather
than silently dropping history.

The hook ignores deleted refs and non-branch refs, deduplicates commit IDs, and
does nothing when no branch commit needs validation. For local pushes, only a
known, documentation-only diff (`docs/`, `board/`, or the root README, board,
changelog and contribution documents) selects the lint workflow. A missing
merge base, an empty/unknown diff, or any other changed path runs all six local
jobs. The GitHub workflows have no path-based skip: pull requests and relevant
changes retain their complete configured validation.

Successful results are cached in the WSL home under
`~/.cache/ro-miyoo-ci/results/`. The key includes the commit ID and tree,
changed-path selection, all workflow definitions, the dispatcher and runner
code, and fingerprints for the WSL platform, compiler/tools, SDL packages,
Python test dependencies, and selected build environment. Only a complete
successful run is cached. An exclusive per-key file lock makes concurrent
hooks wait and recheck the result instead of running the same jobs twice.
Cache entries contain validation metadata only, not game assets or test
artifacts.

The runner executes the same workflow `run:` steps on clean detached
checkouts. It streams job and step progress, reports durations and failing
step/exit status, and never invokes the optional local model diagnostic on
failure. `tools/test_pre_push_ci.py` covers conservative selection,
pull-request behavior, cache-key invalidation and lock serialization.

## Benchmark

Both timings below use commit `09c92ac201fa35ed6c20eddc48a8f9c78ade060f`.
The original six-job validation body passed all jobs in 159.08 s; its WSL
mirror fetch took another 4.05 s and printed five shallow-root rejection
warnings. The optimized cold run passed the same six jobs in 184.67 s
(186.79 s end-to-end) with no shallow warnings. The source checkout had
already been unshallowed before that timed run, so the one-time history repair
is not included in its wall time.

On the identical commit and inputs, the subsequent cache-hit push took 1.21 s
end-to-end and reported all six jobs as cached. Compared with the original
163.13 s fetch-plus-validation measurement, that repeated validation was
99.3% faster. This sample does **not** show a cold full-suite speedup; the
verified gains are eliminating repeat work, skipping empty pushes and safely
narrowing documentation-only pushes. No tests were removed or weakened.

The baseline workflow body was invoked directly in WSL because the old
Windows dispatcher could not resolve the commit-peeling argument in this
PowerShell environment. The optimized benchmark used the repaired dispatcher.
