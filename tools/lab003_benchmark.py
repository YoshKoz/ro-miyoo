#!/usr/bin/env python3
"""LAB-003: reproducible local C99 mutation benchmark (no repository writes).

Requires lab002b_view_gate.py in the same directory. C compilation and execution
use that module's Bubblewrap sandbox. Run only on a low-privilege development host.
"""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import re
import sys
import time

from lab002b_view_gate import ask, check_c, call_api, review, sandbox_run

# Fixed before any model is queried. The mutated snippets come from the REAL
# engine/view.h; model sees a function, specification and visible tests, but not
# the withheld C checks. All compilation happens in a disposable copy.
CASES = (
    {
        "id": "camera-pairs",
        "original": "return (step & (RO_VIEW_STEPS - 1)) >> 1;",
        "mutation": "return (step & (RO_VIEW_STEPS - 1)) >> 2;",
        "signature": "static inline int ro_view_dir8(int step)",
        "spec": "Map 16 camera steps into eight pairs: (0,1)->0, (2,3)->1, ... (14,15)->7; wrap signed steps with existing mask.",
        "visible": """#include "view.h"
int main(void) {
  if(ro_view_dir8(2)!=1) return 1;
  if(ro_view_dir8(15)!=7) return 2;
  return 0;
}""",
        "hidden": """#include "view.h"
int main(void) {
  for(int s=-64;s<64;s++) if(ro_view_dir8(s)!=((s&15)/2)) return 1;
  return 0;
}""",
    },
    {
        "id": "direction-wrap",
        "original": "return (ro_dir + ro_view_dir8(step)) & 7;",
        "mutation": "return (ro_dir - ro_view_dir8(step)) & 7;",
        "signature": "static inline int ro_view_ro_dir(int step, int ro_dir)",
        "spec": "Convert a sprite action direction by adding the camera's eight-way rotation, then wrap to 0..7. The angle step period is 16.",
        "visible": """#include "view.h"
int main(void) {
  if(ro_view_ro_dir(2,3)!=4) return 1;
  if(ro_view_ro_dir(14,3)!=2) return 2;
  return 0;
}""",
        "hidden": """#include "view.h"
int main(void) {
  for(int s=-32;s<32;s++) for(int d=0;d<8;d++)
    if(ro_view_ro_dir(s,d)!=((d+((s&15)>>1))&7)) return 1;
  return 0;
}""",
    },
    {
        "id": "inverse-rotation",
        "original": "ro_view_rot((RO_VIEW_STEPS - (step & (RO_VIEW_STEPS - 1))) & (RO_VIEW_STEPS - 1), x, y, ox, oy);",
        "mutation": "ro_view_rot(step, x, y, ox, oy);",
        "signature": "static inline void ro_view_unrot(int step, float x, float y, float *ox, float *oy)",
        "spec": "Undo ro_view_rot: a rotation followed by unrotation must reconstruct x,y for every camera step including negatives. Preserve existing function signature.",
        "visible": """#include "view.h"
#include <math.h>
int main(void) {
  float a,b,x,y;
  ro_view_rot(3,2.0f,-1.0f,&x,&y);
  ro_view_unrot(3,x,y,&a,&b);
  if(fabsf(a-2.0f)>0.0001f || fabsf(b+1.0f)>0.0001f) return 1;
  return 0;
}""",
        "hidden": """#include "view.h"
#include <math.h>
int main(void) {
  for(int s=-32;s<48;s++) {
    float a,b,x,y;
    ro_view_rot(s,2.25f,-3.75f,&x,&y);
    ro_view_unrot(s,x,y,&a,&b);
    if(fabsf(a-2.25f)>0.0001f || fabsf(b+3.75f)>0.0001f) return 1;
  }
  return 0;
}""",
    },
)

