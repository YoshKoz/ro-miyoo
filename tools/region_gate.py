#!/usr/bin/env python3
"""Host gate for one region of converted maps (plan phase 4): reachability, return paths, catalog counts.

  tools/region_gate.py [--maps-dir data/conv/maps] [--catalog catalog/world.json] [--out report.json]
                       --start MAP[:X,Y] MAP [MAP ...]

Reads only the converted .rmap/.rinfo files (formats in tools/ro_convert.py and tools/ro_db.py), so it runs
without the client data.grf. A node is a walkable area of one map (8-connected cells, engine walkability), not the
map itself: an interior such as prt_in holds many rooms, and a door in another room is not reachable from this one.

Checks:
  files    every MAP has its .rmap and .rinfo
  warps    every warp area holds a walkable cell, and every destination is on a walkable cell
  reach    every MAP is reachable from the start, walking and taking warps only
  return   every warp taken on the way has a way back to where it was taken
  catalog  per MAP, the warps inside the region, spawns and shops equal catalog/world.json (plan phase 2);
           NOT RUN while it is missing

Listed under "gaps" (named, not hidden), not failures of this region: a warp to a map outside MAP..., the
catalogue's scripted NPCs (only shop NPCs are converted until the script engine lands, #141), and the warps of a
RENEWAL_LAYOUT map (tools/ro_world.py: converted from the renewal map, the catalogue holds the pre-re one).

Exit 0 all checks pass, 1 a check failed, 77 the map checks pass but the catalog check could not run.
"""
import argparse
import json
import struct
import sys
from collections import deque
from pathlib import Path

from ro_world import RENEWAL_LAYOUT

NOT_RUN = 77
SPAWN_SIZE = 20                 # u16 mob_id, count, x, y, xs, ys, u32 delay1, delay2
WARP = struct.Struct("<4H16s2H")  # x, y, xs, ys, dest[16], dest_x, dest_y
NPC_HEAD = 4 + 1 + 24 + 24      # u16 x, y, u8 dir, name[24], sprite[24]
WALKABLE = (0, 2)               # engine/core.c load: cell & 3 -> GRASS, WALL, DIRT, TREE; GRASS and DIRT walk


def read_rmap(path):
    b = path.read_bytes()
    if b[:4] != b"RMAP" or len(b) < 8:
        raise ValueError(f"{path.name}: not an RMAP file")
    w, h = struct.unpack_from("<HH", b, 4)
    if len(b) != 8 + w * h:
        raise ValueError(f"{path.name}: {len(b) - 8} cells for {w}x{h}")
    return w, h, bytes((c & 3) in WALKABLE for c in b[8:])


def read_rinfo(path):
    b = path.read_bytes()
    if b[:4] != b"RINF":
        raise ValueError(f"{path.name}: not an RINF file")
    try:
        off = 4 + 16
        (n_spawn,) = struct.unpack_from("<H", b, off)
        off += 2 + n_spawn * SPAWN_SIZE
        (n_warp,) = struct.unpack_from("<H", b, off)
        off += 2
        warps = []
        for _ in range(n_warp):
            x, y, xs, ys, dest, dx, dy = WARP.unpack_from(b, off)
            off += WARP.size
            warps.append({"x": x, "y": y, "xs": xs, "ys": ys,
                          "dest": dest.split(b"\0")[0].decode(), "dx": dx, "dy": dy})
        (n_npc,) = struct.unpack_from("<H", b, off)
        off += 2
    except struct.error as exc:
        raise ValueError(f"{path.name}: truncated ({exc})") from None
    shops = 0
    for _ in range(n_npc):
        if off + NPC_HEAD >= len(b):
            raise ValueError(f"{path.name}: truncated NPC record")
        n_shop = b[off + NPC_HEAD]
        record_len = NPC_HEAD + 1 + 2 * n_shop
        if off + record_len > len(b):
            raise ValueError(f"{path.name}: truncated NPC record")
        shops += n_shop > 0
        off += record_len
    if off != len(b):
        raise ValueError(f"{path.name}: {len(b) - off} trailing bytes")
    return {"spawns": n_spawn, "warps": warps, "npcs": n_npc, "shops": shops}


