import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path.home() / "ro-miyoo-shared/bin"))
import ro_local_ai_review_gate as gate

root = Path(__file__).parent.resolve()
id_ = sys.argv[1]
label = sys.argv[2] if len(sys.argv) > 2 else "gemma-direct"
out = root / f"LOC-{id_}"
repo = root / f"work-{id_}"
diff = subprocess.check_output(["git", "diff", "--binary", "HEAD"], cwd=repo, text=True)
if not diff.startswith("diff --git "):
    sys.exit("Missing applied diff")
(out / "applied.diff").write_text(diff)
task = (out / "task.md").read_text()
context = out / "read-only-context.txt"
if context.exists():
    task += "\n\nRead-only production context:\n" + context.read_text()
task += "\nKeep the review under 180 words, with priority on defects."
prompt = gate.applied_review_prompt(task, diff)
if len(prompt.encode()) > 26000:
    sys.exit("Review exceeds selected context, split or reduce the read-only excerpt")
request = {"model": gate.GEMMA, "prompt": prompt, "stream": True, "think": False,
           "keep_alive": 0, "options": {"num_ctx": 8192, "num_predict": 900,
                                       "temperature": 0.1, "draft_num_predict": 0}}
record = gate.generate(out / label, request, {"prompt_utf8_bytes": len(prompt.encode()),
                       "output_tokens": 900, "validation": "Ollama observed token counts"}, 120)
answer = (out / label / "answer.txt").read_text()
verdict = gate.applied_verdict(answer) if record["status"] == "COMPLETE" else "PARTIAL"
gate.save_json(out / label / "verdict.json", {"verdict": verdict})
sys.exit(0 if verdict == "APPROVE" else 2)
