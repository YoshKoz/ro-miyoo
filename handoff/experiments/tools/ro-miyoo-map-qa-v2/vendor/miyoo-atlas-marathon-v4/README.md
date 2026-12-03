# G14 Atlas Marathon v4 — autonomous upstream-main race recovery

GitHub issue #214; exclusive remaining task **ATLAS-02** (`tools/atlas_graph.py`).

## Why v3 stopped

During each of three fully reviewed attempts, the owner added a new `main` commit before the final push. The v3 runner correctly refused to overwrite new commits, but it treated the *transport race* as a reason to run Swift from scratch and used up the supervisor's entire 3-round budget.

This v4 adds a bounded, safe recovery inside the **same reviewed candidate's runner**. After `UPSTREAM_MOVED_NO_PUSH`, it reads the just-reviewed production source bytes from the already-committed candidate, verifies the original candidate's exact parent and file list, and applies the same source to a **new isolated detached worktree** based on the actual latest `origin/main`.

For **each changed base** v4 must:

1. Reconstruct the original immutable trusted regression test from this package and the exact one-line `build.sh` hook.
2. Verify no file outside `tools/atlas_graph.py`, `tools/test_atlas_graph.py` and that hook is affected. The model cannot change the independent tests or review harness.
3. Run targeted + existing graph regression suites in networkless rootless Podman.
4. Run the entire GCC `-Werror` host suite with enabled sanitizer checks in the offline Podman verifier.
5. Re-parse the three available real local RO maps, **read-only**, when present; no game client data is uploaded.
6. Load Inkling, require rejection of the deliberately incorrect negative-control patch, and independently review the unchanged source against the fresh base. Any rejection or invalid response blocks the push; no pretend approval.
7. Create a new commit with exact parent `latest main`, and perform a **normal non-force** `git push origin HEAD:refs/heads/main`. A race that also happens during the push is detected; authorization/branch-rule failures without a main change are terminal.

This transport-race loop is bounded to **eight changed-main attempts** and by the overall supervisor time budget. It does **not** spend the supervisor's 3 **Swift code-repair rounds** just because the other AI is pushing unrelated commits. A new task module already appearing on main is a hard conflict; it is not overwritten. If the remote continues changing or any new test/review fails, the runner stops and preserves logs and local candidates. Never force-push.

## Run on your G14

Download `miyoo-atlas-marathon-v4.zip` to Windows Downloads, unzip to `$HOME`, then run:

```bash
FILE=/mnt/c/Users/g14/Downloads/miyoo-atlas-marathon-v4.zip
unzip -oq "$FILE" -d "$HOME"
bash "$HOME/miyoo-atlas-marathon-v4/run.sh" --selftest
bash "$HOME/miyoo-atlas-marathon-v4/run.sh" --only ATLAS-02 --max-hours 20 --max-rounds 3
```

The launcher prints `SUPERVISOR_STARTED PID=...` and `SUPERVISOR_LOG=...`. Only ATLAS-02 is selected: ATLAS-01/03/04 already exist on `main` and **must not be reimplemented**. The project still uses the G14's local Swift coder + Inkling reviewer sequentially, with zero automatic Codex calls, zero PRs and direct-to-main pushes only after all gates.

## Verification before shipping

- 22 Python tests PASS (16 v3 supervisor contract tests plus 6 v4 race-recovery integration tests).
- Real Git test cases use an isolated temporary bare remote: successful non-force publish of previously approved candidate, repeated concurrent pushes by an independent writer, changed trusted test rejection, reviewer rejection, collision with a new source file, and retry budget exhaustion without pushing.
- Python and shell syntax validated; ZIP CRC verified.
- **Not tested here:** actual G14 GPU model inference, rootless Podman runs on the real repository, Inkling live negative-control test, real RO map files, device runtime, or real GitHub push from v4. Those occur only after you start this package in WSL and can be verified from logs.

## Security boundaries

No `engine/*` writes. No change to existing world graph or owner's gameplay, quests, NPC, skills, monsters, pets, art, or data. Project original worktree is read-only as far as the runner's file changes; detached worktrees are used for work. The model's Aider subprocess operates with regular WSL user privileges, while test isolation uses Podman. A rogue model/process still has OS-level WSL privileges; for stricter isolation, place the model edit itself in a sandbox in a future separately evaluated change. User authorizes normal non-force direct main pushes only after full tests/review.
