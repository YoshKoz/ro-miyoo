# LAB-004B — multi-module ASan/UBSan local agents

> **Historical experiment — not the current project-wide AI policy.** See
> [AGENTS.md](../AGENTS.md) and the [current autonomous team contract](AUTONOMOUS_TEAM_CONTRACT.md).

**Prepared, not yet run on the G14.**

Test the actual RO-Miyoo implementation files with three intentionally seeded defects:

| Case | Source | Fault |
| --- | --- | --- |
| gfx-clip-memory | engine/soft_gfx.c | Surface clipping writes one pixel beyond width |
| asset-short-buffer | engine/assets.c | Sprite parser reads beyond a short input |
| asset-state-cleanup | engine/assets.c | Cleanup leaves stale pointers and permits double free |

Every case first verifies that the unmodified reference passes ASan+UBSan and that the injected bug fails. The local Qwen3.5 9B coder receives a specification, faulty statement and visible tests, but not the hidden C tests. A separately prompted Gemma 4 e4b reviewer assesses the patch. Both use reasoning. At most two coder attempts by default. AI output may replace only one C statement.

## Run in WSL on G14

```bash
cd ~/projects/ro-miyoo-roadmap
git fetch origin feat/lab-004b-asan-multimodule
git show origin/feat/lab-004b-asan-multimodule:tools/lab002b_view_gate.py > /tmp/lab002b_view_gate.py
git show origin/feat/lab-004b-asan-multimodule:tools/lab004b_asan_agents.py > /tmp/lab004b_asan_agents.py
python3 -m py_compile /tmp/lab002b_view_gate.py /tmp/lab004b_asan_agents.py && \
python3 /tmp/lab004b_asan_agents.py \
  --repo "$HOME/projects/ro-miyoo-roadmap" \
  --output "/tmp/lab004b-$(date +%Y%m%d-%H%M%S)"
```

View the latest report:

```bash
cat "$(ls -td /tmp/lab004b-*/ | head -1)report.json"
```

PASS requires all three baseline references to pass, all seeded mutations to fail and repaired proposals to pass visible and withheld C checks with independent reviewer approval. BLOCKED means a required compilation, sanitizer or sandbox stage could not be established; do not score a blocked case as a model failure or success.

## Boundaries

Source files are read but never modified. The test only writes temporary copies, and C compilation/execution are isolated through Bubblewrap with no networking. The Python controller contacts only local Ollama. Run as an unprivileged user on a non-sensitive development environment; isolation reduces but does not eliminate risk.

LAB-004A INT_MIN regression remains a separate required gate. LAB-004B covers two modules, not every engine subsystem. It does not measure long autonomous repo edits, gameplay state transitions, proprietary assets, ARM device behavior, or fuzz coverage. This draft has not yet been executed on the user's G14.