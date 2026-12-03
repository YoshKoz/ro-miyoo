def build_report(assets, catalogue, rathena):
    m = read_mobs(assets / "db/mobs.rdb")
    i = read_items(assets / "db/items.rdb")
    errors = binary_findings(m, i)
    se, missing, nt = source_findings(m, i, rathena)
    maps, me = audit_spawns(assets, catalogue, PRONTERA, {x[0] for x in m})
    art, ae, ant = audit_sprites(assets, m)
    
    summary = {
        "maps_checked": len(maps),
        "mob_records": len(m),
        "item_records": len(i),
        "spawn_rows": sum(row["spawn_rows"] for row in maps),
        "spawn_instances": sum(row["spawn_instances"] for row in maps),
        "loot_rows": sum(len(row[3]) for row in m),
        "sprites_checked": len(art),
        "directions_checked": sum(1 for d in art if d.get("checked", False)),
        "directions_missing": sum(1 for d in art if not d.get("checked", False))
    }
    
    return {
        "summary": summary,
        "errors": [e for e in errors],
        "missing_source": missing,
        "not_tested": nt + ant,
        "maps": maps,
        "sprites": art
    }
