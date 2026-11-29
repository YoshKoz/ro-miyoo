#!/usr/bin/env python3
"""LAB-004B: isolated local-agent ASan/UBSan benchmark on RO-Miyoo C source.

Needs lab002b_view_gate.py beside this script (for Ollama ask/review only).
Mutations are NEVER written to the source repository.
"""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
from lab002b_view_gate import ask, review, call_api

# Restrict generated text to simple C statements. Keep '-' explicitly in set.
SAFE_CHARS = frozenset("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_ ()&|^<>+*/%~!,.;=-" + chr(34) + chr(39))

CASES = (
    {
        "id": "gfx-clip-memory",
        "file": "engine/soft_gfx.c",
        "header": "engine/soft_gfx.h",
        "before": "if (x1 > d->w) x1 = d->w;",
        "mutant": "if (x1 > d->w) x1 = d->w + 1;",
        "spec": "clip_dst must never let a destination rectangle write beyond the actual width or height; rectangles partially off-screen must clip safely, not alter adjacent memory.",
        "visible": r"""
#include "soft_gfx.h"
#include <stdint.h>
int main(void) {
  uint16_t px[16]={0}; SgSurf s={px,4,4,4};
  sg_fill(&s,3,3,100,1,0x1234);
  return px[15]!=0x1234;
}""",
        "hidden": r"""
#include "soft_gfx.h"
#include <stdint.h>
#include <limits.h>
int main(void) {
  uint16_t px[16]={0}; SgSurf s={px,4,4,4};
  sg_fill(&s,3,3,INT_MAX,INT_MAX,0x1234);
  if(px[15]!=0x1234) return 1;
  for(int i=0;i<15;i++) if(px[i]) return 2;
  sg_fill(&s,-100,-100,100,100,0x2222);
  for(int i=0;i<15;i++) if(px[i]) return 3;
  if(px[15]!=0x1234) return 4;
  return 0;
}""",
    },
    {
        "id": "asset-short-buffer",
        "file": "engine/assets.c",
        "header": "engine/assets.h",
        "before": 'if (!b || len < 10 || memcmp(b, "RSPR", 4) != 0) return 0;',
        "mutant": 'if (!b || len < 8 || memcmp(b, "RSPR", 4) != 0) return 0;',
        "spec": "ro_rspr_parse must reject malformed, null and short input; never access byte offsets 8 and 9 unless at least 10 input bytes exist. On failure the output state remains empty.",
        "visible": r"""
#include "assets.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  uint8_t *p=malloc(8); RoSprMeta m; if(!p) return 10;
  memset(p,0,8); memcpy(p,"RSPR",4); p[4]=1; p[6]=1;
  int ok=ro_rspr_parse(p,8,&m); if(ok) ro_rspr_free(&m);
  free(p); return ok?1:0;
}""",
        "hidden": r"""
#include "assets.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  for(int n=0;n<10;n++){
    uint8_t *p=malloc((size_t)(n?n:1)); RoSprMeta m; if(!p)return 10;
    memset(p,0,(size_t)(n?n:1));
    if(n>=4) memcpy(p,"RSPR",4);
    if(n>=6) p[4]=1;
    if(n>=8) p[6]=1;
    int ok=ro_rspr_parse(p,n,&m);
    if(ok){ro_rspr_free(&m);free(p);return 1;}
    if(m.a || m.n_actions){free(p);return 2;}
    free(p);
  }
  return 0;
}""",
    },
    {
        "id": "asset-state-cleanup",
        "file": "engine/assets.c",
        "header": "engine/assets.h",
        "before": "memset(m, 0, sizeof *m);",
        "mutant": "m->n_actions = 0;",
        "spec": "ro_rspr_free must release owned allocations AND reset the entire RoSprMeta state so it is safe to call again. Preserve the existing cleanup behavior for all members.",
        "visible": r"""
#include "assets.h"
#include <stdint.h>
int main(void) {
  uint8_t b[14]={'R','S','P','R',1,0,1,0,1,0,0,0,0,0};
  RoSprMeta m; if(!ro_rspr_parse(b,14,&m)) return 3;
  ro_rspr_free(&m);
  ro_rspr_free(&m);
  return 0;
}""",
        "hidden": r"""
#include "assets.h"
#include <stdint.h>
int main(void) {
  uint8_t b[14]={'R','S','P','R',1,0,1,0,1,0,0,0,0,0};
  RoSprMeta m; if(!ro_rspr_parse(b,14,&m)) return 3;
  ro_rspr_free(&m);
  if(m.a || m.n_actions || m.atlas_w || m.atlas_h) return 4;
  ro_rspr_free(&m);
  if(m.a || m.n_actions || m.atlas_w || m.atlas_h) return 5;
  return 0;
}""",
    },
)

