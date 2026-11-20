#!/usr/bin/env python3
"""Private physical-playtest kit; no network, deployment, save editing or automatic human PASS.

Read docs/PLAYTEST-AI.md. Commands create new files; result.json is the human-editable report.
Hashes prove byte identity, not truthful observations or trusted build provenance.
"""
import argparse
from collections import deque
import datetime
import hashlib
import json
import math
import os
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import sys
import zipfile
import zlib

from device_evidence import yaw_log

SCHEMA = 1
PHASES = tuple(f"P{i:02}" for i in range(1, 7))
FIXTURES = ("fresh.dat", "shop-ready.dat", "novice-job10.dat", "swordman-job40.dat", "knight.dat")
SHA = re.compile(r"[a-f0-9]{64}")
ID = re.compile(r"[a-zA-Z0-9][a-zA-Z0-9_-]{0,63}")


class Blocked(ValueError):
    """Required existing content/tool capability is unavailable, not a successful test."""


def require(ok, why):
    if not ok:
        raise ValueError(why)


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def unique(pairs):
    out = {}
    for key, value in pairs:
        require(key not in out, f"duplicate JSON key: {key}")
        out[key] = value
    return out


def loads(text):
    def constant(value):
        raise ValueError(f"nonfinite JSON: {value}")
    return json.loads(text, object_pairs_hook=unique, parse_constant=constant)


def read(path):
    return loads(Path(path).read_text(encoding="utf-8"))


def write(path, obj):
    with Path(path).open("x", encoding="utf-8") as stream:
        stream.write(json.dumps(obj, indent=2, allow_nan=False) + "\n")


def safe(root, name):
    require(isinstance(name, str) and name and "\\" not in name and "\0" not in name, "invalid relative path")
    parts = PurePosixPath(name).parts
    require(not PurePosixPath(name).is_absolute() and all(p not in (".", "..", ".git") for p in parts)
            and name == "/".join(parts), f"unsafe/noncanonical path: {name}")
    root = Path(root).absolute()
    require(not any(p.is_symlink() for p in (root, *root.parents)), "symlink evidence directory refused")
    for part in parts:
        root = root / part
        require(not root.is_symlink(), f"symlink evidence refused: {name}")
    return root


def digest(path):
    path = Path(path)
    require(path.is_file() and not path.is_symlink(), f"not a regular file: {path}")
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return {"sha256": h.hexdigest(), "bytes": path.stat().st_size}


def inventory(root):
    root = Path(root)
    require(root.is_dir() and not root.is_symlink(), f"directory required: {root}")
    out = {}
    for path in sorted(root.rglob("*")):
        require(not path.is_symlink(), f"symlink asset refused: {path}")
        if path.is_file():
            out[path.relative_to(root).as_posix()] = digest(path)
    require(out, f"empty inventory: {root}")
    return out


def identity(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()).hexdigest()


def copy_new(src, dst):
    before = digest(src)
    with Path(src).open("rb") as source, Path(dst).open("xb") as target:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            target.write(block)
    require(digest(src) == before == digest(dst), f"source changed during capture: {src}; partial output retained")
    return before


def git(repo, *args):
    return subprocess.run(["git", "-C", str(repo), *args], env={**os.environ, "GIT_OPTIONAL_LOCKS": "0"},
                          check=True, capture_output=True, text=True).stdout.strip()


def helper(exe, *args):
    argv = [str(Path(exe).resolve()), *map(str, args)]
    run = subprocess.run(argv, check=False, capture_output=True, text=True)
    if run.returncode == 77:
        raise Blocked(f"helper exit 77: {run.stderr} {run.stdout[-500:]}")
    require(run.returncode == 0, f"helper exit {run.returncode}: {run.stderr} {run.stdout[-500:]}")
    rows = [loads(line[len("PLAYTEST_JSON "):]) for line in run.stdout.splitlines() if line.startswith("PLAYTEST_JSON ")]
    require(rows, "helper returned no snapshot")
    return rows, {"argv": argv, "exit": run.returncode, "stdout": run.stdout, "stderr": run.stderr}


def walk_path(m, start, goals, blocked=()):
    grid = m["walk"]; w, h = m["width"], m["height"]
    def walk(p):
        x, y = p
        return 0 <= x < w and 0 <= y < h and grid[y][x] == "." and p not in blocked
    start = tuple(start); goals = set(map(tuple, goals)); seen = {start: None}; q = deque([start])
    require(walk(start), f"blocked route start {m['name']} {start}")
    while q:
        here = q.popleft()
        if here in goals:
            route = []
            while here is not None:
                route.append(list(here)); here = seen[here]
            return route[::-1]
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nxt = (here[0] + dx, here[1] + dy)
            if nxt not in seen and walk(nxt):
                seen[nxt] = here; q.append(nxt)
    raise ValueError(f"no walkable route on {m['name']}")


def warp_cells(m, except_warp=None):
    cells = set()
    for warp in m["warps"]:
        if warp is except_warp:
            continue
        x, y = warp["cell"]; xs, ys = warp["radius"]
        cells.update((xx, yy) for xx in range(x-xs, x+xs+1) for yy in range(y-ys, y+ys+1))
    return cells


def trigger_cells(warp):
    x,y = warp["cell"]; xs,ys = warp["radius"]
    return [[xx,yy] for yy in range(y-ys,y+ys+1) for xx in range(x-xs,x+xs+1)]


def landing_cell(m, requested):
    # Same bounded nearest-cell order as core.c place_player; grid uses ro_can_move_box.
    x,y = requested
    for radius in range(9):
        for dy in range(-radius,radius+1):
            for dx in range(-radius,radius+1):
                if abs(dx) != radius and abs(dy) != radius: continue
                xx,yy=x+dx,y+dy
                if 0 <= xx < m["width"] and 0 <= yy < m["height"] and m["walk"][yy][xx] == ".": return [xx,yy]
    raise ValueError(f"no valid landing near {requested}")