def label_areas(w, h, walk):
    """Walkable area id per cell (8-connected), -1 for blocked cells."""
    area = [-1] * (w * h)
    n = 0
    for seed in range(w * h):
        if not walk[seed] or area[seed] >= 0:
            continue
        area[seed] = n
        queue = deque([seed])
        while queue:
            i = queue.popleft()
            x, y = i % w, i // w
            for nx in (x - 1, x, x + 1):
                for ny in (y - 1, y, y + 1):
                    j = ny * w + nx
                    if 0 <= nx < w and 0 <= ny < h and walk[j] and area[j] < 0:
                        area[j] = n
                        queue.append(j)
        n += 1
    return area


class Region:
    def __init__(self, maps_dir, maps):
        self.maps, self.info, self.grid, self.failures = maps, {}, {}, {"files": [], "warps": []}
        self.gaps = []
        for m in maps:
            rmap, rinfo = maps_dir / f"{m}.rmap", maps_dir / f"{m}.rinfo"
            missing = [p.name for p in (rmap, rinfo) if not p.is_file()]
            if missing:
                self.failures["files"].append(f"{m}: missing {', '.join(missing)}")
                continue
            try:
                w, h, walk = read_rmap(rmap)
                self.info[m] = read_rinfo(rinfo)
            except (ValueError, OSError) as exc:
                self.failures["files"].append(str(exc))
                continue
            self.grid[m] = (w, h, label_areas(w, h, walk))

    def area_at(self, m, x, y):
        w, h, area = self.grid[m]
        return area[y * w + x] if 0 <= x < w and 0 <= y < h else -1

    def edges(self):
        """(map, area) -> [(warp label, (dest map, dest area))]; bad warps are recorded as failures."""
        out = {}
        for m in self.grid:
            w, h, area = self.grid[m]
            for wp in self.info[m]["warps"]:
                label = f"{m} {wp['x']},{wp['y']} -> {wp['dest']} {wp['dx']},{wp['dy']}"
                if wp["dest"] not in self.maps:
                    self.gaps.append(label)
                    continue
                if wp["dest"] not in self.grid:
                    continue  # its files failure is already recorded
                dest = self.area_at(wp["dest"], wp["dx"], wp["dy"])
                if dest < 0:
                    self.failures["warps"].append(f"{label}: destination cell blocked or off the map")
                    continue
                sources = {area[y * w + x]
                           for y in range(max(0, wp["y"] - wp["ys"]), min(h, wp["y"] + wp["ys"] + 1))
                           for x in range(max(0, wp["x"] - wp["xs"]), min(w, wp["x"] + wp["xs"] + 1))} - {-1}
                if not sources:
                    self.failures["warps"].append(f"{label}: no walkable cell in the warp area")
                for src in sources:
                    out.setdefault((m, src), []).append((label, (wp["dest"], dest)))
        return out


def reach(edges, node):
    seen, queue = {node}, deque([node])
    while queue:
        for _, nxt in edges.get(queue.popleft(), ()):
            if nxt not in seen:
                seen.add(nxt)
                queue.append(nxt)
    return seen


def start_node(region, spec):
    name, _, cell = spec.partition(":")
    if name not in region.grid:
        raise ValueError(f"start map {name} is not a loaded map of this region")
    if cell:
        x, y = (int(v) for v in cell.split(","))
        area = region.area_at(name, x, y)
        if area < 0:
            raise ValueError(f"start cell {name} {x},{y} is blocked or off the map")
        return name, area
    # No cell given: the largest walkable area, which is the town floor rather than a fenced-off patch.
    areas = [a for a in region.grid[name][2] if a >= 0]
    if not areas:
        raise ValueError(f"start map {name} has no walkable cells")
    return name, max(set(areas), key=areas.count)


