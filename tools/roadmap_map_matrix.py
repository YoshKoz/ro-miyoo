#!/usr/bin/env python3
"""W2/W3/W4: create an evidence-driven map/yaw/spawn audit queue.

Read-only: only aggregate catalogue counts, file presence and sizes.
No client graphics/saves/audio are copied into outputs or commits.
A planned test is always NOT_RUN, never PASS.
"""
import argparse
import json
from pathlib import Path
import sys
from datetime import datetime, timezone

REQUIRED = (".rmap", ".rinfo")
OPTIONAL = (".rgnd", ".rdec", "_ground.png")
PENDING = "NOT_RUN"
ISSUES = {"map": 161, "monster": 162, "resources": 160}

def plan(catalog, conv, selected, all_catalog=False):
    maps = catalog["maps"]
    convmap = conv / "maps" if conv else None
    discovered = ({p.stem for p in convmap.glob("*.rinfo")} |
                  {p.stem for p in convmap.glob("*.rmap")}) if convmap and convmap.exists() else set()
    if selected:
        chosen = sorted(set(selected))
    elif all_catalog:
        chosen = sorted(k for k, v in maps.items() if v.get("status") == "content")
    else:
        chosen = sorted(discovered)
    if not chosen:
        raise ValueError("No map candidates: use --conv with converted maps or --map MAP")
    rows = []
    for name in chosen:
        if name not in maps:
            raise ValueError("Unknown map in catalogue: " + name)
        meta = maps[name]
        spawns = [{"mob_id": int(m), "catalog_count": int(n), "status": PENDING,
                   "evidence": None} for m, n in meta.get("spawns", [])]
        files = {}
        for suffix in REQUIRED + OPTIONAL:
            p = convmap / (name + suffix) if convmap else None
            files[suffix] = {"exists": p.is_file() if p else False,
                             "bytes": p.stat().st_size if p and p.is_file() else None,
                             "verified_in_game": PENDING}
        # Only a capacity estimate: not loaded RAM. The decor directory can be large.
        decor = conv / "decor" / name if conv else None
        decor_count = 0
        decor_bytes = 0
        if decor and decor.is_dir():
            for p in decor.glob("*.png"):
                if p.is_file():
                    decor_count += 1
                    decor_bytes += p.stat().st_size
        gaps = [s for s in REQUIRED if not files[s]["exists"]]
        rows.append({
            "map": name, "issues": ISSUES, "region": meta.get("region"),
            "catalogue": {"warp_links": len(meta.get("warps_out", [])),
                          "spawn_lines": len(spawns),
                          "spawn_total": sum(x["catalog_count"] for x in spawns),
                          "unique_mob_species": len({x["mob_id"] for x in spawns})},
            "converted_files": files,
            "decor_png_count": decor_count, "decor_png_bytes_on_disk": decor_bytes,
            "missing_required_files": gaps,
            "warp_validation": PENDING,
            "asset_load": PENDING,
            "map_load": PENDING,
            "visual_object_audit": PENDING,
            "spawn_validation": spawns,
            "high_density_spawn_stress": PENDING,
            "map_transition_soak": PENDING,
            "ram_peak_device_mib": None, "ram_device_status": PENDING,
            "fps_device": None, "fps_device_status": PENDING,
            "camera_steps": [{"step": i, "sprite_dir": i // 2, "host_render": PENDING,
                              "visual": PENDING, "device": PENDING,
                              "evidence": None} for i in range(16)],
            "acceptance": "NOT_RUN",
            "next_action": (
                "Convert and stage required map files" if gaps
                else "Run mapcheck / region_gate, then host all-yaw and spawn/asset tests"
            ),
        })
    return {
        "schema": 1, "parent_roadmap_issues": [160, 161, 162],
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "result": "NOT_RUN",
        "scope": "catalogue inventory and upcoming test work, NOT runtime validation",
        "limits": {"device_rss_mib": 48, "device_fps_target": 60},
        "map_count": len(rows),
        "camera_cells": len(rows) * 16,
        "monster_spawn_lines": sum(len(r["spawn_validation"]) for r in rows),
        "maps": rows,
    }

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--catalog", type=Path, default=Path("catalog/world.json"))
    ap.add_argument("--conv", type=Path, default=Path("data/conv"))
    ap.add_argument("--map", action="append", default=[], help="Map name, repeatable")
    ap.add_argument("--all-catalog", action="store_true", help="Plan all content maps, including unconverted")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    if not args.catalog.is_file():
        ap.error("Catalogue absent; cannot assert what exists")
    try:
        catalogue = json.loads(args.catalog.read_text())
        result = plan(catalogue, args.conv, args.map, args.all_catalog)
    except (ValueError, KeyError) as err:
        ap.error(str(err))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n")
    print("Roadmap W2/W3/W4 audit queue:", result["map_count"],
          "maps /", result["camera_cells"], "camera cells /",
          result["monster_spawn_lines"], "spawn lines")
    print("Recorded: NOT_RUN (no map rendered or device sampled)")
    print("Output:", args.out)
    return 0

if __name__ == "__main__":
    sys.exit(main())
