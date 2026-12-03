#!/usr/bin/env python3
"""Repair known legacy NPC placements on matching client map layouts."""
import argparse
import hashlib
import os
import struct
import tempfile
from pathlib import Path

from region_gate import read_rmap

RECORD = struct.Struct("<HHBHHHHIII")
TSV_PATH = Path(__file__).resolve().parent.parent / "catalog" / "npc-placements.tsv"


def load_rules(path: Path):
    """Load placement rules from TSV file.
    
    Columns: map,kind,name,old_x,old_y,new_x,new_y,sha256
    Coordinates are in rAthena convention (x, y).
    We convert y to row using: row = height - 1 - y.
    However, since height varies per map, we store the raw y values and convert later.
    For now, we store old_y and new_y as raw integers.
    """
    rules = []
    if not path.exists():
        return rules
    
    with open(path, 'r', encoding='utf-8') as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line.startswith('#'):
                continue
            parts = line.split('\t')
            if len(parts) != 8:
                raise ValueError(f"Malformed TSV line: {line}")
            
            map_name, kind, name, old_x, old_y, new_x, new_y, sha256 = parts
            
            # Filter for script kind only
            if kind != "script":
                continue
            
            try:
                old_x_int = int(old_x)
                old_y_int = int(old_y)
                
                # Handle '-' for new coordinates (administrative-only)
                if new_x == '-' and new_y == '-':
                    new_x_int = None
                    new_y_int = None
                else:
                    new_x_int = int(new_x)
                    new_y_int = int(new_y)
            except ValueError:
                raise ValueError(f"Malformed TSV line: {line}")
            
            rules.append({
                'map': map_name,
                'kind': kind,
                'name': name.encode('utf-8'),
                'old_x': old_x_int,
                'old_y': old_y_int,
                'new_x': new_x_int,
                'new_y': new_y_int,
                'sha256': sha256
            })
    
    return rules