def catalog_counts(region, catalog):
    """Compare per-map counts with the phase-2 catalog (catalog/world.json, PIPE-042): per map the lists
    warps_out ([x, y, dest, ...]), spawns and shops and the dict npcs (kind -> count) give the expected counts.
    Returns (failures, gaps); see the module doc for what counts as a gap."""
    keys = ("warps", "spawns", "shops")
    fields = {"warps": "warps_out", "spawns": "spawns", "shops": "shops", "npcs": "npcs"}
    entries = json.loads(catalog.read_text()).get("maps", {})
    failures, gaps = [], []
    for m in region.maps:
        want = entries.get(m)
        if want is None:
            failures.append(f"{m}: not in {catalog.name}")
            continue
        info = region.info.get(m)
        if info is None:
            continue  # already a files failure
        missing = [f for f in fields.values() if want.get(f) is None]
        if missing:
            failures += [f"{m}: catalog has no '{f}'" for f in missing]
            continue
        inside = [w for w in want["warps_out"] if w[2] in region.maps]
        have = {"warps": sum(w["dest"] in region.maps for w in info["warps"]),
                "spawns": info["spawns"], "shops": info["shops"]}
        count = {"warps": len(inside), "spawns": len(want["spawns"]), "shops": len(want["shops"])}
        if m in RENEWAL_LAYOUT:
            gaps.append(f"{m}: renewal layout, {have['warps']} warps and {have['shops']} shops in the region converted, "
                        f"{count['warps']} warps and {count['shops']} shops in the pre-re catalog")
            del have["warps"]
            del have["shops"]
        for k in have:
            if count[k] != have[k]:
                failures.append(f"{m}: {k} {have[k]} converted, {count[k]} in catalog")
        scripted = sum(n for kind, n in want["npcs"].items() if kind != "shop")
        if scripted:
            gaps.append(f"{m}: {scripted} scripted NPCs not converted (#141)")
    return failures, gaps


def gate(maps_dir, start, maps, catalog):
    region = Region(maps_dir, maps)
    edges = region.edges()
    report = {"maps": maps, "start": start, "checks": {}}
    failures = dict(region.failures)
    failures["reach"], failures["return"] = [], []
    try:
        origin = start_node(region, start)
    except ValueError as exc:
        failures["reach"].append(str(exc))
        origin = None
    if origin is not None:
        reached = reach(edges, origin)
        failures["reach"] = [f"{m}: not reachable from {start}" for m in maps
                             if m in region.grid and not any(node[0] == m for node in reached)]
        back = {}
        for node in sorted(reached):
            for label, nxt in edges.get(node, ()):
                if nxt not in back:
                    back[nxt] = reach(edges, nxt)
                if node not in back[nxt]:
                    failures["return"].append(f"{label}: no way back")
    for name in ("files", "warps", "reach", "return"):
        report["checks"][name] = {"verdict": "FAIL" if failures[name] else "PASS", "failures": failures[name]}
    if catalog is None or not catalog.is_file():
        report["checks"]["catalog"] = {"verdict": "NOT RUN",
                                       "reason": f"{catalog or 'catalog/world.json'} missing (plan phase 2)"}
    else:
        try:
            bad, catalog_gaps = catalog_counts(region, catalog)
            region.gaps += catalog_gaps
            report["checks"]["catalog"] = {"verdict": "FAIL" if bad else "PASS", "failures": bad}
        except (ValueError, OSError) as exc:
            report["checks"]["catalog"] = {"verdict": "FAIL", "failures": [f"{catalog.name}: {exc}"]}
    verdicts = [c["verdict"] for c in report["checks"].values()]
    report["verdict"] = "FAIL" if "FAIL" in verdicts else ("NOT RUN" if "NOT RUN" in verdicts else "PASS")
    report["gaps"] = region.gaps
    report["counts"] = {m: {"warps": len(i["warps"]), "spawns": i["spawns"], "npcs": i["npcs"], "shops": i["shops"]}
                        for m, i in region.info.items()}
    return report


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--maps-dir", type=Path, default=Path("data/conv/maps"))
    ap.add_argument("--catalog", type=Path, default=Path("catalog/world.json"))
    ap.add_argument("--start", required=True, help="MAP or MAP:X,Y (engine cells, row 0 = north)")
    ap.add_argument("--out", type=Path, help="write the JSON report here")
    ap.add_argument("maps", nargs="+")
    a = ap.parse_args(argv)
    maps = list(dict.fromkeys(m.lower() for m in a.maps))
    report = gate(a.maps_dir, a.start.lower(), maps, a.catalog)
    if a.out:
        a.out.write_text(json.dumps(report, indent=2) + "\n")
    for name, check in report["checks"].items():
        print(f"{name:8} {check['verdict']}" + (f"  {check['reason']}" if "reason" in check else ""))
        for line in check.get("failures", []):
            print(f"         - {line}")
    for line in report["gaps"]:
        print(f"gap      {line}")
    print(f"region   {report['verdict']} ({len(maps)} maps, start {a.start})")
    return {"PASS": 0, "FAIL": 1}.get(report["verdict"], NOT_RUN)


if __name__ == "__main__":
    sys.exit(main())
