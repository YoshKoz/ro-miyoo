#!/usr/bin/env python3
"""Content catalogue: what the game must contain, and what of it is present.

The catalogue is the measuring stick. Until a reference bundle is supplied by the
rights holder, `bootstrap` derives a **provisional** catalogue from the converted
pipeline output (data/conv). Provisional means the denominator is "what the
pipeline converted", not "what the game contains"; the report says so on its
first line. Once a reference bundle lands, its entries replace these, and the
checks below keep working unchanged.

    python3 tools/ro_catalog.py bootstrap     # rebuild catalog/catalog.json
    python3 tools/ro_catalog.py check         # CI gate: dangling refs, missing files
    python3 tools/ro_catalog.py check --drift # also fail when the catalogue is stale
    python3 tools/ro_catalog.py report        # per-category progress

Entry types: map, warp, spawn, npc, mob, item, drop. `gear` is derived from the
item table in the report (weapon/armour types) instead of duplicated as entries.
Quests and jobs only get entries when a reference catalogue supplies them.

Exit codes: 0 pass, 1 content errors, 2 unreadable input.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from collections import Counter, defaultdict, deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONV = ROOT / "data" / "conv"
CATALOG = ROOT / "catalog" / "catalog.json"
SCHEMA = "ro-catalog/1"
START_MAP = "prontera"

# The default slice tools/ro_assets.sh converts. Maps outside it are only listed
# once a wider slice is converted.
PRONTERA_RING = frozenset(
    ["prontera", "prt_in", "prt_church", "prt_castle", "prt_fild01", "prt_fild02", "prt_fild03",
     "prt_fild04", "prt_fild05", "prt_fild06", "prt_fild07", "prt_fild08", "izlude", "izlude_in"]
)

TYPES = ("map", "warp", "spawn", "npc", "mob", "item", "drop", "quest", "gear", "job")
OFFLINE = ("required-offline", "offline-variant", "out-of-scope")

# Dependencies every entry of a type must carry (prefix before the first ':').
REQUIRED_DEPS = {
    "warp": ("map",),
    "spawn": ("map", "mob"),
    "npc": ("map",),
    "drop": ("mob", "item"),
}

SOURCE_LABEL = "rAthena 1ca3e77009 + data.grf (converted slice)"


class CatalogError(Exception):
    """Unreadable or corrupt input data."""


# ---------------------------------------------------------------- binary readers
def _need(b: bytes, off: int, size: int, what: str) -> None:
    if off < 0 or off + size > len(b):
        raise CatalogError(f"{what}: truncated at byte {off} (need {size} more)")


def u16(b: bytes, off: int) -> int:
    _need(b, off, 2, "u16")
    return struct.unpack_from("<H", b, off)[0]


def u32(b: bytes, off: int) -> int:
    _need(b, off, 4, "u32")
    return struct.unpack_from("<I", b, off)[0]


def cstr(raw: bytes) -> str:
    return raw.split(b"\0", 1)[0].decode("latin-1")


def read_items(path: Path) -> dict[int, dict]:
    b = path.read_bytes()
    if len(b) < 6 or b[:4] != b"RITM":
        raise CatalogError(f"{path}: not an RITM file")
    n = u16(b, 4)
    off, out = 6, {}
    for _ in range(n):
        _need(b, off, 41, f"{path}: item record")
        iid = u16(b, off)
        out[iid] = {
            "name": cstr(b[off + 2:off + 26]),
            "type": b[off + 26],
            "buy": u32(b, off + 35),
            "weight": u16(b, off + 39),
        }
        off += 41
    if off != len(b):
        raise CatalogError(f"{path}: {len(b) - off} trailing bytes after {n} items")
    return out


def read_mobs(path: Path) -> dict[int, dict]:
    b = path.read_bytes()
    if len(b) < 6 or b[:4] != b"RMOB":
        raise CatalogError(f"{path}: not an RMOB file")
    n = u16(b, 4)
    off, out = 6, {}
    for _ in range(n):
        _need(b, off, 130, f"{path}: mob record")
        mid = u16(b, off)
        drops = [(u16(b, off + 98 + 4 * k), u16(b, off + 100 + 4 * k)) for k in range(8)]
        out[mid] = {
            "name": cstr(b[off + 2:off + 26]),
            "sprite": cstr(b[off + 26:off + 50]),
            "level": u16(b, off + 50),
            "drops": [(i, r) for i, r in drops if i],
        }
        off += 130
    if off != len(b):
        raise CatalogError(f"{path}: {len(b) - off} trailing bytes after {n} mobs")
    return out


def read_rmap(path: Path) -> tuple[int, int, bytes]:
    b = path.read_bytes()
    if len(b) < 8 or b[:4] != b"RMAP":
        raise CatalogError(f"{path}: not an RMAP file")
    w, h = u16(b, 4), u16(b, 6)
    if w <= 0 or h <= 0:
        raise CatalogError(f"{path}: bad size {w}x{h}")
    if len(b) != 8 + w * h:
        raise CatalogError(f"{path}: {len(b)} bytes for a {w}x{h} grid (want {8 + w * h})")
    return w, h, b[8:]


def read_rdec(path: Path) -> tuple[int, int]:
    if not path.exists():
        return 0, 0
    b = path.read_bytes()
    if len(b) < 8 or b[:4] != b"RDE2":
        raise CatalogError(f"{path}: not an RDE2 file")
    n_types, n_inst = u16(b, 4), u16(b, 6)
    if len(b) != 8 + 14 * n_types + 12 * n_inst:
        raise CatalogError(f"{path}: bad size for {n_types} types / {n_inst} instances")
    return n_types, n_inst


def read_rinfo(path: Path, w: int, h: int) -> dict:
    """Mirror engine/core.c parse_rinfo: same layout, same bounds, exact end."""
    b = path.read_bytes()
    if len(b) < 22 or b[:4] != b"RINF":
        raise CatalogError(f"{path}: not an RINF file")
    out = {"bgm": cstr(b[4:20]), "spawns": [], "warps": [], "npcs": []}
    off = 20
    n = u16(b, off)
    off += 2
    for _ in range(n):
        _need(b, off, 20, f"{path}: spawn")
        mob, count, x, y, xs, ys = struct.unpack_from("<HHHHHH", b, off)
        d1, d2 = u32(b, off + 12), u32(b, off + 16)
        if count > 9999:
            raise CatalogError(f"{path}: spawn count {count}")
        if not (x == 0 and y == 0) and (x >= w or y >= h or xs > w or ys > h):
            raise CatalogError(f"{path}: spawn area {x},{y} {xs}x{ys} outside {w}x{h}")
        out["spawns"].append({"mob": mob, "count": count, "area": [x, y, xs, ys],
                              "delay": [d1, d2]})
        off += 20
    n = u16(b, off)
    off += 2
    for _ in range(n):
        _need(b, off, 28, f"{path}: warp")
        x, y, xs, ys = struct.unpack_from("<HHHH", b, off)
        dest = cstr(b[off + 8:off + 24])
        dx, dy = u16(b, off + 24), u16(b, off + 26)
        if x >= w or y >= h or dx > 4096 or dy > 4096:
            raise CatalogError(f"{path}: warp {x},{y} outside {w}x{h}")
        out["warps"].append({"x": x, "y": y, "xs": xs, "ys": ys, "dest": dest,
                             "dest_x": dx, "dest_y": dy})
        off += 28
    n = u16(b, off)
    off += 2
    for _ in range(n):
        _need(b, off, 54, f"{path}: npc")
        x, y = u16(b, off), u16(b, off + 2)
        name = cstr(b[off + 5:off + 29])
        sprite = cstr(b[off + 29:off + 53])
        n_shop = b[off + 53]
        off += 54
        _need(b, off, 2 * n_shop, f"{path}: npc shop")
        shop = [u16(b, off + 2 * k) for k in range(n_shop)]
        off += 2 * n_shop
        if x >= w or y >= h:
            raise CatalogError(f"{path}: npc {name} at {x},{y} outside {w}x{h}")
        out["npcs"].append({"x": x, "y": y, "name": name, "sprite": sprite, "shop": shop})
    if off != len(b):
        raise CatalogError(f"{path}: {len(b) - off} trailing bytes after {n} npcs")
    return out


# ---------------------------------------------------------------- catalogue build
def _slug(text: str) -> str:
    out = "".join(c.lower() if c.isalnum() else "-" for c in text)
    return "-".join(p for p in out.split("-") if p) or "npc"


def _rel(path: Path, root: Path) -> str:
    return path.relative_to(root).as_posix()


def bundle_digest(conv: Path = CONV) -> str:
    """Fingerprint of the shipped converted files, so two builds are comparable."""
    h = hashlib.sha256()
    files = [p for p in conv.rglob("*") if p.is_file()
             and not p.name.endswith(("_preview.png", "_walk.png"))]
    for p in sorted(files, key=lambda q: q.relative_to(conv).as_posix()):
        h.update(p.relative_to(conv).as_posix().encode("utf-8"))
        h.update(b"\0")
        h.update(hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()


def build_catalog(conv: Path = CONV, root: Path = ROOT, start_map: str = START_MAP) -> dict:
    maps_dir = conv / "maps"
    db_dir = conv / "db"
    if not maps_dir.is_dir():
        raise CatalogError(f"{maps_dir}: missing converted maps (run ./build.sh assets)")
    for name in ("items.rdb", "mobs.rdb"):
        if not (db_dir / name).is_file():
            raise CatalogError(f"{db_dir / name}: missing (run ./build.sh assets)")

    items = read_items(db_dir / "items.rdb")
    mobs = read_mobs(db_dir / "mobs.rdb")
    entries: list[dict] = []
    maps: dict[str, dict] = {}

    for rmap in sorted(maps_dir.glob("*.rmap")):
        name = rmap.stem
        w, h, _tiles = read_rmap(rmap)
        info = read_rinfo(maps_dir / f"{name}.rinfo", w, h)
        n_types, n_inst = read_rdec(maps_dir / f"{name}.rdec")
        maps[name] = {"w": w, "h": h, "info": info, "tiles": _tiles}

        entries.append({
            "id": f"map:{name}",
            "type": "map",
            "name": name,
            "work_package": "WP-1-prontera-ring" if name in PRONTERA_RING else "WP-0-unassigned",
            "offline_policy": "required-offline",
            "depends_on": [],
            "accept_test": f"accept:map:{name}",
            "artifacts": [
                _rel(maps_dir / f"{name}.rmap", root),
                _rel(maps_dir / f"{name}.rinfo", root),
                _rel(maps_dir / f"{name}.rgnd", root),
                _rel(maps_dir / f"{name}_ground.png", root),
            ],
            "attrs": {"w": w, "h": h, "spawns": len(info["spawns"]),
                      "warps": len(info["warps"]), "npcs": len(info["npcs"]),
                      "decor_types": n_types, "decor_instances": n_inst},
        })

        seen_warp: Counter[str] = Counter()
        for wp in info["warps"]:
            key = f"{wp['x']}x{wp['y']}"
            seen_warp[key] += 1
            wid = f"warp:{name}:{key}" + (f":{seen_warp[key]}" if seen_warp[key] > 1 else "")
            entries.append({
                "id": wid,
                "type": "warp",
                "name": f"{name} {wp['x']},{wp['y']} -> {wp['dest']}",
                "work_package": "WP-1-prontera-ring" if name in PRONTERA_RING else "WP-0-unassigned",
                "offline_policy": "required-offline",
                "depends_on": [f"map:{wp['dest']}"],
                "accept_test": f"accept:{wid}",
                "artifacts": [],
                "attrs": wp,
            })

        for k, sp in enumerate(info["spawns"]):
            sid = f"spawn:{name}:{k}"
            mob_name = mobs.get(sp["mob"], {}).get("name", f"mob {sp['mob']}")
            entries.append({
                "id": sid,
                "type": "spawn",
                "name": f"{name} {mob_name} x{sp['count']}",
                "work_package": "WP-1-prontera-ring" if name in PRONTERA_RING else "WP-0-unassigned",
                "offline_policy": "required-offline",
                "depends_on": [f"map:{name}", f"mob:{sp['mob']}"],
                "accept_test": f"accept:{sid}",
                "artifacts": [],
                "attrs": sp,
            })

        seen_npc: Counter[str] = Counter()
        for npc in info["npcs"]:
            slug = _slug(npc["name"])
            seen_npc[slug] += 1
            nid = f"npc:{name}:{slug}" + (f":{seen_npc[slug]}" if seen_npc[slug] > 1 else "")
            entries.append({
                "id": nid,
                "type": "npc",
                "name": npc["name"],
                "work_package": "WP-1-prontera-ring" if name in PRONTERA_RING else "WP-0-unassigned",
                "offline_policy": "required-offline",
                "depends_on": [f"map:{name}"] + [f"item:{i}" for i in npc["shop"]],
                "accept_test": f"accept:{nid}",
                "artifacts": [
                    _rel(conv / "sprites" / f"npc_{npc['sprite']}.png", root),
                    _rel(conv / "sprites" / f"npc_{npc['sprite']}.rspr", root),
                ],
                "attrs": {"x": npc["x"], "y": npc["y"], "sprite": npc["sprite"],
                          "shop": npc["shop"]},
            })

    for mid, mob in sorted(mobs.items()):
        entries.append({
            "id": f"mob:{mid}",
            "type": "mob",
            "name": mob["name"],
            "work_package": "WP-1-prontera-ring",
            "offline_policy": "required-offline",
            "depends_on": [],
            "accept_test": f"accept:mob:{mid}",
            "artifacts": [
                _rel(conv / "sprites" / f"{mob['sprite']}.png", root),
                _rel(conv / "sprites" / f"{mob['sprite']}.rspr", root),
            ],
            "attrs": {"sprite": mob["sprite"], "level": mob["level"]},
        })
        seen_drops: Counter[str] = Counter()
        for item_id, rate in mob["drops"]:
            seen_drops[str(item_id)] += 1
            did = f"drop:{mid}:{item_id}"
            if seen_drops[str(item_id)] > 1:
                did += f":{seen_drops[str(item_id)]}"
            entries.append({
                "id": did,
                "type": "drop",
                "name": f"{mob['name']} -> item {item_id}",
                "work_package": "WP-1-prontera-ring",
                "offline_policy": "required-offline",
                "depends_on": [f"mob:{mid}", f"item:{item_id}"],
                "accept_test": f"accept:{did}",
                "artifacts": [],
                "attrs": {"mob": mid, "item": item_id, "rate": rate},
            })

    for iid, item in sorted(items.items()):
        entries.append({
            "id": f"item:{iid}",
            "type": "item",
            "name": item["name"],
            "work_package": "WP-1-prontera-ring",
            "offline_policy": "required-offline",
            "depends_on": [],
            "accept_test": f"accept:item:{iid}",
            "artifacts": [_rel(conv / "icons" / f"{iid}.png", root)],
            "attrs": {"kind": item["type"], "buy": item["buy"], "weight": item["weight"]},
        })

    entries.sort(key=lambda e: (e["type"], e["id"]))
    return {
        "schema": SCHEMA,
        "source": {
            "kind": "provisional",
            "label": SOURCE_LABEL,
            "bundle_sha256": bundle_digest(conv),
        },
        "start_map": start_map,
        "entries": entries,
    }


# ---------------------------------------------------------------- validation
def load_catalog(path: Path = CATALOG) -> dict:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        raise CatalogError(f"{path}: no catalogue (run: python3 tools/ro_catalog.py bootstrap)")
    except json.JSONDecodeError as e:
        raise CatalogError(f"{path}: invalid JSON: {e}")


def _graph(entries: list[dict]) -> dict[str, set[str]]:
    adj: dict[str, set[str]] = defaultdict(set)
    for e in entries:
        if e["type"] == "warp":
            src = e["id"].split(":")[1]
            dest = e["attrs"]["dest"]
            adj[src].add(dest)
    return adj


def _reachable(adj: dict[str, set[str]], start: str) -> set[str]:
    seen = {start}
    queue = deque([start])
    while queue:
        for nxt in adj.get(queue.popleft(), ()):  # type: ignore[arg-type]
            if nxt not in seen:
                seen.add(nxt)
                queue.append(nxt)
    return seen


def _reverse(adj: dict[str, set[str]]) -> dict[str, set[str]]:
    rev: dict[str, set[str]] = defaultdict(set)
    for src, dests in adj.items():
        for dst in dests:
            rev[dst].add(src)
    return rev


Issue = tuple[str | None, str]


def validate(doc: dict, conv: Path = CONV, root: Path = ROOT, strict: bool = False) -> tuple[list[Issue], list[Issue]]:
    """Return (errors, warnings) as (entry_id or None, message) pairs."""
    errors: list[Issue] = []
    warnings: list[Issue] = []

    if doc.get("schema") != SCHEMA:
        errors.append((None, f"schema: expected {SCHEMA}, got {doc.get('schema')!r}"))
    source = doc.get("source") or {}
    if source.get("kind") not in ("provisional", "reference"):
        errors.append((None, f"source.kind: expected provisional|reference, got {source.get('kind')!r}"))
    elif source["kind"] == "provisional":
        warnings.append((None, "source is provisional: the denominator is what the pipeline converted, "
                               "not what the game contains"))

    entries = doc.get("entries")
    if not isinstance(entries, list):
        return errors + [(None, "entries: missing or not a list")], warnings

    all_ids = {e.get("id") for e in entries if isinstance(e, dict)}
    by_id: dict[str, dict] = {}
    for e in entries:
        eid = e.get("id")
        if not isinstance(eid, str) or ":" not in eid:
            errors.append((None, f"entry without a valid id: {e!r}"))
            continue
        if eid in by_id:
            errors.append((eid, f"{eid}: duplicate id"))
            continue
        by_id[eid] = e
        etype = e.get("type")
        if etype not in TYPES:
            errors.append((eid, f"{eid}: unknown type {etype!r}"))
        elif not eid.startswith(f"{etype}:"):
            errors.append((eid, f"{eid}: id prefix does not match type {etype}"))
        if e.get("offline_policy") not in OFFLINE:
            errors.append((eid, f"{eid}: offline_policy {e.get('offline_policy')!r} not in {OFFLINE}"))
        if not isinstance(e.get("work_package"), str) or not e["work_package"]:
            errors.append((eid, f"{eid}: work_package missing"))
        if e.get("accept_test") != f"accept:{eid}":
            errors.append((eid, f"{eid}: accept_test must be 'accept:{eid}'"))
        deps = e.get("depends_on")
        if not isinstance(deps, list):
            errors.append((eid, f"{eid}: depends_on must be a list"))
            deps = []
        for dep in deps:
            if dep not in all_ids:
                errors.append((eid, f"{eid}: dangling dependency {dep}"))
        for prefix in REQUIRED_DEPS.get(etype, ()):
            if not any(str(d).startswith(f"{prefix}:") for d in deps):
                errors.append((eid, f"{eid}: missing required {prefix}:* dependency"))

    for eid, e in by_id.items():
        for art in e.get("artifacts") or []:
            if not (root / art).is_file():
                if e["type"] == "item":
                    warnings.append((eid, f"{eid}: icon missing ({art})"))
                else:
                    errors.append((eid, f"{eid}: artifact missing ({art})"))

    maps = {eid.split(":", 1)[1]: e for eid, e in by_id.items() if e["type"] == "map"}
    start = doc.get("start_map", START_MAP)
    if start not in maps:
        errors.append((None, f"start_map {start!r}: no map entry"))
    adj = _graph(entries)
    reach = _reachable(adj, start) if start in maps else set()
    rev = _reverse(adj)
    back = _reachable(rev, start) if start in maps else set()

    for name in sorted(maps):
        if name not in reach:
            errors.append((f"map:{name}", f"map:{name}: unreachable from {start}"))
        elif name not in back:
            errors.append((f"map:{name}", f"map:{name}: no route back to {start}"))

    for eid, e in by_id.items():
        if e["type"] != "warp":
            continue
        a = e["attrs"]
        dest = a["dest"]
        if dest not in maps:
            errors.append((eid, f"{eid}: destination {dest} is not a converted map"))
            continue
        dw, dh, tiles = read_rmap(conv / "maps" / f"{dest}.rmap")
        idx = a["dest_y"] * dw + a["dest_x"]
        # ro_convert remap: 0 grass, 1 wall, 2 dirt, 3 tree; walkable = 0 or 2.
        if a["dest_x"] >= dw or a["dest_y"] >= dh or idx >= len(tiles) or tiles[idx] not in (0, 2):
            errors.append((eid, f"{eid}: landing {a['dest_x']},{a['dest_y']} on {dest} is not walkable"))

    for eid, e in by_id.items():
        if e["type"] == "npc" and not e["attrs"].get("shop"):
            warnings.append((eid, f"{eid}: no shop and no dialogue engine yet (decoration only)"))

    if strict:
        errors.extend(warnings)
    return errors, warnings


# ---------------------------------------------------------------- report
REASONS = (
    "artifact missing", "icon missing", "dangling dependency", "unreachable", "no route back",
    "is not walkable", "is not a converted map", "offline_policy", "accept_test", "work_package",
    "missing required", "duplicate id", "unknown type", "schema", "start_map", "entries",
)


def _reason(msg: str) -> str:
    for marker in REASONS:
        if marker in msg:
            return marker
    return msg.split(": ", 1)[-1]


def report(doc: dict, errors: list["Issue"], warnings: list["Issue"]) -> dict:
    entries = doc.get("entries", [])
    by_id = {e["id"]: e for e in entries}
    bad = {eid for eid, _msg in errors if eid in by_id}

    rows = []
    for etype in TYPES:
        items = [e for e in entries if e["type"] == etype]
        if not items and etype != "quest":
            continue
        failed = len([e for e in items if e["id"] in bad])
        rows.append({"type": etype, "total": len(items), "ok": len(items) - failed,
                     "failed": failed})

    gear = [e for e in entries if e["type"] == "item" and e["attrs"].get("kind") in (3, 4)]
    rows.append({"type": "gear (derived)", "total": len(gear), "ok": len(gear), "failed": 0})

    maps = [e for e in entries if e["type"] == "map"]
    return {
        "source": doc.get("source", {}),
        "start_map": doc.get("start_map"),
        "entries": len(entries),
        "rows": rows,
        "maps_total": len(maps),
        "maps_failed": len([m for m in maps if m["id"] in bad]),
        "errors": len(errors),
        "warnings": len(warnings),
        "top_reasons": Counter(_reason(msg) for _eid, msg in errors).most_common(8),
    }


def print_report(rep: dict, detail: bool = False, doc: dict | None = None) -> None:
    src = rep["source"]
    print(f"ro-catalog — source {src.get('kind')}: {src.get('label')}")
    print(f"bundle {str(src.get('bundle_sha256'))[:16]}  start {rep['start_map']}  "
          f"entries {rep['entries']}")
    print()
    print("valid = catalogue entry present and its references resolve (not yet playable)")
    print(f"{'type':<16}{'total':>7}{'valid':>7}{'failed':>8}")
    for row in rep["rows"]:
        print(f"{row['type']:<16}{row['total']:>7}{row['ok']:>7}{row['failed']:>8}")
    print()
    print(f"maps failed: {rep['maps_failed']}/{rep['maps_total']}  "
          f"errors: {rep['errors']}  warnings: {rep['warnings']}")
    for reason, n in rep["top_reasons"]:
        print(f"  {n:>3}x {reason}")
    if any(r["type"] == "quest" and r["total"] == 0 for r in rep["rows"]):
        print("  quests: 0 — no entries until a reference catalogue supplies them")
    if detail and doc is not None:
        by_type = defaultdict(list)
        for e in doc["entries"]:
            by_type[e["type"]].append(e["id"])
        for etype in sorted(by_type):
            print(f"  {etype}: {', '.join(by_type[etype][:8])}"
                  + (" ..." if len(by_type[etype]) > 8 else ""))


# ---------------------------------------------------------------- CLI
def cmd_bootstrap(args: argparse.Namespace) -> int:
    doc = build_catalog(Path(args.conv), ROOT)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(doc, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    try:
        shown: object = out.relative_to(ROOT)
    except ValueError:
        shown = out
    print(f"bootstrap: {len(doc['entries'])} entries -> {shown}")
    return 0


def cmd_check(args: argparse.Namespace) -> int:
    doc = load_catalog(Path(args.catalog))
    errors, warnings = validate(doc, Path(args.conv), ROOT, strict=args.strict)
    if args.drift:
        fresh = build_catalog(Path(args.conv), ROOT)
        if json.dumps(doc, sort_keys=True) != json.dumps(fresh, sort_keys=True):
            old = {e["id"] for e in doc.get("entries", [])}
            new = {e["id"] for e in fresh["entries"]}
            missing = sorted(new - old)[:5]
            extra = sorted(old - new)[:5]
            errors.append((None, "catalogue is stale: run bootstrap (new: "
                                f"{missing or '-'}; gone: {extra or '-'})"))
    for _eid, msg in warnings:
        print(f"warning: {msg}", file=sys.stderr)
    for _eid, msg in errors:
        print(f"error: {msg}", file=sys.stderr)
    print(f"check: {len(errors)} errors, {len(warnings)} warnings")
    return 1 if errors else 0


def cmd_report(args: argparse.Namespace) -> int:
    doc = load_catalog(Path(args.catalog))
    errors, warnings = validate(doc, Path(args.conv), ROOT, strict=False)
    rep = report(doc, errors, warnings)
    if args.json:
        print(json.dumps(rep, indent=2, sort_keys=True))
    else:
        print_report(rep, detail=args.detail, doc=doc)
    return 1 if errors else 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--catalog", default=str(CATALOG))
    ap.add_argument("--conv", default=str(CONV))
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("bootstrap", help="rebuild the catalogue from data/conv")
    b.add_argument("--out", default=str(CATALOG))
    b.set_defaults(func=cmd_bootstrap)
    c = sub.add_parser("check", help="validate the catalogue; CI gate")
    c.add_argument("--drift", action="store_true", help="fail when the catalogue is stale")
    c.add_argument("--strict", action="store_true", help="treat warnings as errors")
    c.set_defaults(func=cmd_check)
    r = sub.add_parser("report", help="progress per category")
    r.add_argument("--json", action="store_true")
    r.add_argument("--detail", action="store_true", help="list entry ids per type")
    r.set_defaults(func=cmd_report)
    args = ap.parse_args(argv)
    try:
        return args.func(args)
    except CatalogError as e:
        print(f"ro_catalog: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
