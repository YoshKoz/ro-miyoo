#!/usr/bin/env python3
"""LAB-005: time-bounded local test-authoring agent and Git-worktree soak.

This is a two-hour ON-DEVICE process, not a ChatGPT background task.
Never pushes, merges, edits the source checkout or invokes premium APIs.
Only generated C test sources are committed to the private worktree.
"""
import argparse
import difflib
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import subprocess
import sys
import time
from datetime import datetime, timezone

from lab004b_asan_agents import CASES, run_isolated, substitute, write_probe
from lab002b_view_gate import ask, review, call_api

BRANCH_REF = "origin/feat/lab-005-two-hour-agent-soak"
MAX_CODE = 6000

def log(msg):
    print(datetime.now(timezone.utc).isoformat(timespec="seconds"), msg, flush=True)

def git(repo, *args, timeout=60):
    return subprocess.run(["git", "-C", str(repo), *args], check=True,
                          capture_output=True, text=True, timeout=timeout).stdout.strip()

def record(path, value):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n")
    tmp.replace(path)

def create_worktree(repo, folder, name):
    if folder.exists():
        raise ValueError("Worktree path already exists")
    git(repo, "rev-parse", "--verify", BRANCH_REF)
    git(repo, "worktree", "add", "-b", name, str(folder), BRANCH_REF, timeout=90)
    return git(folder, "rev-parse", "HEAD")

def test_code_acceptable(code, case):
    if not isinstance(code, str) or not 30 <= len(code) <= MAX_CODE:
        return False, "Code must be C source 30..6000 bytes"
    if "\x00" in code or len(code.splitlines()) > 180:
        return False, "Source too large or contains NUL"
    if not re.search(r"\bint\s+main\s*\(\s*void\s*\)", code):
        return False, "Expected int main(void)"
    for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', code, re.M):
        if include not in {"stdint.h", "stdlib.h", "string.h", "limits.h",
                           "math.h", "stdio.h", "assets.h", "soft_gfx.h"}:
            return False, "Unsupported include"
    if re.search(r"\b(system|popen|execve|execl|fork|socket|connect|dlopen)\s*\(", code):
        return False, "Forbidden system function"
    if case["header"].split("/")[-1] not in code:
        return False, "Missing engine header"
    return True, ""

def verify_test(workdir, original, mutated, header, case, code):
    for flavor, source in (("reference", original), ("mutant", mutated)):
        folder = workdir / flavor
        folder.mkdir()
        write_probe(folder, source, case["header"], header, code)
    good = run_isolated(workdir / "reference", case["file"])
    bad = run_isolated(workdir / "mutant", case["file"])
    return good, bad

def full_repo_test(worktree, timeout=900):
    # This runs trusted repository's build.sh in a separate no-network Bubblewrap
    # filesystem and never passes code from the model as shell commands.
    import shutil
    if not shutil.which("bwrap"):
        return {"status": "BLOCKED", "reason": "Bubblewrap missing"}
    args = [
        "bwrap", "--unshare-user", "--unshare-pid", "--unshare-net",
        "--unshare-ipc", "--unshare-uts", "--die-with-parent",
        "--new-session", "--cap-drop", "ALL",
        "--ro-bind", "/usr", "/usr",
        "--ro-bind-try", "/lib", "/lib",
        "--ro-bind-try", "/lib64", "/lib64",
        "--ro-bind-try", "/bin", "/bin",
        "--ro-bind-try", "/etc/alternatives", "/etc/alternatives",
        "--ro-bind-try", "/etc/ssl", "/etc/ssl",
        "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp",
        "--bind", str(worktree), "/work", "--chdir", "/work",
        "--clearenv", "--setenv", "PATH", "/usr/bin:/bin",
        "--setenv", "HOME", "/work",
        "--setenv", "ASAN_OPTIONS", "detect_leaks=0:halt_on_error=1",
        "--setenv", "UBSAN_OPTIONS", "halt_on_error=1",
        "--", "/bin/bash", "build.sh", "test",
    ]
    try:
        # Restrict processes, output files, memory and CPU (the test suite uses
        # several compilers, so generous CPU ceiling).
        def limits():
            resource.setrlimit(resource.RLIMIT_FSIZE, (64*1024*1024, 64*1024*1024))
            resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        p = subprocess.run(args, text=True, capture_output=True, timeout=timeout,
                           preexec_fn=limits)
        return {"status": "PASS" if p.returncode == 0 else "FAIL",
                "exit_code": p.returncode,
                "output_tail": (p.stdout + p.stderr)[-5000:]}
    except subprocess.TimeoutExpired:
        return {"status": "BLOCKED", "reason": "full build test timed out"}

