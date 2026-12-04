#!/usr/bin/env python3
"""
ro_mob_scan.py — Standalone rAthena pre-renewal monster spawn scanner for RO Miyoo (WP-07).

Scans rAthena npc/pre-re/mobs spawn scripts for a given map list, extracts all
unique monster IDs and spawn counts, and optionally resolves AegisName + Name
from rAthena db/pre-re/mob_db.yml without requiring third-party YAML packages.

Usage:
  python3 ro_mob_scan.py --spawns /path/to/rathena/npc/pre-re/mobs \
      --mob-db /path/to/rathena/db/pre-re/mob_db.yml \
      --maps prontera prt_fild01 prt_fild08 izlude
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Set, Tuple

DEFAULT_MAPS = [
    "prontera",
    "prt_fild01",
    "prt_fild02",
    "prt_fild03",
    "prt_fild04",
    "prt_fild05",
    "prt_fild06",
    "prt_fild07",
    "prt_fild08",
    "prt_in",
    "izlude",
    "izlude_in",
    "prt_church",
    "prt_castle",
    "prt_fild00",
    "prt_fild09",
    "prt_monk",
    "prt_gld",
    "prt_maze01",
    "gef_fild01",
    "gef_fild02",
    "mjolnir_09",
    "mjolnir_10",
    "mjolnir_11",
    "moc_fild01",
]

# rAthena writes most spawns as `map,x,y<TAB>monster<TAB>Name<TAB>id,amount` and the
# area variant as `map,x,y,xs,ys<TAB>monster<...>`. Both must parse.
SPAWN_LINE_RE = re.compile(
    r"^\s*([A-Za-z0-9_@-]+)\s*,\s*(\d+)\s*,\s*(\d+)"
    r"(?:\s*,\s*\d+){0,2}"
    r"(?:%TAB%|\t|\s+)"
    r"(boss_monster|monster)"
    r"(?:%TAB%|\t|\s+)"
    r"(.*?)"
    r"(?:%TAB%|\t|\s+)"
    r"(\d+)\s*,\s*(\d+)",
    re.IGNORECASE,
)


def _yaml_without_comment(line: str) -> str:
    quote = None
    escaped = False
    for index, char in enumerate(line):
        if escaped:
            escaped = False
            continue
        if quote == '"' and char == "\\":
            escaped = True
        elif char == quote:
            quote = None
        elif quote is None and char in ("'", '"'):
            quote = char
        elif quote is None and char == "#":
            return line[:index]
    return line


def _yaml_scalar(value: str) -> str:
    value = value.strip()
    if len(value) >= 2 and value[0] == value[-1] == "'":
        return value[1:-1].replace("''", "'")
    if value.startswith('"') and value.endswith('"'):
        return json.loads(value)
    return value


def parse_mob_db_yml(mob_db_path: Path) -> Dict[int, Dict[str, str]]:
    """
    Minimal zero-dependency parser for rAthena mob_db.yml (Id, AegisName, Name).
    Handles standard rAthena YAML list items starting with '- Id:'.
    """
    mobs: Dict[int, Dict[str, str]] = {}
    if not mob_db_path.is_file():
        return mobs

    current_id: Optional[int] = None
    current_aegis: str = ""
    current_name: str = ""

    def flush() -> None:
        if current_id is not None:
            mobs[current_id] = {
                "aegis_name": current_aegis,
                "name": current_name,
            }

    with mob_db_path.open("r", encoding="utf-8", errors="replace") as fh:
        for raw_line in fh:
            line = _yaml_without_comment(raw_line).rstrip()
            if not line.strip():
                continue

            m_id = re.match(r"^\s*-\s*Id:\s*(\d+)\s*$", line)
            if m_id:
                flush()
                current_id = int(m_id.group(1))
                current_aegis = ""
                current_name = ""
                continue

            if current_id is None:
                continue

            m_aegis = re.match(r"^\s+AegisName:\s*(.*?)\s*$", line)
            if m_aegis:
                current_aegis = _yaml_scalar(m_aegis.group(1))
                continue

            m_name = re.match(r"^\s+Name:\s*(.*?)\s*$", line)
            if m_name:
                current_name = _yaml_scalar(m_name.group(1))
                continue

    flush()
    return mobs


def scan_spawn_text(
    lines: Iterable[str],
    allowed_maps: Optional[Set[str]] = None,
) -> Dict[str, Dict[int, Dict[str, object]]]:
    """
    Parses rAthena spawn lines and returns:
      { map_name: { mob_id: { "count": int, "boss": bool, "script_names": [str] } } }
    """
    by_map: Dict[str, Dict[int, Dict[str, object]]] = {}

    for raw in lines:
        line = raw.strip()
        if not line or line.startswith("//"):
            continue
        # Strip inline // comments while avoiding breaking URLs (none in spawns)
        if "//" in line:
            line = line.split("//", 1)[0].strip()
        m = SPAWN_LINE_RE.match(line)
        if not m:
            continue

        map_name = m.group(1).lower()
        if allowed_maps is not None and map_name not in allowed_maps:
            continue

        kind = m.group(4).lower()
        mob_name = m.group(5).strip()
        mob_id = int(m.group(6))
        amount = int(m.group(7))

        map_entry = by_map.setdefault(map_name, {})
        mob_entry = map_entry.setdefault(
            mob_id,
            {"count": 0, "boss": False, "script_names": []},
        )
        mob_entry["count"] = int(mob_entry["count"]) + amount
        if kind == "boss_monster":
            mob_entry["boss"] = True
        names: List[str] = mob_entry["script_names"]  # type: ignore[assignment]
        if mob_name and mob_name not in names:
            names.append(mob_name)

    return by_map


def collect_spawns(
    spawn_paths: List[Path],
    allowed_maps: Optional[Set[str]],
    mob_db: Dict[int, Dict[str, str]],
) -> Dict[str, object]:
    merged: Dict[str, Dict[int, Dict[str, object]]] = {}

    files: List[Path] = []
    for p in spawn_paths:
        if p.is_dir():
            files.extend(sorted(p.rglob("*.txt")))
        elif p.is_file():
            files.append(p)

    files = list(dict.fromkeys(path.resolve() for path in files))

    for file_path in files:
        with file_path.open("r", encoding="utf-8", errors="replace") as fh:
            parsed = scan_spawn_text(fh, allowed_maps=allowed_maps)
        for map_name, mobs in parsed.items():
            dst_map = merged.setdefault(map_name, {})
            for mob_id, info in mobs.items():
                dst = dst_map.setdefault(
                    mob_id, {"count": 0, "boss": False, "script_names": []}
                )
                dst["count"] = int(dst["count"]) + int(info["count"])
                dst["boss"] = bool(dst["boss"]) or bool(info["boss"])
                dst_names: List[str] = dst["script_names"]  # type: ignore[assignment]
                for n in info["script_names"]:  # type: ignore[attr-defined]
                    if n not in dst_names:
                        dst_names.append(n)

    unique_mobs: Dict[int, Dict[str, object]] = {}
    for map_name, mobs in sorted(merged.items()):
        for mob_id, info in mobs.items():
            db_entry = mob_db.get(mob_id, {})
            u = unique_mobs.setdefault(
                mob_id,
                {
                    "id": mob_id,
                    "aegis_name": db_entry.get("aegis_name", ""),
                    "name": db_entry.get("name", "")
                    or (info["script_names"][0] if info["script_names"] else str(mob_id)),
                    "total_amount": 0,
                    "boss": False,
                    "maps": [],
                },
            )
            u["total_amount"] = int(u["total_amount"]) + int(info["count"])
            u["boss"] = bool(u["boss"]) or bool(info["boss"])
            maps_list: List[str] = u["maps"]  # type: ignore[assignment]
            if map_name not in maps_list:
                maps_list.append(map_name)

    return {
        "maps": {m: merged[m] for m in sorted(merged)},
        "unique_mobs": [unique_mobs[mid] for mid in sorted(unique_mobs)],
    }


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Scan rAthena monster spawns for an RO Miyoo map slice."
    )
    parser.add_argument(
        "--spawns",
        nargs="+",
        required=True,
        help="Path(s) to rAthena mob spawn .txt files or directories.",
    )
    parser.add_argument(
        "--mob-db",
        type=Path,
        default=None,
        help="Optional path to rAthena db/pre-re/mob_db.yml.",
    )
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument(
        "--maps",
        nargs="+",
        default=DEFAULT_MAPS,
        help="Map names to include (defaults to the 14-map Prontera/Izlude slice).",
    )
    selection.add_argument(
        "--all-maps",
        action="store_true",
        help="Include all maps found in --spawns instead of filtering by --maps.",
    )
    parser.add_argument(
        "--format",
        choices=["text", "json", "aegis"],
        default="text",
        help="Output format (text summary, JSON manifest, or AegisName list).",
    )
    args = parser.parse_args(argv)

    spawn_paths = [Path(value) for value in args.spawns]
    missing = [str(path) for path in spawn_paths if not (path.is_file() or path.is_dir())]
    empty = [str(path) for path in spawn_paths if path.is_dir() and not any(path.rglob("*.txt"))]
    if missing or empty:
        print("BLOCKED: missing or empty spawn inputs: " + ", ".join(missing + empty), file=sys.stderr)
        return 77
    if args.mob_db is not None and not args.mob_db.is_file():
        print("BLOCKED: requested mob database is missing: " + str(args.mob_db), file=sys.stderr)
        return 77
    allowed = None if args.all_maps else {m.lower() for m in args.maps}
    mob_db = parse_mob_db_yml(args.mob_db) if args.mob_db else {}
    result = collect_spawns([Path(s) for s in args.spawns], allowed, mob_db)

    unique_mobs = result["unique_mobs"]  # type: ignore[assignment]
    if args.format == "json":
        print(json.dumps(result, indent=2, sort_keys=False))
    elif args.format == "aegis":
        for mob in unique_mobs:
            aegis = mob["aegis_name"] or f"ID_{mob['id']}"
            print(aegis)
    else:
        print(
            f"Found {len(unique_mobs)} unique monsters across "
            f"{len(result['maps'])} map(s):"  # type: ignore[arg-type]
        )
        for mob in unique_mobs:
            aegis = mob["aegis_name"] or "-"
            boss_tag = " [MVP/BOSS]" if mob["boss"] else ""
            maps_str = ", ".join(mob["maps"])
            print(
                f"  {mob['id']:>5}  {mob['name']:<22}  aegis={aegis:<18} "
                f"qty={mob['total_amount']:<4} maps=[{maps_str}]{boss_tag}"
            )
    return 0


if __name__ == "__main__":
    sys.exit(main())
