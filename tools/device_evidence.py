"""Fail-closed validators shared by the runner and its host fault-injection tests."""
import json
import math
import re


PERF_LINE = re.compile(r"perf t=(\d+)s fps=([0-9.]+) worst_frame=(\d+)ms VmRSS=(\d+) kB "
                       r"VmHWM=(\d+) kB MemAvailable=(-?\d+) kB mons=(\d+)"
                       r"(?: map=([a-z0-9_]+) yaw=(\d+))?")
WARP_SOAK_MAPS = ("prontera", "prt_in")


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def game_log(text, run_id):
    require("\0" not in text, "NUL in log (do not repair corrupt evidence)")
    require(text.splitlines()[0:1] == [f"run: {run_id}"], "missing/stale run marker")
    exits = re.findall(r"^exit code: (\d+)$", text, re.M)
    require(exits == ["0"], "missing, duplicate or unsuccessful game exit")
    require(not re.search(r"Segmentation|AddressSanitizer|runtime error:|no valid save|not loadable", text),
            "crash, sanitizer failure or fixture silently rejected")


def yaw_log(text, run_id, active_seconds=60, expected_map=None, expected_yaw=None):
    game_log(text, run_id)
    require("no ground mesh" not in text, "placeholder ground is not real-content camera acceptance")
    perf = []
    samples = {}
    profiles = {}
    for line in text.splitlines():
        if line.startswith("perf "):
            m = PERF_LINE.fullmatch(line)
            require(m is not None, "malformed perf sample")
            t, fps, worst, rss, hwm, available, mons = map(float, m.groups()[:7])
            require(expected_map is None or m.group(8) == expected_map, "wrong/missing runtime map")
            require(expected_yaw is None or m.group(9) == str(expected_yaw), "wrong/missing runtime yaw")
            require(all(math.isfinite(v) for v in (t, fps, worst, rss, hwm)), "nonfinite sample")
            require(0 < rss <= hwm < 49152, "invalid RSS/HWM or >=48 MiB")
            perf.append((int(t), fps))
            samples[int(t)] = {"t_s": int(t), "fps": fps, "worst_frame_ms": worst,
                               "VmRSS_kB": rss, "VmHWM_kB": hwm}
        if line.startswith("prof "):
            t = re.match(r"prof t=(\d+)s ", line)
            cells = re.search(r" cells/frame=([0-9.]+)(?: |$)", line)
            submits = re.search(r" ground_submits/frame=([0-9.]+)(?: |$)", line)
            require(t is not None and cells is not None and submits is not None, "missing render counters")
            stamp = int(t.group(1))
            require(stamp not in profiles, "duplicate profile time")
            require(float(submits.group(1)) > 0, "zero ground submissions: no render acceptance")
            require(float(cells.group(1)) > 0 or expected_yaw == 0,
                    "zero direct ground cells in turned view")
            for key in ("draw", "ground", "copy", "present", "busy_max"):
                metric = re.search(rf"\b{key}=([0-9.]+)", line)
                require(metric is not None, f"missing {key}")
                value = float(metric.group(1))
                require(math.isfinite(value) and value >= 0, f"invalid {key}")
            metrics = {"cells_per_frame": float(cells.group(1)),
                       "ground_submits_per_frame": float(submits.group(1))}
            for key in ("draw", "ground", "copy", "present", "busy_max"):
                metrics[key + "_ms"] = float(re.search(rf"\b{key}=([0-9.]+)", line).group(1))
            profiles[stamp] = metrics
    times = [v[0] for v in perf]
    require(len(times) >= 7 and times[0] <= 11, "missing warm-up/start windows")
    require(all(9 <= b - a <= 11 for a, b in zip(times, times[1:])),
            "out-of-order, repeated or gapped samples")
    require(set(times) == set(profiles), "perf/profile windows do not match")
    require(times[-1] - times[0] >= active_seconds, "active duration too short")
    active = [fps for t, fps in perf if t > times[0]]
    require(all(30 <= fps <= 1000 for fps in active), "active fps outside target")
    return {"windows": len(active), "min_fps": min(active), "perf_times": times,
            "samples": [{**samples[t], **profiles[t], "warmup": t == times[0]} for t in times],
            "active_seconds": times[-1] - times[0]}


def driver_rows(text, commands, rc, pid=None):
    require(rc == 0, "driver command failed")
    lines = text.splitlines()
    require(len(lines) == len(commands), "driver reply count differs from commands")
    rows = []
    for command, line in zip(commands, lines):
        def unique_object(pairs):
            result = {}
            for key, value in pairs:
                require(key not in result, "duplicate JSON key")
                result[key] = value
            return result
        obj = json.loads(line, object_pairs_hook=unique_object)
        require(isinstance(obj, dict) and type(obj.get("ok")) is int and obj["ok"] == 1,
                f"driver rejected {command}")
        if command == "attach" or command == "st" or command.startswith(("go ", "near ")):
            require(isinstance(obj.get("map"), str) and type(obj.get("gold")) is int
                    and isinstance(obj.get("inv"), dict), "missing state snapshot")
            require(all(isinstance(k, str) and k.isdigit() and int(k) > 0
                        and type(v) is int and 0 < v <= 999 for k, v in obj["inv"].items()),
                    "invalid state inventory")
            require(pid is None or obj.get("pid") == pid, "driver attached to another process")
        rows.append(obj)
    return rows


