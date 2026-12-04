#!/usr/bin/env python3
"""Acceptance gates for the content catalogue.

Static gates run everywhere and need no SDL: every catalogue entry existing in
this slice must have its files, every warp must land on a walkable cell of a
converted map, every NPC service must resolve, every spawn must name a known
monster. They also prove the route in and the route back from the start map.

The runtime gate is the real engine harness, `bash build.sh content`: it walks
every warp, checks the arrival cell, and does save/reload. Pass --run to include
it; without staged assets that harness exits 77 (NOT RUN), which is reported as
such instead of being counted as a pass.

    python3 tools/ro_accept.py                 # static gates only
    python3 tools/ro_accept.py --run           # static + content harness
    python3 tools/ro_accept.py --map prontera --run
    python3 tools/ro_accept.py --json

Exit codes: 0 all gates pass or are NOT RUN, 1 at least one FAIL, 2 bad input.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

from ro_catalog import (
    ROOT, CONV, CATALOG, START_MAP, load_catalog, validate,
    _graph, _reachable, _reverse,
)


def accept(doc: dict, conv: Path = CONV, root: Path = ROOT) -> dict:
    errors, warnings = validate(doc, conv, root)
    by_id = {e["id"]: e for e in doc.get("entries", [])}
    maps = sorted(e["id"].split(":", 1)[1] for e in by_id.values() if e["type"] == "map")

    per_map: dict[str, list[str]] = defaultdict(list)
    global_errors: list[str] = []
    for eid, msg in errors:
        parts = eid.split(":") if eid else []
        if len(parts) >= 2 and parts[0] in ("map", "warp", "spawn", "npc") and parts[1] in maps:
            per_map[parts[1]].append(msg)
        else:
            global_errors.append(msg)

    counts: dict[str, dict[str, int]] = {name: {"warps": 0, "npcs": 0, "spawns": 0} for name in maps}
    for e in by_id.values():
        parts = e["id"].split(":")
        if e["type"] in ("warp", "npc", "spawn") and len(parts) >= 2 and parts[1] in counts:
            counts[parts[1]][{"warp": "warps", "npc": "npcs", "spawn": "spawns"}[e["type"]]] += 1

    adj = _graph(doc.get("entries", []))
    start = doc.get("start_map", START_MAP)
    reach = _reachable(adj, start)
    back = _reachable(_reverse(adj), start)

    rows = []
    for name in maps:
        issues = per_map.get(name, [])
        rows.append({
            "map": name,
            "warps": counts[name]["warps"],
            "npcs": counts[name]["npcs"],
            "spawns": counts[name]["spawns"],
            "reachable": name in reach,
            "return_path": name in back,
            "issues": issues,
            "verdict": "PASS" if not issues else "FAIL",
        })
    return {
        "source": doc.get("source", {}),
        "start_map": start,
        "rows": rows,
        "global_errors": global_errors,
        "warnings": [msg for _eid, msg in warnings],
        "runtime": None,
    }


def run_content() -> tuple[str, str]:
    proc = subprocess.run(["bash", "build.sh", "content"], cwd=ROOT,
                          capture_output=True, text=True)
    if proc.returncode == 0:
        return "PASS", proc.stdout.strip()
    if proc.returncode == 77:
        return "NOT RUN", proc.stderr.strip()
    return "FAIL", (proc.stdout + proc.stderr).strip()


def print_result(res: dict) -> None:
    src = res["source"]
    print(f"ro-accept — source {src.get('kind')}: {src.get('label')}")
    print(f"start {res['start_map']}")
    print()
    print(f"{'map':<16}{'warps':>7}{'npcs':>6}{'spawns':>8}{'in':>5}{'back':>6}  static")
    for r in res["rows"]:
        print(f"{r['map']:<16}{r['warps']:>7}{r['npcs']:>6}{r['spawns']:>8}"
              f"{'yes' if r['reachable'] else 'NO':>5}{'yes' if r['return_path'] else 'NO':>6}"
              f"  {r['verdict']}")
    for r in res["rows"]:
        for issue in r["issues"]:
            print(f"  {r['map']}: {issue}")
    for msg in res["global_errors"]:
        print(f"  global: {msg}")
    for msg in res["warnings"]:
        print(f"  warning: {msg}")
    print()
    failed = len([r for r in res["rows"] if r["verdict"] == "FAIL"])
    print(f"static: {len(res['rows']) - failed}/{len(res['rows'])} maps pass, "
          f"{len(res['global_errors'])} global errors")
    rt = res.get("runtime")
    print(f"runtime (build.sh content): {rt['verdict'] if rt else 'NOT RUN (pass --run)'}")
    if rt and rt["verdict"] == "FAIL":
        print("  " + rt["detail"][-2000:].replace("\n", "\n  "))


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--catalog", default=str(CATALOG))
    ap.add_argument("--conv", default=str(CONV))
    ap.add_argument("--map", help="check only this map (still reports global errors)")
    ap.add_argument("--run", action="store_true", help="also run build.sh content")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args(argv)
    try:
        doc = load_catalog(Path(args.catalog))
    except Exception as e:  # CatalogError and OSError both mean unusable input
        print(f"ro_accept: {e}", file=sys.stderr)
        return 2

    res = accept(doc, Path(args.conv), ROOT)
    if args.map:
        res["rows"] = [r for r in res["rows"] if r["map"] == args.map]
        if not res["rows"]:
            print(f"ro_accept: no map {args.map!r} in the catalogue", file=sys.stderr)
            return 2
    if args.run:
        verdict, detail = run_content()
        res["runtime"] = {"verdict": verdict, "detail": detail}

    if args.json:
        print(json.dumps(res, indent=2, sort_keys=True))
    else:
        print_result(res)

    bad = any(r["verdict"] == "FAIL" for r in res["rows"])
    bad = bad or bool(res["global_errors"])
    bad = bad or bool(res["runtime"] and res["runtime"]["verdict"] == "FAIL")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
