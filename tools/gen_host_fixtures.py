#!/usr/bin/env python3
"""Generate original, asset-free integration fixtures. Never read RO client data."""
import argparse
from pathlib import Path
import struct


def u16(*values):
    return struct.pack("<" + "H" * len(values), *values)


def name(value, size):
    data = value.encode("ascii")
    if len(data) >= size:
        raise ValueError(value)
    return data.ljust(size, b"\0")


def map_files(root, key, warps, *, monster=False, shop=False):
    width, height = 20, 14
    cells = bytes(int(x in (0, width - 1) or y in (0, height - 1))
                  for y in range(height) for x in range(width))
    (root / f"{key}.rmap").write_bytes(b"RMAP" + u16(width, height) + cells)
    info = b"RINF" + bytes(16) + u16(int(monster))
    if monster:
        # One stationary, deterministic test creature; respawn after the session.
        info += u16(1002, 1, 8, 7, 0, 0) + struct.pack("<II", 30000, 0)
    info += u16(len(warps))
    for x, y, dest, dx, dy in warps:
        info += u16(x, y, 0, 0) + name(dest, 16) + u16(dx, dy)
    info += u16(int(shop))
    if shop:
        info += u16(8, 7) + b"\0" + name("Fixture Merchant", 24)
        info += name("fixture_merchant", 24) + b"\1" + u16(501)
    (root / f"{key}.rinfo").write_bytes(info)


def generate(output, fault=""):
    root = Path(output)
    maps, db = root / "maps", root / "db"
    maps.mkdir(parents=True, exist_ok=True)
    db.mkdir(parents=True, exist_ok=True)
    city_warps = [(16, 7, "field", 4, 7), (4, 7, "store", 4, 7)]
    if fault == "missing-warp":
        city_warps = city_warps[1:]
    map_files(maps, "town", city_warps)
    map_files(maps, "field", [(2, 7, "town", 14, 7)], monster=True)
    map_files(maps, "store", [(2, 7, "town", 6, 7)], shop=fault != "missing-npc")
    mob = bytearray(130)
    struct.pack_into("<H", mob, 0, 1002)
    mob[2:26] = name("Fixture Creature", 24)
    mob[26:50] = name("fixture_creature", 24)
    struct.pack_into("<HIHHHH", mob, 50, 1, 30, 1, 1, 0, 0)
    mob[64:70] = bytes((1, 1, 1, 1, 1, 1))
    struct.pack_into("<IIHH", mob, 70, 2, 1, 400, 1000)
    mob[86:89] = bytes((1, 1, 1))
    struct.pack_into("<I", mob, 93, 128)  # can attack, cannot wander
    mob[97] = 1
    struct.pack_into("<HH", mob, 98, 909, 10000)  # guaranteed original test loot
    (db / "mobs.rdb").write_bytes(b"RMOB" + u16(1) + mob)
    definitions = [
        (501, "Fixture Potion", 1, 45, 45, 50),
        (909, "Fixture Loot", 0, 0, 0, 6),
    ] + [(1000 + i, f"Fixture Item {i}", 0, 0, 0, 2) for i in range(23)]
    items = b"RITM" + u16(len(definitions))
    for id_, label, type_, lo, hi, price in definitions:
        items += u16(id_) + name(label, 24) + bytes((type_,))
        items += u16(lo, hi, 0, 0) + struct.pack("<I", price) + u16(1)
    (db / "items.rdb").write_bytes(items)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output")
    parser.add_argument("--fault", choices=("missing-warp", "missing-npc"), default="")
    args = parser.parse_args()
    generate(args.output, args.fault)
