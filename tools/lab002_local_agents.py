#!/usr/bin/env python3
"""LAB-002: local Ollama coder/reviewer smoke test. Never changes the repository."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time
from urllib.request import Request, urlopen

ORIGINAL = '"""LAB-002 fixture."""\n\ndef clamp_hp(hp, maximum):\n    return min(hp, maximum)\n'
TEST = """import unittest
from fixture import clamp_hp

class FixtureTest(unittest.TestCase):
    def test_normal(self): self.assertEqual(clamp_hp(50, 100), 50)
    def test_maximum(self): self.assertEqual(clamp_hp(150, 100), 100)
    def test_negative(self): self.assertEqual(clamp_hp(-4, 100), 0)
    def test_zero(self): self.assertEqual(clamp_hp(5, 0), 0)
"""

def api(root, endpoint, data=None, timeout=600):
    payload = None if data is None else json.dumps(data).encode()
    request = Request(root.rstrip("/") + endpoint, data=payload,
                      headers={"Content-Type": "application/json"})
    with urlopen(request, timeout=timeout) as response:
        return json.load(response)

def model_call(root, model, prompt, context, timeout):
    started = time.monotonic()
    reply = api(root, "/api/chat", {
        "model": model, "stream": False, "format": "json", "think": False, "keep_alive": "0",
        "options": {"temperature": 0, "num_ctx": context, "num_predict": 3000},
        "messages": [
            {"role": "system", "content": "Return one JSON object only, without markdown."},
            {"role": "user", "content": prompt},
        ],
    }, timeout)
    message = reply.get("message") or {}
    content = message.get("content") or ""
    if not content.strip():
        raise ValueError(f"{model} returned empty content: done_reason={reply.get('done_reason')!r}, thinking_chars={len(message.get('thinking') or '')}, eval_count={reply.get('eval_count')!r}")
    try:
        result = json.loads(content)
    except json.JSONDecodeError as exc:
        raise ValueError(f"{model} returned non-JSON content: {content[:240]!r}") from exc
    metrics = {k: reply.get(k) for k in (
        "prompt_eval_count", "eval_count", "total_duration", "load_duration",
        "prompt_eval_duration", "eval_duration")}
    metrics["wall_seconds"] = round(time.monotonic() - started, 3)
    return result, metrics

def tests(where):
    result = subprocess.run([sys.executable, "-m", "unittest", "discover", "-v"],
                            cwd=where, capture_output=True, text=True, timeout=30)
    return {"status": "PASS" if result.returncode == 0 else "FAIL",
            "output": (result.stdout + result.stderr)[-12000:]}

def save(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True)
    parser.add_argument("--coder", default="qwen3.5:9b")
    parser.add_argument("--reviewer", default="gemma4:e4b")
    parser.add_argument("--context", type=int, default=8192)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--ollama", default="http://127.0.0.1:11434")
    args = parser.parse_args()
    if args.context < 2048 or args.timeout < 30:
        parser.error("Context or timeout too small")
    output = Path(args.output).expanduser().resolve()
    if output.exists() and any(output.iterdir()):
        parser.error("Output directory must be empty")
    output.mkdir(parents=True, exist_ok=True)
    (output / "fixture.py").write_text(ORIGINAL)
    (output / "test_fixture.py").write_text(TEST)
    report = {"lab": "LAB-002", "status": "NOT_RUN",
              "coder": args.coder, "reviewer": args.reviewer,
              "checks": {}, "metrics": {}, "escalation_required": False}
    try:
        if args.coder == args.reviewer:
            raise ValueError("Coder and reviewer must be different local models")
        installed = {m["name"] for m in api(args.ollama, "/api/tags", timeout=15)["models"]}
        for model in (args.coder, args.reviewer):
            if model not in installed:
                raise ValueError("Local model not installed: " + model)
        report["checks"]["baseline"] = tests(output)
        if report["checks"]["baseline"]["status"] != "FAIL":
            raise ValueError("Deliberately broken baseline must FAIL")
        prompt = ("Fix clamp_hp for integer inputs: clamp to [0, maximum], maximum>=0. "
                  "Return JSON {'source': full replacement source of fixture.py}. "
                  "Do not modify tests or use external dependencies.\nSOURCE:\n" +
                  ORIGINAL + "\nTESTS:\n" + TEST)
        answer, report["metrics"]["coder"] = model_call(
            args.ollama, args.coder, prompt, args.context, args.timeout)
        source = answer.get("source")
        if not isinstance(source, str) or not 0 < len(source) <= 12000:
            raise ValueError("Coder returned invalid source")
        compile(source, "fixture.py", "exec")
        if "def clamp_hp(" not in source:
            raise ValueError("Required function missing")
        diff = "".join(difflib.unified_diff(
            ORIGINAL.splitlines(True), source.splitlines(True),
            fromfile="a/fixture.py", tofile="b/fixture.py"))
        (output / "coder.diff").write_text(diff)
        (output / "fixture.py").write_text(source)
        report["checks"]["candidate"] = tests(output)
        prompt = ("Independently review this code change. clamp_hp must clamp integer hp "
                  "to [0, maximum] inclusive. Return JSON with keys approved (boolean), "
                  "findings (list of strings), reason (string). Be skeptical.\nDIFF:\n" +
                  diff + "\nFINAL SOURCE:\n" + source + "\nTEST OUTPUT:\n" +
                  report["checks"]["candidate"]["output"])
        review, report["metrics"]["reviewer"] = model_call(
            args.ollama, args.reviewer, prompt, args.context, args.timeout)
        if (not isinstance(review.get("approved"), bool) or
                not isinstance(review.get("findings"), list) or
                not isinstance(review.get("reason"), str)):
            raise ValueError("Reviewer returned invalid structured verdict")
        save(output / "review.json", review)
        report["checks"]["review_approved"] = review["approved"]
        report["checks"]["source_sha256"] = hashlib.sha256(source.encode()).hexdigest()
        report["status"] = ("PASS" if diff and review["approved"] and
                            report["checks"]["candidate"]["status"] == "PASS"
                            else "FAIL")
    except Exception as exc:
        report["error"] = str(exc)
        report["status"] = ("FAIL" if "candidate" in report["checks"] else "BLOCKED")
    finally:
        report["escalation_required"] = report["status"] != "PASS"
        report["prompt_tokens"] = sum(x.get("prompt_eval_count") or 0
                                      for x in report["metrics"].values())
        report["generated_tokens"] = sum(x.get("eval_count") or 0
                                         for x in report["metrics"].values())
        report["model_wall_seconds"] = round(sum(x.get("wall_seconds") or 0
                                          for x in report["metrics"].values()), 3)
        save(output / "report.json", report)
        if report["escalation_required"]:
            (output / "escalation.txt").write_text(
                "Manual review required. Do not automatically invoke a paid AI.\n")
        print(json.dumps({"status": report["status"], "report": str(output / "report.json"),
                          "escalation_required": report["escalation_required"]}))
    return 0 if report["status"] == "PASS" else 1

if __name__ == "__main__":
    raise SystemExit(main())
