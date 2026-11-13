#!/usr/bin/env python3
"""Print map, zeny, HP, position, tick and inventory of ro-miyoo saves.

Independent of the engine and of any map/asset file, so a reviewer can check
fixture -> result deltas from a dossier on any host. Layout: ro_save() in
engine/core.c (magic "ROMS", version 3); constants are read from core.h.

Usage: tools/ro_save_dump.py save.dat [...]
"""
import os
import re
import struct
import sys

HDR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "engine", "core.h")


def const(src, name):
    return int(re.search(r"#define %s\s+(\d+)" % name, src).group(1))


def dump(path, name_len, max_inv):
    b = open(path, "rb").read()
    if b[:4] != b"ROMS":
        return "%s: not a ROMS save" % path
    ver, = struct.unpack_from("<I", b, 4)
    if ver != 3:
        return "%s: save version %d, expected 3" % (path, ver)
    o = 8
    name = b[o:o + name_len].split(b"\0")[0].decode("ascii", "replace")
    o += name_len
    tick, kills, x, y = struct.unpack_from("<IIff", b, o)
    o += 16 + 1                       # + facing
    o += 2 + 2 + 4 + 6 * 2            # level, job level, exp, six stats
    hp, sp, gold = struct.unpack_from("<III", b, o)
    o += 12 + 2                       # + status points
    inv = []
    for i in range(max_inv):
        item, n = struct.unpack_from("<HH", b, o)
        o += 4
        if item:
            inv.append("%d:%dx%d" % (i, item, n))
    return ("%s: map=%s zeny=%d hp=%d pos=%.0f,%.0f tick=%d kills=%d inv=%s"
            % (os.path.basename(path), name, gold, hp, x, y, tick, kills,
               " ".join(inv)))


def main():
    src = open(HDR).read()
    name_len, max_inv = const(src, "RO_NAME_LEN"), const(src, "RO_MAX_INV")
    for path in sys.argv[1:]:
        print(dump(path, name_len, max_inv))


if __name__ == "__main__":
    main()
