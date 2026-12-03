# RO Miyoo — self-recovery supervisor v3 (Swift)

This is an update for the **existing** `~/ro-miyoo-agent-v2/` installation. It does not create another model environment, install models, touch any RO Miyoo Git branch, or edit `config.json`.

## What it does

- Agent protocol recovery: asks the same local Swift model again if it returns empty/invalid JSON; up to 3 attempts **per decision**. Failed output does not execute a tool.
- Supervisor: starts `agent.py` and examines its persisted run status. On `MODEL_ERROR`, resumes the exact run at most twice. It respects step limits and refuses unsafe resume.
- Optional Swift maintenance diagnosis: `--diagnose` requests a probable cause and **optional proposed patch** for `agent.py` in the incident folder, validates patch structure and Python syntax. It never installs or executes that suggested patch. Review of safety boundaries and tests is required before any proposed controller change.
- Existing Git worktree protections, allowed named tests, independent Gemma reviewer and persistent state remain in `agent.py`.

## Install in WSL

Download `ro-miyoo-selfheal-v3.zip` into Windows Downloads, then:

```bash
cd ~
unzip -o /mnt/c/Users/g14/Downloads/ro-miyoo-selfheal-v3.zip
python3 ~/ro-miyoo-selfheal-v3/install.py
```

The installer runs 9 built-in tests first, backs up the old `agent.py` and preserves config, goals and state.

## Resume the original RO pilot

The previous `MODEL_ERROR` should have left a saved state file. Run this exact command in WSL:

```bash
python3 ~/ro-miyoo-agent-v2/supervisor.py \
  --repo ~/projects/ro-miyoo-autonomous-v2 \
  --config ~/ro-miyoo-agent-v2/config.json \
  --goal-file ~/ro-miyoo-agent-v2/goal-swift-pilot.md \
  --resume --steps 20 --retries 2 --diagnose
```

If the run has already finished, do **not** resume it: review its report and create a fresh goal. If it has an external worktree change, the supervisor intentionally stops.

## Limitations

- Do not use for unattended nights until a true OS-level sandbox is added and the configured build scripts have been reviewed. The Git worktree is not a security sandbox.
- Controller patches produced by Swift are proposals only, not automatically installed. Allowing an AI to rewrite its own safety controller during execution is unsafe without an independently trusted validation and approval mechanism.
- Successful syntax validation is not sufficient proof that a controller patch is correct; passing the included tests also does not establish that it is safe.
- `--retries` does not cause infinite loops. Step limits stay explicit; only communication failures get a bounded restart.