def run_isolated(directory, file, timeout=40):
    """Compile and execute exclusively in Bubblewrap; fail closed."""
    directory = directory.resolve()
    mounts = [
        "bwrap", "--unshare-user", "--unshare-pid", "--unshare-net",
        "--unshare-ipc", "--unshare-uts", "--die-with-parent",
        "--new-session", "--cap-drop", "ALL",
        "--ro-bind", "/usr", "/usr",
        "--ro-bind-try", "/lib", "/lib",
        "--ro-bind-try", "/lib64", "/lib64",
        "--ro-bind-try", "/bin", "/bin",
        "--ro-bind-try", "/etc/alternatives", "/etc/alternatives",
        "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp",
        "--bind", str(directory), "/work", "--chdir", "/work",
        "--clearenv", "--setenv", "PATH", "/usr/bin:/bin",
        "--setenv", "HOME", "/work",
        "--setenv", "ASAN_OPTIONS", "detect_leaks=0:halt_on_error=1",
        "--setenv", "UBSAN_OPTIONS", "halt_on_error=1:print_stacktrace=1",
        "--"
    ]
    gcc = ["/usr/bin/gcc", "-std=c99", "-O1", "-g",
           "-Wall", "-Wextra", "-Werror",
           "-fsanitize=address,undefined",
           "-fno-omit-frame-pointer", "-fno-sanitize-recover=all",
           "-I/work", "/work/test.c", "/work/source.c", "-lm",
           "-o", "/work/probe.bin"]
    try:
        comp = subprocess.run(mounts + gcc, capture_output=True,
                              text=True, timeout=timeout)
        if comp.returncode:
            return {"status": "BLOCKED", "stage": "compile",
                    "details": (comp.stdout + comp.stderr)[-4000:]}
        out = subprocess.run(mounts + ["/work/probe.bin"], capture_output=True,
                             text=True, timeout=timeout)
        log = (out.stdout + out.stderr)[-6000:]
        if "AddressSanitizer:DEADLYSIGNAL" in log and "ERROR: AddressSanitizer" not in log:
            return {"status": "BLOCKED", "stage": "asan-runtime",
                    "details": log}
        return {
            "status": "PASS" if out.returncode == 0 else "FAIL",
            "stage": "execute", "exit_code": out.returncode, "details": log,
            "sanitizer_reported": ("ERROR: AddressSanitizer" in log or
                                   "runtime error:" in log),
        }
    except subprocess.TimeoutExpired as e:
        return {"status": "BLOCKED", "stage": "timeout", "details": str(e)}

def substitute(src, old, new):
    if src.count(old) != 1:
        raise ValueError("Source drift: selected statement must appear exactly once")
    return src.replace(old, new, 1)

def write_probe(folder, source, header_filename, header_content, test):
    """Use the REAL header filename; header_content is file text, not a path."""
    (folder / "source.c").write_text(source)
    (folder / Path(header_filename).name).write_text(header_content)
    (folder / "test.c").write_text(test)

