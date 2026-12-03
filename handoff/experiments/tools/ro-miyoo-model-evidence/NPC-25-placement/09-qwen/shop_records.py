def shop_records(raw):
    pos = 20
    n_spawn = struct.unpack_from("<H", raw, pos)[0]
    pos += 2 + 20 * n_spawn
    n_warp = struct.unpack_from("<H", raw, pos)[0]
    pos += 2 + 28 * n_warp
    n_npc = struct.unpack_from("<H", raw, pos)[0]
    pos += 2
    for _ in range(n_npc):
        x, row = struct.unpack_from("<HH", raw, pos)
        name = bytes(raw[pos+5:pos+29]).split(b"\x00", 1)[0]
        n_shop = raw[pos+53]
        if n_shop > 0:
            yield (pos, name, x, row)
        pos += 54 + 2 * n_shop
