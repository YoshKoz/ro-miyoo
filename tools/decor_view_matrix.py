#!/usr/bin/env python3
"""Capture named, disposable real-game checkpoints at all sixteen camera angles.

Input cases: [{"id":"landmark", "map":"prontera", "x":100,"y":100,
               "radius":20,"purpose":"..."}]. Outputs are private; never update goldens.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess


def validate(cases):
    if not isinstance(cases, list) or not cases:
        raise ValueError("nonempty case list required")
    seen = set()
    for c in cases:
        for key in ("id", "map"):
            if not isinstance(c.get(key), str) or not re.fullmatch(r"[a-zA-Z0-9_-]+", c[key]):
                raise ValueError("unsafe case/map name")
        if c["id"] in seen:
            raise ValueError("duplicate case")
        seen.add(c["id"])
        for key in ("x", "y", "radius"):
            if type(c.get(key)) is not int or not 0 <= c[key] <= (50 if key == "radius" else 4096):
                raise ValueError("invalid checkpoint coordinate/radius")
    return cases


def digest(path):
    with Path(path).open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    for key in ("host", "helper", "assets", "cases", "out"):
        ap.add_argument("--" + key, type=Path, required=True)
    a = ap.parse_args()
    cases = validate(json.loads(a.cases.read_text()))
    a.out = a.out.resolve(); a.assets = a.assets.resolve()
    a.host = a.host.resolve(); a.helper = a.helper.resolve()
    a.out.mkdir(mode=0o700)  # refuse reuse; keep failures and earlier evidence
    env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    rows = []

    def run(name, argv, cwd):
        row = {"id": name, "argv": list(map(str, argv)), "cwd": str(cwd),
               "start": datetime.datetime.now(datetime.timezone.utc).isoformat(),
               "environment": {k: env[k] for k in ("SDL_VIDEODRIVER", "SDL_AUDIODRIVER")}}
        try:
            p = subprocess.run(row["argv"], cwd=cwd, env=env, capture_output=True, timeout=45)
            row["exit"] = p.returncode
            (cwd / (name + ".stdout")).write_bytes(p.stdout)
            (cwd / (name + ".stderr")).write_bytes(p.stderr)
        except subprocess.TimeoutExpired as e:
            row["exit"] = None; row["timeout"] = True
            (cwd / (name + ".stdout")).write_bytes(e.stdout or b"")
            (cwd / (name + ".stderr")).write_bytes(e.stderr or b"")
        row["end"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        rows.append(row)
        (a.out / "executions.json").write_text(json.dumps(rows, indent=2))
        if row["exit"] != 0:
            raise RuntimeError("capture failed; original logs retained: " + name)

    (a.out / "inputs.json").write_text(json.dumps({"cases": cases,
        "host_sha256": digest(a.host), "helper_sha256": digest(a.helper),
        "font_sha256": digest(a.assets / "fonts/ro_font.ttf"),
        "maps": {c["map"]: digest(a.assets / "maps" / (c["map"] + ".rmap")) for c in cases}}, indent=2))
    for c in cases:
        root = a.out / c["id"]; root.mkdir()
        run("fixture", [a.helper, a.assets, c["map"], c["x"], c["y"], root / "seed.dat", c["radius"]], root)
        for yaw in range(16):
            case = root / str(yaw); case.mkdir()
            shutil.copyfile(root / "seed.dat", case / "disposable.dat")
            run("capture", [a.host, "--map", a.assets / "maps" / (c["map"] + ".rmap"),
                "--assets", a.assets, "--font", a.assets / "fonts/ro_font.ttf", "--slot", "0",
                "--shot", case / "frame.ppm", "--shot-ticks", "0", "--yaw", yaw,
                "--save-path", case / "disposable.dat", "--no-perf"], case)
            rows[-1]["frame_sha256"] = digest(case / "frame.ppm")
            (a.out / "executions.json").write_text(json.dumps(rows, indent=2))
    print(json.dumps({"cases": len(cases), "frames": len(cases) * 16, "status": "CAPTURED; visual review separate"}))


if __name__ == "__main__":
    main()
