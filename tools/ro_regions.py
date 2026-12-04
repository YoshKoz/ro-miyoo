#!/usr/bin/env python3
"""Named connected pre-renewal region profiles for incremental world expansion (#161).

  python3 tools/ro_regions.py --list
  python3 tools/ro_regions.py --region geffen
  python3 tools/ro_regions.py --verify [--catalog catalog/world.json]

Every profile starts at Prontera and contains only maps that are 100% reachable from
`prontera` via static warps with zero one-way traps (verified against catalog/world.json).
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import deque
from pathlib import Path

MULTI_MAP_RE = re.compile(r"_cas\d+$|^nguild_|^pvp_|^gld_dun|^arena_room$|^prt_are_in$|^n_castle$")

PRONTERA = (
    "prontera", "prt_fild00", "prt_fild01", "prt_fild02", "prt_fild03", "prt_fild04",
    "prt_fild05", "prt_fild06", "prt_fild07", "prt_fild08", "prt_fild09", "prt_in",
    "izlude", "izlude_in", "prt_church", "prt_castle", "prt_monk", "prt_gld",
    "prt_maze01", "gef_fild01", "gef_fild02", "mjolnir_09", "mjolnir_10", "mjolnir_11", "moc_fild01",
)

GEFFEN_ADD = (
    "gef_fild00", "gef_fild03", "gef_fild04", "gef_fild05", "gef_fild07", "gef_fild09",
    "geffen", "geffen_in", "gef_tower", "gef_dun00", "gef_dun01", "gef_dun02",
)

GLASTHEIM_ADD = (
    "gef_fild06", "glast_01", "gl_church", "gl_chyard", "gl_dun01", "gl_dun02",
    "gl_in01", "gl_knt01", "gl_knt02", "gl_prison", "gl_prison1",
    "gl_sew01", "gl_sew02", "gl_sew03", "gl_sew04", "gl_step",
)

PAYON_ADD = (
    "moc_fild02", "moc_fild03", "pay_gld", "payon", "payon_in01", "payon_in02", "payon_in03",
    "pay_arche", "pay_dun00", "pay_dun01", "pay_dun02", "pay_fild01", "pay_fild04", "pay_fild08",
)

ALDEBARAN_ADD = (
    "mjolnir_12", "aldebaran", "aldeba_in", "c_tower1", "c_tower2", "c_tower3",
    "alde_dun01", "alde_dun02", "alde_dun03", "mjolnir_08", "mjolnir_05", "mjolnir_07",
)

JUNO_ADD = (
    "yuno_fild01", "yuno_fild02", "yuno_fild03", "yuno_fild04", "yuno_fild05", "yuno_fild06",
    "yuno_fild07", "yuno_fild08", "yuno_fild09", "yuno_fild10", "yuno_fild11", "yuno_fild12",
    "ein_fild06", "ein_fild07", "yuno", "yuno_in01", "yuno_in02", "yuno_in03", "yuno_in04",
    "yuno_in05", "yuno_pre",
)

ALBERTA_ADD = (
    "pay_fild11", "pay_fild02", "pay_fild03", "alberta", "alberta_in",
)


def _dedup(*groups: tuple[str, ...]) -> tuple[str, ...]:
    return tuple(dict.fromkeys(m for g in groups for m in g))


REGIONS: dict[str, tuple[str, ...]] = {
    "prontera": PRONTERA,
    "geffen": _dedup(PRONTERA, GEFFEN_ADD),
    "glastheim": _dedup(PRONTERA, GEFFEN_ADD, GLASTHEIM_ADD),
    "payon": _dedup(PRONTERA, PAYON_ADD),
    "alberta": _dedup(PRONTERA, PAYON_ADD, ALBERTA_ADD),
    "aldebaran": _dedup(PRONTERA, ALDEBARAN_ADD),
    "juno": _dedup(PRONTERA, ALDEBARAN_ADD, JUNO_ADD),
    "midgard": _dedup(PRONTERA, GEFFEN_ADD, PAYON_ADD, ALDEBARAN_ADD, ALBERTA_ADD),
}


def prontera_world_scc(cat: dict, start: str = "prontera") -> tuple[str, ...]:
    """Compute the full single-player strongly connected component reachable from start (0 one-way traps)."""
    sp = {k: v for k, v in cat["maps"].items() if v.get("status") == "content" and not MULTI_MAP_RE.search(k)}
    if start not in sp:
        return ()
    fwd = {start}
    q = deque([start])
    while q:
        u = q.popleft()
        for w in sp[u].get("warps_out", ()):
            v = w[2]
            if v in sp and v not in fwd:
                fwd.add(v)
                q.append(v)
    rev: dict[str, list[str]] = {u: [] for u in fwd}
    for u in fwd:
        for w in sp[u].get("warps_out", ()):
            if w[2] in fwd:
                rev[w[2]].append(u)
    scc = {start}
    q = deque([start])
    while q:
        u = q.popleft()
        for p in rev[u]:
            if p not in scc:
                scc.add(p)
                q.append(p)
    return tuple([start] + sorted(scc - {start}))


def all_sp_maps(cat: dict, start: str = "prontera") -> tuple[str, ...]:
    """Return all single-player content maps in catalog/world.json (526 maps, start first)."""
    sp = sorted(k for k, v in cat["maps"].items()
                if v.get("status") == "content" and not MULTI_MAP_RE.search(k))
    if start in sp:
        return tuple([start] + [m for m in sp if m != start])
    return tuple(sp)


def resolve_region(name: str, cat: dict | None = None) -> tuple[str, ...]:
    if name in ("world", "all_sp"):
        if cat is None:
            raise ValueError(f"region '{name}' requires catalog/world.json")
        return prontera_world_scc(cat) if name == "world" else all_sp_maps(cat)
    return REGIONS[name]


def verify_profile(cat: dict, name: str, start: str = "prontera") -> dict:
    """Verify 100% reachability from start and 0 one-way traps inside the profile."""
    maps = cat["maps"]
    profile = resolve_region(name, cat)
    allowed = set(profile)
    unknown = sorted(m for m in allowed if m not in maps)
    if unknown:
        return {"region": name, "ok": False, "unknown": unknown, "unreachable": [], "one_way": []}

    seen = {start}
    q = deque([start])
    while q:
        u = q.popleft()
        for w in maps[u].get("warps_out", ()):
            v = w[2]
            if v in allowed and v not in seen:
                seen.add(v)
                q.append(v)

    unreachable = sorted(allowed - seen)
    one_way: list[tuple[str, str]] = []
    rev_cache: dict[str, set[str]] = {}
    internal_warps = 0
    for u in sorted(seen):
        for w in maps[u].get("warps_out", ()):
            v = w[2]
            if v not in allowed:
                continue
            internal_warps += 1
            if v not in rev_cache:
                rs = {v}
                rq = deque([v])
                while rq:
                    x = rq.popleft()
                    for rw in maps[x].get("warps_out", ()):
                        if rw[2] in allowed and rw[2] not in rs:
                            rs.add(rw[2])
                            rq.append(rw[2])
                rev_cache[v] = rs
            if u not in rev_cache[v] and (u, v) not in one_way:
                one_way.append((u, v))

    unique_mobs = len({int(mid) for m in profile for mid, _ in maps[m].get("spawns", ())})
    return {
        "region": name,
        "maps": len(profile),
        "reachable": len(seen),
        "unknown": unknown,
        "unreachable": unreachable,
        "one_way": one_way,
        "internal_warps": internal_warps,
        "unique_mobs": unique_mobs,
        "ok": not unknown and not unreachable and not one_way,
    }


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--catalog", type=Path, default=Path("catalog/world.json"))
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--list", action="store_true", help="list named region profiles")
    g.add_argument("--region", choices=sorted(list(REGIONS.keys()) + ["world", "all_sp"]),
                   help="print maps in the given region profile")
    g.add_argument("--verify", action="store_true", help="verify all profiles against catalog/world.json")
    args = ap.parse_args(argv)

    if args.list:
        for name, mlist in REGIONS.items():
            print(f"{name:<12} {len(mlist):>3} maps")
        if args.catalog.is_file():
            cat = json.loads(args.catalog.read_text(encoding="utf-8"))
            print(f"{'world':<12} {len(prontera_world_scc(cat)):>3} maps")
            print(f"{'all_sp':<12} {len(all_sp_maps(cat)):>3} maps")
        return 0
    if args.region:
        cat = json.loads(args.catalog.read_text(encoding="utf-8")) if args.region in ("world", "all_sp") else None
        for m in resolve_region(args.region, cat):
            print(m)
        return 0

    if not args.catalog.is_file():
        print(f"ro_regions: catalog not found: {args.catalog}", file=sys.stderr)
        return 1
    cat = json.loads(args.catalog.read_text(encoding="utf-8"))
    failed = 0
    for name in list(REGIONS.keys()) + ["world"]:
        r = verify_profile(cat, name)
        status = "PASS" if r["ok"] else "FAIL"
        print(f"{name:<12} {status}  maps={r['reachable']}/{r['maps']}  warps={r['internal_warps']}  "
              f"mobs={r['unique_mobs']}  one_way={len(r['one_way'])}")
        if not r["ok"]:
            failed += 1
            if r["unreachable"]:
                print(f"  unreachable: {', '.join(r['unreachable'])}", file=sys.stderr)
            if r["one_way"]:
                print(f"  one_way: {r['one_way']}", file=sys.stderr)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
