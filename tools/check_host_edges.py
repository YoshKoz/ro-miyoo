#!/usr/bin/env python3
"""Independent gate for real-UI inventory/economy cases and cold reloads."""
import json
from pathlib import Path
import sys

from check_host_loop import must

SHARED = {
    "game returns success", "edge scenario completes", "edge save loads",
    "edge save matches final observed state",
}
EXPECTED = {
    "poor": (49, 0, 0, 14),
    "exact": (25, 0, 0, 14),
    "full": (1000, 0, 24, 14),
    "stack": (975, 0, 23, 44),
    "stack-cap": (1000, 999, 24, 14),
    "hold-buy": (950, 1, 1, 14),
    "cycles": (9500, 3, 1, 14),
    "cancel": (1000, 3, 1, 14),
}
CHECKS = {
    "poor": {"refused purchase is atomic", "cancel after refusal preserves inventory"},
    "full": {"refused purchase is atomic", "cancel after refusal preserves inventory"},
    "stack-cap": {"refused purchase is atomic", "cancel after refusal preserves inventory"},
    "exact": {
        "exact funds buy exactly one", "second purchase without funds refused",
        "selling last item empties slot exactly", "empty sell list creates no money",
        "shop closes after exact-funds case",
    },
    "stack": {
        "full inventory permits existing stack", "menu use reduces stack without deleting slot",
        "selling final stacked potion frees one slot", "shop closes after stack case",
    },
    "hold-buy": {
        "held A and repeat events buy only once", "closing held-input shop does not consume",
    },
    "cycles": {"twenty UI cycles balance exactly", "shop closes after twenty cycles"},
    "cancel": {
        "cancel never consumes an item", "menu pauses world",
        "held movement ignored while paused", "closing menu restores control without state change",
    },
}


def validate(root, rc, case, run):
    root = Path(root)
    must(case in EXPECTED)
    must(run == "normal" or run in {f"reload-{i}" for i in range(1, 6)})
    result = json.loads((root / f"{run}-result.json").read_text())
    must(type(result["schema"]) is int and result["schema"] == 1)
    must(result["environment"] == "synthetic-host")
    must(rc == 0 and result["status"] == "PASS")
    must(result["case"] == case and result["run"] == run)
    rows = result["checks"]
    names = [row["name"] for row in rows]
    must(len(names) == len(set(names)))
    must(all(type(row["passed"]) is bool and row["passed"] for row in rows))
    required = SHARED | ({"fixture loaded through game", "shop opens through input"} |
                         CHECKS[case] if run == "normal" else
                         {"cold reload restores pre-tick state"})
    must(set(names) == required, f"missing/unexpected edge checks: {required ^ set(names)}")
    trace = [json.loads(line) for line in (root / f"{run}-trace.jsonl").read_text().splitlines()]
    must(bool(trace), "missing edge observations")
    must(all(event["map"] == "store" for event in trace))
    final = trace[-1]
    must(final["event"] == ("complete" if run == "normal" else "reloaded"))
    must((final["gold"], final["potions"], final["slots"], final["hp"]) == EXPECTED[case])
    must(final["x"] == 336 and final["y"] == 336, "unexpected movement during UI scenario")
    print(f"PASS UI edge {case}/{run}: {len(rows)} checks")


if __name__ == "__main__":
    if len(sys.argv) != 5:
        sys.exit("usage: check_host_edges.py <directory> <rc> <case> <run>")
    try:
        validate(sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4])
    except (AssertionError, KeyError, ValueError, OSError, TypeError) as exc:
        sys.exit(f"FAIL edge evidence: {exc}")
