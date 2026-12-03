from pathlib import Path
import sys
import subprocess

sys.path.insert(0, str(Path.home() / "ro-miyoo-shared/bin"))
import ro_local_ai_review_gate as gate

root = Path(__file__).parent
kind, label = sys.argv[1:3]
model = {"swift": gate.SWIFT, "qwen": "qwen3.5:9b", "gemma": gate.GEMMA}[kind]
task = (root / f"{label}-task.txt").read_text()
ctx = (root / f"{label}-context.txt").read_text()
if kind in {"swift", "qwen"}:
    prompt = gate.prompt_for(task, ctx, "program", "coder")
    budget, window = 4200, 8192
else:
    prompt = gate.applied_review_prompt(task + "\nGive a focused verdict in under 170 words.", ctx)
    budget, window = 850, 8192
assert model in gate.installed_models(0)
request = {"model": model, "prompt": prompt, "stream": True, "think": False, "keep_alive": 0,
    "options": {"num_ctx": window, "num_predict": budget, "temperature": 0, "draft_num_predict": 3 if kind == "swift" else 0}}
out = root / label
result = gate.generate(out, request, {"prompt_utf8_bytes": len(prompt.encode()),
                       "output_tokens": budget, "validation": "Ollama observed token counts"}, 120)
if kind == "gemma":
    verdict = gate.applied_verdict((out / "answer.txt").read_text()) if result["status"] == "COMPLETE" else "PARTIAL"
    gate.save_json(out / "verdict.json", {"verdict": verdict})
    sys.exit(0 if verdict == "APPROVE" else 2)
sys.exit(0 if result["status"] == "COMPLETE" else 2)
