#!/usr/bin/env python3
"""Generate an asset-free 3-map early-game route fixture (prontera, prt_fild08, prt_in).

Includes:
  - prontera.rmap/.rinfo/.rnpc: south gate warp to prt_fild08, shop door warp to prt_in,
    and a Prontera Guide NPC script compiled by tools/ro_npc.py (goal -> quest var -> turn-in).
  - prt_fild08.rmap/.rinfo: return warp to prontera and a deterministic Poring spawn with loot.
  - prt_in.rmap/.rinfo: return warp to prontera and an Armor Dealer selling Cotton Shirt (2301) & Red Potion (501).
  - db/mobs.rdb, db/items.rdb: minimal synthetic pre-renewal definitions for the route.

Never reads client files or data.grf.
"""
import argparse
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ro_npc  # noqa: E402
import test_ro_npc  # noqa: E402

MAP_W, MAP_H = 24, 24

GUIDE_SCRIPT = """\
prontera,12,14,4\tscript\tProntera Guide\t4_M_01,{
\tif (route_quest == 2) {
\t\tmes "[Prontera Guide]";
\t\tmes "Well done! You are ready for Rune-Midgarts.";
\t\tclose;
\t}
\tif (route_quest == 1) {
\t\tmes "[Prontera Guide]";
\t\tmes "Back from Prontera Field already?";
\t\tnext;
\t\tif (select("Report progress:Not yet") == 1) {
\t\t\tset route_quest, 2;
\t\t\tgetitem 501, 1;
\t\t\tmes "Take this Red Potion for the road ahead.";
\t\t\tclose;
\t\t}
\t\tclose;
\t}
\tmes "[Prontera Guide]";
\tmes "Head south to Prontera Field, defeat a Poring, sell its loot and buy armor.";
\tnext;
\tif (select("Accept route:Maybe later") == 1) {
\t\tset route_quest, 1;
\t\tmes "Good luck out south!";
\t\tclose;
\t}
\tclose;
}
"""


def u16(*vals):
    return struct.pack("<" + "H" * len(vals), *vals)


def pad_ascii(text, size):
    raw = text.encode("ascii")
    if len(raw) >= size:
        raise ValueError(f"string too long for {size}: {text!r}")
    return raw.ljust(size, b"\0")


def write_map(maps: Path, name: str, warps, *, spawns=(), npcs=()):
    # Border wall around a walkable interior, plus one small obstacle pillar in prontera to exercise pathing.
    cells = bytearray(MAP_W * MAP_H)
    for y in range(MAP_H):
        for x in range(MAP_W):
            blocked = x in (0, MAP_W - 1) or y in (0, MAP_H - 1)
            if name == "prontera" and x == 12 and y in (14, 15):
                blocked = True
            cells[y * MAP_W + x] = 1 if blocked else 0
    (maps / f"{name}.rmap").write_bytes(b"RMAP" + u16(MAP_W, MAP_H) + bytes(cells))

    info = bytearray(b"RINF" + bytes(16))
    info += u16(len(spawns))
    for mob_id, count, sx, sy, xs, ys in spawns:
        info += u16(mob_id, count, sx, sy, xs, ys) + struct.pack("<II", 30000, 0)
    info += u16(len(warps))
    for x, y, dest, dx, dy in warps:
        info += u16(x, y, 0, 0) + pad_ascii(dest, 16) + u16(dx, dy)
    info += u16(len(npcs))
    for x, y, direction, label, sprite, shop_items in npcs:
        info += u16(x, y) + bytes((direction,)) + pad_ascii(label, 24) + pad_ascii(sprite, 24)
        info += bytes((len(shop_items),)) + u16(*shop_items)
    (maps / f"{name}.rinfo").write_bytes(bytes(info))


def write_db(db: Path):
    db.mkdir(parents=True, exist_ok=True)
    # Poring (1002): 50 HP, low stats, guaranteed Jellopy (909) + Apple (512) drop for deterministic route proof.
    # Mode 0x80 = CANATTACK only (stationary so combat stays deterministic on the fixture).
    mob = bytearray(130)
    struct.pack_into("<H", mob, 0, 1002)
    mob[2:26] = pad_ascii("Poring", 24)
    mob[26:50] = pad_ascii("poring", 24)
    struct.pack_into("<HIHHHH", mob, 50, 1, 50, 7, 10, 0, 5)
    mob[64:70] = bytes((1, 1, 1, 0, 6, 30))
    struct.pack_into("<IIHH", mob, 70, 2, 1, 400, 1000)
    mob[86:89] = bytes((1, 1, 1))
    struct.pack_into("<I", mob, 93, 128)
    mob[97] = 2
    struct.pack_into("<HH", mob, 98, 512, 10000)   # Apple (sell 7z)
    struct.pack_into("<HH", mob, 102, 909, 10000)  # Jellopy (sell 3z) -> 7 + 3 = 10z = Cotton Shirt!
    (db / "mobs.rdb").write_bytes(b"RMOB" + u16(1) + bytes(mob))

    items_def = [
        (501, "Red Potion", 1, 45, 65, 50, 70),
        (512, "Apple", 1, 16, 22, 15, 20),
        (909, "Jellopy", 0, 0, 0, 6, 10),
        (2301, "Cotton Shirt", 3, 0, 0, 10, 100),
    ]
    items = bytearray(b"RITM" + u16(len(items_def)))
    for item_id, label, kind, lo, hi, price, weight in items_def:
        items += u16(item_id) + pad_ascii(label, 24) + bytes((kind,))
        items += u16(lo, hi, 0, 0) + struct.pack("<I", price) + u16(weight)
    (db / "items.rdb").write_bytes(bytes(items))


def generate(out_dir: Path):
    maps = out_dir / "maps"
    maps.mkdir(parents=True, exist_ok=True)
    write_db(out_dir / "db")

    write_map(
        maps, "prontera",
        warps=[
            (12, 21, "prt_fild08", 12, 4),   # south gate -> field
            (19, 11, "prt_in", 5, 11),       # armor shop door -> prt_in
        ],
    )
    write_map(
        maps, "prt_fild08",
        warps=[(12, 2, "prontera", 12, 19)],  # north return gate -> prontera
        spawns=[(1002, 1, 12, 12, 0, 0)],
    )
    write_map(
        maps, "prt_in",
        warps=[(3, 11, "prontera", 17, 11)],  # exit door -> prontera
        npcs=[(12, 11, 0, "Armor Dealer", "4_m_02", [501, 2301])],
    )

    ra = out_dir / "_ra"
    files = {
        "src/map/script.cpp": test_ro_npc.SCRIPT_CPP,
        "src/map/script_constants.hpp": test_ro_npc.CONSTANTS,
        "src/map/status.hpp": test_ro_npc.STATUS_HPP,
        "src/map/npc.hpp": test_ro_npc.NPC_HPP,
        "db/pre-re/item_db_usable.yml": test_ro_npc.ITEM_DB,
        "npc/pre-re/scripts_main.conf": "npc: npc/route.txt\n",
        "npc/route.txt": GUIDE_SCRIPT,
    }
    for rel, text in files.items():
        p = ra / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8")

    rc = ro_npc.main(["--rathena", str(ra), "--conv", str(out_dir), "prontera"])
    if rc != 0:
        raise RuntimeError(f"ro_npc failed with exit code {rc}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out", type=Path, help="output fixture directory")
    args = ap.parse_args(argv)
    generate(args.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
