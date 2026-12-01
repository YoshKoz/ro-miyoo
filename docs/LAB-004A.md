# LAB-004A — UBSan boundary regression

> **Historical experiment — not the current project-wide AI policy.** See
> [AGENTS.md](../AGENTS.md) and the [current autonomous team contract](AUTONOMOUS_TEAM_CONTRACT.md).

**Prepared, NOT RUN on the G14.** This gate tests an actual defect in the previously successful LAB-003 result before proceeding with broader local-agent work.

## Why this test

LAB-003 accepted a local AI correction to `ro_view_unrot`:

```c
ro_view_rot(-step, x, y, ox, oy);
```

For `step == INT_MIN`, negating the signed int causes undefined behavior in C99. The current reference code first reduces the step modulo 16 using a bit-mask and avoids the overflow.

LAB-004A tests both variants on `INT_MIN`, `INT_MAX`, negative and wrapped steps. It compiles the **actual current `engine/view.h`** with GCC UndefinedBehaviorSanitizer, not a separately invented C implementation.

## Run on WSL/G14

```bash
cd ~/projects/ro-miyoo-roadmap
git fetch origin feat/lab-004-sanitizer-boundary
git show origin/feat/lab-004-sanitizer-boundary:tools/lab004_boundary_gate.py > /tmp/lab004_boundary_gate.py
python3 -m py_compile /tmp/lab004_boundary_gate.py
python3 /tmp/lab004_boundary_gate.py \
  --repo "$HOME/projects/ro-miyoo-roadmap" \
  --output "/tmp/lab004a-$(date +%Y%m%d-%H%M%S)"
```

Expected PASS is intentionally **reference PASS + defective AI patch FAIL with a UBSan runtime error**. A compiler failure, timeout, or missing isolation is **not** a successful detection.

Both the reference and known-defective candidate are written into separate disposable directories. Compilation and execution take place inside Bubblewrap with no network, limited read-only system mounts and only the disposable working directory writable. The original repo is untouched; no model, Git push, premium API or merge is invoked.

## Next gate

After LAB-004A is verified on G14, build LAB-004B with multiple real module fault-injection cases (asset input validation, graphics bounds, and state handling) and mutation detection. Add ASan/UBSan, independently generated hidden tests, and an isolated agent repair/review loop. The limited logic-only LAB-003 result must not be interpreted as general memory safety.
