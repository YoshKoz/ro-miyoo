#!/usr/bin/env python3
"""Generate the asset-free playtest field (ASCII map, see engine/core.c parse_ascii).

Deterministic (fixed seed) so every build produces the same map. Contains only
procedural layout; no Gravity data. Legend: . , grass  d dirt  r road  w water
t tree  # wall  P player spawn  1 Poring  2 Lunatic  3 Fabre  a Red  b Yellow potion.

  python3 tools/gen_playtest_map.py <out.txt> [--monsters N]
"""
import random
import sys

W, H = 96, 72


def main() -> None:
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    n_mons = int(sys.argv[sys.argv.index("--monsters") + 1]) if "--monsters" in sys.argv else 30
    n_mons = max(0, min(n_mons, 32))  # engine limit RO_MAX_MONSTERS
    rnd = random.Random(20261112)  # noqa: S311 - deterministic map layout, not security
    g = [["." if rnd.random() < 0.8 else "," for _ in range(W)] for _ in range(H)]
    for x in range(W):
        g[0][x] = g[H - 1][x] = "#"
    for y in range(H):
        g[y][0] = g[y][W - 1] = "#"
    # cross-shaped road through the field
    for x in range(1, W - 1):
        g[H // 2][x] = g[H // 2 + 1][x] = "r"
    for y in range(1, H - 1):
        g[y][W // 2] = g[y][W // 2 + 1] = "r"
    # pond (not walkable) and a dirt patch
    cx, cy = 20, 16
    for y in range(H):
        for x in range(W):
            if ((x - cx) / 7) ** 2 + ((y - cy) / 4.5) ** 2 < 1:
                g[y][x] = "w"
            if ((x - 72) / 8) ** 2 + ((y - 54) / 5) ** 2 < 1:
                g[y][x] = "d"
    # tree clusters, kept off the roads and the spawn area
    for _ in range(26):
        tx, ty = rnd.randrange(3, W - 3), rnd.randrange(3, H - 3)
        for _ in range(rnd.randrange(3, 9)):
            x, y = tx + rnd.randrange(-2, 3), ty + rnd.randrange(-2, 3)
            if g[y][x] in ".," and abs(x - W // 2) > 3 and abs(y - H // 2) > 3:
                g[y][x] = "t"
    sx, sy = W // 2 - 3, H // 2 + 3
    g[sy][sx] = "P"

    def free_cell(min_d: int) -> tuple[int, int]:
        while True:
            x, y = rnd.randrange(2, W - 2), rnd.randrange(2, H - 2)
            if g[y][x] in ".,d" and abs(x - sx) + abs(y - sy) >= min_d:
                return x, y

    # monsters: mostly Porings near spawn, tougher ones further out
    for i in range(n_mons):
        kind = "1" if i < n_mons * 0.5 else ("2" if i < n_mons * 0.8 else "3")
        x, y = free_cell(8 if kind == "1" else 16)
        g[y][x] = kind
    for kind in "aaab":
        x, y = free_cell(3)
        g[y][x] = kind
    with open(out, "w", newline="\n") as f:
        f.write(f"{W} {H}\n")
        for row in g:
            f.write("".join(row) + "\n")
    print(f"{out}: {W}x{H}, {n_mons} monsters")


if __name__ == "__main__":
    main()