def routes(data):
    maps = {m["name"]: m for m in data["maps"]}
    town, field, interior = (maps[k] for k in ("prontera", "prt_fild08", "prt_in"))
    start = [156, town["height"] - 1 - 191]
    npc = next((n for n in interior["npcs"] if "Tool" in n["name"] and 501 in n["items"]), None)
    require(npc, "Tool Dealer selling potion 501 missing")
    legs = []; current = start
    for source, dest in ((town, field), (field, town), (town, interior)):
        candidates = []
        for warp in source["warps"]:
            if warp["dest"] != dest["name"]:
                continue
            try:
                route = walk_path(source, current, trigger_cells(warp), warp_cells(source, warp))
                if dest is interior:
                    x, y = npc["cell"]
                    approach = walk_path(dest, landing_cell(dest, warp["landing"]),
                                         [[x+dx, y+dy] for dx, dy in ((0,1),(1,0),(0,-1),(-1,0))], warp_cells(dest))
                else:
                    approach = []
                candidates.append((len(route) + len(approach), warp, route, approach))
            except ValueError:
                continue
        require(candidates, f"no safe linked route {source['name']} -> {dest['name']}")
        _, warp, route, approach = min(candidates, key=lambda c: c[0])
        legs.append({"map": source["name"], "start": current, "path": route,
                     "warp": warp, "arrival_path": approach})
        current = approach[-1] if approach else landing_cell(dest, warp["landing"])
    # Return via an actually reachable interior exit; do not assume all prt_in rooms connect.
    candidates = []
    for warp in interior["warps"]:
        if warp["dest"] == "prontera":
            try:
                path = walk_path(interior, current, trigger_cells(warp), warp_cells(interior, warp))
                candidates.append((len(path), warp, path))
            except ValueError:
                pass
    require(candidates, "no safe Tool Dealer return route")
    _, warp, path = min(candidates, key=lambda c: c[0])
    legs.append({"map": "prt_in", "start": current, "path": path, "warp": warp, "arrival_path": []})
    return {"coordinates": "engine cells; x east, y south; RA y = height-1-y; not fixed walking times",
            "npc": npc, "legs": legs}


def init(args):
    repo = Path(args.repo).resolve(); out = Path(args.out).resolve(); assets = Path(args.assets).resolve()
    require(not out.exists() and not out.is_relative_to(repo) and not out.is_relative_to(assets), "kit needs a new private directory outside repository/assets")
    source = {"commit": git(repo, "rev-parse", "HEAD"), "tree": git(repo, "rev-parse", "HEAD^{tree}"),
              "status": git(repo, "status", "--porcelain=v1", "--untracked-files=all"), "prepared_at": utc()}
    require(not source["status"], "prepare from a clean source checkout; do not reset existing changes")
    before = inventory(assets)
    out.mkdir(mode=0o700, parents=True)
    write(out / "source.json", source)
    write(out / "private-assets.json", before)
    rows, run = helper(args.helper, "make", assets, out / "fixtures")
    write(out / "fixture-generation.json", run)
    require(len(rows) == 2*len(FIXTURES), "wrong fixture roundtrip count")
    fixtures = {}
    for i, name in enumerate(FIXTURES):
        expected, loaded = rows[2*i:2*i+2]
        require(expected == loaded, f"fixture lost state during native roundtrip {name}")
        actual, _ = helper(args.helper, "inspect", assets, out / "fixtures" / name)
        require(actual == [expected], f"unstable fixture roundtrip {name}")
        fixtures[name] = {**digest(out / "fixtures" / name), "snapshot": expected}
    bad = out / "fixtures" / "truncated.dat"
    with bad.open("xb") as stream:
        stream.write((out / "fixtures/fresh.dat").read_bytes()[:40])
    fixtures["truncated.dat"] = {**digest(bad), "expected": "load rejection/quarantine on a separate disposable app; never a playable fixture"}
    write(out / "fixtures.json", fixtures)
    write(out/"build-record.template.json", {"commit":source["commit"],"tree":source["tree"],"clean":True,
          "asset_inventory_sha256":identity(before),"ro_version":source["commit"],
          "compiler":"","sdk_pins":"","commands":"","readelf":"","library_closure":""})
    rows, run = helper(args.helper, "maps", assets)
    route = routes(rows[0]); write(out / "private-maps.json", rows[0]); write(out / "routes.json", route)
    route_text = ["# Private route aid — not an in-game screenshot", "", route["coordinates"], "",
                  "Each endpoint enters the actual warp trigger area; do not aim at a blocked nominal centre.",
                  "Follow the map, not fixed timing. STOP if physical behaviour differs; record a defect.", ""]
    for i,leg in enumerate(route["legs"],1):
        steps = leg["path"]
        turns = [steps[0]] + [steps[j] for j in range(1,len(steps)-1)
                if [steps[j][a]-steps[j-1][a] for a in (0,1)] != [steps[j+1][a]-steps[j][a] for a in (0,1)]] + [steps[-1]]
        route_text.append(f"{i}. {leg['map']}: corners {turns}; warp -> {leg['warp']['dest']} requested landing {leg['warp']['landing']}.")
        if leg["arrival_path"]: route_text.append(f"   Walk to Tool Dealer adjacent cell {leg['arrival_path'][-1]}; NPC {route['npc']['cell']}.")
    (out/"ROUTE.md").write_text("\n".join(route_text)+"\n")
    for m in rows[0]["maps"]:
        # Original schematic only; contains derived private map geometry and never enters public export.
        paths = [leg["path"] for leg in route["legs"] if leg["map"] == m["name"]]
        paths += [leg["arrival_path"] for leg in route["legs"] if leg["warp"]["dest"] == m["name"] and leg["arrival_path"]]
        svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {m["width"]} {m["height"]}"><rect width="100%" height="100%" fill="#eee"/>'
        for y,line in enumerate(m["walk"]):
            for segment in re.finditer(r"\.+",line):
                svg += f'<path d="M{segment.start()},{y}h{segment.end()-segment.start()}" stroke="#aaa" stroke-width="1"/>'
        for points in paths:
            svg +=  '<polyline fill="none" stroke="red" stroke-width="1" points="'+' '.join(f'{x},{y}' for x,y in points)+'"/>'
        if m["name"] == "prt_in":
            x,y = route["npc"]["cell"]; svg += f'<circle cx="{x}" cy="{y}" r="2" fill="blue"/>'
        svg += '</svg>'; (out/f'private-route-{m["name"]}.svg').write_text(svg)
    write(out / "route-generation.json", run)
    require(inventory(assets) == before, "assets changed during preparation; kit is incomplete")
    write(out / "kit.json", {"schema": SCHEMA, "source": source, "asset_inventory_sha256": identity(before),
                             "installed_assets_sha256": identity({k:v for k,v in before.items() if k != "icon.png"}),
                             "helper": digest(args.helper), "readiness": "DRAFT — no ARM binary/package bound"})
    write(out / "result.json", {"schema": SCHEMA, "tester": "", "device": "", "onion": "", "cpu_policy": "", "volume": "",
                               "checks": [{"id": p, "status": "NOT RUN", "session": "", "start_s": None, "end_s": None,
                                           "physical_confirmed": False, "observation": "", "evidence": []} for p in PHASES],
                               "defects": [], "restart_sessions": [], "restart_observations": {}, "camera_matrix": "NOT RUN",
                               "state_checks": {}, "media": [], "owner_signoff": "PENDING"})
    (out / "sessions").mkdir()
    print(f"DRAFT {out}; fixtures/routes prepared, ARM binding and all physical tests NOT RUN")


