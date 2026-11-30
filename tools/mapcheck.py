#!/usr/bin/env python3
"""Compare the world catalogue (catalog/world.json) with what the game actually carries.

  python3 tools/mapcheck.py [--catalog catalog/world.json] --conv data/conv [--json out.json]
  python3 tools/mapcheck.py [--catalog catalog/world.json] --slice MAP [MAP ...]

--conv reads every converted map (data/conv/maps/MAP.rinfo, written by tools/ro_db.py) and compares its
warps, spawns and shop NPCs with the catalogue. That is the real check: it sees every warp ro_db.py
dropped, for whatever reason. Per map it also reports the size on SD of the files build.sh stages.

--slice needs no converted data: it lists the catalogue warps that leave the given map set, which is
what ro_db.py drops by design ("only warps whose destination is one of the given maps are kept").

Maps in RENEWAL_LAYOUT (tools/ro_world.py) take their warps from the renewal map, which the pre-re catalogue does
not hold; their warp gaps are listed as "renewal layout" and not counted as dropped.

Gaps are reported, never hidden. RAM at load needs the engine and is not measured here (NOT RUN).
Exit code 1 when a converted map is not in the catalogue or a .rinfo cannot be read.
"""
from __future__ import annotations

import argparse
import json
import struct
import sys
from collections import Counter
from pathlib import Path

from ro_world import RENEWAL_LAYOUT

STAGED = (".rmap", ".rgnd", "_ground.png", ".rdec", ".rinfo")   # what build.sh copies per map


def read_rinfo(path: Path) -> dict:
    """data/conv/maps/MAP.rinfo, layout in tools/ro_db.py."""
    b = path.read_bytes()
    if b[:4] != b"RINF":
        raise ValueError(f"{path}: not a RINF file")
    o = 4 + 16
    if o + 2 > len(b):
        raise ValueError(f"{path}: truncated spawn count")
    (n,) = struct.unpack_from("<H", b, o)
    o += 2
    spawns = []
    for _ in range(n):
        if o + 20 > len(b):
            raise ValueError(f"{path}: truncated spawn record")
        mob, count = struct.unpack_from("<HH", b, o)
        spawns.append([mob, count])
        o += 20
    if o + 2 > len(b):
        raise ValueError(f"{path}: truncated warp count")
    (n,) = struct.unpack_from("<H", b, o)
    o += 2
    warps = []
    for _ in range(n):
        if o + 28 > len(b):
            raise ValueError(f"{path}: truncated warp record")
        dest = b[o + 8:o + 24].split(b"\0")[0].decode("ascii", "replace")
        warps.append(dest)
        o += 28
    if o + 2 > len(b):
        raise ValueError(f"{path}: truncated NPC count")
    (n,) = struct.unpack_from("<H", b, o)
    o += 2
    shops = 0
    for _ in range(n):
        if o + 54 > len(b):
            raise ValueError(f"{path}: truncated NPC record")
        n_shop = b[o + 53]
        if o + 54 + 2 * n_shop > len(b):
            raise ValueError(f"{path}: truncated shop items")
        shops += 1
        o += 54 + 2 * n_shop
    if o != len(b):
        raise ValueError(f"{path}: {len(b) - o} trailing bytes")
    return {"spawns": spawns, "warps": warps, "shops": shops}


def dropped(catalogue_dests: list[str], kept: list[str]) -> Counter:
    return Counter(catalogue_dests) - Counter(kept)


