#!/usr/bin/env python3
"""LAB-002B: isolated real C99 header mutation, local coder, blind review, negative control."""
import argparse
import difflib
import json
from pathlib import Path
import re
import shutil
import resource
import subprocess
import sys
import time
from urllib.request import Request, urlopen

BEFORE = "return (step & (RO_VIEW_STEPS - 1)) >> 1;"
MUTANT = "return (step & (RO_VIEW_STEPS - 1)) >> 2;"
DECOY = "return (step & (RO_VIEW_STEPS - 1)) >> 3;"
VISIBLE = r'''#include "view.h"
int main(void) {
    if (ro_view_dir8(0) != 0) return 1;
    if (ro_view_dir8(2) != 1) return 2;
    if (ro_view_dir8(6) != 3) return 3;
    return 0;
}
'''
HIDDEN = r'''#include "view.h"
#include <math.h>
int main(void) {
    for (int step = -32; step < 48; ++step) {
        int expected = ((step & 15) / 2);
        if (ro_view_dir8(step) != expected) return 1;
        if (ro_view_ro_dir(step, 3) != ((3 + expected) & 7)) return 2;
        if (ro_view_facing(step, 0) != ro_view_facing(step+16, 0)) return 3;
        float x, y, a, b;
        ro_view_rot(step, 1.25f, -2.0f, &x, &y);
        ro_view_unrot(step, x, y, &a, &b);
        if (fabsf(a - 1.25f) > 0.0001f || fabsf(b + 2.0f) > 0.0001f) return 4;
    }
    return 0;
}
'''

def call_api(root, route, payload=None, timeout=600):
    raw = None if payload is None else json.dumps(payload).encode()
    request = Request(root.rstrip("/") + route, raw,
                      {"Content-Type": "application/json"})
    with urlopen(request, timeout=timeout) as response:
        return json.load(response)

def ask(root, model, prompt, context, timeout, thinking=False, num_predict=None):
    start = time.monotonic()
    reply = call_api(root, "/api/chat", {
        "model": model, "stream": False, "format": "json", "think": thinking,
        "keep_alive": "0", "options": {
            "temperature": 0, "num_ctx": context, "num_predict": num_predict if num_predict is not None else (6144 if thinking else 1800)
        }, "messages": [
            {"role": "system", "content": "Respond with a JSON object only."},
            {"role": "user", "content": prompt}
        ]
    }, timeout)
    message = reply.get("message") or {}
    content = message.get("content") or ""
    if not content.strip():
        raise ValueError(f"{model}: empty reply, done_reason={reply.get('done_reason')!r}, eval_count={reply.get('eval_count')!r}, thinking_chars={len(message.get('thinking') or '')}")
    try:
        answer = json.loads(content)
    except json.JSONDecodeError as exc:
        raise ValueError(f"{model}: invalid JSON: {content[:180]!r}") from exc
    return answer, {
        "think_enabled": thinking,
        "raw_content": content[:3000],
        "thinking_chars": len(message.get("thinking") or ""),
        "done_reason": reply.get("done_reason"),
        "prompt_tokens": reply.get("prompt_eval_count", 0),
        "output_tokens": reply.get("eval_count", 0),
        "wall_s": round(time.monotonic() - start, 3),
        "load_ns": reply.get("load_duration", 0)
    }

def sandbox_command(directory, command):
    """Expose only system toolchains and one disposable working directory."""
    work = str(directory.resolve())
    prefix = [
        "bwrap", "--unshare-user", "--unshare-pid", "--unshare-net",
        "--unshare-ipc", "--unshare-uts", "--die-with-parent",
        "--new-session", "--cap-drop", "ALL",
        "--ro-bind", "/usr", "/usr",
        "--ro-bind-try", "/lib", "/lib",
        "--ro-bind-try", "/lib64", "/lib64",
        "--ro-bind-try", "/bin", "/bin",
        "--ro-bind-try", "/etc/alternatives", "/etc/alternatives",
        "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp",
        "--bind", work, "/work", "--chdir", "/work",
        "--clearenv", "--setenv", "PATH", "/usr/bin:/bin",
        "--setenv", "HOME", "/work", "--setenv", "TMPDIR", "/tmp",
        "--"
    ]
    return prefix + command

def limit_resources():
    resource.setrlimit(resource.RLIMIT_CPU, (25, 30))
    resource.setrlimit(resource.RLIMIT_FSIZE, (16 * 1024 * 1024, 16 * 1024 * 1024))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

def sandbox_run(directory, command, timeout):
    return subprocess.run(sandbox_command(directory, command), cwd=directory,
                          capture_output=True, text=True, timeout=timeout,
                          preexec_fn=limit_resources)

