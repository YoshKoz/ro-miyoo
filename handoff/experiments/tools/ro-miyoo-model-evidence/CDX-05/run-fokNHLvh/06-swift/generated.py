from pathlib import Path
from collections import Counter

def binary_findings(mobs, items):
    findings = []
    mob_ids = [m[0] for m in mobs]
    item_ids = list(items)
    # Detect exact duplicated/0 mob and item IDs
    for val, cnt in Counter(mob_ids).items():
        if val == 0:
            findings.append({"code": "zero_mob_id", "detail": f"mob id 0 found"})
        elif cnt > 1:
            findings.append({"code": "dup_mob_id", "detail": f"mob id {val} duplicated"})
    for val, cnt in Counter(item_ids).items():
        if val == 0:
            findings.append({"code": "zero_item_id", "detail": f"item id 0 found"})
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
    item_name_map = {it["AegisName"]: it["Id"] for it in item_map.values()}
    for mob in mobs:
        mid, sprite, mode, drops = mob
        if mid not in mob_map:
            missing_source.append({"code": "mob_not_in_source", "detail": f"mob {mid} not in mob_db"})
            continue
        src_mob = mob_map[mid]
        expected_name = src_mob.get("AegisName", "")
        if not expected_name.isascii() or len(expected_name) > 23:
            errors.append({"code": "invalid_aegis_name", "detail": f"mob {mid} AegisName '{expected_name}' invalid"})
        if sprite != expected_name:
            errors.append({"code": "sprite_mismatch", "detail": f"mob {mid} sprite '{sprite}' != '{expected_name}'"})
        # Build expected drops from source
        src_drops = []
        for d in src_mob.get("Drops", []) + src_mob.get("MvpDrops", []):
            name = d.get("Item")
            rate = min(d.get("Rate", 0), 10000)
            if name in item_name_map:
                src_drops.append((item_name_map[name], rate))
            else:
                missing_source.append({"code": "item_name_unresolved", "detail": f"mob {mid} item '{name}' not in source"})
        src_drops = src_drops[:8]
        staged = [(d[0], min(d[1], 10000)) for d in drops]
        if staged != src_drops:
            errors.append({"code": "loot_mismatch", "detail": f"mob {mid} staged {staged} != source {src_drops}"})
    return errors, missing_source, not_tested
