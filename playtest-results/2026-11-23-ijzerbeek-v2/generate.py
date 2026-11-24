"""Generate three original collision maps and their links."""
from pathlib import Path
from struct import pack
import sys

DORP, DAL, MIJN = "ijzerbeek_dorp", "ijzerbeek_dal", "ijzerbeek_mijn"
MAPS = {
    DORP: ([(4, 3, 8, 5), (13, 9, 19, 12)], [(21, 7, DAL, 3, 7)]),
    DAL: ([(11, 1, 11, 5), (11, 9, 11, 13)], [(2, 7, DORP, 20, 7), (21, 7, MIJN, 3, 7)]),
    MIJN: ([(9, 4, 15, 5), (9, 9, 15, 10), (15, 6, 15, 8)], [(2, 7, DAL, 20, 7)]),
}
WIDTH, HEIGHT = 24, 15
# A built-in monster and item serve as deterministic engine fixtures.
SPAWNS = {MIJN: [(1002, 1, 4, 7, 0, 0, 120_000, 0)]}
NPCS = {DORP: [(11, 7, "Voorman Mare", "fixture_merchant", [501])]}


def generate(output):
    output.mkdir(parents=True, exist_ok=True)
    for name, (obstacles, exits) in MAPS.items():
        tiles = bytearray(
            int(x in (0, WIDTH - 1) or y in (0, HEIGHT - 1)
                or any(x0 <= x <= x1 and y0 <= y <= y1
                       for x0, y0, x1, y1 in obstacles))
            for y in range(HEIGHT) for x in range(WIDTH)
        )
        (output / f"{name}.rmap").write_bytes(pack("<4sHH", b"RMAP", WIDTH, HEIGHT) + tiles)
        warps = b"".join(pack("<4H16s2H", x, y, 0, 0, target.encode(), dx, dy)
                         for x, y, target, dx, dy in exits)
        spawns = SPAWNS.get(name, [])
        npcs = NPCS.get(name, [])
        info = bytearray(pack("<4s16sH", b"RINF", b"", len(spawns)))
        for spawn in spawns:
            info.extend(pack("<6H2I", *spawn))
        info.extend(pack("<H", len(exits)))
        info.extend(warps)
        info.extend(pack("<H", len(npcs)))
        for x, y, npc, sprite, items in npcs:
            info.extend(pack("<2HB24s24sB", x, y, 0, npc.encode(), sprite.encode(), len(items)))
            for item in items:
                info.extend(pack("<H", item))
        (output / f"{name}.rinfo").write_bytes(info)


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