def parse_save(text):
    m = re.fullmatch(
        r"dump map=([a-z0-9_]+) zeny=(\d+) hp=(\d+)/(\d+) pos=(-?\d+),(-?\d+) inv=(.*)\n?", text)
    require(m is not None, "invalid save dump")
    name, gold, hp, max_hp, x, y, inventory = m.groups()
    require(0 <= int(hp) <= int(max_hp) and int(max_hp) > 0, "invalid HP")
    inv, slots = {}, set()
    for token in inventory.split():
        item = re.fullmatch(r"(\d+):(\d+)x(\d+)", token)
        require(item is not None, "malformed inventory token")
        slot, ident, count = map(int, item.groups())
        require(0 <= slot < 24 and slot not in slots and ident > 0 and 0 < count <= 999,
                "invalid/duplicate inventory slot")
        slots.add(slot)
        inv[str(ident)] = inv.get(str(ident), 0) + count
    return {"map": name, "gold": int(gold), "hp": int(hp), "max_hp": int(max_hp),
            "x": int(x), "y": int(y), "inv": inv}


def validate_shop(case, before, after, price):
    require(before["map"] == after["map"], "shop case changed map")
    require(before.get("x") == after.get("x") and before.get("y") == after.get("y"),
            "movement during shop interaction")
    inv = dict(before["inv"])
    gold = before["gold"]
    if case == "S02":
        inv["501"] = inv.get("501", 0) + 2
        gold -= 2 * price
    elif case == "S03":
        require(before["paused"] == after["paused"] == 1, "potion not observed in paused Items UI")
        require(before["hp"] < before["max_hp"] and after["hp"] > before["hp"], "no measurable healing")
        inv["501"] -= 1
        if not inv["501"]:
            del inv["501"]
    elif case == "S04":
        inv["501"] -= 1
        if not inv["501"]:
            del inv["501"]
        gold += price // 2
    elif case == "S05":
        require(before["gold"] < price and before["inv"] == {}, "not an insufficient-funds fixture")
    elif case == "S06":
        require(sum(v != 0 for v in before["inv_slots"]) == 24 and "501" not in inv,
                "not a full-bag fixture without the target stack")
    else:
        require(case in ("S01", "S07"), "unknown shop case")
    require(after["gold"] == gold and after["inv"] == inv, "wrong exact money/inventory delta")


def validate_full_route(commands, rows, labels, price):
    require(len(commands) == len(rows) == len(labels), "checkpoint/reply count mismatch")
    required = ["start-town", "entered-shop", "bought-one", "bought-two", "returned-town"]
    require([label for label in labels if label] == required, "missing/reordered route checkpoints")
    points = {}
    for command, row, label in zip(commands, rows, labels):
        if label:
            require(command == "st", "route checkpoint must be a fresh state read")
            points[label] = row
    start = points["start-town"]
    require(start["map"] == points["returned-town"]["map"] == "prontera", "not town-return route")
    for name in required[1:4]:
        require(points[name]["map"] == "prt_in", "shop transition missing")
    for name, count in (("entered-shop", 0), ("bought-one", 1), ("bought-two", 2), ("returned-town", 2)):
        state = points[name]
        if name in ("bought-one", "bought-two"):
            require(state.get("paused") == 1, "purchase not observed in paused shop UI")
        expected = dict(start["inv"])
        expected["501"] = expected.get("501", 0) + count
        if not expected["501"]:
            del expected["501"]
        require(state["gold"] == start["gold"] - count * price and state["inv"] == expected,
                f"route transaction mismatch at {name}")


def validate_warp_soak(commands, rows, labels, text, warps):
    """Region gate on the device: `warps` consecutive town/interior warps, nothing else changes, fps and RSS hold."""
    require(len(commands) == len(rows) == len(labels), "checkpoint/reply count mismatch")
    required = ["start-town"] + [f"warp-{i:02}" for i in range(1, warps + 1)]
    require([label for label in labels if label] == required, "missing/reordered warp checkpoints")
    points = {}
    for command, row, label in zip(commands, rows, labels):
        if label:
            require(command == "st", "warp checkpoint must be a fresh state read")
            points[label] = row
    start = points["start-town"]
    require(start["map"] == WARP_SOAK_MAPS[0], "warp soak did not start in town")
    for i, label in enumerate(required[1:], 1):
        state = points[label]
        require(state["map"] == WARP_SOAK_MAPS[i % 2], f"{label}: expected {WARP_SOAK_MAPS[i % 2]}, "
                                                        f"on {state['map']}")
        require(state["gold"] == start["gold"] and state["inv"] == start["inv"] and state["hp"] > 0,
                f"{label}: state changed during travel")
    samples = []
    for line in text.splitlines():
        if line.startswith("perf "):
            m = PERF_LINE.fullmatch(line)
            require(m is not None, "malformed perf sample")
            t, fps, worst, rss, hwm = map(float, m.groups()[:5])
            require(all(math.isfinite(v) for v in (t, fps, worst, rss, hwm)), "nonfinite sample")
            require(0 < rss <= hwm < 49152, "invalid RSS/HWM or >=48 MiB")
            samples.append({"t_s": int(t), "fps": fps, "worst_frame_ms": worst, "VmRSS_kB": rss, "VmHWM_kB": hwm,
                            "map": m.group(8), "warmup": not samples})
    active = [s["fps"] for s in samples if not s["warmup"]]
    require(bool(active), "no perf window after warm-up")
    require(all(30 <= fps <= 1000 for fps in active), "active fps outside target")
    return {"warps": warps, "min_fps": min(active), "max_VmHWM_kB": max(s["VmHWM_kB"] for s in samples),
            "samples": samples}


def same_saved_state(left, right):
    for key in ("map", "gold", "inv", "x", "y"):
        a, b = left[key], right[key]
        require((round(a) == round(b)) if key in ("x", "y") else a == b,
                f"reload/save differs at {key}")
