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
            continue
        x0, x1 = max(0, x - xs), min(w - 1, x + xs)
        y0, y1 = max(0, row - ys), min(h - 1, row + ys)
        walkable = any(any(walk[y * w + x0:y * w + x1 + 1]) for y in range(y0, y1 + 1))
        if not walkable:
            findings.append({"code": "spawn_area_blocked",
                             "detail": f"{rinfo_path.name} mob {mob_id} count {count} area ({x},{row})±({xs},{ys}) has zero walkable cells"})
    return findings
