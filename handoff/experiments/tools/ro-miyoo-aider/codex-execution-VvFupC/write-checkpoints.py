import json
from pathlib import Path
import re
import sys

root = Path(__file__).parent
base = "a65dafc20e09976096d392a17bb382174f067c96"
issues = [None, 165, 166, 161, 166, 161, 165, 163]
primary = {
    "01": ["python"], "02": ["arm", "targeted"], "03": ["python", "generated-populated-write", "generated-populated-read"],
    "04": ["audit", "contract", "verify-extraction"], "05": ["targeted", "arm-compile", "arm"], "06": ["python"],
    "07": ["arm"], "08": ["python", "fixture", "targeted", "arm", "qemu-compile", "qemu-npcvm"],
}
expected_failures = {
    "01": ["baseline"], "02": ["original-with-hook"], "03": ["baseline"],
    "05": ["baseline"], "08": ["baseline-compiler", "baseline-runtime"],
}
rows = (root / "LOC-final/delivery-paths.log").read_text().splitlines()
for idx, row in enumerate(rows):
    loc, commit, delivery, *paths = row.split()
    number = loc[-2:]
    directory = root / loc
    modeldir = directory / ("gemma" if number in {"01", "02"} else "gemma-direct")
    model_record = modeldir / ("manifest.json" if number in {"01", "02"} else "verdict.json")
    verdict = json.loads(model_record.read_text())["verdict"]
    if verdict != "APPROVE":
        sys.exit(f"{loc}: review {verdict}")
    checks = {}
    for label in ["host", "hostcheck"] + primary[number]:
        log = directory / f"{label}.log"
        content = log.read_text()
        exits = re.findall(r"^exit=(\d+)$", content, re.M)
        if exits and exits[-1] != "0":
            sys.exit(f"{loc}: {label} failed")
        if not exits and not (number == "01" and label == "python" and re.search(r"^OK$", content, re.M)) and not (
            number == "02" and label == "targeted" and "441/441 checks passed" in content
        ):
            sys.exit(f"{loc}: no result from {label}")
        checks[label] = {"status": "PASS", "log": log.name}
    for label in expected_failures.get(number, ()):
        checks[label] = {"status": "FAIL", "expected": True, "log": f"{label}.log"}
    if number not in {"02", "05", "07", "08"}:
        checks["qemu"] = {"status": "NOT_RUN", "reason": "Python/tooling or audit scope"}
    checks["miyoo"] = {"status": "NOT_RUN"}
    checkpoint = {
        "id": loc, "status": "DONE", "owner": "Codex/G14", "issue": issues[idx],
        "base": base, "commit": commit, "delivery_commit": delivery, "paths": paths,
        "asset_set": "LOC-04 local client BGM + original mp3nametable + pinned catalog" if number == "04" else "N/A",
        "review": {"model": "gemma4:e4b", "verdict": verdict, "evidence": str(model_record.relative_to(directory))},
        "checks": checks,
    }
    tmp = directory / "checkpoint.tmp"
    tmp.write_text(json.dumps(checkpoint, indent=2) + "\n")
    tmp.replace(directory / "checkpoint.json")