def one_case(parent, case, opts, report):
    name = case["id"]
    folder = parent / name
    folder.mkdir()
    original = (opts.repo / case["file"]).read_text()
    header = (opts.repo / case["header"]).read_text()
    mutant = substitute(original, case["before"], case["mutant"])
    record = {"id": name, "file": case["file"],
              "source_sha256": hashlib.sha256(original.encode()).hexdigest(),
              "attempts": [], "status": "BLOCKED"}
    report["cases"].append(record)
    reference_dir = folder / "reference"
    mutated_dir = folder / "mutant"
    reference_dir.mkdir()
    mutated_dir.mkdir()
    write_probe(reference_dir, original, case["header"], header, case["hidden"])
    write_probe(mutated_dir, mutant, case["header"], header, case["visible"])
    record["reference"] = run_isolated(reference_dir, case["file"])
    record["baseline"] = run_isolated(mutated_dir, case["file"])
    if record["reference"]["status"] != "PASS":
        record["error"] = "Valid reference / sanitizer environment not established"
        return
    if record["baseline"]["status"] != "FAIL":
        record["error"] = "Deliberate mutation not detected by baseline; no model scored"
        return
    # Give the model the actual mutated function context without showing the
    # ground-truth repair or the withheld tests.
    loc = mutant.index(case["mutant"])
    lines_before = mutant[:loc].splitlines()
    lines_after = mutant[loc + len(case["mutant"]):].splitlines()
    source_context = "\n".join(lines_before[-9:] + [case["mutant"]] + lines_after[:9])
    feedback = ""
    cached = (opts.replay_cases.get(name) if opts.replay_cases else None)
    if cached:
        if cached.get("source_sha256") != record["source_sha256"]:
            record["error"] = "Source differs from recorded run; replay not valid"
            return
        record["replayed"] = True
    for i in range(1, 2 if cached else opts.attempts + 1):
        # The model sees only the mutated statement and visible tests, not the
        # original statement or hidden tests; synthetic state is not persisted.
        prompt = (
            "You are repairing ONE C99 statement in the RO-Miyoo codebase. "
            "Return JSON with key 'replacement' (a single complete C statement). "
            "Do not touch other lines.\nFILE: " + case["file"] +
            "\nSPECIFICATION: " + case["spec"] +
            "\nSOURCE CONTEXT (mutated):\n" + source_context +
            "\nBUGGY STATEMENT: " + case["mutant"] +
            "\nVISIBLE TEST: " + case["visible"] +
            "\nPREVIOUS FEEDBACK: " + feedback
        )
        if cached:
            previous = next((v for v in cached.get("attempts", [])
                             if isinstance(v.get("replacement"), str)), None)
            if not previous:
                raise ValueError("No previous coder candidate available for replay: " + name)
            answer = {"replacement": previous["replacement"]}
            usage = previous.get("coder_usage", {})
        else:
            answer, usage = ask(opts.ollama, opts.coder, prompt, opts.context,
                                opts.timeout, thinking=True, num_predict=opts.coder_tokens)
        proposed = answer.get("replacement")
        attempt = {"number": i, "replacement": proposed,
                   "coder_usage": usage, "status": "INVALID"}
        record["attempts"].append(attempt)
        if (not isinstance(proposed, str) or not 1 <= len(proposed) <= 300 or
                "\n" in proposed or "{" in proposed or "}" in proposed or proposed.count(";") != 1 or
                not proposed.strip().endswith(";") or
                any(ch not in SAFE_CHARS for ch in proposed)):
            feedback = "Output must be exactly one valid C statement."
            continue
        proposed = proposed.strip()
        if proposed == case["mutant"]:
            attempt["status"] = "NO_CHANGE"
            feedback = "Unchanged; repair the defect."
            continue
        candidate = substitute(mutant, case["mutant"], proposed)
        delta = "".join(difflib.unified_diff(
            mutant.splitlines(True), candidate.splitlines(True),
            fromfile="a/" + case["file"], tofile="b/" + case["file"]))
        (folder / f"attempt-{i}.diff").write_text(delta)
        trial = folder / f"attempt-{i}"
        trial.mkdir()
        write_probe(trial, candidate, case["header"], header, case["visible"])
        visible = run_isolated(trial, case["file"])
        write_probe(trial, candidate, case["header"], header, case["hidden"])
        hidden = run_isolated(trial, case["file"])
        verdict, review_usage = review(opts.ollama, opts.reviewer,
                                        case["spec"], delta, opts.context,
                                        opts.timeout, thinking=True)
        attempt.update({"visible": visible, "hidden": hidden,
                        "review": verdict, "review_usage": review_usage})
        if visible["status"] == "PASS" and hidden["status"] == "PASS":
            attempt["status"] = "PASS" if verdict["approved"] else "REVIEW_DISAGREEMENT"
            record["status"] = attempt["status"]
            break
        if visible["status"] == "BLOCKED" or hidden["status"] == "BLOCKED":
            attempt["status"] = "BLOCKED"
            record["status"] = "BLOCKED"
            break
        attempt["status"] = "FAIL"
        feedback = ("Visible: " + visible["status"] + "; hidden: " +
                    hidden["status"] + "; reviewer: " +
                    "; ".join(verdict["findings"])[:350])
    else:
        record["status"] = "FAIL"

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--ollama", default="http://127.0.0.1:11434")
    p.add_argument("--coder", default="qwen3.5:9b")
    p.add_argument("--reviewer", default="gemma4:e4b")
    p.add_argument("--context", type=int, default=16384)
    p.add_argument("--coder-tokens", type=int, default=10000,
                   help="Maximum output tokens including hidden thinking for each Qwen repair")
    p.add_argument("--timeout", type=int, default=600)
    p.add_argument("--attempts", type=int, default=2)
    p.add_argument("--replay-report", type=Path,
                   help="Revalidate prior model proposals against C tests and reviewer without recoding")
    a = p.parse_args()
    a.repo = a.repo.expanduser().resolve()
    a.replay_cases = None
    if a.replay_report:
        # Prior versions wrote a literal backslash-n suffix; raw_decode handles both.
        previous, _ = json.JSONDecoder().raw_decode(a.replay_report.expanduser().read_text())
        if previous.get("lab") != "LAB-004B" or previous.get("coder") != a.coder:
            p.error("Replay report must originate from LAB-004B and the same coder")
        a.replay_cases = {c["id"]: c for c in previous["cases"]}
    if a.attempts < 1 or a.attempts > 3:
        p.error("--attempts must be between 1 and 3")
    if not 1024 <= a.coder_tokens <= 16384:
        p.error("--coder-tokens must be in [1024, 16384]")
    directory = a.output.expanduser().resolve()
    if directory.exists() and any(directory.iterdir()):
        p.error("Output must be empty")
    directory.mkdir(parents=True, exist_ok=True)
    report = {"lab": "LAB-004B", "status": "BLOCKED",
              "started_at": time.time(), "premium_calls": 0,
              "coder": a.coder, "reviewer": a.reviewer,
              "coder_token_limit": a.coder_tokens, "cases": [],
              "replay_report": str(a.replay_report) if a.replay_report else None}
    try:
        if not shutil.which("bwrap") or not Path("/usr/bin/gcc").exists():
            raise ValueError("Bubblewrap and GCC mandatory; no unsafe fallback")
        if a.coder == a.reviewer:
            raise ValueError("Coder and reviewer must be different models")
        installed = {m["name"] for m in call_api(
            a.ollama, "/api/tags", timeout=15)["models"]}
        if a.coder not in installed or a.reviewer not in installed:
            raise ValueError("Coder or reviewer not installed in Ollama")
        for case in CASES:
            one_case(directory, case, a, report)
            if report["cases"][-1]["status"] == "BLOCKED":
                break
        states = [c["status"] for c in report["cases"]]
        if len(states) == len(CASES):
            report["status"] = ("PASS" if all(x == "PASS" for x in states)
                                else "REVIEW_DISAGREEMENT" if "REVIEW_DISAGREEMENT" in states
                                else "FAIL")
    except Exception as e:
        report["error"] = str(e)
    finally:
        report["elapsed_wall_s"] = round(time.time() - report["started_at"], 3)
        report["case_results"] = {c["id"]: c["status"] for c in report["cases"]}
        report["escalation_required"] = report["status"] != "PASS"
        (directory / "report.json").write_text(
            json.dumps(report, indent=2, ensure_ascii=False) + "\n")
        print(json.dumps({"status": report["status"],
                          "report": str(directory / "report.json"),
                          "case_results": report["case_results"]}))
    return 0 if report["status"] == "PASS" else 1

if __name__ == "__main__":
    sys.exit(main())
