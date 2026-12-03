import struct
from pathlib import Path

WARP = struct.Struct("<4H16s2H")  # x, y, xs, ys, dest[16], dest_x, dest_y
NPC_HEAD = 4 + 1 + 24 + 24        # u16 x, y, u8 dir, name[24], sprite[24]
WALKABLE = (0, 2)                 # engine/core.c load: cell & 3 -> GRASS, WALL, DIRT, TREE; GRASS and DIRT walk

def read_rinfo(path):
    b = path.read_bytes()
    if b[:4] != b"RINF":
        raise ValueError(f"{path.name}: not an RINF file")
    try:
        off = 4 + 16
        (n_spawn,) = struct.unpack_from("<H", b, off)
        off += 2 + n_spawn * SPAWN_SIZE
        (n_warp,) = struct.unpack_from("<H", b, off)
        off += 2
        warps = []
        for _ in range(n_warp):
            x, y, xs, ys, dest, dx, dy = WARP.unpack_from(b, off)
            off += WARP.size
            warps.append({"x": x, "y": y, "xs": xs, "ys": ys,
                          "dest": dest.split(b"\0")[0].decode(), "dx": dx, "dy": dy})
        (n_npc,) = struct.unpack_from("<H", b, off)
        off += 2
    except struct.error as exc:
        raise ValueError(f"{path.name}: truncated ({exc})") from None
    shops = 0
    for _ in range(n_npc):
        if off + NPC_HEAD >= len(b):
            raise ValueError(f"{path.name}: truncated NPC record")
        n_shop = b[off + NPC_HEAD]
        record_len = NPC_HEAD + 1 + 2 * n_shop
        if off + record_len > len(b):
            raise ValueError(f"{path.name}: truncated NPC record")
        shops += n_shop > 0
        off += record_len
    if off != len(b):
        raise ValueError(f"{path.name}: {len(b) - off} trailing bytes")
    return {"spawns": n_spawn, "warps": warps, "npcs": n_npc, "shops": shops}

def label_areas(w, h, walk):
    """Walkable area id per cell (8-connected), -1 for blocked cells."""
    pass # Placeholder as per original source snippet

def patch_shops(rinfo_path, rules, width, height, walk):
    path = Path(rinfo_path)
    rinfo = read_rinfo(path)
    
    raw_bytes = path.read_bytes()
    n_warp = struct.unpack_from("<H", raw_bytes, 20)[0]
    warp_offset = 22
    
    warps_rects = []
    for i in range(n_warp):
        x, y, xs, ys, dest, dx, dy = WARP.unpack_from(raw_bytes, warp_offset)
        warp_offset += WARP.size
        # Warp rectangle defined by (x,y) and (xs,ys)
        warps_rects.append((x, y, xs, ys))

    n_npc = struct.unpack_from("<H", raw_bytes, 20 + 2 + n_warp * WARP.size)[0]
    npc_offset = 20 + 2 + n_warp * WARP.size + 2
    
    matches = []
    for i in range(n_npc):
        if npc_offset + NPC_HEAD >= len(raw_bytes):
            break
        n_shop = raw_bytes[npc_offset + NPC_HEAD]
        record_len = NPC_HEAD + 1 + 2 * n_shop
        
        # Extract x, y (little endian u16 at offset 0 and 2 relative to npc_offset)
        rel_x = struct.unpack_from("<H", raw_bytes, npc_offset)[0]
        rel_y = struct.unpack_from("<H", raw_bytes, npc_offset + 2)[0]
        
        # Extract name (bytes 4 to 28 relative to npc_offset)
        name_bytes = raw_bytes[npc_offset + 4 : npc_offset + 28]
        
        # Check if this NPC has shops
        if n_shop == 0:
            npc_offset += record_len
            continue
            
        # Check rules for exact match of name, old_x, old_y
        found_rule = None
        for rule_name, rule_data in rules.items():
            if rule_data['name'] != name_bytes.decode('utf-8', errors='ignore'):
                continue
            if rule_data['old_x'] != rel_x:
                continue
            # engine row = height - 1 - old_y
            if rule_data['old_y'] != (height - 1 - rel_y):
                continue
            
            found_rule = rule_data
            break
        
        if found_rule:
            new_x = found_rule['new_x']
            new_y = found_rule['new_y']
            
            # Validate bounds
            if not (0 <= new_x < width and 0 <= new_y < height):
                continue
            
            # Validate walkability
            cell_idx = new_y * width + new_x
            if cell_idx >= len(walk) or (walk[cell_idx] & 3) not in WALKABLE:
                continue
            
            # Check outside any warp rectangle
            inside_warp = False
            for wx, wy, wxs, wys in warps_rects:
                # Assuming simple bounding box check based on x,y,xs,ys
                if wx <= new_x < wx + wxs and wy <= new_y < wy + wys:
                    inside_warp = True
                    break
            
            if inside_warp:
                continue
                
            matches.append((npc_offset, rel_x, rel_y, new_x, new_y))
        
        npc_offset += record_len

    # Apply changes in reverse order to maintain offsets if needed, though we are using pack_into on original bytes
    # We need to modify the x,y fields of the matching NPC records.
    # The x is at offset 0, y at offset 2 relative to npc_offset.
    
    for match in matches:
        npc_off, old_x, old_y, new_x, new_y = match
        struct.pack_into("<HH", raw_bytes, npc_off, new_x, new_y)

    return (raw_bytes, len(matches))