def check_conv(cat: dict, conv: Path) -> tuple[list[dict], list[str]]:
    maps = cat["maps"]
    rows, errors = [], []
    maps_dir = conv / "maps"
    if not maps_dir.is_dir():
        return [], [f"{maps_dir}: missing maps directory"]
    rmaps = sorted(maps_dir.glob("*.rmap"))
    rinfos = sorted(maps_dir.glob("*.rinfo"))
    if not rmaps and not rinfos:
        return [], [f"{maps_dir}: empty map inventory"]
    for rmap in rmaps:
        m = rmap.stem
        rinfo_path = maps_dir / f"{m}.rinfo"
        if not rinfo_path.is_file():
            errors.append(f"{rinfo_path.name}: missing for {rmap.name}")
    errors.sort()
    for f in rinfos:
        m = f.stem
        e = maps.get(m)
        if e is None:
            errors.append(f"{m}: converted but not in the catalogue")
            continue
        try:
            r = read_rinfo(f)
        except (ValueError, struct.error, OSError) as ex:
            errors.append(str(ex))
            continue
        dests = [w[2] for w in e["warps_out"]]
        cat_spawns = Counter(mob for mob, _ in e["spawns"])
        got_spawns = Counter(mob for mob, _ in r["spawns"])
        size = sum((conv / "maps" / f"{m}{x}").stat().st_size for x in STAGED if (conv / "maps" / f"{m}{x}").is_file())
        decor = conv / "decor" / m
        size += sum(p.stat().st_size for p in decor.glob("*.png")) if decor.is_dir() else 0
        gap = dict(sorted(dropped(dests, r["warps"]).items()))
        renewal = m in RENEWAL_LAYOUT
        rows.append({
            "map": m,
            "warps": [len(r["warps"]), len(dests)],
            "warps_dropped": {} if renewal else gap,
            "warps_layout": gap if renewal else {},
            "warps_extra": dict(sorted((Counter(r["warps"]) - Counter(dests)).items())),
            "spawns": [len(r["spawns"]), len(e["spawns"])],
            "mobs_missing": sorted((cat_spawns - got_spawns).keys()),
            "shops": [r["shops"], len(e["shops"])],
            "sd_bytes": size,
        })
    return rows, errors


def check_slice(cat: dict, slice_maps: list[str]) -> tuple[list[dict], list[str]]:
    maps = cat["maps"]
    want = {m.lower() for m in slice_maps}
    rows, errors = [], []
    for m in sorted(want):
        e = maps.get(m)
        if e is None:
            errors.append(f"{m}: not in the catalogue")
            continue
        dests = [w[2] for w in e["warps_out"]]
        kept = [d for d in dests if d in want]
        rows.append({"map": m, "warps": [len(kept), len(dests)],
                     "warps_dropped": dict(sorted(dropped(dests, kept).items())),
                     "spawns": [None, len(e["spawns"])], "shops": [None, len(e["shops"])]})
    return rows, errors


def report(cat: dict, rows: list[dict], errors: list[str], mode: str) -> None:
    t = cat["totals"]
    ref = cat["reference"]
    grf = ref["grf_sha256"][:16] if ref["grf_sha256"] else "NOT RUN (no hash)"
    print(f"catalogue: rAthena {(ref['rathena_commit'] or '?')[:10]}, data.grf {grf}, "
          f"{t['maps_content']} maps with content")
    for r in rows:
        line = f"{r['map']:<14} warps {r['warps'][0]}/{r['warps'][1]}"
        if r["spawns"][0] is not None:
            line += f"  spawns {r['spawns'][0]}/{r['spawns'][1]}  shops {r['shops'][0]}/{r['shops'][1]}"
            line += f"  {r['sd_bytes'] / 1e6:.1f} MB"
        gaps = [f"-> {d} x{n}" for d, n in r["warps_dropped"].items()]
        gaps += [f"extra -> {d} x{n}" for d, n in r.get("warps_extra", {}).items()]
        gaps += [f"renewal layout -> {d} x{n}" for d, n in r.get("warps_layout", {}).items()]
        gaps += [f"mob {i} missing" for i in r.get("mobs_missing", [])]
        print(line + ("  dropped: " + ", ".join(gaps) if gaps else ""))
    n_drop = sum(sum(r["warps_dropped"].values()) for r in rows)
    print(f"{mode}: {len(rows)}/{t['maps_content']} maps, {n_drop} catalogue warps dropped, "
          f"{len(errors)} errors; RAM at load NOT RUN")
    for e in errors:
        print(f"  error: {e}", file=sys.stderr)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--catalog", type=Path, default=Path("catalog/world.json"))
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--conv", type=Path, help="converted data dir (data/conv)")
    g.add_argument("--slice", nargs="+", metavar="MAP", help="map set to check without converted data")
    ap.add_argument("--json", type=Path, help="also write the rows as JSON")
    a = ap.parse_args()
    cat = json.loads(a.catalog.read_text(encoding="utf-8"))
    if a.conv:
        rows, errors = check_conv(cat, a.conv)
        mode = "conv"
    else:
        rows, errors = check_slice(cat, a.slice)
        mode = "slice"
    report(cat, rows, errors, mode)
    if a.json:
        a.json.write_text(json.dumps({"mode": mode, "rows": rows, "errors": errors}, indent=1) + "\n")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