def arm_elf(path):
    b = Path(path).read_bytes()
    require(len(b) >= 52 and b[:7] == b"\x7fELF\x01\x01\x01", "ELF32 little-endian binary required")
    require(struct.unpack_from("<H", b, 18)[0] == 40, "not ARM")
    flags = struct.unpack_from("<I", b, 36)[0]
    require(flags & 0x400 and not flags & 0x200, "ARM hard-float flag missing/conflicting")
    require(struct.unpack_from("<H", b, 16)[0] in (2, 3), "not executable/shared PIE ELF")
    # This is a format gate, not an ARMv7/ABI/library-closure or execution proof.
    return {"class": "ELF32", "machine": "ARM", "hard_float_flag": True,
            "limitations": "readelf attributes/interpreter/NEEDED, SDK pins and device loading require the build record/review"}


def bind(args):
    kit = Path(args.kit); meta = read(kit / "kit.json"); record = read(args.build_record)
    require(record.get("commit") == meta["source"]["commit"] and record.get("tree") == meta["source"]["tree"], "build/source identity mismatch")
    require(record.get("clean") is True and record.get("asset_inventory_sha256") == meta["asset_inventory_sha256"], "dirty build or different assets")
    for key in ("compiler", "sdk_pins", "commands", "readelf", "library_closure", "ro_version"):
        require(isinstance(record.get(key), str) and record[key].strip() and "TODO" not in record[key], f"missing build record {key}")
    require(record["ro_version"] == meta["source"]["commit"], "stamp RO_VERSION with the full source commit")
    elf = arm_elf(args.binary)
    expected = digest(args.binary); package_identity = digest(args.package); assets = read(kit / "private-assets.json")
    with zipfile.ZipFile(args.package) as archive:
        names = archive.namelist(); require(len(names) == len(set(names)), "duplicate package paths")
        for name in names:
            safe(kit, name.rstrip("/"))
            require(not (archive.getinfo(name).external_attr >> 16) & 0o170000 == 0o120000, "package symlink refused")
        binaries = [n for n in names if n.endswith("/App/ROMiyoo/ro_miyoo") or n == "App/ROMiyoo/ro_miyoo"]
        require(len(binaries) == 1, "package must contain exactly one ROMiyoo binary")
        binary = binaries[0]; require(hashlib.sha256(archive.read(binary)).hexdigest() == expected["sha256"], "ZIP binary differs")
        prefix = binary[:-len("ro_miyoo")] + "assets/"
        packaged = {n[len(prefix):]: {"sha256": hashlib.sha256(archive.read(n)).hexdigest(), "bytes": archive.getinfo(n).file_size}
                    for n in names if n.startswith(prefix) and not n.endswith("/")}
        app_prefix = binary[:-len("ro_miyoo")]
        runtime = {n[len(app_prefix):]: {"sha256":hashlib.sha256(archive.read(n)).hexdigest(), "bytes":archive.getinfo(n).file_size}
                   for n in names if n.startswith(app_prefix) and not n.startswith(prefix) and not n.endswith("/")}
        require(not any(re.fullmatch(r"(?:log.*\.txt|trace.*\.jsonl|save\.dat.*)",n) for n in runtime), "package contains old logs/saves")
        # build.sh removes assets/icon.png when it becomes app/icon.png.
        require(packaged == {k:v for k,v in assets.items() if k != "icon.png"}, "ZIP assets differ from prepared fixture/route assets")
    require(digest(args.binary) == expected and digest(args.package) == package_identity, "binary/package changed during binding")
    write(kit / "binding.json", {"schema": SCHEMA, "bound_at": utc(), "binary": expected, "package": package_identity,
                                "asset_inventory_sha256": meta["asset_inventory_sha256"], "build_record": record, "elf": elf,
                                "installed_identity":{"binary":expected,"assets_sha256":identity(packaged),"runtime_sha256":identity(runtime)}})
    print("BOUND — build provenance still needs reviewer confirmation; no device PASS")


