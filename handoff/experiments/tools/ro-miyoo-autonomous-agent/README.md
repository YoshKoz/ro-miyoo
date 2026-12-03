# RO Miyoo autonomous local coding agent — prototype v1

This prototype uses an Ollama coding model as the **decision-maker**, not a scripted edit generator. The model iteratively chooses to list, search and read files, produce Git patches, execute approved tests, diagnose failures, and request a separate Gemma review. The controller controls **boundaries**, not the solution.

## Setup in WSL

Prerequisites: `git`, `python3`, Ollama running (typically at `http://127.0.0.1:11434`), `qwen3.5:9b` and `gemma4:e4b` pulled. Model choices are configurable; test with the installed tag before using another coder. The repo paths match the previously discussed setup; adjust if they changed.

```bash
# 1. Create a fresh isolated branch/worktree from your LOCAL central repo.
cd ~/projects/ro-miyoo-local
git worktree add -b ai/autonomous-v1 ~/projects/ro-miyoo-autonomous HEAD

# 2. Copy this package into a folder OUTSIDE the Git repo, e.g.:
mkdir -p ~/ro-miyoo-agent
cp /mnt/c/Users/g14/Downloads/ro-miyoo-autonomous-agent/* ~/ro-miyoo-agent/

# 3. Check what test commands really exist in that worktree.
cd ~/projects/ro-miyoo-autonomous
ls -l build.sh

# 4. In ~/ro-miyoo-agent/config.json configure approved tests.
# For a first run, start with safe local tests only:
cp ~/ro-miyoo-agent/config.example.json ~/ro-miyoo-agent/config.json

# 5. Start with one small goal; do not start an overnight run yet.
python3 ~/ro-miyoo-agent/agent.py \
  --repo ~/projects/ro-miyoo-autonomous \
  --goal-file ~/ro-miyoo-agent/goal.example.md \
  --config ~/ro-miyoo-agent/config.json \
  --steps 35
```

**Important:** this tool requires the dedicated worktree to be *clean*. If your existing main branch is dirty, do not clean it or discard changes; make a clean worktree from a suitable commit. `build.sh` may need arguments in your repo; edit `config.json` to match. Do not copy any package into your monitored worktree before starting it.

For Windows, save the package in Downloads and extract it, then replace the `/mnt/c/.../Downloads/...` source path above if necessary. You can also run the `agent.py` directly from its extracted location.

## What the agent is free to do

- Explore the source tree, find relevant code, and determine implementation strategy.
- Apply multi-file textual unified Git patches and learn from rejected patches.
- Run **only** test commands listed under `tests` in `config.json`; the model chooses when and why.
- Diagnose failed tests, propose fixes, and ask Gemma for a separate review.
- Log each step and save a candidate patch after reviewer PASS.

## Deliberate safety limits

- No shell tool for arbitrary commands; subprocesses are `shell=False` and limited to named tests. **Treat entries in config.json as trusted code**, because any listed command executes with your user privileges. Do not give the model the ability to edit config.json.
- Requires a clean linked Git worktree; no `git push`, fetch, commits, merge, or asset synchronization.
- No binary assets, `.grf` edits, `.git` edits, `AGENTS.md` or `.gitignore` edits. Avoid targets with symlinks. The repo working tree can still be modified: inspect the final diff before accepting it.
- No merging or pushing, even on PASS. Review the saved patch and tests manually.
- `REVIEW_PASS` is an advisory model review, not proof the change is correct.
- The code has not been tested end-to-end on your G14 or your version of RO Miyoo. Start with a low-risk goal.

## Inspect output

Runs are logged in `~/.local/state/ro-miyoo-auto/<timestamp>/`. A PASS stores `final.patch` and `summary.json`. Check `git -C ~/projects/ro-miyoo-autonomous diff` and optionally run your trusted, comprehensive tests. To retry from scratch use a **new** worktree/branch or carefully review/clear the previous test worktree; never run destructive Git commands against the central repo.

## Planned v2 after successful smoke test

Task queue, dynamic test catalog, persistent goal/state summaries, improved tool-call validation, better context compaction, patch rollback checkpoints, two local-model disagreement handling and time/token budgets. Do not start unlimited overnight runs with v1.
