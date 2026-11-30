"""ATLAS-03: Disk inventory and conservative, non-device storage estimates."""
from pathlib import Path


def _safe_join(base: Path, name: str) -> Path | None:
    """
    Safely join a base path with a name, preventing path traversal.

    Args:
        base: The base directory path.
        name: The name to join.

    Returns:
        The joined path if safe, None if the name is invalid or escapes base.
    """
    if not name or name in (".", "..") or "/" in name or "\\" in name:
        return None
    candidate = base / name
    try:
        candidate.resolve().relative_to(base.resolve())
    except (ValueError, OSError):
        return None
    return candidate


def _safe_stat_size(path: Path) -> int:
    """
    Safely get the size of a file, returning 0 on failure.

    Args:
        path: The file path.

    Returns:
        The file size in bytes, or 0 if the file cannot be read.
    """
    try:
        if path.is_file():
            return path.stat().st_size
    except OSError:
        pass
    return 0


def audit(conv: Path, names: list[str]) -> dict:
    """
    Audit disk usage for a set of maps in a converted-data root.

    Args:
        conv: Path to the local converted-data root.
        names: List of map names to audit.

    Returns:
        A dictionary containing audit results.
    """
    # Deduplicate and sort names for deterministic order
    unique_names = sorted(set(names))

    map_count = len(unique_names)
    paired_count = 0
    missing_rmap = []
    missing_rinfo = []
    total_disk_bytes = 0
    decor_disk_bytes = 0
    map_details = []

    for name in unique_names:
        map_bytes = 0
        has_rmap = False
        has_rinfo = False

        # Check maps/MAP.rmap
        rmap_path = _safe_join(conv / "maps", f"{name}.rmap")
        if rmap_path is not None:
            size = _safe_stat_size(rmap_path)
            if size > 0:
                has_rmap = True
                map_bytes += size
            else:
                missing_rmap.append(name)
        else:
            missing_rmap.append(name)

        # Check maps/MAP.rinfo
        rinfo_path = _safe_join(conv / "maps", f"{name}.rinfo")
        if rinfo_path is not None:
            size = _safe_stat_size(rinfo_path)
            if size > 0:
                has_rinfo = True
                map_bytes += size
            else:
                missing_rinfo.append(name)
        else:
            missing_rinfo.append(name)

        # Check decor/MAP/*.png
        decor_dir = _safe_join(conv / "decor", name)
        if decor_dir is not None:
            try:
                if decor_dir.is_dir():
                    for png_file in decor_dir.glob("*.png"):
                        size = _safe_stat_size(png_file)
                        if size > 0:
                            map_bytes += size
                            decor_disk_bytes += size
            except OSError:
                pass

        if has_rmap and has_rinfo:
            paired_count += 1

        total_disk_bytes += map_bytes
        map_details.append({
            "map": name,
            "disk_bytes": map_bytes
        })

    # Sort largest_maps: descending bytes, ascending name
    largest_maps = sorted(map_details, key=lambda x: (-x["disk_bytes"], x["map"]))

    return {
        "map_count": map_count,
        "paired_count": paired_count,
        "missing_rmap": sorted(missing_rmap),
        "missing_rinfo": sorted(missing_rinfo),
        "total_disk_bytes": total_disk_bytes,
        "decor_disk_bytes": decor_disk_bytes,
        "largest_maps": largest_maps,
        "device_rss_mib": None,
        "device_status": "NOT_RUN"
    }