def app_identity(app):
    app = Path(app)
    require(not app.is_symlink(), "symlink app refused")
    runtime = {name:row for name,row in inventory(app).items() if not name.startswith("assets/")
               and not re.fullmatch(r"(?:log(?:\.\d+)?\.txt|trace(?:\.\d+)?\.jsonl|save\.dat.*)",name)}
    return {"binary": digest(safe(app, "ro_miyoo")), "assets_sha256": identity(inventory(safe(app, "assets"))),
            "runtime_sha256": identity(runtime)}


def expected_app(kit):
    binding = read(Path(kit) / "binding.json")
    return binding["installed_identity"]


def begin(args):
    kit = Path(args.kit).resolve(); app = Path(args.app).absolute()
    require(not kit.is_relative_to(app) and not app.is_relative_to(kit), "app and kit must be separate")
    require(ID.fullmatch(args.session), "invalid session ID")
    actual = app_identity(app); require(actual == expected_app(kit), "installed app differs from bound build/assets")
    fixture = args.fixture
    saves = sorted(p.name for p in app.glob("save.dat*") if p.is_file())
    if fixture == "new-character":
        require(not saves, "new-character case requires a separate app without saves, including slot/tmp/bad saves")
    elif fixture != "resume":
        expected = read(kit / "fixtures.json").get(fixture)
        require(expected is not None, "unknown fixture")
        require(digest(safe(app, "save.dat")) == {k:expected[k] for k in ("sha256", "bytes")}, "installed test save differs from chosen fixture")
        require(saves == ["save.dat"], "unexpected extra save slots; use an isolated test app")
    else:
        require(saves, "resume requires an existing disposable test save")
        known = [row for old in (kit/"sessions").iterdir() if (old/"capture.json").is_file()
                 for name, row in read(old/"capture.json")["files"].items() if name.startswith("save.dat")]
        require(all(digest(safe(app,n)) in known for n in saves), "resume save not known from a previous captured disposable session")
    before = {n:digest(safe(app,n)) for n in ("log.txt", "trace.jsonl") if safe(app,n).exists()}
    session = kit / "sessions" / args.session; session.mkdir(mode=0o700)
    write(session / "begin.json", {"schema": SCHEMA, "id": args.session, "began_at": utc(), "app": str(app),
                                    "identity": actual, "fixture": fixture, "previous_logs": before,
                                    "save_inventory_before": {n:digest(safe(app,n)) for n in saves}})
    print("Session opened. Yoshi starts manually via Onion; capture immediately after exit, before another launch.")


def capture(args):
    kit = Path(args.kit); session = safe(kit / "sessions", args.session); start = read(session / "begin.json")
    require(not (session / "capture.json").exists() and not (session / "raw").exists(), "capture exists; never overwrite it")
    app = Path(start["app"]); raw = session / "raw"; raw.mkdir(mode=0o700)
    rows = {}; warnings = []
    try:
        actual = app_identity(app)
        if actual != start["identity"] or actual != expected_app(kit):
            warnings.append("installed build/assets changed")
    except (ValueError, OSError) as error:
        actual = None; warnings.append(str(error))
    for name in ("log.txt", "trace.jsonl", *args.save):
        src = safe(app, name)
        require(name in ("log.txt", "trace.jsonl") or re.fullmatch(r"save\.dat(?:\.s[1-3])?", name), "only explicit disposable save slot names may be captured")
        if not src.is_file():
            warnings.append(f"missing {name}"); continue
        row = copy_new(src, raw / name); rows[name] = row
        if name in ("log.txt", "trace.jsonl") and row == start["previous_logs"].get(name):
            warnings.append(f"unchanged old {name}")
    for name in ("log.txt", "trace.jsonl"):
        if name in rows and rows[name]["bytes"] == 0:
            warnings.append(f"empty {name}")
    write(session / "capture.json", {"schema": SCHEMA, "id": args.session, "captured_at": utc(), "begin_sha256": digest(session / "begin.json"),
                                      "identity": actual, "files": rows, "warnings": warnings,
                                      "save_inventory_after":{p.name:digest(p) for p in sorted(app.glob("save.dat*")) if p.is_file()}})
    print(json.dumps({"session": args.session, "warnings": warnings, "captured": list(rows)}))
    return 1 if warnings else 0


def known_save(kit, row, public=False, valid_session=False):
    fixtures = read(Path(kit)/"fixtures.json")
    if any(row == {k:v[k] for k in ("sha256","bytes")} for v in fixtures.values()): return True
    for folder in (Path(kit)/"sessions").iterdir():
        if not (folder/"capture.json").is_file(): continue
        captures = read(folder/"capture.json")["files"]
        if not any(re.fullmatch(r"save\.dat(?:\.s[1-3])?",name) and value == row for name,value in captures.items()): continue
        if valid_session:
            try: session_check(kit,folder.name,public)
            except (ValueError,KeyError,TypeError,OSError): continue
        return True
    return False


def inspect_save(args):
    kit = Path(args.kit).resolve(); meta = read(kit/"kit.json")
    require(digest(args.helper) == meta["helper"], "different native inspector binary")
    require(identity(inventory(args.assets)) == meta["asset_inventory_sha256"], "different snapshot assets")
    src = Path(args.save)
    before = digest(src)
    require(known_save(kit,before), "snapshot must refer to a fixture or captured disposable save")
    rows, execution = helper(args.helper, "inspect", args.assets, src)
    require(len(rows) == 1 and digest(src) == before, "single unchanged save snapshot required")
    write(args.out, {"schema": SCHEMA, "save": before, "snapshot": rows[0],
                     "execution": {**execution, "helper": meta["helper"], "assets_sha256": meta["asset_inventory_sha256"]}})


