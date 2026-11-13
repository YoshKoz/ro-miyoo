#!/usr/bin/env python3
"""Fail closed: validate driver status, required checkpoints and observed route."""
import json
from pathlib import Path
import sys

REQUIRED = {
    "initial synthetic save loaded",
    "walked town to field warp",
    "real combat awards EXP and defeats creature",
    "combat creates guaranteed fixture drop",
    "walking collects drop exactly once",
    "field return preserves loot and progress",
    "walked into fixture store",
    "B opens shop through game input",
    "two UI purchases debit exactly 100",
    "closing shop does not drink potion",
    "walked home with purchases",
    "potion tested while injured",
    "B heals and consumes exactly one potion",
    "walked back to store",
    "B reopens shop through game input",
    "UI sale returns exactly 25 and retains loot",
    "shop closes after sale",
    "six actual warps complete the economic route",
    "first game invocation returns success",
    "scenario reached final save checkpoint",
    "result save exists and loads",
    "saved map player and tick match final game state",
}


def must(condition, message="invalid host evidence"):
    # Unlike Python's assert, this gate remains active under python -O.
    if not condition:
        raise AssertionError(message)


def validate(root, rc, fault):
    root = Path(root)
    reload = fault == "verify-reload"
    result = json.loads((root / ("reload-result.json" if reload else "result.json")).read_text())
    rows = result["checks"]
    names = [row["name"] for row in rows]
    must(type(result["schema"]) is int and result["schema"] == 1 and
         result["environment"] == "synthetic-host")
    must(len(names) == len(set(names)), "duplicate checks")
    must(all(type(row["passed"]) is bool for row in rows))
    good = result["status"] == "PASS" and all(row["passed"] for row in rows)
    if reload:
        must(rc == 0 and good)
        must(set(names) == {
            "cold reload source is the completed route",
            "actual game relaunch restores state",
            "cold process reload completes",
        })
        trace = [json.loads(line) for line in (root / "reload-trace.jsonl").read_text().splitlines()]
        must(bool(trace), "missing cold-reload observations")
        must(trace[-1]["event"] == "reloaded" and trace[-1]["map"] == "town")
        final = trace[-1]
        must((final["gold"], final["potions"], final["loot"], final["exp"],
              final["hp"], final["kills"]) == (925, 0, 1, 2, 44, 1),
             "cold-reload observation contradicts expected final state")
        print("PASS cold process reload: separate executable invocation restores saved state")
        return
    if fault != "none":
        expected_failure = {
            "missing-warp": "bounded scenario completed",
            "missing-npc": "walked into fixture store",
            "skip-buy": "two UI purchases debit exactly 100",
            "missing-save": "result save exists and loads",
        }[fault]
        must(rc == 1 and result["status"] == "FAIL" and any(
            not row["passed"] for row in rows
        ), f"negative case did not fail through a real assertion: {fault}, rc={rc}")
        must(any(row["name"] == expected_failure and not row["passed"] for row in rows),
            f"{fault} failed for the wrong reason"
        )
        print(f"PASS negative {fault}: failure detected, no false-green verdict")
        return
    must(rc == 0 and good, f"scenario failed, rc={rc}; see {root / 'run.log'}")
    must(set(names) == REQUIRED, f"missing/unexpected checkpoints: {REQUIRED ^ set(names)}")
    trace = [json.loads(line) for line in (root / "trace.jsonl").read_text().splitlines()]
    must(bool(trace), "missing route observations")
    maps = []
    for event in trace:
        if not maps or maps[-1] != event["map"]:
            maps.append(event["map"])
    must(maps == ["town", "field", "town", "store", "town", "store", "town"], maps)
    must(trace[-1]["event"] == "checkpoint")
    must(trace[-1]["gold"] == 925 and trace[-1]["potions"] == 0)
    must(trace[-1]["loot"] == 1 and trace[-1]["exp"] == 2)
    must(trace[-1]["hp"] == 44 and trace[-1]["kills"] == 1)
    print(f"PASS continuous host loop: {len(rows)} checks; six warps, combat, loot, UI economy, save")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("usage: check_host_loop.py <case-directory> <exit-code> <fault>")
    try:
        validate(sys.argv[1], int(sys.argv[2]), sys.argv[3])
    except (AssertionError, KeyError, ValueError, OSError, TypeError) as exc:
        sys.exit(f"FAIL host evidence: {exc}")
