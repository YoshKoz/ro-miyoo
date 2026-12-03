#!/usr/bin/env python3
"""tools/ro_npc_placements.py: repair visible script NPC placements in offline RNPC files."""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

import region_gate

NONE16 = 0xFFFF
NONE32 = 0xFFFFFFFF
NPC_FMT = struct.Struct("<HHBHHHHIII")
NPC_SIZE = 25


def read_rnpc(path: Path):
    b = path.read_bytes()
    if b[:4] != b"RNPC" or len(b) < 8:
        raise ValueError(f"{path.name}: not an RNPC file")
    p, strs = 8, []
    n_str = struct.unpack_from("<H", b, 6)[0]
    for _ in range(n_str):
        n = struct.unpack_from("<H", b, p)[0]
        strs.append(b[p + 2:p + 2 + n].decode("ascii", "replace"))
        p += 2 + n
    code_len = struct.unpack_from("<I", b, p)[0]
    p += 4 + code_len
    n_npc = struct.unpack_from("<H", b, p)[0]
    npcs = []
    for _ in range(n_npc):
        vals = NPC_FMT.unpack_from(b, p + 2)
        npcs.append(vals)
        p += 2 + NPC_SIZE
    if p + 2 != len(b):
        raise ValueError(f"{path.name}: trailing bytes")
    return strs, npcs, b


def write_rnpc(path: Path, strs, code_bytes, npcs):
    out = bytearray(b"RNPC") + struct.pack("<H", 1)
    out += struct.pack("<H", len(strs))
    for s in strs:
        sb = s.encode("ascii", "replace")
        out += struct.pack("<H", len(sb)) + sb
    out += struct.pack("<I", len(code_bytes)) + code_bytes
    out += struct.pack("<H", len(npcs))
    for v in npcs:
        out += NPC_FMT.pack(*v)
    path.write_bytes(bytes(out))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Repair RO NPC placements")
    ap.add_argument("--maps-dir", required=True, type=Path)
    args = ap.parse_args(argv)

    target_map = "prt_fild02"
    target_hash = "c4cb91d0be0475ce7eb3079e0adbf8f0022c684a3c708f8a7f7129ecb8b6ec20"
    target_name = "Dvalin#1"
    old_x, old_y = 185, 270
    new_x, new_y = 184, 269

    rmap_path = args.maps_dir / f"{target_map}.rmap"
    rmap_path = rmap_path if rmap_path.exists() else Path("assets/maps") / f"{target_map}.rmap"
    if not rmap_path.exists():
        sys.exit(f"Missing RMAP: {rmap_path}")

    h = hashlib.sha256(rmap_path.read_bytes()).hexdigest()
    if h != target_hash:
        sys.exit(f"Hash mismatch for {target_map}.rmap: {h}")

    w, hgt, walkable = region_gate.read_rmap(rmap_path)
    if not (0 <= new_x < w and 0 <= new_y < hgt):
        sys.exit(f"Target ({new_x},{new_y}) out of bounds for {w}x{hgt}")
    if not walkable[new_y * w + new_x]:
        sys.exit(f"Target ({new_x},{new_y}) is not walkable")

    rnpc_path = args.maps_dir / f"{target_map}.rnpc"
    if not rnpc_path.exists():
        rnpc_path = Path("assets/maps") / f"{target_map}.rnpc"
    if not rnpc_path.exists():
        sys.exit(f"Missing RNPC: {rnpc_path}")

    strs, npcs, raw = read_rnpc(rnpc_path)
    code_len = struct.unpack_from("<I", raw, 8 + sum(2 + len(s.encode('ascii','replace')) for s in strs))[0]
    code_start = 8 + sum(2 + len(s.encode('ascii','replace')) for s in strs)
    code_bytes = raw[code_start:code_start + code_len]

    found = False
    new_npcs = []
    for i, v in enumerate(npcs):
        x, y, d, ns, ss, xs, ys, click, init, touch = v
        name = strs[ns]
        if name == target_name and x == old_x and y == old_y:
            if xs != 0 or ys != 0:
                sys.exit(f"NPC {name} has non-zero touch extents ({xs},{ys})")
            if touch != NONE32:
                sys.exit(f"NPC {name} has touch event set")
            new_npcs.append((new_x, new_y, d, ns, ss, 0, 0, click, init, NONE32))
            found = True
        else:
            new_npcs.append(v)

    if not found:
        sys.exit(f"NPC {target_name} at ({old_x},{old_y}) not found")

    write_rnpc(rnpc_path, strs, code_bytes, new_npcs)
    print(f"Updated {target_name} from ({old_x},{old_y}) to ({new_x},{new_y}) in {rnpc_path.name}")
    print(f"Total NPCs: {len(new_npcs)}")


if __name__ == "__main__":
    main()
