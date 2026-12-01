# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow>=11"]
# ///
"""Convert RO client files (extracted from data.grf) into ro-miyoo engine assets.

  uv run tools/ro_convert.py sprite <name.spr> <name.act> <out_prefix> [--pal file.pal]
  uv run tools/ro_convert.py gat <map.gat> <out_prefix>
  uv run tools/ro_convert.py gndfix <map.rgnd>      (soften + fill an existing .rgnd in place; cmd_gnd already does this)

Format references: roBrowser src/Loaders/{Sprite,Action,Altitude}.js.
"""
import json
import math
import struct
import sys
from pathlib import Path
from typing import Any

from PIL import Image, ImageStat


class Reader:
    def __init__(self, data: bytes):
        self.d, self.p = data, 0

    def take(self, fmt: str) -> Any:
        v: tuple[Any, ...] = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        return v[0] if len(v) == 1 else v

    def skip(self, n: int):
        self.p += n


def load_spr(data: bytes, pal_override: bytes | None = None) -> tuple[list[Image.Image], int]:
    r = Reader(data)
    if r.take("2s") != b"SP":
        raise ValueError("not an SPR file")
    minor, major = r.take("BB")
    ver = major + minor / 10
    n_pal = r.take("H")
    n_rgba = r.take("H") if ver > 1.1 else 0
    raw = []
    for _ in range(n_pal):
        w, h = r.take("HH")
        if ver < 2.1:
            px = r.d[r.p:r.p + w * h]
            r.skip(w * h)
        else:
            end = r.take("H") + r.p
            out = bytearray()
            while r.p < end:
                c = r.take("B")
                out.append(c)
                if c == 0:
                    cnt = r.take("B")
                    if cnt == 0:
                        out.append(0)
                    else:
                        out.extend(b"\0" * (cnt - 1))
            px = bytes(out[:w * h]).ljust(w * h, b"\0")
        raw.append((w, h, px))
    rgba = []
    for _ in range(n_rgba):
        w, h = r.take("hh")
        px = r.d[r.p:r.p + w * h * 4]
        r.skip(w * h * 4)
        rgba.append((w, h, px))
    pal = pal_override or data[-1024:]

    frames = []
    lut = [(pal[i * 4], pal[i * 4 + 1], pal[i * 4 + 2], 0 if i == 0 else 255) for i in range(256)]
    for w, h, px in raw:
        im = Image.new("RGBA", (max(w, 1), max(h, 1)))
        im.putdata([lut[b] for b in px] if w and h else [(0, 0, 0, 0)])
        frames.append(im)
    for w, h, px in rgba:
        # stored ABGR, bottom-up
        im = Image.frombytes("RGBA", (w, h), bytes(px)).transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        a, b, g, rr = im.split()
        frames.append(Image.merge("RGBA", (rr, g, b, a)))
    return frames, n_pal


def load_act(data: bytes):
    r = Reader(data)
    if r.take("2s") != b"AC":
        raise ValueError("not an ACT file")
    minor, major = r.take("BB")
    ver = major + minor / 10
    n_actions = r.take("H")
    r.skip(10)
    actions = []
    for _ in range(n_actions):
        anims = []
        for _ in range(r.take("I")):
            r.skip(32)
            layers = []
            for _ in range(r.take("I")):
                x, y, idx, mirror = r.take("iiii")
                L = {"x": x, "y": y, "idx": idx, "mirror": mirror, "sx": 1.0, "sy": 1.0,
                     "angle": 0, "type": 0, "color": (255, 255, 255, 255)}
                if ver >= 2.0:
                    L["color"] = r.take("BBBB")
                    L["sx"] = r.take("f")
                    L["sy"] = L["sx"] if ver <= 2.3 else r.take("f")
                    L["angle"] = r.take("i")
                    L["type"] = r.take("i")
                    if ver >= 2.5:
                        r.skip(8)
                layers.append(L)
            if ver >= 2.0:
                r.skip(4)  # sound id
            anchors = []
            if ver >= 2.3:
                for _ in range(r.take("i")):
                    r.skip(4)
                    anchors.append(r.take("ii"))
                    r.skip(4)
            anims.append({"layers": layers, "anchors": anchors})
        actions.append({"frames": anims, "delay": 150.0})
    if ver >= 2.1:
        n_snd = r.take("i")
        r.skip(40 * n_snd)
        if ver >= 2.2:
            for a in actions:
                a["delay"] = r.take("f") * 25
    return actions