def save(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n")

def substitute_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError("Selected source line missing or duplicated; fail closed")
    return source.replace(old, new, 1)

def diff_of(old, new):
    return "".join(difflib.unified_diff(
        old.splitlines(True), new.splitlines(True),
        fromfile="a/engine/view.h", tofile="b/engine/view.h"))

def verify(directory, header, test):
    (directory / "view.h").write_text(header)
    return check_c(directory, test, 30)

def task(directory, source, case, opts, report):
    tag = case["id"]
    folder = directory / tag
    folder.mkdir()
    original_line = case["original"]
    broken = substitute_once(source, original_line, case["mutation"])
    reference = verify(folder, source, case["hidden"])
    baseline = verify(folder, broken, case["visible"])
    record = {
        "id": tag, "source_sha256": hashlib.sha256(source.encode()).hexdigest(),
        "reference_hidden": reference, "baseline": baseline, "attempts": [],
        "status": "BLOCKED",
    }
    report["cases"].append(record)
    if reference["status"] != "PASS" or baseline["status"] != "FAIL":
        record["error"] = "Valid reference or deliberately broken baseline not established"
        return
    feedback = ""
    for i in range(1, opts.attempts + 1):
        # Coder receives only small context and visible tests, never hidden checks.
        prompt = (
            "Repair this ONE buggy C99 statement from RO-Miyoo. "
            "Return JSON with one key 'replacement' containing ONLY the full "
            "replacement C statement, no markdown. Do not edit any other code.\n"
            "FUNCTION: " + case["signature"] + "\n"
            "SPECIFICATION: " + case["spec"] + "\n"
            "BUGGY STATEMENT: " + case["mutation"] + "\n"
            "VISIBLE TEST: " + case["visible"] + "\nFEEDBACK: " + feedback
        )
        result, usage = ask(opts.ollama, opts.coder, prompt,
                            opts.context, opts.timeout, thinking=True)
        proposal = result.get("replacement")
        attempt = {"number": i, "usage": usage, "replacement": proposal,
                   "status": "INVALID"}
        record["attempts"].append(attempt)
        if (not isinstance(proposal, str) or not 1 <= len(proposal) <= 250
                or "\n" in proposal or "{" in proposal or "}" in proposal
                or proposal.count(";") != 1 or not proposal.strip().endswith(";")
                or re.search(r"[^A-Za-z0-9_ ()&|^<>+*/%~!,.;=-]", proposal)):
            feedback = "Output must be exactly one valid C expression statement."
            continue
        proposed = proposal.strip()
        candidate = substitute_once(broken, case["mutation"], proposed)
        if proposed == case["mutation"] or candidate == broken:
            attempt["status"] = "NO_CHANGE"
            feedback = "Code unchanged; visible test fails. Change the defective operation."
            continue
        patch = diff_of(broken, candidate)
        (folder / f"attempt-{i}.diff").write_text(patch)
        visible = verify(folder, candidate, case["visible"])
        hidden = verify(folder, candidate, case["hidden"])
        verdict, review_usage = review(opts.ollama, opts.reviewer, case["spec"],
                                        patch, opts.context, opts.timeout,
                                        thinking=True)
        attempt.update({"status": "FAIL", "visible": visible, "hidden": hidden,
                        "review": verdict, "review_usage": review_usage})
        if visible["status"] == "PASS" and hidden["status"] == "PASS":
            attempt["status"] = "PASS" if verdict["approved"] else "REVIEW_DISAGREEMENT"
            record["status"] = attempt["status"]
            break
        feedback = ("Visible: " + visible["status"] + "; hidden: " +
                    hidden["status"] + ". Tests still fail. Reviewer findings: " +
                    "; ".join(verdict["findings"])[:500])
    else:
        record["status"] = "FAIL"

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--coder", default="qwen3.5:9b")
    p.add_argument("--reviewer", default="gemma4:e4b")
    p.add_argument("--ollama", default="http://127.0.0.1:11434")
    p.add_argument("--context", type=int, default=16384)
    p.add_argument("--timeout", type=int, default=600)
    p.add_argument("--attempts", type=int, default=2)
    a = p.parse_args()
    if a.attempts not in (1, 2, 3):
        p.error("attempts must be between 1 and 3")
    directory = a.output.expanduser().resolve()
    if directory.exists() and any(directory.iterdir()):
        p.error("Output directory must be empty")
    directory.mkdir(parents=True, exist_ok=True)
    report = {"lab": "LAB-003", "status": "BLOCKED", "started_at": time.time(),
              "coder": a.coder, "reviewer": a.reviewer, "cases": [],
              "premium_calls": 0}
    try:
        # Even a correct model must not be used without the sandbox preflight.
        import shutil
        if not shutil.which("bwrap") or not Path("/usr/bin/gcc").exists():
            raise ValueError("Bubblewrap and GCC are required")
        if a.coder == a.reviewer:
            raise ValueError("Coder and reviewer must be distinct models")
        installed = {m["name"] for m in call_api(
            a.ollama, "/api/tags", timeout=15)["models"]}
        if a.coder not in installed or a.reviewer not in installed:
            raise ValueError("Missing installed local Ollama model")
        source = (a.repo.expanduser().resolve() / "engine/view.h").read_text()
        pre = directory / "preflight"
        pre.mkdir()
        (pre / "view.h").write_text(source)
        report["sandbox_preflight"] = check_c(pre, CASES[0]["hidden"], 30)
        if report["sandbox_preflight"]["status"] != "PASS":
            raise ValueError("Sandbox / C99 preflight failed")
        for case in CASES:
            task(directory, source, case, a, report)
        states = [c["status"] for c in report["cases"]]
        report["status"] = ("PASS" if all(x == "PASS" for x in states)
                            else "REVIEW_DISAGREEMENT" if "REVIEW_DISAGREEMENT" in states
                            else "FAIL")
    except Exception as exc:
        report["error"] = str(exc)
    finally:
        report["elapsed_wall_s"] = round(time.time() - report["started_at"], 3)
        report["case_results"] = {c["id"]: c["status"] for c in report["cases"]}
        report["model_tokens"] = sum(
            (entry.get(k, {}).get("prompt_tokens") or 0) +
            (entry.get(k, {}).get("output_tokens") or 0)
            for c in report["cases"] for entry in c["attempts"]
            for k in ("usage", "review_usage"))
        report["escalation_required"] = report["status"] != "PASS"
        save(directory / "report.json", report)
        print(json.dumps({"status": report["status"],
                          "report": str(directory / "report.json"),
                          "case_results": report["case_results"]}))
    return 0 if report["status"] == "PASS" else 1

if __name__ == "__main__":
    sys.exit(main())
