"""ATLAS-01 synthetic catalog consistency and counts."""


def audit(catalog):
    """Audit a synthetic catalog dict and return summary metrics."""
    if not isinstance(catalog, dict) or "maps" not in catalog:
        raise ValueError("catalog must contain a 'maps' dict")
    maps = catalog["maps"]
    if not isinstance(maps, dict):
        raise ValueError("catalog['maps'] must be a dict")

    catalogue_maps = len(maps)
    content_maps = 0
    warp_links = 0
    spawn_lines = 0
    unique_mobs = set()
    dangling = set()
    duplicates = set()
    by_region = {}

    for name, data in maps.items():
        if not isinstance(data, dict):
            raise ValueError(f"map {name!r} must be a dict")
        status = data.get("status")
        region = data.get("region")
        warps = data.get("warps_out") or []
        spawns = data.get("spawns") or []

        if status == "content":
            content_maps += 1
            if region:
                by_region[region] = by_region.get(region, 0) + 1

        warp_links += len(warps)
        spawn_lines += len(spawns)

        for spawn in spawns:
            if isinstance(spawn, (list, tuple)) and len(spawn) > 0:
                unique_mobs.add(spawn[0])

        seen_warps = set()
        for warp in warps:
            if not isinstance(warp, (list, tuple)) or len(warp) < 3:
                continue
            dest = warp[2]
            if dest not in maps:
                dangling.add(f"{name} -> {dest}")
            key = tuple(warp)
            if key in seen_warps:
                x = warp[0] if len(warp) > 0 else 0
                y = warp[1] if len(warp) > 1 else 0
                duplicates.add(f"{name} -> {dest} @ {x},{y}")
            else:
                seen_warps.add(key)

    return {
        "catalogue_maps": catalogue_maps,
        "content_maps": content_maps,
        "warp_links": warp_links,
        "spawn_lines": spawn_lines,
        "unique_mobs": len(unique_mobs),
        "dangling_targets": sorted(dangling),
        "duplicate_warps": sorted(duplicates),
        "by_region": by_region,
        "scope": "catalogue metadata only",
        "device_status": "NOT_RUN",
    }
