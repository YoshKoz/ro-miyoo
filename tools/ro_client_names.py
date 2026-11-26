"""Client sprite name for each monster: mob id -> JT_ key (npcidentity.lub) -> sprite name (jobname.lub).

usage: ro_client_names.py <npcidentity.lub> <jobname.lub> <mob_db.yml> <sprites.txt>
prints "<aegis> <client>" per line of sprites.txt (both lowercase); client = aegis when the client has no entry.
The .lub files are Lua 5.1 bytecode; the tables are read from their SETTABLE instructions.
"""
import re
import struct
import sys
from pathlib import Path


def read_chunk(b: bytes):
    if b[:5] != b"\x1bLua\x51":
        raise SystemExit("not Lua 5.1 bytecode")
    size_int, size_t = b[7], b[8]
    pos = 12

    def u(n):
        nonlocal pos
        v = int.from_bytes(b[pos:pos + n], "little")
        pos += n
        return v

    def string():
        nonlocal pos
        n = u(size_t)
        s = b[pos:pos + n - 1].decode("latin-1") if n else None
        pos += n
        return s

    def function():
        nonlocal pos
        string()
        u(size_int)
        u(size_int)
        pos += 4
        code = [u(4) for _ in range(u(size_int))]
        consts = []
        for _ in range(u(size_int)):
            t = b[pos]
            pos += 1
            if t == 1:
                consts.append(bool(b[pos]))
                pos += 1
            elif t == 3:
                consts.append(struct.unpack_from("<d", b, pos)[0])
                pos += 8
            elif t == 4:
                consts.append(string())
            else:
                consts.append(None)
        for _ in range(u(size_int)):
            function()
        pos += 4 * u(size_int)
        for _ in range(u(size_int)):
            string()
            pos += 2 * size_int
        for _ in range(u(size_int)):
            string()
        return code, consts

    return function()


def table_pairs(path: Path) -> dict:
    """Every t[k] = v the main chunk stores, with k and v resolved through constants, LOADK and GETTABLE."""
    code, k = read_chunk(path.read_bytes())
    regk, out = {}, {}

    def rk(x):
        return k[x - 256] if x >= 256 else regk.get(x)

    for i in code:
        op, a, c, b_ = i & 0x3F, (i >> 6) & 0xFF, (i >> 14) & 0x1FF, (i >> 23) & 0x1FF
        if op == 1:                      # LOADK
            regk[a] = k[i >> 14]
        elif op == 6:                    # GETTABLE: jobtbl.JT_X keeps the key name
            regk[a] = rk(c)
        elif op == 9:                    # SETTABLE
            key, val = rk(b_), rk(c)
            if isinstance(key, str) and val is not None:
                out[key] = val
    return out


def main(argv):
    ident, jobname, mob_db, sprites = map(Path, argv[1:5])
    jt_of = {int(v): key for key, v in table_pairs(ident).items() if isinstance(v, float)}
    name_of = {key: v for key, v in table_pairs(jobname).items() if isinstance(v, str)}
    text = mob_db.read_text(encoding="utf-8")
    id_of = {a.lower(): int(i) for i, a in re.findall(r"-\s*Id:\s*(\d+)\s*\n\s*AegisName:\s*(\S+)", text)}
    for aegis in sprites.read_text(encoding="ascii").split():
        client = name_of.get(jt_of.get(id_of.get(aegis, -1), ""), aegis)
        print(aegis, client.lower())


if __name__ == "__main__":
    main(sys.argv)