def process_map(map_path: Path, rnpc_path: Path, rules_for_map: list, map_width: int, map_height: int, walk: bytes):
    """Process a single map's RNPC file with the given rules.
    
    Returns the number of updated records.
    """
    if not rnpc_path.exists():
        print(f"Skipped: {rnpc_path} not found")
        return 0

    raw = bytearray(rnpc_path.read_bytes())
    if len(raw) < 8 or raw[0:4] != b"RNPC":
        raise ValueError(f"{rnpc_path}: invalid RNPC header")

    version, n_str = struct.unpack_from("<HH", raw, 4)
    if version != 1:
        raise ValueError(f"{rnpc_path}: unsupported RNPC version {version}")

    pos = 8
    strings = []
    for _ in range(n_str):
        if pos + 2 > len(raw):
            raise struct.error("truncated string length")
        n = struct.unpack_from("<H", raw, pos)[0]
        pos += 2
        if pos + n > len(raw):
            raise struct.error("truncated string data")
        strings.append(bytes(raw[pos:pos + n]))
        pos += n

    if pos + 4 > len(raw):
        raise struct.error("truncated bytecode length")
    bc_len = struct.unpack_from("<I", raw, pos)[0]
    pos += 4 + bc_len
    if pos + 2 > len(raw):
        raise struct.error("truncated record count")
    count = struct.unpack_from("<H", raw, pos)[0]
    pos += 2
    if pos + count * RECORD.size != len(raw):
        raise struct.error("record table size mismatch")

    updated = 0
    
    # First pass: identify all matching records and check for duplicates
    matches = []  # List of (index, rule)
    for i in range(count):
        off = pos + i * RECORD.size
        x, row, _, name_idx, sprite_idx, tx, ty, _, _, touch = RECORD.unpack_from(raw, off)
        
        if name_idx >= n_str:
            raise ValueError(f"{rnpc_path}: NPC {i} has an invalid string index")
        if sprite_idx != 0xFFFF and sprite_idx >= n_str:
            raise ValueError(f"{rnpc_path}: NPC {i} has an invalid sprite index")
        
        name_bytes = strings[name_idx]
        
        for rule in rules_for_map:
            # Convert rule's old_y to row: row = height - 1 - y
            rule_old_row = map_height - 1 - rule['old_y']
            
            if (x, row) == (rule['old_x'], rule_old_row) and name_bytes == rule['name']:
                matches.append((i, rule))
                break  # One record can only match one rule position
    
    # Check for duplicates: same record index matched by multiple rules, 
    # or multiple records matching the same rule
    rule_matched_indices = {}
    for idx, rule in matches:
        rule_key = (rule['name'], rule['old_x'], rule['old_y'])
        if rule_key in rule_matched_indices:
            # Multiple records match the same rule
            raise ValueError(f"{rnpc_path}: duplicate matching records for {rule['name'].decode()}")
        rule_matched_indices[rule_key] = idx
    
    # Now process each match
    for idx, rule in matches:
        off = pos + idx * RECORD.size
        x, row, _, name_idx, sprite_idx, tx, ty, _, _, touch = RECORD.unpack_from(raw, off)
        
        # Validate the record
        if sprite_idx != 0xFFFF and sprite_idx >= n_str:
            raise ValueError(f"{rnpc_path}: NPC {idx} has an invalid sprite index")
        
        # Check constraints for ordinary records
        if rule['new_x'] is not None:
            # Ordinary record: enforce exact name, old cell, visible sprite, no touch extents, unset touch event
            if sprite_idx == 0xFFFF:
                raise ValueError(f"{rnpc_path}: unexpected invisible sprite for {rule['name'].decode()}")
            if tx != 0 or ty != 0:
                raise ValueError(f"{rnpc_path}: unexpected touch extents for {rule['name'].decode()}")
            if touch != 0xFFFFFFFF:
                raise ValueError(f"{rnpc_path}: unexpected touch event for {rule['name'].decode()}")
            
            # Convert new_y to row
            new_row = map_height - 1 - rule['new_y']
            
            # Check walkability
            if not (0 <= rule['new_x'] < map_width and 0 <= new_row < map_height and walk[new_row * map_width + rule['new_x']]):
                raise ValueError(f"{map_path}: destination for {rule['name'].decode()} is blocked or out of bounds")
            
            # Update coordinates
            struct.pack_into("<HH", raw, off, rule['new_x'], new_row)
        else:
            # Administrative-only: change sprite index to 0xFFFF
            if sprite_idx == 0xFFFF:
                # Already invisible, no-op
                continue
            if tx != 0 or ty != 0:
                raise ValueError(f"{rnpc_path}: unexpected touch extents for administrative NPC {rule['name'].decode()}")
            if touch != 0xFFFFFFFF:
                raise ValueError(f"{rnpc_path}: unexpected touch event for administrative NPC {rule['name'].decode()}")
            
            # Change sprite index to 0xFFFF
            struct.pack_into("<H", raw, off + 7, 0xFFFF)
        
        updated += 1

    if updated:
        with tempfile.NamedTemporaryFile(dir=rnpc_path.parent, delete=False) as tmp:
            tmp_path = Path(tmp.name)
            try:
                tmp.write(raw)
                tmp.flush()
                tmp_path.chmod(rnpc_path.stat().st_mode & 0o777)
                os.replace(tmp_path, rnpc_path)
            finally:
                tmp_path.unlink(missing_ok=True)
    
    return updated


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps-dir", type=Path, required=True)
    args = ap.parse_args()

    rules = load_rules(TSV_PATH)
    
    # Group rules by map
    rules_by_map = {}
    for rule in rules:
        rules_by_map.setdefault(rule['map'], []).append(rule)
    
    total_updated = 0
    for map_name, map_rules in rules_by_map.items():
        map_path = args.maps_dir / f"{map_name}.rmap"
        if not map_path.exists():
            print(f"Skipped: {map_path} not found")
            continue
        
        sha = hashlib.sha256(map_path.read_bytes()).hexdigest()
        # Check SHA against the first rule's expected SHA (all rules for a map should have same SHA)
        expected_sha = map_rules[0]['sha256']
        if sha != expected_sha:
            print(f"Skipped: SHA-256 mismatch for {map_path}")
            continue
        
        # Get map dimensions
        w, h, walk = read_rmap(map_path)
        
        rnpc_path = args.maps_dir / f"{map_name}.rnpc"
        if not rnpc_path.exists():
            print(f"Skipped: {rnpc_path} not found")
            continue
        
        updated = process_map(map_path, rnpc_path, map_rules, w, h, walk)
        if updated:
            print(f"Updated {updated} record(s) in {map_name}")
            total_updated += updated
    
    print(f"Total updated: {total_updated}")


if __name__ == "__main__":
    main()