def compose(frame, sprites, n_pal):
    """Render one ACT frame to (image, origin_x, origin_y); origin = feet anchor in image px."""
    parts = []
    for L in frame["layers"]:
        if L["idx"] < 0:
            continue
        idx = L["idx"] + (n_pal if L["type"] == 1 else 0)
        if idx >= len(sprites):
            continue
        im = sprites[idx]
        if L["mirror"]:
            im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        if (L["sx"], L["sy"]) != (1.0, 1.0):
            im = im.resize((max(1, round(im.width * abs(L["sx"]))), max(1, round(im.height * abs(L["sy"])))),
                           Image.Resampling.NEAREST)
        if L["angle"]:
            im = im.rotate(-L["angle"], expand=True, resample=Image.Resampling.NEAREST)
        if L["color"] != (255, 255, 255, 255):
            cr, cg, cb, ca = L["color"]
            bands = [b.point([i * m // 255 for i in range(256)]) for b, m in zip(im.split(), (cr, cg, cb, ca), strict=True)]
            im = Image.merge("RGBA", bands)
        # layer pos is the sprite centre relative to the anchor
        parts.append((im, L["x"] - im.width // 2, L["y"] - im.height // 2))
    if not parts:
        return Image.new("RGBA", (1, 1)), 0, 0
    # Include the feet origin even when every layer is on one side of it.
    x0 = min(0, min(x for _, x, _ in parts))
    y0 = min(0, min(y for _, _, y in parts))
    x1 = max(0, max(x + im.width for im, x, _ in parts))
    y1 = max(0, max(y + im.height for im, _, y in parts))
    canvas = Image.new("RGBA", (x1 - x0, y1 - y0))
    for im, x, y in parts:
        canvas.alpha_composite(im, (x - x0, y - y0))
    return canvas, -x0, -y0


MAX_FRAME = 256
MAX_TEX = 2048


def cmd_sprite(spr_path, act_path, out_prefix, pal_path=None, scale=1.0, only=None):
    """scale < 1 stores the atlas smaller (an effect drawn at the world zoom does not need native pixels);
    only = action indices to keep (the portal sprite ships 8 near-identical variants of the same swirl)."""
    pal = Path(pal_path).read_bytes() if pal_path else None
    sprites, n_pal = load_spr(Path(spr_path).read_bytes(), pal)
    actions = [a for ai, a in enumerate(load_act(Path(act_path).read_bytes())) if only is None or ai in only]
    if not actions:
        raise ValueError(f"{out_prefix}: no action left after --actions")

    cells = []
    uniq = {}
    owner = {}  # (action, frame) -> index into cells
    anchors = {}
    for ai, a in enumerate(actions):
        for fi, f in enumerate(a["frames"]):
            anchor = f["anchors"][0] if f["anchors"] else (0, 0)
            anchors[(ai, fi)] = (round(anchor[0] * scale), round(anchor[1] * scale))
            im, ox, oy = compose(f, sprites, n_pal)
            if scale != 1.0:
                # Resample the colour and the alpha separately, then harden the alpha. A plain RGBA LANCZOS resize
                # mixes edge texels with the transparent background and leaves thousands of semi-transparent
                # red/black pixels; the engine keys on alpha < 128, so they became KEY for a plain blit, but
                # additive blending (glow effects) adds them and the sprite's bounding square shows as a dark
                # checkerboard. Compositing over black first keeps the colour, and the 128 threshold restores the
                # sprite's hard edges the way the client draws it.
                rgb = im.convert("RGB").resize((max(1, round(im.width * scale)), max(1, round(im.height * scale))),
                                               Image.Resampling.LANCZOS)
                am = im.split()[3].resize(rgb.size, Image.Resampling.LANCZOS).point(lambda v: 255 if v >= 128 else 0)
                im = rgb.copy()
                im.putalpha(am)
                ox, oy = round(ox * scale), round(oy * scale)
            if im.width > MAX_FRAME or im.height > MAX_FRAME:
                # oversized effect frames blow the atlas; reuse the previous frame
                owner[(ai, fi)] = owner.get((ai, fi - 1), owner.get((0, 0), 0))
                continue
            key = (im.size, im.tobytes(), ox, oy)
            if key not in uniq:
                uniq[key] = len(cells)
                cells.append((im, ox, oy))
            owner[(ai, fi)] = uniq[key]

    # shelf-pack; widen until the atlas fits the GLES2 texture limit
    for width in (256, 512, 1024, 2048):
        x = y = shelf = 0
        pos: list[tuple[int, int]] = [(0, 0)] * len(cells)
        for c in sorted(range(len(cells)), key=lambda i: -cells[i][0].height):
            im = cells[c][0]
            if x + im.width > width:
                x, y, shelf = 0, y + shelf, 0
            pos[c] = (x, y)
            x += im.width + 1
            shelf = max(shelf, im.height + 1)
        height = 1 << math.ceil(math.log2(max(1, y + shelf)))
        if height <= MAX_TEX:
            break
    else:
        raise ValueError(f"{out_prefix}: frames do not fit a {MAX_TEX}px atlas")
    atlas = Image.new("RGBA", (width, height))
    for (im, _, _), p in zip(cells, pos, strict=True):
        atlas.alpha_composite(im, p)

    # .rspr: "RSPR", u16 atlas w, h, n_actions; per action u16 delay_ms, n_frames;
    # per frame u16 x, y, w, h, i16 ox, oy (feet origin in frame px), ax, ay (attach anchor)
    out = bytearray(b"RSPR" + struct.pack("<HHH", width, height, len(actions)))  # actions already filtered
    for ai, a in enumerate(actions):
        out += struct.pack("<HH", round(a["delay"]), len(a["frames"]))
        for fi in range(len(a["frames"])):
            c = owner[(ai, fi)]
            im, ox, oy = cells[c]
            out += struct.pack("<HHHHhhhh", *pos[c], im.width, im.height, ox, oy, *anchors[(ai, fi)])
    Path(out_prefix).parent.mkdir(parents=True, exist_ok=True)
    atlas.save(out_prefix + ".png", optimize=True)
    Path(out_prefix + ".rspr").write_bytes(bytes(out))
    print(f"{out_prefix}: {len(actions)} actions, {len(cells)} unique frames, atlas {width}x{height}")


GAT_WALK, GAT_BLOCK, GAT_WATER, GAT_SNIPE = 0, 1, 3, 5


def cmd_gat(gat_path, out_prefix):
    r = Reader(Path(gat_path).read_bytes())
    if r.take("4s") != b"GRAT":
        raise ValueError("not a GAT file")
    r.skip(2)
    w, h = r.take("II")
    # engine cell: 0 walkable, 1 blocked, 2 water (walkable), 3 blocked but shootable
    remap = {0: 0, 1: 1, 2: 0, 3: 2, 4: 0, 5: 3, 6: 0}
    cells = bytearray(w * h)
    heights = []
    for i in range(w * h):
        hts = r.take("ffff")
        cells[i] = remap.get(r.take("I"), 1)
        heights.append(sum(hts) / 4)
    Path(out_prefix).parent.mkdir(parents=True, exist_ok=True)
    # .rmap: magic, u16 w, u16 h, w*h u8 cells; GAT row 0 is the south edge, flipped here so row 0 = north
    rows = [cells[y * w:(y + 1) * w] for y in range(h)][::-1]
    Path(out_prefix + ".rmap").write_bytes(b"RMAP" + struct.pack("<HH", w, h) + b"".join(rows))
    colors = {0: (90, 150, 70), 1: (40, 40, 40), 2: (60, 110, 200), 3: (120, 90, 60)}
    prev = Image.new("RGB", (w, h))
    prev.putdata([colors[c] for row in rows for c in row])
    prev.save(out_prefix + "_walk.png")
    walk = sum(1 for c in cells if c in (0, 2))
    print(f"{out_prefix}: {w}x{h} cells, {walk / (w * h):.0%} walkable, height range {min(heights):.0f}..{max(heights):.0f}")


GND_TEX = 128  # per-texture size in the ground atlas


GND_CELL = 20  # .rgnd cell: u8 slot (255 = no ground), 8 x u16 uv, 3 x u8 rgb
GND_HOLE_MAX = 40  # an enclosed run of empty cells up to this size is a gap in the floor, not the map edge


def black_slots(atlas: Image.Image) -> set[int]:
    """Atlas slots whose texture is (nearly) black: the client's filler for floor it draws models over."""
    cols = atlas.width // GND_TEX
    out = set()
    for slot in range(cols * (atlas.height // GND_TEX)):
        x, y = (slot % cols) * GND_TEX, (slot // cols) * GND_TEX
        tile = atlas.crop((x, y, x + GND_TEX, y + GND_TEX)).convert("L").resize((1, 1), Image.Resampling.BOX)
        if ImageStat.Stat(tile).mean[0] < 6:
            out.add(slot)
    return out


def fix_rgnd(data: bytes, atlas: Image.Image) -> bytes:
    """Make baked ground colour smooth and plug gaps in the floor.

    The client's lightmap darkens whole 48 px cells under tree models, and the engine draws one colour per cell, so
    shadows read as hard squares (the trees themselves are billboards now). Two passes of a weighted 3x3 blur over
    the cell colours turn them into soft patches. Empty cells fully enclosed by ground (counters, furniture and
    pillars that the client draws as models) copy the nearest ground cell instead of showing black, and so do
    enclosed runs of cells textured with a black filler (see black_slots). Runs that reach the map edge or touch
    an empty cell are the outside of the map and stay as they are.
    """
    if data[:4] != b"RGND":
        raise ValueError("not an RGND file")
    w, h = struct.unpack_from("<HH", data, 4)
    body = bytearray(data[12:])
    if len(body) != w * h * GND_CELL:
        raise ValueError("RGND size mismatch")
    black = black_slots(atlas)
    empty = [body[i * GND_CELL] == 255 or body[i * GND_CELL] in black for i in range(w * h)]

    seen = [False] * (w * h)
    nbrs = ((0, 1), (0, -1), (1, 0), (-1, 0))
    for start in range(w * h):
        if not empty[start] or seen[start]:
            continue
        comp, edge, stack = [], False, [start]
        seen[start] = True
        while stack:
            c = stack.pop()
            comp.append(c)
            x, y = c % w, c // w
            edge |= x in (0, w - 1) or y in (0, h - 1)
            for dx, dy in nbrs:
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and empty[ny * w + nx] and not seen[ny * w + nx]:
                    seen[ny * w + nx] = True
                    stack.append(ny * w + nx)
        if edge or len(comp) > GND_HOLE_MAX:
            continue
        todo = set(comp)
        while todo:  # grow inward from the ground around the gap
            for c in sorted(todo):
                x, y = c % w, c // w
                src = next((ny * w + nx for dx, dy in nbrs for nx, ny in [(x + dx, y + dy)]
                            if 0 <= nx < w and 0 <= ny < h and not empty[ny * w + nx]), None)
                if src is not None:
                    body[c * GND_CELL:(c + 1) * GND_CELL] = body[src * GND_CELL:(src + 1) * GND_CELL]
                    empty[c] = False
                    todo.discard(c)

    for _ in range(2):
        old = [tuple(body[i * GND_CELL + 17:i * GND_CELL + 20]) for i in range(w * h)]
        for y in range(h):
            for x in range(w):
                if empty[y * w + x]:
                    continue
                acc, tot = [0, 0, 0], 0
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        nx, ny = x + dx, y + dy
                        if 0 <= nx < w and 0 <= ny < h and not empty[ny * w + nx]:
                            k = 4 if dx == dy == 0 else 2 if 0 in (dx, dy) else 1
                            col = old[ny * w + nx]
                            acc = [a + k * c for a, c in zip(acc, col, strict=True)]
                            tot += k
                o = (y * w + x) * GND_CELL + 17
                body[o:o + 3] = bytes(round(a / tot) for a in acc)
    return data[:12] + bytes(body)


def cmd_gndfix(path):
    p = Path(path)
    p.write_bytes(fix_rgnd(p.read_bytes(), Image.open(path[: -len(".rgnd")] + "_ground.png").convert("RGB")))
    print(f"{path}: softened and gap-filled")


def cmd_gnd(gnd_path, manifest_path, out_prefix):
    """Ground mesh -> top-down quads: atlas PNG + .rgnd (per gnd cell: slot, 4 uv corners, rgb)."""
    man = json.loads(Path(manifest_path).read_text(encoding="utf-8"))
    root = Path(manifest_path).parent
    r = Reader(Path(gnd_path).read_bytes())
    if r.take("4s") != b"GRGN":
        raise ValueError("not a GND file")
    r.skip(2)
    w, h = r.take("II")
    r.skip(4)  # zoom
    n_tex, name_len = r.take("II")
    names = [r.take(f"{name_len}s").split(b"\0")[0].decode("euc-kr").replace("\\", "/") for _ in range(n_tex)]
    n_lm, lx, ly, lc = r.take("Iiii")
    per = lx * ly * lc
    lm = r.d[r.p:r.p + n_lm * per * 4]
    r.skip(n_lm * per * 4)

    slots, slot_of = [], {}
    for n in names:
        if n.lower() not in slot_of:
            slot_of[n.lower()] = len(slots)
            slots.append(n)
    cols = 8
    rows = math.ceil(len(slots) / cols)
    aw, ah = cols * GND_TEX, 1 << math.ceil(math.log2(max(1, rows * GND_TEX)))
    atlas = Image.new("RGB", (aw, ah), (255, 0, 255))
    lower = {k.lower(): v for k, v in man["textures"].items()}
    for i, n in enumerate(slots):
        src = lower.get(n.lower())
        if src and (root / src).exists():
            im = Image.open(root / src).convert("RGB").resize((GND_TEX, GND_TEX), Image.Resampling.LANCZOS)
            atlas.paste(im, ((i % cols) * GND_TEX, (i // cols) * GND_TEX))
        else:
            print(f"  missing texture {n}")

    n_tiles = r.take("I")
    tiles = []
    for _ in range(n_tiles):
        u = r.take("ffff")
        v = r.take("ffff")
        tex, light = r.take("Hh")
        b, g, rr, _a = r.take("BBBB")
        tiles.append((u, v, slot_of[names[tex].lower()] if tex < len(names) else 255, light, (rr, g, b)))

    def uv_px(slot, uu, vv):
        inset = 0.5 / GND_TEX
        uu = min(max(uu, inset), 1 - inset)
        vv = min(max(vv, inset), 1 - inset)
        return ((slot % cols) * GND_TEX + uu * GND_TEX) / aw, ((slot // cols) * GND_TEX + vv * GND_TEX) / ah

    cells = []
    for _ in range(w * h):
        r.skip(16)  # corner heights; top-down view ignores them
        up, _front, _right = r.take("iii")
        cells.append(up)
    rows_out = [cells[y * w:(y + 1) * w] for y in range(h)][::-1]  # row 0 = north

    out = bytearray(b"RGND" + struct.pack("<HHHH", w, h, aw, ah))
    prev = Image.new("RGB", (w * 8, h * 8))
    for y, row in enumerate(rows_out):
        for x, up in enumerate(row):
            if up < 0 or up >= len(tiles) or tiles[up][2] == 255:
                out += struct.pack("<B", 255) + b"\0" * 19
                continue
            (u1, u2, u3, u4), (v1, v2, v3, v4), slot, light, col = tiles[up]
            shade = 255
            if 0 <= light < n_lm:
                sh = lm[light * per * 4: light * per * 4 + lx * ly]
                # half strength: without the tree models a full shadow reads as a black square
                shade = 128 + sum(sh) // max(1, len(sh)) // 2
            col = tuple(min(255, c * shade // 255) for c in col)
            # gnd corner order: 1=(x,y) 2=(x+1,y) 3=(x,y+1) 4=(x+1,y+1), y up; emit TL TR BL BR
            corners = [(u3, v3), (u4, v4), (u1, v1), (u2, v2)]
            uvs = [uv_px(slot, cu, cv) for cu, cv in corners]
            out += struct.pack("<B", slot)
            for cu, cv in uvs:
                out += struct.pack("<HH", round(cu * 65535), round(cv * 65535))
            out += struct.pack("<BBB", *col)
            quad = []
            for i in (0, 2, 3, 1):  # PIL QUAD wants TL, BL, BR, TR in source px
                quad += [uvs[i][0] * aw, uvs[i][1] * ah]
            tile_im = atlas.transform((8, 8), Image.Transform.QUAD, quad, Image.Resampling.BILINEAR)
            if col != (255, 255, 255):
                tile_im = Image.merge("RGB", [b.point([i * m // 255 for i in range(256)]) for b, m in zip(tile_im.split(), col, strict=True)])
            prev.paste(tile_im, (x * 8, y * 8))
    Path(out_prefix).parent.mkdir(parents=True, exist_ok=True)
    atlas.save(out_prefix + "_ground.png", optimize=True)
    Path(out_prefix + ".rgnd").write_bytes(fix_rgnd(bytes(out), atlas))
    prev.save(out_prefix + "_ground_preview.png")
    print(f"{out_prefix}: gnd {w}x{h}, {len(slots)} textures, atlas {aw}x{ah}, {len(out) // 1024} KiB")


def arg_value(a: list[str], name: str) -> str | None:
    """Value of `--name <value>` in argv, None when absent. A missing value is a usage error, not a crash."""
    if name not in a:
        return None
    i = a.index(name) + 1
    if i >= len(a):
        sys.exit(f"ro_convert: {name} needs a value")
    return a[i]


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["sprite"] and len(a) >= 4:
        scale, actions = arg_value(a, "--scale"), arg_value(a, "--actions")
        try:
            scale_f = float(scale) if scale is not None else 1.0
            actions_s = {int(x) for x in actions.split(",")} if actions is not None else None
        except ValueError:
            sys.exit("ro_convert: --scale takes a number, --actions a comma-separated list of indices")
        cmd_sprite(a[1], a[2], a[3], arg_value(a, "--pal"), scale_f, actions_s)
    elif a[:1] == ["gat"] and len(a) == 3:
        cmd_gat(a[1], a[2])
    elif a[:1] == ["gnd"] and len(a) == 4:
        cmd_gnd(a[1], a[2], a[3])
    elif a[:1] == ["gndfix"] and len(a) == 2:
        cmd_gndfix(a[1])
    else:
        sys.exit(__doc__)
