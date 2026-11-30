#!/usr/bin/env python3
"""World warp-connectivity graph, reachability audit, and expansion-ring planner (#161).

  python3 tools/world_graph.py [--catalog catalog/world.json] [--start prontera]
  python3 tools/world_graph.py --default-slice [--json out.json] [--strict]
  python3 tools/world_graph.py --slice prontera prt_fild08 prt_in [--strict]
  python3 tools/world_graph.py --maps-dir data/conv/maps [--start prontera] [--strict]

Two complementary modes:
  * Catalog mode (default, --slice, or --default-slice): builds the static warp graph from
    catalog/world.json (rAthena pre-renewal scripts), computes BFS reachability from --start,
    detects one-way traps (warps with no return path inside the analyzed set), checks engine
    capacity headroom (engine/core.h limits), and lists the 1-hop next expansion ring beyond
    a slice (flagging one-way trap neighbors such as moc_fild20).
  * Converted-map mode (--maps-dir): reads actual converted .rmap/.rinfo files via
    tools/region_gate.py and verifies 8-connected walkable-area reachability, bidirectional
    return paths, and warp landing walkability.

Read-only, stdlib-only. Never touches client assets or claims Miyoo device runtime PASS.
Exit 0 on clean run, 1 on invalid input or (with --strict) unreachable/broken/one-way maps.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from collections import deque
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from region_gate import Region, reach as area_reach, start_node  # noqa: E402
from ro_world import RENEWAL_LAYOUT  # noqa: E402

# Engine static limits from engine/core.h (audited against catalog slices).
ENGINE_LIMITS = {
    "RO_MAX_MOB_DEFS": 1024,
    "RO_MAX_WARPS": 128,
    "RO_MAX_MONSTERS": 384,
    "RO_MAX_NPCS": 128,
}

REGIONAL_HUBS = ("izlude", "geffen", "aldebaran", "payon", "alberta", "morocc", "yuno", "comodo")


def default_slice_maps(repo_root: Path) -> list[str]:
    """Read the canonical default map list from tools/ro_assets.sh --list-maps."""
    script = repo_root / "tools" / "ro_assets.sh"
    res = subprocess.run(["bash", str(script), "--list-maps"], capture_output=True, text=True, check=True)
    return [line.strip().lower() for line in res.stdout.splitlines() if line.strip()]


def bfs_catalog(maps: dict, start: str, allowed: set[str] | None = None) -> tuple[dict[str, int], dict[str, str | None]]:
    """Shortest hop distance and predecessor map via static warps_out."""
    if start not in maps or (allowed is not None and start not in allowed):
        return {}, {}
    dist = {start: 0}
    prev: dict[str, str | None] = {start: None}
    q = deque([start])
    while q:
        u = q.popleft()
        for w in maps.get(u, {}).get("warps_out", ()):
            v = w[2]
            if v not in maps:
                continue
            if allowed is not None and v not in allowed:
                continue
            if v not in dist:
                dist[v] = dist[u] + 1
                prev[v] = u
                q.append(v)
    return dist, prev


def reconstruct_path(prev: dict[str, str | None], target: str) -> list[str] | None:
    if target not in prev:
        return None
    path = []
    cur: str | None = target
    while cur is not None:
        path.append(cur)
        cur = prev[cur]
    path.reverse()
    return path


def analyze_catalog(cat: dict, start: str, slice_maps: list[str] | None = None) -> dict:
    """Analyze reachability, one-way traps, engine capacity, and 1-hop expansion ring."""
    maps = cat["maps"]
    start = start.lower().split(":", 1)[0]
    if start not in maps:
        raise ValueError(f"start map '{start}' not in catalog")

    if slice_maps is not None:
        ordered = list(dict.fromkeys(m.lower() for m in slice_maps))
        unknown = [m for m in ordered if m not in maps]
        if unknown:
            raise ValueError(f"unknown catalog maps: {', '.join(unknown)}")
        allowed: set[str] | None = set(ordered)
        scope_maps = ordered
    else:
        allowed = None
        scope_maps = sorted(k for k, v in maps.items() if v.get("status") == "content")

    dist, prev = bfs_catalog(maps, start, allowed)
    reachable = sorted(dist.keys(), key=lambda m: (dist[m], m))
    unreachable = [m for m in scope_maps if m not in dist]

    # Audit internal warps (edges between maps in scope) for return paths inside scope.
    internal_warps = 0
    external_warps = 0
    one_way_edges: list[dict] = []
    rev_cache: dict[str, dict[str, int]] = {}
    seen_oneway: set[tuple[str, str]] = set()
    for u in reachable:
        for w in maps[u].get("warps_out", ()):
            v = w[2]
            if allowed is not None and v not in allowed:
                external_warps += 1
                continue
            if v not in maps:
                continue
            internal_warps += 1
            if v not in rev_cache:
                rev_cache[v], _ = bfs_catalog(maps, v, allowed)
            if u not in rev_cache[v] and (u, v) not in seen_oneway:
                seen_oneway.add((u, v))
                one_way_edges.append({"from": u, "to": v, "x": w[0], "y": w[1], "dx": w[3], "dy": w[4]})

    # Next 1-hop expansion ring beyond a restricted slice.
    ring: list[dict] = []
    slice_mobs = {int(mid) for m in scope_maps for mid, _ in maps[m].get("spawns", ())}
    if allowed is not None:
        ring_acc: dict[str, dict] = {}
        for u in reachable:
            for w in maps[u].get("warps_out", ()):
                v = w[2]
                if v in allowed or v not in maps:
                    continue
                acc = ring_acc.setdefault(v, {"from_maps": set(), "warps_in": 0})
                acc["from_maps"].add(u)
                acc["warps_in"] += 1
        for v, acc in ring_acc.items():
            entry = maps[v]
            warps_back = sum(1 for w in entry.get("warps_out", ()) if w[2] in allowed)
            v_mobs = {int(mid) for mid, _ in entry.get("spawns", ())}
            ring.append({
                "map": v,
                "region": entry.get("region"),
                "warps_in": acc["warps_in"],
                "warps_back": warps_back,
                "has_return": warps_back > 0,
                "from_maps": sorted(acc["from_maps"]),
                "spawns_total": sum(int(c) for _, c in entry.get("spawns", ())),
                "unique_mobs": len(v_mobs),
                "new_mobs_added": len(v_mobs - slice_mobs),
                "shops": len(entry.get("shops", ())),
                "renewal_layout": v in RENEWAL_LAYOUT,
            })
        ring.sort(key=lambda r: (not r["has_return"], -r["warps_in"], r["map"]))

    # Engine capacity headroom checks across the analyzed scope.
    max_warps_map = max(scope_maps, key=lambda m: len(maps[m].get("warps_out", ())), default=None)
    max_warps = len(maps[max_warps_map].get("warps_out", ())) if max_warps_map else 0
    max_spawns_map = max(scope_maps, key=lambda m: sum(int(c) for _, c in maps[m].get("spawns", ())), default=None)
    max_spawns = sum(int(c) for _, c in maps[max_spawns_map].get("spawns", ())) if max_spawns_map else 0
    max_npcs_map = max(
        scope_maps,
        key=lambda m: sum(int(n) for n in maps[m].get("npcs", {}).values()),
        default=None,
    )
    max_npcs = sum(int(n) for n in maps[max_npcs_map].get("npcs", {}).values()) if max_npcs_map else 0
    capacity_warnings: list[str] = []
    if len(slice_mobs) > ENGINE_LIMITS["RO_MAX_MOB_DEFS"]:
        capacity_warnings.append(
            f"unique_mobs {len(slice_mobs)} exceeds RO_MAX_MOB_DEFS ({ENGINE_LIMITS['RO_MAX_MOB_DEFS']})"
        )
    if max_warps > ENGINE_LIMITS["RO_MAX_WARPS"]:
        capacity_warnings.append(
            f"{max_warps_map}: warps {max_warps} exceeds RO_MAX_WARPS ({ENGINE_LIMITS['RO_MAX_WARPS']})"
        )
    if max_spawns > ENGINE_LIMITS["RO_MAX_MONSTERS"]:
        capacity_warnings.append(
            f"{max_spawns_map}: spawns {max_spawns} exceeds RO_MAX_MONSTERS ({ENGINE_LIMITS['RO_MAX_MONSTERS']})"
        )
    if max_npcs > ENGINE_LIMITS["RO_MAX_NPCS"]:
        capacity_warnings.append(
            f"{max_npcs_map}: npcs {max_npcs} exceeds RO_MAX_NPCS ({ENGINE_LIMITS['RO_MAX_NPCS']})"
        )

    hub_paths = {}
    if allowed is None:
        for hub in REGIONAL_HUBS:
            if hub in maps:
                p = reconstruct_path(prev, hub)
                hub_paths[hub] = {"hops": len(p) - 1, "path": p} if p is not None else None

    return {
        "mode": "catalog_slice" if allowed is not None else "catalog_full",
        "start": start,
        "scope_count": len(scope_maps),
        "reachable_count": len(reachable),
        "unreachable": unreachable,
        "internal_warps": internal_warps,
        "external_warps": external_warps,
        "one_way_edges": one_way_edges,
        "capacity": {
            "unique_mobs": len(slice_mobs),
            "mob_defs_limit": ENGINE_LIMITS["RO_MAX_MOB_DEFS"],
            "max_warps": max_warps,
            "max_warps_map": max_warps_map,
            "max_spawns": max_spawns,
            "max_spawns_map": max_spawns_map,
            "max_npcs": max_npcs,
            "max_npcs_map": max_npcs_map,
            "warnings": capacity_warnings,
        },
        "next_ring": ring,
        "hub_paths": hub_paths,
        "device_runtime": "NOT RUN",
    }


def analyze_converted(maps_dir: Path, start: str) -> dict:
    """Analyze real converted .rmap/.rinfo files on disk at 8-connected walkable-area granularity."""
    if not maps_dir.is_dir():
        raise ValueError(f"maps dir not found: {maps_dir}")
    discovered = sorted({p.stem.lower() for p in maps_dir.glob("*.rmap")} |
                        {p.stem.lower() for p in maps_dir.glob("*.rinfo")})
    if not discovered:
        raise ValueError(f"no converted .rmap/.rinfo files in {maps_dir}")

    region = Region(maps_dir, discovered)
    edges = region.edges()
    failures = dict(region.failures)
    failures["reach"] = []
    failures["return"] = []

    origin = None
    try:
        origin = start_node(region, start.lower())
    except ValueError as exc:
        failures["reach"].append(str(exc))

    reachable_maps: list[str] = []
    unreachable_maps: list[str] = []
    internal_warps = 0
    if origin is not None:
        reached = area_reach(edges, origin)
        reached_names = {node[0] for node in reached}
        reachable_maps = sorted(m for m in discovered if m in reached_names)
        unreachable_maps = sorted(m for m in discovered if m in region.grid and m not in reached_names)
        for m in unreachable_maps:
            failures["reach"].append(f"{m}: not reachable from {start}")
        back: dict[tuple[str, int], set[tuple[str, int]]] = {}
        seen_labels: set[str] = set()
        for node in sorted(reached):
            for label, nxt in edges.get(node, ()):
                if label not in seen_labels:
                    seen_labels.add(label)
                    internal_warps += 1
                if nxt not in back:
                    back[nxt] = area_reach(edges, nxt)
                if node not in back[nxt]:
                    failures["return"].append(f"{label}: no way back")
    else:
        unreachable_maps = sorted(region.grid.keys())

    return {
        "mode": "converted_maps",
        "maps_dir": str(maps_dir),
        "start": start.lower(),
        "converted_count": len(discovered),
        "converted_maps": discovered,
        "reachable_count": len(reachable_maps),
        "reachable_maps": reachable_maps,
        "unreachable": unreachable_maps,
        "internal_warps": internal_warps,
        "external_warps": len(region.gaps),
        "external_warp_labels": region.gaps,
        "failures": failures,
        "device_runtime": "NOT RUN",
    }


def print_catalog_report(rep: dict) -> None:
    print(f"world_graph ({rep['mode']}): start={rep['start']}, "
          f"reachable={rep['reachable_count']}/{rep['scope_count']} maps, "
          f"internal_warps={rep['internal_warps']}, external_warps={rep['external_warps']}, "
          f"one_way_edges={len(rep['one_way_edges'])}")
    cap = rep["capacity"]
    print(f"capacity: unique_mobs={cap['unique_mobs']}/{cap['mob_defs_limit']}, "
          f"max_warps={cap['max_warps']} ({cap['max_warps_map']}), "
          f"max_spawns={cap['max_spawns']} ({cap['max_spawns_map']}), "
          f"max_npcs={cap['max_npcs']} ({cap['max_npcs_map']})")
    for w in cap["warnings"]:
        print(f"  capacity-warn: {w}")
    if rep["unreachable"]:
        print(f"unreachable ({len(rep['unreachable'])}): {', '.join(rep['unreachable'][:20])}"
              + (" ..." if len(rep["unreachable"]) > 20 else ""))
    if rep["one_way_edges"]:
        print(f"one-way warps ({len(rep['one_way_edges'])}):")
        for e in rep["one_way_edges"][:20]:
            print(f"  {e['from']} -> {e['to']} ({e['x']},{e['y']} -> {e['dx']},{e['dy']})")
    if rep["next_ring"]:
        safe = [r for r in rep["next_ring"] if r["has_return"]]
        traps = [r for r in rep["next_ring"] if not r["has_return"]]
        print(f"next 1-hop ring: {len(rep['next_ring'])} maps ({len(safe)} bidirectional, {len(traps)} one-way traps)")
        for r in rep["next_ring"]:
            flag = " [ONE-WAY TRAP]" if not r["has_return"] else ""
            if r["renewal_layout"]:
                flag += " [RENEWAL_LAYOUT]"
            print(f"  {r['map']:<14} region={str(r['region']):<12} in={r['warps_in']} back={r['warps_back']} "
                  f"spawns={r['spawns_total']:<4} +mobs={r['new_mobs_added']:<2} from={','.join(r['from_maps'])}{flag}")
    if rep["hub_paths"]:
        print("regional hub shortest static-warp paths:")
        for hub, info in rep["hub_paths"].items():
            if info is None:
                print(f"  {hub:<12} unreachable via static warps")
            else:
                print(f"  {hub:<12} {info['hops']:>2} hops: {' -> '.join(info['path'])}")
    print(f"device_runtime: {rep['device_runtime']}")


def print_converted_report(rep: dict) -> None:
    fails = rep["failures"]
    print(f"world_graph (converted_maps): dir={rep['maps_dir']}, start={rep['start']}, "
          f"reachable={rep['reachable_count']}/{rep['converted_count']} maps, "
          f"internal_warps={rep['internal_warps']}, external_warps={rep['external_warps']}")
    for k in ("files", "warps", "reach", "return"):
        status = "FAIL" if fails[k] else "PASS"
        print(f"  {k:<8} {status}")
        for line in fails[k]:
            print(f"           - {line}")
    print(f"device_runtime: {rep['device_runtime']}")


def has_strict_failure(rep: dict) -> bool:
    if rep["mode"] == "converted_maps":
        return any(rep["failures"][k] for k in ("files", "warps", "reach", "return"))
    return bool(rep["unreachable"] or rep["one_way_edges"])


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--catalog", type=Path, default=Path("catalog/world.json"))
    ap.add_argument("--start", default="prontera", help="start map (or MAP:X,Y with --maps-dir)")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--default-slice", action="store_true",
                   help="analyze the canonical default map slice from tools/ro_assets.sh --list-maps")
    g.add_argument("--slice", nargs="+", metavar="MAP", help="analyze a specific map subset in catalog/world.json")
    g.add_argument("--maps-dir", type=Path, help="analyze converted .rmap/.rinfo files at walkable-area granularity")
    ap.add_argument("--json", type=Path, help="write JSON report here (use - for stdout)")
    ap.add_argument("--strict", action="store_true", help="exit 1 if unreachable maps, broken warps, or one-way traps exist")
    args = ap.parse_args(argv)

    try:
        if args.maps_dir is not None:
            rep = analyze_converted(args.maps_dir, args.start)
        else:
            if not args.catalog.is_file():
                raise ValueError(f"catalog not found: {args.catalog}")
            cat = json.loads(args.catalog.read_text(encoding="utf-8"))
            if args.default_slice:
                slice_maps = default_slice_maps(TOOLS_DIR.parent)
            else:
                slice_maps = args.slice
            rep = analyze_catalog(cat, args.start, slice_maps)
    except (ValueError, subprocess.CalledProcessError, OSError) as exc:
        print(f"world_graph: {exc}", file=sys.stderr)
        return 1

    if args.json is not None:
        blob = json.dumps(rep, indent=2) + "\n"
        if str(args.json) == "-":
            sys.stdout.write(blob)
        else:
            args.json.parent.mkdir(parents=True, exist_ok=True)
            args.json.write_text(blob, encoding="utf-8")
    if args.json is None or str(args.json) != "-":
        if rep["mode"] == "converted_maps":
            print_converted_report(rep)
        else:
            print_catalog_report(rep)

    if args.strict and has_strict_failure(rep):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