def compare_snapshots(before, after, action):
    b, a = before["snapshot"], after["snapshot"]
    require(b.get("schema") == a.get("schema") == 1, "unknown snapshot schema")
    p, q = b["persistent"], a["persistent"]
    if action == "reload":
        require(p == q, "persistent state changed after reload (compare before movement; do not erase the difference)")
        return {"status": "PASS", "scope": "persistent player state; HP/SP/timers/world changes reported separately",
                "volatile_before": b["volatile"], "volatile_after": a["volatile"]}
    def totals(slots):
        out = {}
        for ident, count in slots:
            require(type(ident) is int and type(count) is int and ident >= 0 and count >= 0, "invalid inventory")
            if ident:
                out[ident] = out.get(ident, 0) + count
        return out
    expected = dict(p); inv = totals(p["inventory"]); gold = p["gold"]
    if action == "buy2":
        require(b["expected"]["buy_price"] > 0, "invalid buy price")
        gold -= 2*b["expected"]["buy_price"]; inv[501] = inv.get(501, 0)+2
    elif action in ("use1", "sell1"):
        require(inv.get(501, 0) >= 1, "no potion before action")
        inv[501] -= 1
        if not inv[501]: del inv[501]
        if action == "sell1": gold += b["expected"]["sell_price"]
        else: require(a["volatile"]["hp"] > b["volatile"]["hp"], "no HP gain; record regeneration/timing ambiguity rather than PASS")
    elif action == "str1":
        require(p["status_points"] >= b["expected"]["str_cost"], "not enough status points")
        expected["stats"] = list(p["stats"]); expected["stats"][0] += 1
        expected["status_points"] -= b["expected"]["str_cost"]
    else:
        raise ValueError("unknown comparison action")
    expected["gold"] = gold
    require(gold >= 0 and q["gold"] == gold and totals(q["inventory"]) == inv, "wrong money/item delta")
    # Slot rearrangement is not item loss; all other persistent fields must match exactly.
    expected.pop("inventory"); actual = dict(q); actual.pop("inventory")
    require(expected == actual, "unexpected persistent state changes during controlled action")
    return {"status": "PASS", "scope": "numeric delta only; human/trace must confirm the intended action, no regen ambiguity hidden",
            "volatile_before": b["volatile"], "volatile_after": a["volatile"]}


def compare(args):
    result = compare_snapshots(read(args.before), read(args.after), args.action)
    write(args.out, {**result, "action": args.action, "before": digest(args.before), "after": digest(args.after)})
    print(json.dumps(result))


def session_check(kit, name, public=False):
    require(ID.fullmatch(name), "invalid session ID")
    root = safe(Path(kit) / "sessions", name); start = read(root / "begin.json"); cap = read(root / "capture.json")
    begin_time = datetime.datetime.fromisoformat(start["began_at"])
    end_time = datetime.datetime.fromisoformat(cap["captured_at"])
    require(begin_time.tzinfo is not None and end_time.tzinfo is not None and end_time >= begin_time, "invalid/reversed capture times")
    require(start["id"] == cap["id"] == name and cap["begin_sha256"] == digest(root/"begin.json"), "session identity/begin changed")
    require(not cap["warnings"] and start["identity"] == cap["identity"], "capture warnings/build changed")
    for file, row in cap["files"].items():
        require(file in ("log.txt","trace.jsonl") or re.fullmatch(r"save\.dat(?:\.s[1-3])?",file), "unexpected captured filename")
        if file in ("log.txt","trace.jsonl"):
            require(row != start["previous_logs"].get(file), "stale raw log/trace despite cleared warning list")
        if public and file.startswith("save.dat"):
            continue  # Raw save hashes retained; bytes stay private.
        require(digest(safe(root/"raw", file)) == row, f"capture hash mismatch: {file}")
    require(set(("log.txt", "trace.jsonl")).issubset(cap["files"]), "missing raw log/trace")
    text = (root/"raw/log.txt").read_text(encoding="utf-8")
    require("\0" not in text and re.findall(r"^exit code: (\d+)$", text, re.M) == ["0"], "missing/failed/duplicate exit code")
    bad_pattern = r"Segmentation|AddressSanitizer|runtime error:"
    if start["fixture"] != "truncated.dat": bad_pattern += r"|no valid save|not loadable"
    require(not re.search(bad_pattern,text), "crash/unexpected rejected save in log")
    commit = read(Path(kit)/"kit.json")["source"]["commit"]
    versions = re.findall(r"^ro-miyoo (\S+) start:", text, re.M)
    require(versions == [commit], "wrong/missing/multiple logged source versions")
    binding = read(Path(kit)/"binding.json")
    require(cap["identity"] == binding["installed_identity"], "session binary/launcher/libraries/assets differ from candidate")
    require(cap["identity"]["assets_sha256"] == read(Path(kit)/"kit.json")["installed_assets_sha256"], "session assets differ from candidate")
    traces = [loads(line) for line in (root/"raw/trace.jsonl").read_text().splitlines()]
    require(traces and all(isinstance(t, dict) for t in traces), "empty/invalid trace")
    for row in traces:
        require(all(key in row for key in ("t","map","x","y","yaw","lv","hp","sp","zeny","kind","msg")), "missing native trace fields")
        require(all(type(row[key]) is int and row[key] >= 0 for key in ("t","yaw","lv","hp","sp","zeny"))
                and row["yaw"] < 8, "invalid native trace numbers")
        require(all(type(row[key]) in (int,float) and math.isfinite(row[key]) for key in ("x","y")), "invalid trace position")
        require(all(isinstance(row[key],str) for key in ("map","kind","msg")), "invalid trace strings")
    require(traces[0]["kind"] == "start" and traces[-1]["kind"] == "save"
            and sum(t["kind"] == "quit" for t in traces) == 1, "trace does not show one start/quit/save cycle")
    require(all(b["t"] >= a["t"] for a,b in zip(traces,traces[1:])), "trace ticks reversed")
    return text, traces


