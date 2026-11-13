#!/usr/bin/env python3
"""Prepare the game's text font: subset a Windows UI face down to the glyphs this game draws.

    tools/ro_font.py <src.ttf> <out.ttf> [unicodes]

Ragnarok Online draws its UI text through the Windows GDI with Gulim (12 px, black outline); data.grf carries no
font file at all, only bitmap digit sheets for damage numbers. Gulim is gone from modern Windows, so the closest
faithful choice is Malgun Gothic, the face that replaced it: put malgun.ttf in data/raw/fonts/ and build.sh will
subset it here. build.sh falls back to Liberation Sans when it is absent.

The subset keeps ASCII and Latin-1, which is every character the game currently prints (item, monster and NPC
names come from rAthena's English database). A translation that prints Hangul needs the full face: pass
`--unicodes` to widen the set, e.g. 'U+0020-007E,U+AC00-D7A3'.
"""
import sys
from pathlib import Path

from fontTools import subset


def main() -> int:
    if len(sys.argv) < 3:
        return int(print(__doc__) is None)
    src, dest = Path(sys.argv[1]), Path(sys.argv[2])
    unicodes = sys.argv[3] if len(sys.argv) > 3 else "U+0020-007E,U+00A0-00FF"
    dest.parent.mkdir(parents=True, exist_ok=True)
    args = [
        str(src),
        f"--output-file={dest}",
        f"--unicodes={unicodes}",
        "--layout-features=*",
        "--no-hinting",
        "--desubroutinize",
        "--drop-tables+=DSIG",
    ]
    subset.main(args)
    print(f"ro_font: {src.name} {src.stat().st_size // 1024} KiB -> {dest} {dest.stat().st_size // 1024} KiB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
