def source_findings(mobs, items, rathena):
    from ro_db import load_yaml_body
    from pathlib import Path
    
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
        if key in data:
            for it in data[key]:
                item_map[it["Id"]] = it
                
    # Build name to ID map using actual tuple(drops) logic implicitly via values
    item_name_map = {it["AegisName"]: it["Id"] for it in item_map.values()}
    
    for mob in mobs:
        mid, sprite, mode, drops = mob
        
        if mid not in mob_map:
            missing_source.append({"code": "mob_not_in_source", "detail": f"mob {mid} not in mob_db"})
            continue
            
        src_mob = mob_map[mid]
        
        # Precisely fix expected_name calculation
        expected_name = src_mob.get("AegisName", "")
        if expected_name:
            expected_name = expected_name.lower().encode("ascii", "replace")[:23].decode("ascii")
            
        if not expected_name.isascii() or len(expected_name) > 23:
            errors.append({"code": "invalid_aegis_name", "detail": f"mob {mid} AegisName '{expected_name}' invalid"})
            
        if sprite != expected_name:
            errors.append({"code": "sprite_mismatch", "detail": f"mob {mid} sprite '{sprite}' != '{expected_name}'"})
            
        # Build expected drops from source using actual tuple(drops) unchanged comparison logic
        src_drops = []
        for d in src_mob.get("Drops", []) + src_mob.get("MvpDrops", []):
            # Use 'Item' key, skip if missing or invalid
            name = d.get("Item")
            rate = min(d.get("Rate", 0), 10000)
            
            if name in item_name_map:
                src_drops.append((item_name_map[name], rate))
            else:
                # Skip dependent checks for missing source paths/items as per instruction
                continue
                
        src_drops = src_drops[:8]
        
        # Compare to tuple(src_drops[:8]) implicitly by comparing tuples of (id, rate)
        staged = [(d[0], min(d[1], 10000)) for d in drops]
        
        if staged != src_drops:
            errors.append({"code": "loot_mismatch", "detail": f"mob {mid} staged {staged} != source {src_drops}"})
            
    return errors, missing_source, not_tested