def validate(kit, public=False):
    kit = Path(kit); result = read(kit/"result.json"); errors = []; pending = []; failed = []
    require(result.get("schema") == 1, "unknown result schema")
    meta = read(kit/"kit.json")
    require(meta.get("schema") == 1 and re.fullmatch(r"[a-f0-9]{40}",meta["source"]["commit"])
            and meta["source"]["commit"] != "0"*40 and not meta["source"]["status"], "invalid/dirty candidate source")
    if not (kit/"binding.json").is_file():
        pending.append("ARM candidate not bound")
    for key in ("tester", "device", "onion", "cpu_policy", "volume"):
        if not isinstance(result.get(key), str) or not result[key].strip(): pending.append(f"missing {key}")
    session_diagnostics = []
    for folder in sorted((kit/"sessions").glob("*")):
        if not folder.is_dir(): continue
        if not (folder/"capture.json").is_file():
            pending.append(f"unfinished session {folder.name}"); continue
        try:
            session_check(kit,folder.name,public)
            session_diagnostics.append({"session":folder.name,"status":"consistent capture (not physical PASS)"})
        except (ValueError,KeyError,TypeError,OSError) as error:
            errors.append(f"session {folder.name}: {error}")
            session_diagnostics.append({"session":folder.name,"status":"FAIL","reason":str(error)})
    checks = result.get("checks", [])
    require(isinstance(checks, list) and len(checks) == 6 and {c.get("id") for c in checks} == set(PHASES), "exactly P01..P06 required")
    for check in checks:
        name = check["id"]; state = check.get("status")
        require(state in ("PASS", "FAIL", "BLOCKED", "NOT RUN"), f"invalid status {name}")
        if state == "FAIL": failed.append(name)
        if state != "PASS": pending.append(f"{name} {state}"); continue
        try:
            require(check.get("physical_confirmed") is True and check.get("observation", "").strip(), f"{name}: no physical observation")
            a, b = check.get("start_s"), check.get("end_s")
            require(all(type(t) in (int,float) and math.isfinite(t) and t >= 0 for t in (a,b)) and b > a, f"{name}: invalid phase time")
            text, _ = session_check(kit, check.get("session", ""), public)
            times = [int(t) for t in re.findall(r"^perf t=(\d+)s ",text,re.M)]
            require(times and b <= max(times)+15, f"{name}: phase extends beyond measured session")
            require(check.get("evidence"), f"{name}: missing evidence references")
            for ref in check["evidence"]:
                path = safe(kit, ref); require(path.is_file() and path.stat().st_size, f"missing evidence {ref}")
            if name == "P03":
                require(b-a >= 120, "P03 needs >=120 seconds actual combat")
                require("no ground mesh" not in text, "placeholder ground is not real-content performance evidence")
                # Derived view only: original raw files remain byte-for-byte unchanged.
                lines = [line for line in text.splitlines() if line.startswith(("perf ","prof "))
                         and (m := re.search(r"\bt=(\d+)s", line)) and a <= int(m[1]) <= b]
                # yaw_log requires a near-start warm-up; shift selected timestamps in memory, never on disk.
                require(lines, "no measured combat windows")
                origin = int(re.search(r"\bt=(\d+)s", lines[0])[1])-10
                selected = [re.sub(r"\bt=(\d+)s", lambda m: f"t={int(m[1])-origin}s", line, count=1) for line in lines]
                yaw_log("run: physical\n"+"\n".join(selected)+"\nexit code: 0\n", "physical", active_seconds=120)
        except (ValueError, KeyError, TypeError, OSError) as error:
            errors.append(f"{name}: {error}")
    restarts = result.get("restart_sessions", [])
    if len(restarts) < 5 or len(set(restarts)) != len(restarts):
        pending.append("five distinct launch/exit sessions not supplied")
    else:
        for name in restarts:
            try:
                session_check(kit, name, public)
                observation = result.get("restart_observations",{}).get(name,{})
                require(observation.get("physical_confirmed") is True and observation.get("return_to_onion") is True
                        and isinstance(observation.get("observation"),str) and observation["observation"].strip(), "missing physical return-to-Onion observation")
            except (ValueError, KeyError, OSError) as error: errors.append(f"restart {name}: {error}")
    # Numeric evidence is an explicit further gate, never inferred from a prose PASS.
    for action in ("buy2", "use1", "sell1", "str1", "reload"):
        item = result.get("state_checks", {}).get(action)
        if not item:
            pending.append(f"state comparison missing: {action}"); continue
        try:
            before, after = safe(kit,item["before"]), safe(kit,item["after"])
            for file in (before, after):
                snap = read(file)
                require(SHA.fullmatch(snap["save"]["sha256"]) and snap["save"]["bytes"] > 0, "snapshot has no save identity")
                require(known_save(kit,snap["save"],public,valid_session=True), "snapshot save has no valid candidate session/fixture")
                meta = read(kit/"kit.json")
                require(snap["execution"]["exit"] == 0 and snap["execution"]["helper"] == meta["helper"]
                        and snap["execution"]["assets_sha256"] == meta["asset_inventory_sha256"], "unbound snapshot inspector/assets")
            compare_snapshots(read(before), read(after), action)
        except (ValueError, KeyError, TypeError, OSError) as error: errors.append(f"{action}: {error}")
    if result.get("owner_signoff") != "ACCEPT": pending.append("Yoshi signoff pending")
    return {"status": "FAIL" if errors or failed else ("BLOCKED" if pending else "READY FOR HUMAN REVIEW"),
            "errors": errors, "failed_checks": failed, "pending": pending, "session_diagnostics":session_diagnostics,
            "limits": "Mechanical consistency only; observations, snapshot provenance and build record need independent human review. Camera matrix/additional device gates remain separate."}