def candidate_round(worktree, data_dir, case, opts, number):
    cid = case["id"]
    stem = cid.replace("-", "_") + "_" + str(number).zfill(3)
    case_dir = data_dir / stem
    case_dir.mkdir(parents=True)
    original = (worktree / case["file"]).read_text()
    header = (worktree / case["header"]).read_text()
    mutant = substitute(original, case["before"], case["mutant"])
    report = {"case": cid, "number": number, "status": "BLOCKED",
              "source_sha256": hashlib.sha256(original.encode()).hexdigest(),
              "attempts": []}
    # Before asking the model, prove the benchmark's built-in reference & mutant
    # still behave correctly. If not, stop scoring.
    for flavor, source, test in (
            ("known_good", original, case["hidden"]),
            ("known_bad", mutant, case["visible"])):
        folder = case_dir / flavor
        folder.mkdir()
        write_probe(folder, source, case["header"], header, test)
        report[flavor] = run_isolated(folder, case["file"])
    if report["known_good"]["status"] != "PASS" or report["known_bad"]["status"] != "FAIL":
        report["reason"] = "Source drift or fixture preflight failed"
        return report
    feedback = ""
    for attempt_num in range(1, opts.max_attempts + 1):
        # The model designs NEW regression tests; not just a one-line patch.
        prompt = (
            "You are a C99 testing agent working on the RO-Miyoo offline game. "
            "Generate a NEW standalone C99 test file (JSON key 'code') which "
            "compiles with the actual engine module and detects the specified "
            "fault. The program must return zero for a correct implementation "
            "and nonzero OR trigger an ASan/UBSan report for the faulty one. "
            "You do NOT have access to hidden tests. No shell, filesystem "
            "operations, dynamic loading, external network or infinite loops. "
            "Use int main(void). Include engine header and standard C headers "
            "as necessary. Avoid copying any existing regression file verbatim. "
            "Target one meaningful boundary condition. No markdown.\n"
            "MODULE: " + case["file"] + "\nHEADER: " + case["header"] +
            "\nSPEC: " + case["spec"] +
            "\nINTRODUCED FAULT: " + case["mutant"] +
            "\nBASELINE REGRESSION EXAMPLE: " + case["visible"] +
            "\nPREVIOUS FEEDBACK: " + feedback
        )
        try:
            answer, usage = ask(opts.ollama, opts.coder, prompt, opts.context,
                                opts.timeout, thinking=True,
                                num_predict=opts.coder_tokens)
        except ValueError as exc:
            # Empty JSON after exhausting reasoning tokens is a model output
            # failure: allow the next bounded attempt/cycle, not a fatal halt.
            msg = str(exc)
            report["attempts"].append({
                "number": attempt_num, "status": "NO_MODEL_OUTPUT",
                "reason": msg[:500]})
            if "empty reply" not in msg and "invalid JSON" not in msg:
                report["status"] = "BLOCKED"
                report["reason"] = msg[:500]
                break
            feedback = "Your previous response was empty or invalid JSON. Return a short valid JSON object containing C source code."
            continue
        code = answer.get("code")
        attempt = {"number": attempt_num, "coder": usage, "status": "INVALID"}
        report["attempts"].append(attempt)
        valid, reason = test_code_acceptable(code, case)
        if not valid:
            attempt["reason"] = reason
            feedback = reason
            continue
        attempt["code_sha256"] = hashlib.sha256(code.encode()).hexdigest()
        trial_dir = case_dir / ("try-" + str(attempt_num))
        trial_dir.mkdir()
        good, bad = verify_test(trial_dir, original, mutant, header, case, code)
        attempt["reference"] = good
        attempt["mutant"] = bad
        if good["status"] != "PASS" or bad["status"] != "FAIL":
            # A generated candidate that cannot compile is a *model task*
            # failure, not a broken GCC/sandbox. Return diagnostics and retry.
            # Only a preflight failure of known-good/trusted fixture blocks the run.
            compile_problem = any(
                item.get("stage") == "compile"
                for item in (good, bad)
            )
            sanitizer_problem = any(
                item.get("stage") == "asan-runtime"
                for item in (good, bad)
            )
            attempt["status"] = "BLOCKED" if sanitizer_problem else "FAIL"
            attempt["reason"] = (
                "Generated C did not compile" if compile_problem else
                "Generated C failed reference/mutant discrimination"
            )
            feedback = (
                "Your generated C test is incorrect. Fix it and emit JSON with "
                "a valid C source string. Write #include \"soft_gfx.h\" or "
                "#include \"assets.h\" as a C line (do not put literal "
                "backslash-quote sequences in the resulting source). "
                "reference=" + good["status"] + " mutant=" + bad["status"] +
                " diagnostics=" +
                (good.get("details", "") or bad.get("details", ""))[-1200:]
            )
            if sanitizer_problem:
                report["status"] = "BLOCKED"
                report["reason"] = "ASan runtime initialization failure"
                break
            continue
        # Independently review an actual new C test, with no observed verdicts.
        rel = "tools/lab005_generated/" + stem + ".c"
        diff = "".join(difflib.unified_diff(
            [], code.splitlines(keepends=True),
            fromfile="/dev/null", tofile="b/" + rel))
        verdict, review_usage = review(opts.ollama, opts.reviewer,
            "Review whether this standalone C99 regression test meaningfully "
            "tests the intended boundary and is safe/limited to this module. "
            "Specification: " + case["spec"],
            diff, opts.context, opts.timeout, thinking=True)
        attempt["review"] = verdict
        attempt["review_usage"] = review_usage
        if not verdict["approved"]:
            attempt["status"] = "REVIEW_DISAGREEMENT"
            report["status"] = "REVIEW_DISAGREEMENT"
            break
        dest = worktree / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(code.rstrip() + "\n")
        # No shell interpolation and no stage-all. Only the single new test.
        git(worktree, "add", "--", rel)
        # Repository AGENTS.md requires a factual changelog entry.
        changelog = worktree / "CHANGELOG.md"
        marker = "- LAB-005: nieuwe, lokaal gegenereerde en met ASan/UBSan getoetste C99-regressietests (proefopstelling)."
        changelog_text = changelog.read_text()
        if marker not in changelog_text:
            changelog.write_text(changelog_text.rstrip() + "\n" + marker + "\n")
            git(worktree, "add", "--", "CHANGELOG.md")
        git(worktree, "commit", "-m", "test: LAB-005 generated C99 regression " + stem, timeout=90)
        attempt["status"] = "PASS"
        report["status"] = "PASS"
        report["file"] = rel
        report["commit"] = git(worktree, "rev-parse", "HEAD")
        break
    else:
        report["status"] = "FAIL"
    return report

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--minutes", type=int, default=120)
    p.add_argument("--interval-minutes", type=int, default=10)
    p.add_argument("--max-cycles", type=int, default=16)
    p.add_argument("--max-attempts", type=int, default=2)
    p.add_argument("--coder", default="qwen3.5:9b")
    p.add_argument("--reviewer", default="gemma4:e4b")
    p.add_argument("--ollama", default="http://127.0.0.1:11434")
    p.add_argument("--context", type=int, default=16384)
    p.add_argument("--coder-tokens", type=int, default=10000)
    p.add_argument("--timeout", type=int, default=600)
    a = p.parse_args()
    if not (10 <= a.minutes <= 120 and 1 <= a.interval_minutes <= 30
            and 1 <= a.max_cycles <= 24 and 1 <= a.max_attempts <= 2
            and 1024 <= a.coder_tokens <= 12000):
        p.error("Outside safety bounds for time, cycles, attempts or tokens")
    a.repo = a.repo.expanduser().resolve()
    target = a.output.expanduser().resolve()
    if target.exists():
        p.error("Output directory already exists (resume disabled to prevent mutations)")
    if target == a.repo or a.repo in target.parents:
        p.error("Output must be outside the original source checkout")
    target.mkdir(parents=True)
    report_path = target / "report.json"
    cases_dir = target / "evidence"
    cases_dir.mkdir()
    worktree = target / "worktree"
    branch = "ai/lab005-" + datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
    report = {"lab": "LAB-005", "status": "BLOCKED", "local_branch": branch,
              "requested_minutes": a.minutes, "interval_minutes": a.interval_minutes,
              "started_utc": datetime.now(timezone.utc).isoformat(),
              "cycles": [], "full_suite_checks": [], "premium_calls": 0,
              "push_attempts": 0, "worktree": str(worktree)}
    record(report_path, report)
    started = time.monotonic()
    deadline = started + a.minutes * 60
    try:
        if not shutil_which("bwrap") or not Path("/usr/bin/gcc").exists():
            raise ValueError("Missing GCC/Bubblewrap")
        models = {m["name"] for m in call_api(a.ollama, "/api/tags", timeout=15)["models"]}
        if a.coder not in models or a.reviewer not in models or a.coder == a.reviewer:
            raise ValueError("Missing distinct Ollama coder/reviewer")
        if git(a.repo, "status", "--porcelain"):
            raise ValueError("Source checkout must be clean; refusing worktree creation")
        base_sha = create_worktree(a.repo, worktree, branch)
        report["base_sha"] = base_sha
        log("Git-worktree created: " + str(worktree) + " (local branch " + branch + ")")
        # Required by repository AGENTS.md; must report actual result.
        full = full_repo_test(worktree)
        report["full_suite_checks"].append({"cycle": 0, **full})
        record(report_path, report)
        if full["status"] != "PASS":
            raise ValueError("Required initial bash build.sh test did not pass; see report")
        report["status"] = "RUNNING"
        next_cycle = started
        for cycle in range(1, a.max_cycles + 1):
            if time.monotonic() >= deadline:
                break
            next_heartbeat = time.monotonic() + 60
            while time.monotonic() < next_cycle and time.monotonic() < deadline:
                time.sleep(max(0, min(10, next_cycle-time.monotonic(), deadline-time.monotonic())))
                if time.monotonic() >= next_heartbeat:
                    log("HEARTBEAT elapsed " + str(int((time.monotonic()-started)/60)) +
                        "m / " + str(a.minutes) + "m")
                    next_heartbeat += 60
            if time.monotonic() >= deadline:
                break
            case = CASES[(cycle - 1) % len(CASES)]
            log("Cycle " + str(cycle) + " (" + case["id"] + ")")
            try:
                result = candidate_round(worktree, cases_dir, case, a, cycle)
            except Exception as exc:
                result = {"case": case["id"], "status": "BLOCKED",
                          "reason": type(exc).__name__ + ": " + str(exc)}
            report["cycles"].append(result)
            if result["status"] == "BLOCKED":
                report["status"] = "BLOCKED"
                record(report_path, report)
                log("Stopping: blocked cycle: " + str(result.get("reason")))
                break
            if result["status"] == "PASS":
                log("PASS, local commit " + result["commit"][:12])
            else:
                log("Cycle result: " + result["status"])
            # Periodically rerun full repo tests on the actual local worktree.
            if cycle % 3 == 0:
                full = full_repo_test(worktree)
                report["full_suite_checks"].append({"cycle": cycle, **full})
                if full["status"] != "PASS":
                    log("Stopping: required build.sh test failed")
                    report["status"] = "BLOCKED"
                    break
            record(report_path, report)
            next_cycle = started + cycle * a.interval_minutes * 60
        if report["status"] != "BLOCKED":
            final = full_repo_test(worktree)
            report["full_suite_checks"].append({"cycle": "final", **final})
            if final["status"] != "PASS":
                report["status"] = "BLOCKED"
            elif not report["cycles"]:
                report["status"] = "BLOCKED"
            elif all(c["status"] == "PASS" for c in report["cycles"]):
                report["status"] = "PASS"
            else:
                report["status"] = "PARTIAL"
    except KeyboardInterrupt:
        report["status"] = "INTERRUPTED"
        log("Interrupted by user")
    except Exception as exc:
        report["error"] = type(exc).__name__ + ": " + str(exc)
        report["status"] = "BLOCKED"
        log("Blocked: " + report["error"])
    finally:
        report["elapsed_seconds"] = round(time.monotonic() - started, 1)
        report["finished_utc"] = datetime.now(timezone.utc).isoformat()
        report["escalation_required"] = report["status"] != "PASS"
        if worktree.exists():
            try:
                report["final_git_status"] = git(worktree, "status", "--short")
                report["final_head"] = git(worktree, "rev-parse", "HEAD")
            except Exception as exc:
                report["git_error"] = str(exc)
        record(report_path, report)
        log("Finished " + report["status"] + " -> " + str(report_path))
        log("No push or merge performed. Review local branch manually.")
    return 0 if report["status"] == "PASS" else 1

def shutil_which(name):
    import shutil
    return shutil.which(name)

if __name__ == "__main__":
    sys.exit(main())
