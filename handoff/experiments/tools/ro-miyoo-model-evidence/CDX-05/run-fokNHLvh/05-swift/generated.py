from collections import Counter
from mapcheck import read_rinfo
import region_gate

def audit_spawns(assets, catalogue, maps, mob_ids):
    """Audit spawn rows against catalogue and validate mob IDs."""
    rows, errors = [], []
    for name in maps:
        rinfo_path = assets / "maps" / f"{name}.rinfo"
        rmap_path = assets / "maps" / f"{name}.rmap"
        try:
            rinfo = read_rinfo(rinfo_path)
        except Exception:
            errors.append({"code": "missing_metadata", "detail": f"Failed to read {rinfo_path}"})
            continue
        try:
            region_gate.read_rmap(rmap_path)
        except Exception:
            errors.append({"code": "missing_rmap", "detail": f"Failed to read {rmap_path}"})
            continue
        if "spawns" not in rinfo:
            errors.append({"code": "malformed_metadata", "detail": f"No spawns in {name}"})
            continue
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
            errors.append({"code": "mismatch", "detail": f"Missing: {dict(missing)}, Extra: {dict(extra)}"})
        by_mob = {}
        total_instances = 0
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
            total_instances += count
        rows.append({
            "map": name,
            "spawn_rows": len(real_rows),
            "spawn_instances": total_instances,
            "by_mob": by_mob
        })
    return rows, errors