def png_check(path):
    require(Path(path).stat().st_size <= 4*1024*1024, "PNG file exceeds size limit")
    data = Path(path).read_bytes()
    require(0 < len(data) <= 4*1024*1024 and data[:8] == b"\x89PNG\r\n\x1a\n", "bounded PNG required")
    pos = 8; kinds = []; width = height = None; compressed = bytearray(); channels = 0
    while pos < len(data):
        require(pos+12 <= len(data), "truncated PNG")
        length = struct.unpack_from(">I",data,pos)[0]; kind = data[pos+4:pos+8]
        end = pos+12+length; require(end <= len(data), "truncated PNG chunk")
        require(kind in (b"IHDR",b"IDAT",b"IEND"), "PNG metadata/unknown chunks refused; export a clean RGB/RGBA screenshot")
        payload = data[pos+8:pos+8+length]
        require(zlib.crc32(kind+payload) & 0xffffffff == struct.unpack_from(">I",data,pos+8+length)[0], "PNG CRC mismatch")
        if kind == b"IHDR":
            require(not kinds and length == 13, "bad/duplicate PNG header")
            width,height,depth,color,compression,filter_,interlace = struct.unpack(">IIBBBBB",payload)
            require((width,height) in ((640,480),(480,640)) and depth == 8 and color in (2,6)
                    and compression == filter_ == interlace == 0, "only noninterlaced 640x480/480x640 RGB/RGBA game frames")
            channels = 3 if color == 2 else 4
        if kind == b"IDAT": compressed.extend(payload)
        if kind == b"IEND": require(length == 0 and end == len(data), "PNG trailing data")
        kinds.append(kind);pos = end
    require(kinds[:1] == [b"IHDR"] and kinds[-1:] == [b"IEND"] and b"IDAT" in kinds, "incomplete PNG")
    expected = height*(1+width*channels); decoder = zlib.decompressobj()
    try: pixels = decoder.decompress(compressed,expected+1)
    except zlib.error as error: raise ValueError(f"invalid PNG image stream: {error}") from error
    require(len(pixels) == expected and decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail,
            "PNG decompressed size/trailing stream mismatch")
    require(all(pixels[row*(1+width*channels)] <= 4 for row in range(height)), "invalid PNG filter")
    return {"width":width,"height":height}


def attach(args):
    require(ID.fullmatch(args.id) and args.reviewed_by.strip() and args.caption.strip(), "media ID/reviewer/caption required")
    kit = Path(args.kit); folder = kit/"media"; folder.mkdir(exist_ok=True)
    png_check(args.png)
    target = safe(folder,args.id+".png"); row = copy_new(args.png,target)
    write(folder/(args.id+".json"), {"schema":1,"file":"media/"+args.id+".png","identity":row,
                                    "reviewed_by":args.reviewed_by,"caption":args.caption,"publication_approved":True})
    print(f"Add media/{args.id}.json to result.json media only after Yoshi approves this exact frame for GitHub.")


def media_rows(kit):
    rows = []
    for name in read(Path(kit)/"result.json").get("media",[]):
        require(re.fullmatch(r"media/[A-Za-z0-9_-]+\.json",name), "invalid media record path")
        obj = read(safe(kit,name))
        require(obj.get("schema") == 1 and obj.get("publication_approved") is True
                and isinstance(obj.get("reviewed_by"),str) and obj["reviewed_by"].strip()
                and isinstance(obj.get("caption"),str) and obj["caption"].strip(), "media approval/caption missing")
        require(obj["file"] == name[:-5]+".png" and digest(safe(kit,obj["file"])) == obj["identity"], "media hash/path mismatch")
        png_check(safe(kit,obj["file"])); rows.extend((name,obj["file"]))
    return rows


