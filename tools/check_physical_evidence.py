#!/usr/bin/env python3
"""Check structural completeness, NOT truth or gameplay correctness."""
import json
import re
import sys
from pathlib import Path


def check(path):
    errors = []
    root = path.resolve().parent
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise ValueError("result must be an object")
    build = data.get("build", {})
    if not isinstance(build, dict):
        build = {}
    for key, length in (("commit", 40), ("binary_sha256", 64)):
        if not re.fullmatch(r"[0-9a-fA-F]{" + str(length) + "}", str(build.get(key, ""))):
            errors.append(f"build.{key}: real hash required")
    for key in ("tester", "device", "cpu_policy", "volume"):
        if not isinstance(data.get(key), str) or not data[key].strip():
            errors.append(f"{key}: required")
    checks = data.get("checks")
    if not isinstance(checks, list):
        raise ValueError("checks must be a list")
    expected = {f"P{i:02}" for i in range(1, 7)}
    seen = set()
    for row in checks:
        if not isinstance(row, dict):
            errors.append("check must be an object")
            continue
        cid = str(row.get("id", ""))
        if cid not in expected or cid in seen:
            errors.append(f"{cid}: unknown or duplicate ID")
        seen.add(cid)
        if row.get("status") not in ("PASS", "FAIL"):
            errors.append(f"{cid}: not executed (OPEN/BLOCKED or invalid status)")
        if row.get("physical_confirmed") is not True:
            errors.append(f"{cid}: physical confirmation missing")
        for key in ("session", "observation"):
            if not isinstance(row.get(key), str) or not row[key].strip():
                errors.append(f"{cid}: {key} required")
        start, end = row.get("start_s"), row.get("end_s")
        valid_times = all(type(v) in (int, float) and 0 <= v < float("inf")
                          for v in (start, end))
        if not valid_times or end <= start:
            errors.append(f"{cid}: valid elapsed start/end required")
        elif cid == "P03" and end - start < 120:
            errors.append("P03: at least 120 s combat required")
        evidence = row.get("evidence")
        if not isinstance(evidence, list) or not evidence:
            errors.append(f"{cid}: evidence files required")
            continue
        for name in evidence:
            if not isinstance(name, str) or not name:
                errors.append(f"{cid}: invalid evidence path")
                continue
            file = (root / name).resolve()
            if root not in file.parents or not file.is_file() or file.stat().st_size == 0:
                errors.append(f"{cid}: missing/empty or outside dossier: {name}")
    for cid in sorted(expected - seen):
        errors.append(f"{cid}: missing")
    return errors, sum(isinstance(r, dict) and r.get("status") == "FAIL" for r in checks)


def main():
    if len(sys.argv) != 2:
        print("usage: check_physical_evidence.py path/to/result.json")
        return 1
    try:
        errors, failures = check(Path(sys.argv[1]))
    except (OSError, ValueError, TypeError) as exc:
        print(f"INCOMPLETE: {exc}")
        return 1
    for error in errors:
        print(f"INCOMPLETE: {error}")
    if errors:
        return 1
    print(f"Dossier structurally complete; {failures} failed check(s).")
    print("Human content review required. This is NOT a gameplay PASS.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