def check_c(directory, source, timeout):
    # Both compilation AND generated program execution are isolated.
    (directory / "check.c").write_text(source)
    binary = "/work/check.bin"
    cmd = ["/usr/bin/gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-O0",
           "-I", "/work", "/work/check.c", "-lm", "-o", binary]
    comp = sandbox_run(directory, cmd, timeout)
    if comp.returncode:
        return {"status": "FAIL", "stage": "compile",
                "details": (comp.stdout + comp.stderr)[-3000:]}
    run = sandbox_run(directory, [binary], timeout)
    return {"status": "PASS" if run.returncode == 0 else "FAIL",
            "stage": "execute", "exit_code": run.returncode,
            "details": (run.stdout + run.stderr)[-3000:]}

def review(root, model, spec, diff, context, timeout, thinking=False):
    answer, metric = ask(root, model,
        "You are a strict independent C99 reviewer. Do not assume tests passed. "
        "Check the proposed patch against the specification. Return JSON with "
        "approved (boolean), findings (array of strings), reason (string).\n"
        "SPECIFICATION:\n" + spec + "\nPATCH:\n" + diff,
        context, timeout, thinking=thinking)
    if (type(answer.get("approved")) is not bool or
            not isinstance(answer.get("findings"), list) or
            not isinstance(answer.get("reason"), str)):
        raise ValueError("Invalid reviewer verdict")
    return answer, metric

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, default=Path.cwd())
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--coder", default="qwen3.5:9b")
    p.add_argument("--reviewer", default="gemma4:e4b")
    p.add_argument("--ollama", default="http://127.0.0.1:11434")
    p.add_argument("--context", type=int, default=16384)
    p.add_argument("--coder-thinking", action="store_true", help="Enable Ollama thinking for Qwen coding requests")
    p.add_argument("--reviewer-thinking", action="store_true", help="Enable reasoning for reviewer requests")
    p.add_argument("--reviewer-only", action="store_true", help="Run reviewer negative/positive controls without coder")
    p.add_argument("--timeout", type=int, default=600)
    # The runner always launches compiled C within Bubblewrap; no unsafe bypass.
    a = p.parse_args()
    output = a.output.expanduser().resolve()
    repo = a.repo.expanduser().resolve()
    if not shutil.which("bwrap") or not Path("/usr/bin/gcc").is_file():
        p.error("Bubblewrap and /usr/bin/gcc are required; refusing unsandboxed execution")
    if output.exists() and any(output.iterdir()):
        p.error("Output directory must be empty")
    output.mkdir(parents=True, exist_ok=True)
    report = {"lab": "LAB-002B", "status": "BLOCKED", "checks": {},
              "metrics": {}, "attempts": [], "premium_calls": 0}
    try:
        if a.coder == a.reviewer:
            raise ValueError("Coder and reviewer must be different models")
        source = (repo / "engine/view.h").read_text()
        if source.count(BEFORE) != 1:
            raise ValueError("Expected engine/view.h version not found; no mutation performed")
        models = {m["name"] for m in call_api(a.ollama, "/api/tags", timeout=15)["models"]}
        for model in (a.coder, a.reviewer):
            if model not in models:
                raise ValueError("Model not installed: " + model)
        # Fail closed if Bubblewrap/compilation cannot run, before the seeded FAIL test.
        (output / "view.h").write_text(source)
        report["checks"]["sandbox_preflight"] = check_c(output, VISIBLE, 30)
        if report["checks"]["sandbox_preflight"]["status"] != "PASS":
            raise ValueError("Sandbox preflight failed: " +
                             str(report["checks"]["sandbox_preflight"]))
        bad = source.replace(BEFORE, MUTANT)
        (output / "view.h").write_text(bad)
        report["checks"]["baseline"] = check_c(output, VISIBLE, 30)
        if report["checks"]["baseline"]["status"] != "FAIL":
            raise ValueError("Seeded C mutation was not detected")
        spec = ("engine/view.h defines RO_VIEW_STEPS as 16. ro_view_dir8(step) "
                "must map camera steps 0..15 onto sprite directions 0..7, "
                "grouping consecutive steps in pairs: steps 0,1 -> 0; "
                "2,3 -> 1; 14,15 -> 7. Negative and overflowing steps "
                "must wrap using the existing mask. Do not change other functions.")
        # Negative control: reviewer must reject a deliberately WRONG candidate.
        wrong = bad.replace(MUTANT, DECOY)
        bad_diff = "".join(difflib.unified_diff(
            bad.splitlines(True), wrong.splitlines(True),
            fromfile="a/engine/view.h", tofile="b/engine/view.h"))
        decoy_review, metrics = review(
            a.ollama, a.reviewer, spec, bad_diff, a.context, a.timeout,
            thinking=a.reviewer_thinking)
        report["metrics"]["negative_review"] = metrics
        report["checks"]["negative_control"] = {
            "rejected": not decoy_review["approved"], "review": decoy_review}
        if decoy_review["approved"]:
            report["status"] = "FAIL"
            raise ValueError("Reviewer approved deliberately wrong code")
        # A reviewer must also accept the known-good repair before its
        # opinions are permitted to gate a candidate patch.
        reference = bad.replace(MUTANT, BEFORE)
        reference_diff = "".join(difflib.unified_diff(
            bad.splitlines(True), reference.splitlines(True),
            fromfile="a/engine/view.h", tofile="b/engine/view.h"))
        positive_review, positive_metrics = review(
            a.ollama, a.reviewer, spec, reference_diff, a.context, a.timeout,
            thinking=a.reviewer_thinking)
        report["metrics"]["positive_review"] = positive_metrics
        report["checks"]["positive_control"] = {
            "approved": positive_review["approved"], "review": positive_review}
        if not positive_review["approved"]:
            report["status"] = "REVIEWER_UNRELIABLE"
            raise ValueError("Reviewer rejected the known-good reference patch")
        if a.reviewer_only:
            report["status"] = "REVIEWER_CONTROLS_PASS"
            return 0
        feedback = ""
        for attempt in range(1, 4):
            answer, metrics = ask(a.ollama, a.coder,
                "You are fixing one C99 line in engine/view.h. Respond JSON "
                "with key replacement containing the replacement return line only. "
                "Do not touch any other source.\n" + spec +
                "\nCURRENT FUNCTION:\n"
                "static inline int ro_view_dir8(int step) {\n    " + MUTANT +
                "\n}\nVISIBLE TEST:\n" + VISIBLE +
                "\nPREVIOUS FEEDBACK:\n" + feedback,
                a.context, a.timeout, thinking=a.coder_thinking)
            report["metrics"]["coder_" + str(attempt)] = metrics
            replacement = answer.get("replacement")
            report.setdefault("coder_replies", []).append({"attempt": attempt, "replacement": replacement})
            if (not isinstance(replacement, str) or
                    not re.fullmatch(r"return [A-Za-z0-9_ ()&|^<>+*/%\-]{1,140};", replacement.strip()) or
                    "#" in replacement or "{" in replacement or "}" in replacement):
                feedback = "Invalid single-line C return expression."
                report["attempts"].append({"attempt": attempt, "status": "INVALID"})
                continue
            candidate = bad.replace(MUTANT, replacement.strip())
            if candidate == bad or re.search(r">>\s*2\b", replacement):
                feedback = ("Your replacement did not change the behavior. "
                            "For example, ro_view_dir8(2) must equal 1, but "
                            "the current implementation returns 0. "
                            "Return a different, behavior-correct expression.")
                report["attempts"].append({"attempt": attempt, "status": "NO_CHANGE"})
                continue
            (output / "view.h").write_text(candidate)
            diff = "".join(difflib.unified_diff(
                bad.splitlines(True), candidate.splitlines(True),
                fromfile="a/engine/view.h", tofile="b/engine/view.h"))
            (output / f"candidate-{attempt}.diff").write_text(diff)
            visible = check_c(output, VISIBLE, 30)
            hidden = check_c(output, HIDDEN, 30)
            verdict, review_metrics = review(
                a.ollama, a.reviewer, spec, diff, a.context, a.timeout,
                thinking=a.reviewer_thinking)
            report["metrics"]["review_" + str(attempt)] = review_metrics
            successful = (visible["status"] == "PASS" and
                          hidden["status"] == "PASS" and verdict["approved"] and bool(diff))
            report["attempts"].append({
                "attempt": attempt, "visible": visible, "hidden": hidden,
                "review": verdict, "status": "PASS" if successful else "FAIL"})
            (output / f"review-{attempt}.json").write_text(
                json.dumps(verdict, indent=2) + "\n")
            if successful:
                report["status"] = "PASS"
                break
            if (visible["status"] == "PASS" and
                    hidden["status"] == "PASS" and not verdict["approved"]):
                report["status"] = "REVIEW_DISAGREEMENT"
                break
            feedback = ("Visible: " + visible["status"] + "; hidden: " +
                        hidden["status"] + "; review: " + verdict["reason"] +
                        ". Concrete counterexample: step=2 must return 1, "
                        "step=6 must return 3, step=15 must return 7. "
                        "Do not repeat the prior expression.")
        else:
            report["status"] = "FAIL"
    except Exception as exc:
        report["error"] = str(exc)
    finally:
        report["escalation_required"] = report["status"] not in ("PASS", "REVIEWER_CONTROLS_PASS")
        report["tokens_total"] = sum(
            (m.get("prompt_tokens") or 0) + (m.get("output_tokens") or 0)
            for m in report["metrics"].values())
        report["model_wall_s"] = round(sum(
            m.get("wall_s") or 0 for m in report["metrics"].values()), 3)
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps({"status": report["status"],
                          "report": str(output / "report.json")}))
    return 0 if report["status"] in ("PASS", "REVIEWER_CONTROLS_PASS") else 1

if __name__ == "__main__":
    sys.exit(main())
