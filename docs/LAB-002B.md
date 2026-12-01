# LAB-002B — real project C99 mutation gate

> **Historical experiment — not the current project-wide AI policy.** See
> [AGENTS.md](../AGENTS.md) and the [current autonomous team contract](AUTONOMOUS_TEAM_CONTRACT.md).

**Status: implementation prepared, NOT RUN on the owner's laptop.** This is an intermediate test, not permission to change game code.

## Purpose

Use the real `engine/view.h` camera helper from the current RO-Miyoo checkout. Copy it to an **empty, disposable output directory**, seed a deterministic fault in `ro_view_dir8` (`>> 1` becomes `>> 2`), and ask local Qwen3.5 to fix only that return expression. Never modify the original header.

The runner requires:
1. Broken baseline fails a visible C test.
2. Gemma 4 rejects a deliberately wrong `>> 3` candidate (negative reviewer control), without seeing test output.
3. Qwen repairs source, with up to three total attempts, and receives limited failure feedback.
4. Corrected C compiles with C99 `-Wall -Wextra -Werror` and passes visible and hidden tests (all 16 camera steps, wraparound, facing, and inverse rotation).
5. Gemma 4 reviews the patch blind to test outcomes and approves.
6. Token counts, wall time, all verdicts and diffs are recorded, with explicit escalation status and **no premium model invocation**.

## Execution

The runner now invokes Bubblewrap for **both compilation and execution**. Bubblewrap exposes read-only system toolchain directories and one writable disposable work directory, with no network. Use a dedicated low-privilege environment when practical; sandboxing reduces risk but is not a guarantee against kernel vulnerabilities.

Within the isolated environment with local Ollama reachable and a checked-out RO-Miyoo repository available read-only:

```bash
python3 tools/lab002b_view_gate.py \
  --repo /path/to/ro-miyoo \
  --output "/tmp/lab002b-$(date +%Y%m%d-%H%M%S)" \
  --coder qwen3.5:9b --reviewer gemma4:e4b \
  --unsafe-local-execution
```

The runner refuses to start without Bubblewrap and GCC, and performs a known-good sandbox compiler preflight before running the deliberately broken baseline. There is no unsafe bypass. Avoid running on a privileged host, and inspect results before publishing.

The script requires `bwrap`, `/usr/bin/gcc`, Python 3, Ollama with both named models, and the repository containing `engine/view.h`.

## Interpretation

PASS = one bounded local coder/reviewer cycle correctly repaired a seeded fault in a copied real C99 project header, passed hidden checks, and rejected one negative review control.

PASS does NOT establish large-codebase navigation, arbitrary bug-fixing, security of generated code, sustained autonomy, full game regressions, device behavior or reliable reviewer recall. Run multiple independent variants before promoting agents to real project code.

Record the `report.json`, `candidate-*.diff` and `review-*.json` files. Do not copy proprietary assets or credentials into the output directory.
