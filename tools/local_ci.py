#!/usr/bin/env python3
"""Run this checkout's GitHub Actions CI locally, without GitHub runners or Actions minutes.

The workflows in .github/workflows stay the single definition of CI: every job that runs on `pull_request`
is executed here step by step, the way a hosted runner would, on a fresh clone of HEAD per job.

  python3 tools/local_ci.py                   # every pull_request job, logs in build/local-ci/
  python3 tools/local_ci.py --job lint        # only jobs whose name starts with "lint"
  python3 tools/local_ci.py --out DIR --json  # logs in DIR, plus a JSON summary on stdout

What differs from a hosted runner, on purpose:
  - `uses:` steps are skipped (checkout is the fresh clone; setup-uv and upload-artifact are not needed).
  - `sudo apt-get ...` is a no-op: the host must already have the packages (see BUILD.md).
  - Only `${{ matrix.* }}` expressions are supported; any other expression fails the job, never silently.
Exit code: 0 when every job passed, 1 when a job failed, 2 on a usage or workflow error.
"""
import argparse
import itertools
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import yaml

EXPR = re.compile(r"\$\{\{\s*([^}]*?)\s*\}\}")
# A `sudo` that only swallows apt-get; anything else needing root is a real failure.
SUDO_SHIM = '#!/bin/sh\ncase "$1" in apt-get) echo "local-ci: skipped: sudo $*" >&2; exit 0;; esac\n' \
            'echo "local-ci: sudo $* is not available" >&2; exit 1\n'


def runs_on_pull_request(wf):
    on = wf.get("on", wf.get(True))   # YAML 1.1 reads a bare `on:` key as boolean True
    if isinstance(on, str):
        return on == "pull_request"
    if isinstance(on, list):
        return "pull_request" in on
    return isinstance(on, dict) and "pull_request" in on


def matrix_combos(job):
    matrix = (job.get("strategy") or {}).get("matrix") or {}
    axes = {k: v for k, v in matrix.items() if isinstance(v, list)}
    if set(matrix) - set(axes):
        raise ValueError("only list-valued matrix axes are supported")
    keys = sorted(axes)
    return [dict(zip(keys, vals)) for vals in itertools.product(*(axes[k] for k in keys))] or [{}]


def expand(text, matrix):
    def sub(m):
        expr = m.group(1)
        if expr.startswith("matrix.") and expr[7:] in matrix:
            return str(matrix[expr[7:]])
        raise ValueError(f"unsupported expression ${{{{ {expr} }}}}")
    return EXPR.sub(sub, str(text))


def collect_jobs(root, prefix):
    jobs = []
    for wf_path in sorted((root / ".github/workflows").glob("*.y*ml")):
        wf = yaml.safe_load(wf_path.read_text(encoding="utf-8")) or {}
        if not runs_on_pull_request(wf):
            continue
        for job_id, job in (wf.get("jobs") or {}).items():
            for matrix in matrix_combos(job):
                suffix = "".join(f"-{v}" for v in matrix.values())
                name = f"{wf.get('name', wf_path.stem)}/{job_id}{suffix}"
                if not prefix or name.startswith(prefix) or job_id.startswith(prefix):
                    jobs.append((name, job, matrix))
    return jobs


def run_job(root, name, job, matrix, log_path, shim_dir):
    """Fresh clone of HEAD, then each run step under bash -eo pipefail, like a hosted runner."""
    start = time.monotonic()
    timeout = 60 * float(job.get("timeout-minutes", 30))
    with tempfile.TemporaryDirectory(prefix="local-ci-") as tmp, open(log_path, "w", encoding="utf-8") as log:
        work = Path(tmp) / "repo"
        subprocess.run(["git", "clone", "-q", "--no-hardlinks", str(root), str(work)], check=True)
        env = dict(os.environ, CI="true", PATH=f"{shim_dir}:{os.environ['PATH']}")
        try:
            env.update({k: expand(v, matrix) for k, v in (job.get("env") or {}).items()})
            for i, step in enumerate(job.get("steps") or []):
                label = step.get("name") or step.get("uses") or step.get("run", "").splitlines()[0]
                if "uses" in step:
                    log.write(f"### skip uses: {step['uses']}\n")
                    continue
                if step.get("if", "").strip() not in ("", "success()"):
                    log.write(f"### skip (if: {step['if']}) {label}\n")
                    continue
                step_env = dict(env, **{k: expand(v, matrix) for k, v in (step.get("env") or {}).items()})
                script = expand(step["run"], matrix)
                log.write(f"### step {i}: {expand(label, matrix)}\n")
                log.flush()
                left = timeout - (time.monotonic() - start)
                if left <= 0:
                    raise subprocess.TimeoutExpired(name, timeout)
                rc = subprocess.run(["bash", "--noprofile", "--norc", "-eo", "pipefail", "-c", script],
                                    cwd=work, env=step_env, stdout=log, stderr=subprocess.STDOUT,
                                    timeout=left).returncode
                if rc != 0:
                    log.write(f"### FAILED: exit {rc}\n")
                    return False, f"{label}: exit {rc}", time.monotonic() - start
        except subprocess.TimeoutExpired:
            log.write(f"### FAILED: timeout after {timeout / 60:g} min\n")
            return False, "timeout", time.monotonic() - start
        except ValueError as e:
            log.write(f"### FAILED: {e}\n")
            return False, str(e), time.monotonic() - start
    return True, "", time.monotonic() - start


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--job", default="", help="run only jobs whose name or id starts with this")
    ap.add_argument("--out", type=Path, default=Path("build/local-ci"), help="log directory")
    ap.add_argument("--json", action="store_true", help="print a JSON summary on stdout")
    a = ap.parse_args(argv)
    root = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], check=True, capture_output=True,
                               text=True).stdout.strip())
    if subprocess.run(["git", "-C", str(root), "status", "--porcelain", "--untracked-files=no"],
                      capture_output=True, text=True).stdout:
        print("local-ci: tracked files are modified; CI tests HEAD, so commit first", file=sys.stderr)
        return 2
    try:
        jobs = collect_jobs(root, a.job)
    except (ValueError, yaml.YAMLError) as e:
        print(f"local-ci: workflow error: {e}", file=sys.stderr)
        return 2
    if not jobs:
        print("local-ci: no pull_request jobs matched", file=sys.stderr)
        return 2
    out = a.out if a.out.is_absolute() else root / a.out
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    shim = out / "shim"
    shim.mkdir()
    (shim / "sudo").write_text(SUDO_SHIM)
    (shim / "sudo").chmod(0o755)
    results = []
    for name, job, matrix in jobs:
        log = out / (re.sub(r"[^A-Za-z0-9_.-]+", "_", name) + ".log")
        ok, why, secs = run_job(root, name, job, matrix, log, shim)
        results.append({"job": name, "ok": ok, "reason": why, "seconds": round(secs, 1), "log": str(log)})
        print(f"{'PASS' if ok else 'FAIL'}  {name}  ({secs:.0f}s){'  ' + why if why else ''}", file=sys.stderr)
    if a.json:
        head = subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
        print(json.dumps({"sha": head, "jobs": results}))
    return 0 if all(r["ok"] for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