def export(args):
    kit = Path(args.kit); out = Path(args.out)
    require(not out.exists() and not out.resolve().is_relative_to(kit.resolve()), "export requires a new directory outside private kit")
    out.mkdir(parents=True, mode=0o700)
    # Only explicit report JSON and raw text are public. No saves, assets, screenshots or arbitrary files.
    names = [n for n in ("kit.json", "binding.json", "fixtures.json", "result.json") if (kit/n).is_file()]
    for session in sorted((kit/"sessions").iterdir()):
        if session.is_dir():
            for tail in ("begin.json", "capture.json", "raw/log.txt", "raw/trace.jsonl"):
                if (session/tail).is_file(): names.append(f"sessions/{session.name}/{tail}")
    names += media_rows(kit)
    # Normalize begin envelopes: remove local mount paths from the public dossier.
    hashes = {}
    for name in names:
        src = safe(kit,name); dst = safe(out,name); dst.parent.mkdir(parents=True,exist_ok=True)
        if name.endswith("/begin.json"):
            obj = read(src); obj["app"] = "[private device app path]"; write(dst,obj)
            # capture references the original begin; keep both hashes with explicit normalization.
        elif name.endswith("/capture.json"):
            obj = read(src); obj["private_begin_sha256"] = obj["begin_sha256"]
            obj["begin_sha256"] = digest(dst.parent/"begin.json"); write(dst,obj)
        else: copy_new(src,dst)
        hashes[name] = digest(dst)
    # State JSON is accepted only through a narrow schema; never copy renamed raw assets/saves.
    for item in read(kit/"result.json").get("state_checks", {}).values():
        for key in ("before", "after"):
            name = item[key]; require(re.fullmatch(r"states/[A-Za-z0-9_-]+\.json",name), "state path must be states/NAME.json")
            src = safe(kit,name); obj = read(src)
            require(set(obj) == {"schema","save","snapshot","execution"} and obj["schema"] == 1, "unknown private state document")
            # Native helper stdout contains only the game snapshot; local paths are redacted.
            obj["execution"] = {"note": "native ro_load inspector; private invocation paths omitted", "exit": obj["execution"]["exit"], "helper": obj["execution"]["helper"], "assets_sha256": obj["execution"]["assets_sha256"]}
            dst = safe(out,name); dst.parent.mkdir(parents=True,exist_ok=True)
            if not dst.exists(): write(dst,obj)
            hashes[name] = digest(dst)
    try: report = validate(out, public=True)
    except (ValueError, KeyError, TypeError, OSError) as error: report = {"status":"FAIL", "errors":[str(error)]}
    write(out/"validation.json", report); hashes["validation.json"] = digest(out/"validation.json")
    summary = ("# Physical playtest handoff\n\nMechanical verdict: **"+report["status"]+"**.\n\n"
               "This dossier is evidence for review, not automatic gameplay acceptance. Raw logs are unmodified. "
               "Raw saves/assets and unreviewed media remain private. Camera matrix and other open board gates are separate.\n\n"
               "See result.json for Yoshi observations, FAIL/BLOCKED/NOT RUN and defects; validation.json for missing/failed checks. "
               "Review build receipt, phase times and original trace/log lines independently.\n")
    (out/"RESULTS.md").write_text(summary); hashes["RESULTS.md"] = digest(out/"RESULTS.md")
    write(out/"public-manifest.json", {"schema":1, "exported_at":utc(), "files":hashes,
                                     "limits":"Unsigned checksum inventory, not proof of physical execution or provenance"})
    print(f"Export {out}: {report['status']}; inspect privacy, then publish only this allowlisted directory")


def verify_public(args):
    root = Path(args.out); manifest = read(root/"public-manifest.json")
    media_rows(root)
    require(manifest.get("schema") == 1, "unknown public manifest")
    actual = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file() or p.is_symlink()}
    require(actual == set(manifest["files"]) | {"public-manifest.json"}, "extra or missing public files")
    fixed = {"kit.json","binding.json","fixtures.json","result.json","validation.json","RESULTS.md"}
    for name, row in manifest["files"].items():
        require(name in fixed or re.fullmatch(r"sessions/[A-Za-z0-9_-]+/(?:begin\.json|capture\.json|raw/log\.txt|raw/trace\.jsonl)",name)
                or re.fullmatch(r"(?:states/[A-Za-z0-9_-]+\.json|media/[A-Za-z0-9_-]+\.(?:png|json))",name), "non-allowlisted public file")
        require(digest(safe(root,name)) == row, f"public hash mismatch: {name}")
    report = validate(root,public=True)
    require(report == read(root/"validation.json"), "recorded/recomputed verdict differs")
    print(json.dumps(report,indent=2))
    return 1 if report["status"] == "FAIL" else (77 if report["status"] == "BLOCKED" else 0)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__); sub = p.add_subparsers(dest="command",required=True)
    s = sub.add_parser("init"); s.add_argument("--repo",required=True); s.add_argument("--assets",required=True); s.add_argument("--helper",required=True); s.add_argument("--out",required=True)
    s = sub.add_parser("bind"); s.add_argument("--kit",required=True); s.add_argument("--binary",required=True); s.add_argument("--package",required=True); s.add_argument("--build-record",required=True)
    s = sub.add_parser("begin"); s.add_argument("--kit",required=True); s.add_argument("--app",required=True); s.add_argument("--session",required=True); s.add_argument("--fixture",required=True,choices=("new-character","resume",*FIXTURES,"truncated.dat"))
    s = sub.add_parser("capture"); s.add_argument("--kit",required=True); s.add_argument("--session",required=True); s.add_argument("--save",action="append",default=[])
    s = sub.add_parser("snapshot"); s.add_argument("--kit",required=True); s.add_argument("--helper",required=True); s.add_argument("--assets",required=True); s.add_argument("--save",required=True); s.add_argument("--out",required=True)
    s = sub.add_parser("compare"); s.add_argument("--before",required=True); s.add_argument("--after",required=True); s.add_argument("--out",required=True); s.add_argument("--action",required=True,choices=("buy2","use1","sell1","str1","reload"))
    s = sub.add_parser("attach"); s.add_argument("--kit",required=True); s.add_argument("--png",required=True); s.add_argument("--id",required=True); s.add_argument("--reviewed-by",required=True); s.add_argument("--caption",required=True)
    s = sub.add_parser("validate"); s.add_argument("--kit",required=True)
    s = sub.add_parser("export"); s.add_argument("--kit",required=True); s.add_argument("--out",required=True)
    s = sub.add_parser("verify-public"); s.add_argument("--out",required=True)
    a = p.parse_args(argv)
    try:
        if a.command == "validate":
            r = validate(a.kit); print(json.dumps(r,indent=2)); return 1 if r["status"] == "FAIL" else (77 if r["status"] == "BLOCKED" else 0)
        return {"init":init,"bind":bind,"begin":begin,"capture":capture,"snapshot":inspect_save,
                "compare":compare,"attach":attach,"export":export,"verify-public":verify_public}[a.command](a) or 0
    except Blocked as error:
        print(f"BLOCKED: {error}. Partial output retained; use a new output directory after resolving prerequisites.",file=sys.stderr); return 77
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError, zipfile.BadZipFile) as error:
        print(f"FAIL: {error}. Existing files retained; use a new output directory/session after fixing the cause.",file=sys.stderr); return 1


if __name__ == "__main__":
    sys.exit(main())
