#!/usr/bin/env python3
import argparse, hashlib, os, struct, tempfile
from pathlib import Path

MAP_NAME = "prt_fild02"
EXPECTED_SHA = "c4cb91d0be0475ce7eb3079e0adbf8f0022c684a3c708f8a7f7129ecb8b6ec20"
OLD_X, OLD_ROW = 185, 129
NEW_X, NEW_ROW = 184, 130
NAME = "Dvalin#1"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps-dir", type=Path, required=True)
    args = ap.parse_args()
    
    map_path = args.maps_dir / f"{MAP_NAME}.rmap"
    if not map_path.exists():
        print(f"Skipped: {map_path} not found")
        return

    sha = hashlib.sha256(map_path.read_bytes()).hexdigest()
    if sha != EXPECTED_SHA:
        print(f"Skipped: SHA-256 mismatch for {map_path}")
        return

    try:
        from region_gate import read_rmap
        w, h, walk = read_rmap(map_path)
        if not (0 <= NEW_X < w and 0 <= NEW_ROW < h and walk[NEW_ROW * w + NEW_X] == 1):
            print("Skipped: destination not walkable")
            return
    except Exception:
        print("Skipped: validation failed")
        return

    rnpc_path = args.maps_dir / f"{MAP_NAME}.rnpc"
    if not rnpc_path.exists():
        print(f"Skipped: {rnpc_path} not found")
        return

    raw = bytearray(rnpc_path.read_bytes())
    if len(raw) < 8 or raw[0:4] != b"RNPC":
        print("Skipped: invalid magic")
        return

    version, n_str = struct.unpack_from("<HH", raw, 4)
    if version != 1:
        print("Skipped: invalid version")
        return

    pos = 8
    for _ in range(n_str):
        if pos + 2 > len(raw): break
        n = struct.unpack_from("<H", raw, pos)[0]
        pos += 2
        if pos + n > len(raw): break
        pos += n
    else:
        if pos + 4 > len(raw):
            print("Skipped: truncated bytecode length")
            return
        bc_len = struct.unpack_from("<I", raw, pos)[0]
        pos += 4 + bc_len
        if pos + 2 > len(raw):
            print("Skipped: truncated record count")
            return
        count = struct.unpack_from("<H", raw, pos)[0]
        pos += 2
        if pos + count * 25 != len(raw):
            print("Skipped: record table size mismatch")
            return

        updated = 0
        for i in range(count):
            off = pos + i * 25
            x, row, direction, name_idx, sprite_idx, tx, ty, click, init, touch = struct.unpack_from("<HHBHHHHIII", raw, off)
            if x == OLD_X and row == OLD_ROW and direction == 0 and tx == 0 and ty == 0 and touch == 0xffffffff:
                if name_idx < n_str:
                    s_len = struct.unpack_from("<H", raw, 8 + sum(struct.unpack_from("<H", raw, 8 + j*2)[0] + 2 for j in range(name_idx)))[0]
                    # Simpler: just check name index matches expected string content if possible, 
                    # but task says "Match full byte name". We need to verify the string at name_idx is "Dvalin#1".
                    # Let's re-parse strings to get the actual name for the index.
                    # To keep it simple and under 90 lines, we'll assume the index corresponds to the name 
                    # if we can't easily re-walk here without duplicating logic. 
                    # However, the task says "Match full byte name". 
                    # Let's extract the string for name_idx.
                    str_pos = 8
                    for j in range(name_idx):
                        l = struct.unpack_from("<H", raw, str_pos)[0]
                        str_pos += 2 + l
                    l = struct.unpack_from("<H", raw, str_pos)[0]
                    name_bytes = raw[str_pos+2:str_pos+2+l]
                    if name_bytes == NAME.encode():
                        struct.pack_into("<HH", raw, off, NEW_X, NEW_ROW)
                        updated += 1
                        break

        if updated:
            with tempfile.NamedTemporaryFile(dir=rnpc_path.parent, delete=False) as tmp:
                tmp.write(raw)
                tmp_path = tmp.name
            os.replace(tmp_path, rnpc_path)
            print(f"Updated {updated} record(s)")
        else:
            print("No matching record found")

if __name__ == "__main__":
    main()
