#!/usr/bin/env python3
"""Repair legacy NPC placements and validate RINF shop layers."""
import argparse, hashlib, os, struct, tempfile
from pathlib import Path
from region_gate import read_rmap

SPAWN_SIZE = 20
WARP = struct.Struct("<4H16s2H")
NPC_HEAD = 53
RECORD = struct.Struct("<HHBHHHHIII")

def parse_rules(path):
    rules = {}
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#'): continue
        parts = line.split('\t')
        if len(parts) != 8: raise ValueError(f"Malformed rule: {line}")
        m, kind, name, ox, oy, nx, ny, sha = parts
        rules[(m, kind, name)] = (int(ox), int(oy), int(nx) if nx != '-' else None,
                                  int(ny) if ny != '-' else None, sha)
    return rules

def atomic_write(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp_path = Path(tmp.name)
        try:
            tmp.write(data); tmp.flush()
            tmp_path.chmod(path.stat().st_mode & 0o777)
            os.replace(tmp_path, path)
        finally:
            tmp_path.unlink(missing_ok=True)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps-dir", type=Path, required=True)
    ap.add_argument("--rules", type=Path, required=True)
    args = ap.parse_args()
    rules = parse_rules(args.rules)

    for (map_name, kind, name), (ox, oy, nx, ny, sha) in rules.items():
        map_path = args.maps_dir / f"{map_name}.rmap"
        if not map_path.exists(): continue
        sha256 = hashlib.sha256(map_path.read_bytes()).hexdigest()
        if sha256 != sha: continue

        w, h, walk = read_rmap(map_path)
        if nx is not None:
            if not (0 <= nx < w and 0 <= ny < h and walk[ny * w + nx]):
                raise ValueError(f"{map_path}: destination blocked")

        rnpc_path = args.maps_dir / f"{map_name}.rnpc"
        if not rnpc_path.exists(): continue
        raw = bytearray(rnpc_path.read_bytes())
        if len(raw) < 8 or raw[0:4] != b"RNPC": raise ValueError("Invalid RNPC")
        version, n_str = struct.unpack_from("<HH", raw, 4)
        if version != 1: raise ValueError("Unsupported version")

        pos = 8
        strings = []
        for _ in range(n_str):
            n = struct.unpack_from("<H", raw, pos)[0]; pos += 2
            strings.append(bytes(raw[pos:pos+n])); pos += n

        bc_len = struct.unpack_from("<I", raw, pos)[0]; pos += 4 + bc_len
        count = struct.unpack_from("<H", raw, pos)[0]; pos += 2
        if pos + count * RECORD.size != len(raw): raise struct.error("Size mismatch")

        updated = 0
        for i in range(count):
            off = pos + i * RECORD.size
            x, row, _, name_idx, sprite_idx, tx, ty, _, _, touch = RECORD.unpack_from(raw, off)
            if name_idx >= n_str or (sprite_idx != 0xFFFF and sprite_idx >= n_str):
                raise ValueError("Invalid string index")
            if (name_idx, x, row) == (strings.index(name.encode()) if name.encode() in strings else -1, ox, oy):
                if updated: raise ValueError("Duplicate match")
                if sprite_idx == 0xFFFF or tx or ty or touch != 0xFFFFFFFF:
                    raise ValueError("Unexpected record state")
                struct.pack_into("<HH", raw, off, nx, ny)
                struct.pack_into("<H", raw, off+7, 0xFFFF)
                updated += 1

        if updated:
            atomic_write(rnpc_path, raw)
            print(f"Updated {map_name}")

if __name__ == "__main__":
    main()
