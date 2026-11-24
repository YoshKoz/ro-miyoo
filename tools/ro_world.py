#!/usr/bin/env python3
"""Build the pre-renewal world catalogue (catalog/world.json) from rAthena.

  python3 tools/ro_world.py --rathena <dir> [--grf data.grf] [--out catalog/world.json]

<dir> is an rAthena checkout at the commit pinned in docs/sources.md. A sparse checkout is enough:
npc/, db/pre-re/ and conf/maps_athena.conf.

What counts as "the pre-renewal world":
  * The script set is exactly what a pre-renewal map-server loads: the npc:/import: chain that starts at
    npc/pre-re/scripts_main.conf (commented lines are not loaded). Files outside that chain, such as
    npc/re/, are never read.
  * The map list is conf/maps_athena.conf (the maps the server loads). A map is "content" when a loaded
    script puts a warp, a monster spawn or an NPC on it, or warps into it. Only content maps form the
    denominator; the other listed maps stay in the catalogue with status "listed".

Per map the catalogue records: section (maps_athena.conf header), region (stem of the first loaded warp
or mob file that mentions the map, "_fild" dropped), the outgoing warps, the number of incoming warps,
the spawns, the shops, the NPC scripts per script category, and the quest NPCs.

Schema 1: {"reference": {...}, "totals": {...}, "errors": [...], "maps": {MAP: ENTRY}}, one map per line. ENTRY:
  section, region      str or null
  status               "content" | "listed" (in maps_athena.conf, no scripts) | "unlisted" (an error)
  warps_out            [[x, y, dest, dest_x, dest_y], ...]  rAthena cells (y = 0 is south), load order
  warps_in             int, warps on other maps that land here
  spawns               [[mob_id, count], ...]  one per spawn line, like the n_spawn of a .rinfo
  shops                [{"name", "type", "items": [item_id, ...]}, ...]
  npcs                 {category: count}  scripts and duplicates per npc/ subdirectory, "shop" for shops
  quests               int, NPCs from npc/quests/

The reference is the rAthena commit plus the SHA-256 of data.grf. Without --grf the hash is null: the
catalogue then describes rAthena only and the asset side stays NOT RUN.

Stdlib only. Exit code 1 when the catalogue has errors (a loaded file is missing, a script refers to a
map that maps_athena.conf does not list, or a spawn/shop uses an unknown mob or item id).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

SCRIPT_ROOT = "npc/pre-re/scripts_main.conf"
# Maps whose layout in a current client data.grf is the renewal rebuild: pre-renewal rAthena still sends its warps to
# the old map's cells (prt_fild08 -> izlude 35,78 lands in a wall of the 268x300 map). tools/ro_db.py takes warps to or
# from these maps from npc/re/warps/cities/<map>.txt instead ("Updated to match the new Izlude Map"); all game rules
# stay pre-re. The catalogue keeps the pre-re warps, so tools/mapcheck.py cannot compare these maps' warps.
RENEWAL_LAYOUT = {"izlude"}
MAP_LIST = "conf/maps_athena.conf"
SHOP_TYPES = {"shop", "cashshop", "itemshop", "pointshop", "marketshop"}
WARP_TYPES = {"warp", "warp2"}
MONSTER_TYPES = {"monster", "boss_monster"}
ID_RE = re.compile(r"^\s*-\s*Id:\s*(\d+)\s*$", re.MULTILINE)


def load_chain(root: Path, conf: str, seen: set[str] | None = None) -> tuple[list[str], list[str]]:
    """Script files in load order and the missing entries, following npc:/import:/delnpc: like npc.cpp."""
    seen = set() if seen is None else seen
    files: list[str] = []
    missing: list[str] = []
    path = root / conf
    if not path.is_file():
        return files, [conf]
    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.split("//", 1)[0].strip()
        key, sep, val = line.partition(":")
        if not sep:
            continue
        key, val = key.strip(), val.strip()
        if key == "import":
            if val not in seen:
                seen.add(val)
                f, m = load_chain(root, val, seen)
                files += f
                missing += m
        elif key == "npc":
            if not (root / val).is_file():
                missing.append(val)
            elif val not in files:
                files.append(val)
        elif key == "delnpc":
            files = [f for f in files if f != val]
    return files, missing


def strip_code(line: str, in_comment: bool) -> tuple[str, bool]:
    """The line without strings and comments, for brace counting. Tracks /* */ across lines."""
    out = []
    i, n = 0, len(line)
    while i < n:
        if in_comment:
            j = line.find("*/", i)
            if j < 0:
                return "".join(out), True
            i, in_comment = j + 2, False
        elif line.startswith("//", i):
            break
        elif line.startswith("/*", i):
            i, in_comment = i + 2, True
        elif line[i] == '"':
            i += 1
            while i < n and line[i] != '"':
                i += 2 if line[i] == "\\" else 1
            i += 1
        else:
            out.append(line[i])
            i += 1
    return "".join(out), in_comment


def definitions(text: str):
    """Top-level definition lines (depth 0, outside comments), split on tabs."""
    depth, in_comment = 0, False
    for line in text.splitlines():
        if depth == 0 and not in_comment:
            parts = line.rstrip("\r").split("\t")
            if len(parts) >= 3 and not parts[0].lstrip().startswith("//"):
                yield parts
        code, in_comment = strip_code(line, in_comment)
        depth = max(0, depth + code.count("{") - code.count("}"))


def category(rel: str) -> str:
    """Script category: first directory under npc/ or npc/pre-re/ (cities, quests, merchants, ...)."""
    p = rel.split("/")[1:]
    if p and p[0] in ("pre-re", "re"):
        p = p[1:]
    return p[0] if len(p) > 1 else "other"


REGION_RANK = {("warps", "cities"): 0, ("warps", "fields"): 1, ("warps", "dungeons"): 2,
               ("mobs", "fields"): 3, ("mobs", "dungeons"): 4}


def region_of(rel: str) -> tuple[int, str] | None:
    """(rank, region) from a warp or mob file: warps/cities/payon.txt -> payon, fields/payon_fild -> payon.
    City and field warp files outrank dungeon files, mob files and odd ones such as mobs/citycleaners.txt."""
    p = rel.split("/")
    for kind in ("warps", "mobs"):
        if kind in p:
            sub = p[p.index(kind) + 1] if p.index(kind) + 2 < len(p) else ""
            stem = Path(rel).stem
            return REGION_RANK.get((kind, sub), 9), stem.removesuffix("_fild")
    return None


def read_map_list(root: Path) -> dict[str, str]:
    sections: dict[str, str] = {}
    section = ""
    for raw in (root / MAP_LIST).read_text(encoding="utf-8", errors="replace").splitlines():
        s = raw.strip()
        m = re.match(r"^//\s*-{3,}\s*(.+?)\s*-*\s*$", s)   # "//--- Ep4.0 Turtle Island ---", not "// -- dunno --"
        if m:
            section = m.group(1)
        elif s.startswith("map:"):
            sections.setdefault(s[4:].strip().lower(), section)
    return sections


def rathena_commit(root: Path) -> str | None:
    try:
        r = subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"], capture_output=True, text=True, check=True)
        return r.stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def ids(root: Path, *names: str) -> set[int]:
    out: set[int] = set()
    for n in names:
        p = root / "db/pre-re" / n
        if p.is_file():
            out |= {int(x) for x in ID_RE.findall(p.read_text(encoding="utf-8", errors="replace"))}
    return out


def build(root: Path, grf: Path | None = None) -> dict:
    files, missing = load_chain(root, SCRIPT_ROOT)
    listed = read_map_list(root)
    mob_ids = ids(root, "mob_db.yml")
    item_ids = ids(root, "item_db.yml", "item_db_usable.yml", "item_db_equip.yml", "item_db_etc.yml")
    maps: dict[str, dict] = {}
    errors: list[str] = [f"missing script file: {m}" for m in missing]
    rank: dict[str, tuple[int, str]] = {}

    def entry(m: str) -> dict:
        if m not in maps:
            maps[m] = {"section": listed.get(m), "region": None, "warps_out": [], "warps_in": 0,
                       "spawns": [], "shops": [], "npcs": Counter(), "quests": 0}
        return maps[m]

    for rel in files:
        text = (root / rel).read_text(encoding="utf-8", errors="replace")
        for parts in definitions(text):
            loc = [s.strip() for s in parts[0].split(",")]
            kind = parts[1].strip()
            # npc.cpp takes all after the third tab and its sscanf stops at the last number, so an empty field
            # ("#to_lhz\t\t1,1,...") and a trailing "\t/*To No.1-21*/" are both fine
            rest = re.sub(r"/\*.*?\*/", "", "\t".join(parts[3:])).split("//")[0].strip()
            m = loc[0].lower()
            if m in ("-", "function", "") or len(loc) < 3 and kind != "mapflag":
                continue
            where = f"{rel}: {parts[0]}"
            try:
                if kind in WARP_TYPES:
                    v = [s.strip() for s in rest.split(",")]
                    dest = v[2].lower()
                    entry(m)["warps_out"].append([int(loc[1]), int(loc[2]), dest, int(v[3]), int(v[4])])
                    entry(dest)["warps_in"] += 1
                elif kind in MONSTER_TYPES:
                    v = [s.strip() for s in rest.split(",")]
                    mob, count = int(v[0]), int(v[1])
                    entry(m)["spawns"].append([mob, count])
                    if mob_ids and mob not in mob_ids:
                        errors.append(f"unknown mob {mob}: {where}")
                elif kind in SHOP_TYPES:
                    items = [int(t.split(":")[0]) for t in rest.split(",")[1:] if t.strip()]
                    entry(m)["shops"].append({"name": parts[2].split("#")[0].strip(), "type": kind, "items": items})
                    entry(m)["npcs"]["shop"] += 1
                    errors += [f"unknown item {i}: {where}" for i in items if item_ids and i not in item_ids]
                elif kind == "script" or kind.startswith("duplicate("):
                    e = entry(m)
                    e["npcs"][category(rel)] += 1
                    e["quests"] += category(rel) == "quests"
                else:
                    continue
            except (IndexError, ValueError):
                errors.append(f"unparsed definition: {where}")
                continue
            r = region_of(rel)
            if r and r < rank.get(m, (99, "")):
                rank[m] = r
                maps[m]["region"] = r[1]

    for m in listed:
        entry(m)
    out = {}
    for m in sorted(maps):
        e = maps[m]
        content = bool(e["warps_out"] or e["warps_in"] or e["spawns"] or e["npcs"])
        if m not in listed:
            e["status"] = "unlisted"
            errors.append(f"map not in {MAP_LIST}: {m}")
        else:
            e["status"] = "content" if content else "listed"
        e["npcs"] = dict(sorted(e["npcs"].items()))
        out[m] = e

    content = [e for e in out.values() if e["status"] == "content"]
    return {
        "schema": 1,
        "reference": {
            "rathena_commit": rathena_commit(root),
            "grf_sha256": sha256(grf) if grf else None,
            "script_root": SCRIPT_ROOT,
            "map_list": MAP_LIST,
            "script_files": len(files),
        },
        "totals": {
            "maps_listed": len(listed),
            "maps_content": len(content),
            "warps": sum(len(e["warps_out"]) for e in out.values()),
            "spawn_lines": sum(len(e["spawns"]) for e in out.values()),
            "monsters": sum(c for e in out.values() for _, c in e["spawns"]),
            "shops": sum(len(e["shops"]) for e in out.values()),
            "npc_scripts": sum(n for e in out.values() for k, n in e["npcs"].items() if k != "shop"),
            "quest_npcs": sum(e["quests"] for e in out.values()),
        },
        "errors": errors,
        "maps": out,
    }


def dump(cat: dict) -> str:
    """One map per line: the catalogue stays diffable in review."""
    head = {k: v for k, v in cat.items() if k != "maps"}
    body = ",\n".join(f"    {json.dumps(m)}: " + json.dumps(e, ensure_ascii=False, separators=(",", ":"))
                      for m, e in cat["maps"].items())
    text = json.dumps(head, ensure_ascii=False, indent=2)[:-2]
    return f'{text},\n  "maps": {{\n{body}\n  }}\n}}\n'


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rathena", required=True, type=Path)
    ap.add_argument("--grf", type=Path, help="data.grf to hash into the reference (local only, never committed)")
    ap.add_argument("--out", type=Path, default=Path("catalog/world.json"))
    a = ap.parse_args()
    if not (a.rathena / MAP_LIST).is_file():
        print(f"error: {a.rathena / MAP_LIST} missing (sparse checkout needs conf/maps_athena.conf)", file=sys.stderr)
        return 2
    cat = build(a.rathena, a.grf)
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_text(dump(cat), encoding="utf-8")
    t = cat["totals"]
    print(f"{a.out}: {t['maps_content']}/{t['maps_listed']} maps with content, {t['warps']} warps, "
          f"{t['spawn_lines']} spawn lines ({t['monsters']} monsters), {t['shops']} shops, "
          f"{t['npc_scripts']} NPC scripts, {t['quest_npcs']} quest NPCs, {len(cat['errors'])} errors")
    for e in cat["errors"][:20]:
        print(f"  {e}", file=sys.stderr)
    return 1 if cat["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
