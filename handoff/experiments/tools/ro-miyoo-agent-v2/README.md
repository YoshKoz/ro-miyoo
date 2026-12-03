# RO Miyoo local autonomous agent v2

**Goal-oriented agent loop**, not a deterministic patch-script or model benchmark. The local coder chooses tools and can dynamically plan, inspect, patch, test and repair. Optional local reviewer provides a second pass. Python standard library only.

## What v2 genuinely does

- `list`, `read`, `search`, `plan`, `patch`, `test`, `status`, `note`, `finish`: model chooses next action each turn.
- Persistent `state.json`, `events.jsonl`, `candidate.patch`, `REPORT.md` outside repository. `--resume` restores plan/history after interruption and rejects unexpected concurrent edits.
- Git linked worktree required, initially clean; all patch paths validated; binary/assets/AGENTS.md/policy paths blocked; no model-supplied arbitrary shell commands, git push or merge.
- Test commands are chosen by the **operator** in JSON config. `finish` requires at least one successful test, plus local reviewer PASS if configured.

## Important limitations

- **Not yet integrated** with existing CDX gate, ATLAS night supervisor, Swift/llama.cpp endpoints, task database or Codex escalation. This version uses Ollama's HTTP API (`/api/chat`). To use a non-Ollama endpoint, add an adapter; do not assume Swift is accessible via Ollama.
- Git worktree isolation is *not an OS sandbox*. Operator-approved test commands may access host files/network. For unattended use, run in a restricted Linux user/container with resource limits and a readonly asset mount. Do not point it at untrusted tests until isolated.
- `git diff` excludes untracked files from `candidate.patch`. New files are captured in the state/worktree but must be reviewed and exported separately; use tracked-file work packages for the first run.
- `git apply` guards path and file types, but not every possible destructive semantic source-code change. Human must review candidate patch before applying elsewhere.
- Context is periodically compressed into plan, notes, tests and most recent tool actions; record important findings using `note`.
- No automatic Codex invocation or autonomous overnight task queue yet. The safe escalation mechanism is a report for review.

## Install on your G14 (WSL)

Copy/extract this directory to `~/ro-miyoo-agent-v2`. From the WSL shell:

```bash
cd ~/projects/ro-miyoo-local
git worktree add -b ai/autonomous-v2 ~/projects/ro-miyoo-autonomous-v2 HEAD
cp ~/ro-miyoo-agent-v2/config.example.json ~/ro-miyoo-agent-v2/config.json
ollama list
```

Edit `config.json` to select the **already installed** model tag that you currently use as coder. No need to benchmark Qwen or download new models. Adjust the test command to the actual host test command in your local worktree; the example `bash build.sh` is only a placeholder. Optionally select your already installed reviewer tag; leaving blank disables review. Edit the goal file if desired.

```bash
python3 ~/ro-miyoo-agent-v2/agent.py \
  --repo ~/projects/ro-miyoo-autonomous-v2 \
  --config ~/ro-miyoo-agent-v2/config.json \
  --goal-file ~/ro-miyoo-agent-v2/goal.example.md \
  --steps 80
```

Continue after a `STEP_LIMIT` or interrupted session:

```bash
python3 ~/ro-miyoo-agent-v2/agent.py \
  --repo ~/projects/ro-miyoo-autonomous-v2 \
  --config ~/ro-miyoo-agent-v2/config.json \
  --goal-file ~/ro-miyoo-agent-v2/goal.example.md \
  --steps 80 --resume
```

If you edit the worktree manually, resume intentionally stops rather than silently mixing edits. Save a patch and start a fresh run/worktree instead.

## Design notes

The model makes **decisions**. The controller merely enforces allowed actions and records evidence. Model-produced source text is applied as a bounded unified diff, and the same model can respond to patch/test failures by choosing further tool calls. The supervisor still limits total calls per invocation and validates side effects.

For overnight production use next: add operating-system sandbox, native project-specific test adapters, persistent task scheduling, per-task branches, local two-model escalation, and Codex intervention only after a structured failure packet. No automated push to YoshKoz/ro-miyoo.
