#!/usr/bin/env python3
"""LAB-004A: sanitizer regression for an AI patch that passed LAB-003.

No model calls; only compiles and executes fixed C tests in a Bubblewrap sandbox.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import time

# The original engine/view.h is safe because it masks the step before negation.
ORIGINAL = "ro_view_rot((RO_VIEW_STEPS - (step & (RO_VIEW_STEPS - 1))) & (RO_VIEW_STEPS - 1), x, y, ox, oy);"
AI_PROPOSAL = "ro_view_rot(-step, x, y, ox, oy);"

TEST_C = r"""
#include "view.h"
#include <limits.h>
#include <math.h>
int main(void) {
    const int steps[] = {INT_MIN, INT_MIN + 1, -33, -16, -1, 0,
                         1, 7, 8, 15, 16, 31, INT_MAX};
    for (unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i) {
        float a, b, x, y;
        ro_view_rot(steps[i], 1.25f, -2.5f, &x, &y);
        ro_view_unrot(steps[i], x, y, &a, &b);
        if (!isfinite(a) || !isfinite(b)) return 4;
        if (fabsf(a - 1.25f) > 0.0001f || fabsf(b + 2.5f) > 0.0001f) return 5;
    }
    return 0;
}
"""

def execute(directory, timeout):
    # Fail closed: avoid running any built binary on the host.
    directory = directory.resolve()
    mounts = [
        "bwrap", "--unshare-user", "--unshare-pid", "--unshare-net",
        "--unshare-ipc", "--unshare-uts", "--die-with-parent", "--new-session",
        "--cap-drop", "ALL",
        "--ro-bind", "/usr", "/usr",
        "--ro-bind-try", "/lib", "/lib",
        "--ro-bind-try", "/lib64", "/lib64",
        "--ro-bind-try", "/bin", "/bin",
        "--ro-bind-try", "/etc/alternatives", "/etc/alternatives",
        "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp",
        "--bind", str(directory), "/work", "--chdir", "/work",
        "--clearenv", "--setenv", "PATH", "/usr/bin:/bin",
        "--setenv", "HOME", "/work",
        "--setenv", "UBSAN_OPTIONS", "halt_on_error=1:print_stacktrace=1",
        "--",
    ]
    compile_command = [
        "/usr/bin/gcc", "-std=c99", "-O1", "-g",
        "-Wall", "-Wextra", "-Werror",
        "-fsanitize=undefined,signed-integer-overflow",
        "-fno-sanitize-recover=all",
        "-I/work", "/work/test.c", "-lm", "-o", "/work/test.bin",
    ]
    try:
        comp = subprocess.run(mounts + compile_command, timeout=timeout,
                              capture_output=True, text=True)
        if comp.returncode != 0:
            return {"status": "BLOCKED", "stage": "compile",
                    "exit_code": comp.returncode,
                    "details": (comp.stdout + comp.stderr)[-6000:]}
        run = subprocess.run(mounts + ["/work/test.bin"], timeout=timeout,
                             capture_output=True, text=True)
        output = (run.stdout + run.stderr)[-6000:]
        return {"status": "PASS" if run.returncode == 0 else "FAIL",
                "stage": "execute", "exit_code": run.returncode,
                "details": output,
                "ubsan_reported": "runtime error:" in output}
    except subprocess.TimeoutExpired as exc:
        return {"status": "BLOCKED", "stage": "timeout", "details": str(exc)}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.expanduser().resolve()
    if output.exists() and any(output.iterdir()):
        parser.error("Output directory must be empty")
    output.mkdir(parents=True, exist_ok=True)
    report = {"lab": "LAB-004A", "status": "BLOCKED", "checks": {},
              "premium_calls": 0, "started_at": time.time()}
    try:
        if not shutil.which("bwrap") or not Path("/usr/bin/gcc").is_file():
            raise ValueError("Bubblewrap and GCC required; no host fallback")
        header = (args.repo.expanduser().resolve() / "engine/view.h").read_text()
        if header.count(ORIGINAL) != 1:
            raise ValueError("Expected engine/view.h reference not found; source drift")
        report["source_sha256"] = hashlib.sha256(header.encode()).hexdigest()
        ref = output / "reference"
        candidate = output / "lab003-ai-patch"
        ref.mkdir()
        candidate.mkdir()
        (ref / "view.h").write_text(header)
        (candidate / "view.h").write_text(header.replace(ORIGINAL, AI_PROPOSAL, 1))
        (ref / "test.c").write_text(TEST_C)
        (candidate / "test.c").write_text(TEST_C)
        report["checks"]["reference"] = execute(ref, 30)
        report["checks"]["lab003_patch"] = execute(candidate, 30)
        reference_ok = report["checks"]["reference"]["status"] == "PASS"
        rejected_bad = (report["checks"]["lab003_patch"]["status"] == "FAIL" and
                        report["checks"]["lab003_patch"]["ubsan_reported"])
        report["status"] = "PASS" if reference_ok and rejected_bad else "FAIL"
    except Exception as exc:
        report["error"] = str(exc)
    finally:
        report["elapsed_wall_s"] = round(time.time() - report["started_at"], 3)
        report["escalation_required"] = report["status"] != "PASS"
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps({"status": report["status"],
                          "report": str(output / "report.json")}))
    return 0 if report["status"] == "PASS" else 1

if __name__ == "__main__":
    sys.exit(main())
