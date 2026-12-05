"""Audit staged monster data against its source definitions and the engine's own rules.

Read-only. It cross-checks the converted db/mobs, db/items and per-map spawn rows against a
pinned pre-renewal rAthena tree, the world catalogue and the staged sprites, and it reports a
blocked spawn area with the coordinates, the walkability of that area and the conversion
provenance, so a source error and a runtime behaviour are not confused.

Every result keeps its denominator: maps checked, spawn rows, spawn instances, species, item
records, sprite directions. A run over a slice is a run over that slice, not over the world.

Requires PyYAML and Pillow. The JSON output path must not exist yet (a report is evidence, not
a file to overwrite). Exit 0 no findings, 1 a finding, 2 the inputs were incomplete or
unreadable (nothing was proven either way).
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from collections import Counter
from pathlib import Path
from typing import List, Tuple

from PIL import Image
import yaml

import region_gate
from mapcheck import read_rinfo
from ro_regions import PRONTERA

MOB_REC = 130
ITEM_REC_V1 = 41
ITEM_REC_V2 = 84

MAGIC_MOB = b"RMOB"
MAGIC_ITEM_V1 = b"RITM"
MAGIC_ITEM_V2 = b"RIT2"
MAGIC_SPR = b"RSPR"

MAX_DROPS = 8
MAX_MOB_DEFS = 1024
MAX_ITEM_DEFS = 8192
MAX_SPR_ACTIONS = 1024
MAX_SPR_FRAMES = 4096


def _read_u16(data: bytes, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def _read_u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]



def _validate_magic(data: bytes, magic: bytes) -> None:
    if len(data) < 4 or data[:4] != magic:
        raise ValueError(f"Invalid magic: expected {magic!r}, got {data[:4]!r}")


def _validate_exact_length(data: bytes, expected: int, label: str) -> None:
    if len(data) != expected:
        raise ValueError(
            f"{label} length mismatch: expected {expected} bytes, got {len(data)}"
        )


def _read_nul_terminated_lower(data: bytes, offset: int, max_len: int) -> str:
    end = data.find(b"\x00", offset)
    if end == -1 or (end - offset) >= max_len:
        raise ValueError(f"NUL terminator missing or string too long at offset {offset}")
    raw = data[offset:end]
    for byte in raw:
        c = chr(byte)
        if not ('a' <= c <= 'z' or '0' <= c <= '9' or c == '_'):
            raise ValueError(f"Invalid character {c!r} at offset {offset}")
    if not raw:
        raise ValueError("Empty sprite name")
    return raw.decode("ascii")

def read_mobs(path: Path) -> List[Tuple[int, str, int, Tuple[Tuple[int, int], ...]]]:
    """Read RMOB binary file and return list of (id, sprite, mode, drops).

    Each drops entry is a tuple of (item_id, rate) pairs.
    Duplicates and zero IDs are retained for later audit.
    """
    data = path.read_bytes()

    _validate_magic(data, MAGIC_MOB)

    if len(data) < 6:
        raise ValueError("RMOB file too short: need at least 6 bytes for header")

    n_mobs = _read_u16(data, 4)
    if n_mobs < 1 or n_mobs > MAX_MOB_DEFS:
        raise ValueError(f"Invalid mob count: {n_mobs}")

    expected_len = 6 + n_mobs * MOB_REC
    _validate_exact_length(data, expected_len, "RMOB")

    mobs: List[Tuple[int, str, int, Tuple[Tuple[int, int], ...]]] = []

    for i in range(n_mobs):
        base = 6 + i * MOB_REC

        mob_id = _read_u16(data, base)
        # Retain zero IDs for audit; do not raise here.

        # Sprite name: NUL-terminated, lower [a-z0-9_], starts at offset 26
        sprite = _read_nul_terminated_lower(data, base + 26, 24)

        # mode: u32 at offset 93
        mode = _read_u32(data, base + 93)

        # n_drops: u8 at offset 97
        n_drops = data[base + 97]
        if n_drops > MAX_DROPS:
            raise ValueError(
                f"Mob {mob_id} has {n_drops} drops, max allowed is {MAX_DROPS}"
            )

        drops: List[Tuple[int, int]] = []
        for k in range(n_drops):
            drop_base = base + 98 + k * 4
            item_id = _read_u16(data, drop_base)
            rate = _read_u16(data, drop_base + 2)
            drops.append((item_id, rate))

        mobs.append((mob_id, sprite, mode, tuple(drops)))

    return mobs


def read_items(path: Path) -> List[int]:
    """Read RITM or RIT2 binary file and return list of item IDs.

    Duplicates and zero IDs are retained for later audit.
    """
    data = path.read_bytes()

    if len(data) < 6:
        raise ValueError("Item file too short: need at least 6 bytes for header")

    magic = data[:4]
    if magic == MAGIC_ITEM_V1:
        item_rec = ITEM_REC_V1
    elif magic == MAGIC_ITEM_V2:
        item_rec = ITEM_REC_V2
    else:
        raise ValueError(f"Invalid item magic: expected RITM or RIT2, got {magic!r}")

    n_items = _read_u16(data, 4)
    if n_items < 1 or n_items > MAX_ITEM_DEFS:
        raise ValueError(f"Invalid item count: {n_items}")

    expected_len = 6 + n_items * item_rec
    _validate_exact_length(data, expected_len, "Item")

    item_ids: List[int] = []
    for i in range(n_items):
        base = 6 + i * item_rec
        item_id = _read_u16(data, base)
        # Retain zero IDs and duplicates for audit.
        item_ids.append(item_id)

    return item_ids


def read_actions(
    path: Path,
) -> Tuple[Tuple[int, int], List[List[Tuple[int, int, int, int]]]]:
    """Read RSPR binary file and return ((width, height), actions).

    Each action is a list of (x, y, w, h) frame rectangles.
    Zero-size frames are allowed if they lie within the atlas bounds.
    """
    data = path.read_bytes()

    _validate_magic(data, MAGIC_SPR)

    if len(data) < 10:
        raise ValueError("RSPR file too short: need at least 10 bytes for header")

    atlas_w = _read_u16(data, 4)
    atlas_h = _read_u16(data, 6)
    if atlas_w == 0 or atlas_h == 0:
        raise ValueError(f"Invalid atlas dimensions: {atlas_w}x{atlas_h}")

    n_actions = _read_u16(data, 8)
    if n_actions <= 0 or n_actions > MAX_SPR_ACTIONS:
        raise ValueError(f"Invalid action count: {n_actions}")

    actions: List[List[Tuple[int, int, int, int]]] = []
    pos = 10

    for i in range(n_actions):
        if len(data) - pos < 4:
            raise ValueError(
                f"Not enough data for action {i}: need 4 bytes, have {len(data) - pos}"
            )

        # delay = _read_u16(data, pos)  # not needed for audit
        n_frames = _read_u16(data, pos + 2)
        pos += 4

        if n_frames > MAX_SPR_FRAMES:
            raise ValueError(f"Action {i} has too many frames: {n_frames}")

        if n_frames * 16 > len(data) - pos:
            raise ValueError(
                f"Not enough data for {n_frames} frames in action {i}: "
                f"need {n_frames * 16} bytes, have {len(data) - pos}"
            )

        frames: List[Tuple[int, int, int, int]] = []
        for k in range(n_frames):
            q = pos
            x = _read_u16(data, q)
            y = _read_u16(data, q + 2)
            w = _read_u16(data, q + 4)
            h = _read_u16(data, q + 6)
            # ox, oy, ax, ay are at q+8..q+14, not needed for audit

            # Validate frame rect bounds: frame must lie inside the atlas.
            # Zero-size frames (w=0 or h=0) are allowed if x,y are in bounds.
            if x + w > atlas_w or y + h > atlas_h:
                raise ValueError(
                    f"Frame {k} in action {i} out of bounds: "
                    f"({x},{y},{w},{h}) exceeds atlas {atlas_w}x{atlas_h}"
                )

            frames.append((x, y, w, h))
            pos += 16

        actions.append(frames)

    if pos != len(data):
        raise ValueError(
            f"RSPR trailing data: expected end at {len(data)}, stopped at {pos}"
        )

    return (atlas_w, atlas_h), actions


def plant_spawn_diagnostic(rinfo_path, grid, mob_id=1080):
    """Read-only diagnostic for a plant mob spawn area (e.g. prt_fild06 Green Plant 1080).

    Exposes official spawn coordinates, parsed GAT/.rmap passability,
    conversion provenance, area bounds, and a reasoned result separating
    source error from runtime behavior. Reports cannot_be_placed without
    altering maps, spawns, or engine rules.
    """
    w, h, walk = grid
    raw = rinfo_path.read_bytes()
    (spawn_count,) = struct.unpack_from("<H", raw, 20)

    entry = None
    for i in range(spawn_count):
        mid, count, x, row, xs, ys, _, _ = struct.unpack_from("<6H2I", raw, 22 + 20 * i)
        if mid == mob_id:
            entry = (count, x, row, xs, ys)
            break

    if entry is None:
        return {
            "mob_id": mob_id,
            "requested_count": 0,
            "observed_count": 0,
            "spawn_coords": None,
            "area_bounds": None,
            "grid_size": (w, h),
            "walkable_cells": 0,
            "passability": "no_spawn_entry",
            "provenance": {"source": str(rinfo_path), "format": "RINF", "spawn_count": spawn_count},
            "result": "cannot_be_placed",
            "reasoning": f"mob {mob_id} has no spawn entry in {rinfo_path.name}; source data omits this mob.",
        }

    count, x, row, xs, ys = entry

    if x == 0 and row == 0:
        x0, y0, x1, y1 = 0, 0, w - 1, h - 1
    else:
        x0, x1 = max(0, x - xs), min(w - 1, x + xs)
        y0, y1 = max(0, row - ys), min(h - 1, row + ys)

    walkable = sum(
        1 for y in range(y0, y1 + 1)
        for xx in range(x0, x1 + 1)
        if walk[y * w + xx]
    )

    passability = "fully_blocked" if walkable == 0 else "has_walkable"
    result = "cannot_be_placed" if walkable == 0 else "placeable"

    if walkable == 0:
        reasoning = (
            f"Source error: rinfo declares {count}x mob {mob_id} at ({x},{row})±({xs},{ys}), "
            f"but the parsed GAT/.rmap grid ({w}x{h}) has zero walkable cells in that area. "
            f"Runtime behavior: engine cannot place any instance; no map, spawn, or engine rule is altered."
        )
    else:
        reasoning = (
            f"mob {mob_id} at ({x},{row})±({xs},{ys}) has {walkable} walkable cells; "
            f"spawn is placeable under current grid passability."
        )

    return {
        "mob_id": mob_id,
        "requested_count": count,
        "observed_count": 0,
        "spawn_coords": (x, row),
        "area_bounds": (x0, y0, x1, y1),
        "grid_size": (w, h),
        "walkable_cells": walkable,
        "passability": passability,
        "provenance": {"source": str(rinfo_path), "format": "RINF", "spawn_count": spawn_count},
        "result": result,
        "reasoning": reasoning,
    }


def spawn_area_findings(rinfo_path, grid):
    w, h, walk = grid
    raw = rinfo_path.read_bytes()
    (spawn_count,) = struct.unpack_from("<H", raw, 20)
    findings = []
    for i in range(spawn_count):
        mob_id, count, x, row, xs, ys, _, _ = struct.unpack_from("<6H2I", raw, 22 + 20 * i)
        if count == 0:
            continue
        if x == 0 and row == 0:
            if not any(walk):
                findings.append({"code": "spawn_area_blocked",
                                 "detail": f"{rinfo_path.name} mob {mob_id} count {count} area whole map has no walkable cells"})
            continue
        if x >= w or row >= h or xs > w or ys > h:
            findings.append({"code":"spawn_area_out_of_bounds","detail":f"{rinfo_path.name} mob {mob_id} invalid area ({x},{row}) +/- ({xs},{ys}) on {w}x{h}"})
            continue
        x0, x1 = max(0, x - xs), min(w - 1, x + xs)
        y0, y1 = max(0, row - ys), min(h - 1, row + ys)
        walkable = any(any(walk[y * w + x0:y * w + x1 + 1]) for y in range(y0, y1 + 1))
        if not walkable:
            findings.append({"code": "spawn_area_blocked",
                             "detail": f"{rinfo_path.name} mob {mob_id} count {count} area ({x},{row})±({xs},{ys}) has zero walkable cells"})
    return findings


def audit_spawns(assets, catalogue, maps, mob_ids):
    """Audit spawn rows against catalogue and validate mob IDs."""
    rows, errors = [], []
    for name in maps:
        rinfo_path = assets / "maps" / f"{name}.rinfo"
        rmap_path = assets / "maps" / f"{name}.rmap"
        try:
            rinfo = read_rinfo(rinfo_path)
        except (OSError, ValueError, struct.error) as error:
            errors.append({"code": "map_metadata", "detail": f"{rinfo_path}: {error}"})
            continue
        try:
            grid = region_gate.read_rmap(rmap_path)
        except (OSError, ValueError, struct.error) as error:
            errors.append({"code": "map_grid", "detail": f"{rmap_path}: {error}"})
            continue
        if "spawns" not in rinfo:
            errors.append({"code": "malformed_metadata", "detail": f"No spawns in {name}"})
            continue
        area_findings = spawn_area_findings(rinfo_path, grid)
        for finding in area_findings:
            # A blocked area is the case the G14 content run hit; keep the coordinates, the
            # walkability and the provenance next to the finding instead of a bare sentence.
            if finding["code"] == "spawn_area_blocked":
                mob = int(str(finding["detail"]).split(" mob ")[1].split()[0])
                finding["diagnostic"] = plant_spawn_diagnostic(rinfo_path, grid, mob_id=mob)
        errors.extend(area_findings)
        real_rows = rinfo["spawns"]
        cat_entry = catalogue.get("maps", {}).get(name)
        if cat_entry is None:
            errors.append({"code": "missing_catalogue", "detail": f"No catalogue entry for {name}"})
            continue
        cat_spawns = cat_entry.get("spawns", [])
        real_counter = Counter(tuple(row) for row in real_rows)
        cat_counter = Counter(tuple(row) for row in cat_spawns)
        if real_counter != cat_counter:
            missing = cat_counter - real_counter
            extra = real_counter - cat_counter
            errors.append({"code": "mismatch", "detail": f"{name}: missing {dict(missing)}, extra {dict(extra)}"})
        by_mob = {}
        total_instances = sum(count for _, count in real_rows)
        for row in real_rows:
            if len(row) != 2:
                errors.append({"code": "malformed_row", "detail": f"Invalid row {row} in {name}"})
                continue
            mob_id, count = row
            if mob_id == 0:
                errors.append({"code": "zero_mob_id", "detail": f"Zero mob id in {name}"})
                continue
            if mob_ids is not None and mob_id not in mob_ids:
                errors.append({"code": "unknown_mob_id", "detail": f"Unknown mob id {mob_id} in {name}"})
                continue
            if count <= 0:
                errors.append({"code": "nonpositive_count", "detail": f"Nonpositive count {count} for mob {mob_id} in {name}"})
                continue
            by_mob[mob_id] = by_mob.get(mob_id, 0) + count
        rows.append({
            "map": name,
            "spawn_rows": len(real_rows),
            "spawn_instances": total_instances,
            "by_mob": by_mob
        })
    return rows, errors


def binary_findings(mobs, items):
    findings = []
    mob_ids = [m[0] for m in mobs]
    item_ids = list(items)
    # Detect exact duplicated/0 mob and item IDs
    for val, cnt in Counter(mob_ids).items():
        if val == 0:
            findings.append({"code": "zero_mob_id", "detail": "mob id 0 found"})
        elif cnt > 1:
            findings.append({"code": "dup_mob_id", "detail": f"mob id {val} duplicated"})
    for val, cnt in Counter(item_ids).items():
        if val == 0:
            findings.append({"code": "zero_item_id", "detail": "item id 0 found"})
        elif cnt > 1:
            findings.append({"code": "dup_item_id", "detail": f"item id {val} duplicated"})
    item_set = set(item_ids)
    for mob in mobs:
        mid, sprite, mode, drops = mob
        for drop in drops:
            item_id, rate = drop
            if item_id == 0:
                findings.append({"code": "zero_loot_id", "detail": f"mob {mid} loot item id 0"})
            elif item_id not in item_set:
                findings.append({"code": "missing_loot_item", "detail": f"mob {mid} loot item {item_id} not in items"})
            if rate > 10000:
                findings.append({"code": "rate_too_high", "detail": f"mob {mid} loot {item_id} rate {rate} > 10000"})
    return findings


def audit_sprites(assets, mobs):
    rows = []
    errors = []
    not_tested = []
    for mob_id, sprite, mode, drops in mobs:
        rspr = assets / "sprites" / f"{sprite}.rspr"
        png = assets / "sprites" / f"{sprite}.png"
        missing_paths = []
        if not rspr.exists():
            missing_paths.append(str(rspr))
        if not png.exists():
            missing_paths.append(str(png))
        if missing_paths:
            errors.append({"code": "missing_sprite", "detail": f"mob {mob_id} sprite {sprite} missing staged files: {', '.join(missing_paths)}"})
            not_tested.append({"code": "sprite_actions_not_tested", "detail": f"mob {mob_id} {sprite}"})
            continue
        try:
            with Image.open(png) as img:
                if img.format != "PNG":
                    raise ValueError("not PNG")
                atlas = img.convert("RGBA")
                alpha = atlas.getchannel("A")
                atlas_w, atlas_h = atlas.size
        except (OSError, ValueError) as e:
            errors.append({"code": "decode_error", "detail": f"mob {mob_id} sprite {sprite} decode failed: {e}"})
            not_tested.append({"code": "sprite_actions_not_tested", "detail": f"mob {mob_id} {sprite}"})
            continue
        try:
            actions = read_actions(rspr)
        except (OSError, ValueError) as e:
            errors.append({"code": "decode_error", "detail": f"mob {mob_id} sprite {sprite} actions failed: {e}"})
            not_tested.append({"code": "sprite_actions_not_tested", "detail": f"mob {mob_id} {sprite}"})
            continue
        (aw, ah), action_list = actions
        if (aw, ah) != (atlas_w, atlas_h):
            errors.append({"code": "dimension_mismatch", "detail": f"mob {mob_id} sprite {sprite} atlas mismatch"})
            not_tested.append({"code": "sprite_actions_not_tested", "detail": f"mob {mob_id} {sprite}"})
            continue
        required_groups = [0]
        if mode & 1:
            required_groups.append(1)
        if mode & 0x80:
            required_groups.append(2)
        group_names = {0: "idle", 1: "move", 2: "attack"}
        directions_checked = 0
        missing_dirs = []
        for g in required_groups:
            for d in range(8):
                idx = g * 8 + d
                directions_checked += 1
                if idx >= len(action_list):
                    missing_dirs.append((group_names[g], d))
                    continue
                frames = action_list[idx]
                rendered = False
                for (x, y, w, h) in frames:
                    if w > 0 and h > 0:
                        crop = alpha.crop((x, y, x + w, y + h))
                        if crop.getextrema()[1] >= 128:
                            rendered = True
                            break
                if not rendered:
                    missing_dirs.append((group_names[g], d))
        rows.append({"mob": mob_id, "sprite": sprite, "directions_checked": directions_checked, "directions_missing": len(missing_dirs)})
        if missing_dirs:
            detail_parts = [f"{g} {d}" for g, d in missing_dirs]
            errors.append({"code": "missing_directions", "detail": f"mob {mob_id} sprite {sprite} missing directions {', '.join(detail_parts)}"})
    return rows, errors, not_tested


def source_item_findings(items, item_map):
    missing_ids = sorted(set(item_id for item_id in items if item_id not in item_map))
    return [{"code": "item_missing_from_source", "detail": f"item {item_id} not in source item database"}
            for item_id in missing_ids]


def source_findings(mobs, items, rathena):
    from ro_db import load_yaml_body
    errors = []
    missing_source = []
    not_tested = []
    base = Path(rathena) / "db" / "pre-re"
    files = {
        "mob": base / "mob_db.yml",
        "usable": base / "item_db_usable.yml",
        "etc": base / "item_db_etc.yml",
        "equip": base / "item_db_equip.yml",
    }
    data = {}
    for key, path in files.items():
        if not path.exists():
            missing_source.append({"code": "missing_file", "detail": str(path)})
        else:
            data[key] = load_yaml_body(path)
    if len(data) < 4:
        not_tested.append({"code": "incomplete_source", "detail": "missing source files"})
        return errors, missing_source, not_tested
    mob_map = {m["Id"]: m for m in data["mob"]}
    item_map = {}
    for key in ["usable", "etc", "equip"]:
        for it in data[key]:
            item_map[it["Id"]] = it
    errors.extend(source_item_findings(items, item_map))
    item_name_map = {it["AegisName"]: it["Id"] for it in item_map.values()}
    for mob in mobs:
        mid, sprite, mode, drops = mob
        if mid not in mob_map:
            missing_source.append({"code": "mob_not_in_source", "detail": f"mob {mid} not in mob_db"})
            continue
        src_mob = mob_map[mid]
        expected_name = src_mob["AegisName"].lower().encode("ascii", "replace")[:23].decode("ascii")
        if sprite != expected_name:
            errors.append({"code": "sprite_mismatch", "detail": f"mob {mid} sprite '{sprite}' != '{expected_name}'"})
        # Build expected drops from source
        src_drops = []
        for d in (src_mob.get("Drops") or []) + (src_mob.get("MvpDrops") or []):
            name = d.get("Item")
            rate = min(d.get("Rate", 0), 10000)
            if name in item_name_map:
                src_drops.append((item_name_map[name], rate))
            else:
                missing_source.append({"code": "item_name_unresolved", "detail": f"mob {mid} item '{name}' not in source"})
        src_drops = tuple(src_drops[:8])
        staged = tuple(drops)
        if staged != src_drops:
            errors.append({"code": "loot_mismatch", "detail": f"mob {mid} staged {staged} != source {src_drops}"})
    return errors, missing_source, not_tested


def build_report(assets, catalogue, rathena, map_slice=None):
    m = read_mobs(assets / "db/mobs.rdb")
    i = read_items(assets / "db/items.rdb")
    errors = binary_findings(m, i)
    se, missing, nt = source_findings(m, i, rathena)
    maps, me = audit_spawns(assets, catalogue, map_slice or PRONTERA, {x[0] for x in m})
    if map_slice:
        summary_scope = "explicit --maps selection"
    else:
        summary_scope = "default Prontera slice (ro_regions.PRONTERA)"
    art, ae, ant = audit_sprites(assets, m)

    summary = {
        "maps_checked": len(maps),
        "mob_records": len(m),
        "item_records": len(i),
        "spawn_rows": sum(row["spawn_rows"] for row in maps),
        "spawn_instances": sum(row["spawn_instances"] for row in maps),
        "loot_rows": sum(len(row[3]) for row in m),
        "sprites_checked": len(art),
        "directions_checked": sum(row["directions_checked"] for row in art),
        "directions_missing": sum(row["directions_missing"] for row in art)
    }

    return {
        "summary": summary,
        "errors": errors + se + me + ae,
        "missing_source": missing,
        "not_tested": nt + ant,
        "maps": maps,
        "scope_notes": ["Hit/death animations and per-species live combat/loot rolls were not assessed.",
                        f"Map selection: {summary_scope}"],
        "sprites": art
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", required=True, type=Path)
    parser.add_argument("--catalog", required=True, type=Path)
    parser.add_argument("--rathena", required=True, type=Path)
    parser.add_argument("--json", required=True, type=Path,
                        help="new file for the JSON report (an existing path is refused)")
    parser.add_argument("--maps", nargs="*", default=None,
                        help="map names to audit (default: the Prontera slice from ro_regions)")
    args = parser.parse_args()

    try:
        catalogue = json.loads(args.catalog.read_text(encoding="utf-8"))
        if not isinstance(catalogue, dict) or not isinstance(catalogue.get("maps"), dict):
            raise ValueError(f"{args.catalog}: missing maps dictionary")
        report = build_report(args.assets, catalogue, args.rathena, args.maps)
    except (OSError, ValueError, KeyError, TypeError, struct.error, yaml.YAMLError) as error:
        report = {
            "summary": {},
            "errors": [{"code": "input_error", "detail": str(error)}],
            "missing_source": [],
            "not_tested": [{"code": "audit_incomplete", "detail": "Input could not be read or parsed"}],
        }

    report["inputs"] = {"assets": str(args.assets), "catalog": str(args.catalog),
                        "rathena": str(args.rathena)}
    try:
        with args.json.open("x", encoding="utf-8") as output:
            json.dump(report, output, indent=2)
            output.write("\n")
    except OSError as error:
        print(f"{args.json}: {error}", file=sys.stderr)
        return 1
    print(json.dumps(report["summary"], sort_keys=True))
    if any(error.get("code") == "input_error" for error in report["errors"]):
        return 2                       # the run could not read its inputs: nothing was proven
    if report["errors"]:
        return 1
    return 2 if report["missing_source"] or report["not_tested"] else 0


if __name__ == "__main__":
    sys.exit(main())
