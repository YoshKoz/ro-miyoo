#!/usr/bin/env python3
"""Gate for the ENG-008 held-input probe: the reproducer must reproduce, the control must hold."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))

from check_host_loop import must

REQUIRED = (
    "game returns success",
    "held right walked into the town warp and changed map",
    "reproduced: a lost release keeps the player walking",
    "control: a real release stops the movement",
)


def validate(root, rc):
    root = Path(root)
    must(rc == 0, "hold probe exited {}".format(rc))
    result = json.loads((root / "input-hold-result.json").read_text())
    must(result["schema"] == 1 and type(result["schema"]) is int, "bad hold schema")
    must(result["case"] == "eng-008-hold", "bad hold case name")
    must(result["status"] == "PASS", "hold probe reported FAIL: {}".format(result))
    rows = result["checks"]
    names = [row["name"] for row in rows]
    must(len(names) == len(set(names)), "duplicate hold checks")
    must(all(type(row["passed"]) is bool and row["passed"] for row in rows), "a hold check failed")
    for required in REQUIRED:
        must(required in names, "missing hold check: {}".format(required))
    must(result["reproduced"] is True, "the lost-release reproducer did not reproduce")
    must(result["walked_px"] > 48.0, "walked only {} px after the map change".format(result["walked_px"]))
    must(result["moved_after_release_px"] == 0.0, "movement continued after a real release")
    trace = [json.loads(line) for line in (root / "input-hold-trace.jsonl").read_text().splitlines()]
    events = [row["event"] for row in trace]
    must(events == ["warped", "held-without-release", "released"],
         "unexpected hold trace: {}".format(events))
    must(all(row["map"] == "field" for row in trace), "the map change did not happen where expected")
    must(trace[1]["x"] > trace[0]["x"], "no movement between arrival and the lost release")
    must(trace[2]["x"] == trace[1]["x"], "movement continued after the release")


if __name__ == "__main__":
    validate(sys.argv[1], int(sys.argv[2]))
