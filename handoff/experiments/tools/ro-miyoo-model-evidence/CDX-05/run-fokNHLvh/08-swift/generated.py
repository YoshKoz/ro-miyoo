from pathlib import Path
from ro_db import cstr, load_yaml_body

def source_findings(mobs, items, rathena):
    errors = []
    missing_source = []
    not_tested = []
    base = Path(rathena) / "db" / "pre-re"
    mob_path = base / "mob_db.yml"
    item_paths = [base / "item_db_usable.yml", base / "item_db_etc.yml", base / "item_db_equip.yml"]
    mob_rows = None
    if mob_path.exists():
        mob_rows = load_yaml_body(mob_path)
    else:
        missing_source.append({"code": "missing_source", "detail": "mob_db.yml"})
    item_rows = []
    all_items_present = True
    for p in item_paths:
        if p.exists():
            item_rows.extend(load_yaml_body(p))
        else:
            all_items_present = False
            missing_source.append({"code": "missing_source", "detail": p.name})
    mob_map = {}
    if mob_rows is not None:
        for row in mob_rows:
            try:
                sprite = cstr(row["AegisName"].lower(), 24).split(b"\x00", 1)[0].decode("ascii")
                mob_map[int(row["ID"])] = sprite
            except Exception:
                continue
    item_ids = set()
    if all_items_present:
        for row in item_rows:
            try:
                item_ids.add(int(row["ID"]))
            except Exception:
                continue
    for mob in mobs:
        mid, sprite, mode, drops = mob
        if mob_rows is not None:
            if mid not in mob_map:
                errors.append({"code": "mob_missing", "detail": f"mob id {mid} not in source"})
            elif mob_map[mid] != sprite:
                errors.append({"code": "mob_sprite_mismatch", "detail": f"mob {mid} sprite {sprite} != source {mob_map[mid]}"})
    if all_items_present:
        for iid in items:
            if iid not in item_ids:
                errors.append({"code": "item_missing", "detail": f"item id {iid} not in source"})
    if mob_rows is not None and all_items_present:
        for mob in mobs:
            mid, sprite, mode, drops = mob
            if mid not in mob_map:
                continue
            row = next((r for r in mob_rows if int(r["ID"]) == mid), None)
            if row is None:
                continue
            expected = []
            for key in ("Drops", "MvpDrops"):
                for entry in row.get(key, []):
                    name, rate = entry.split(",")
                    rate = int(rate)
                    if name in item_ids:
                        expected.append((name, min(rate, 10000)))
                    else:
                        missing_source.append({"code": "unresolved_drop", "detail": f"mob {mid} drop {name}"})
            expected = tuple(expected[:8])
            actual = tuple(drops)
            if actual != expected:
                errors.append({"code": "drop_mismatch", "detail": f"mob {mid} drops {actual} != expected {expected}"})
    else:
        not_tested.append({"code": "not_tested", "detail": "loot comparison skipped due to missing sources"})
    return errors, missing_source, not_tested
