# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow>=11"]
# ///
"""Convert RO client files (extracted from data.grf) into ro-miyoo engine assets.

  uv run tools/ro_convert.py sprite <name.spr> <name.act> <out_prefix> [--pal file.pal]
  uv run tools/ro_convert.py gat <map.gat> <out_prefix>

Format references: roBrowser src/Loaders/{Sprite,Action,Altitude}.js.
"""
import json
import math
import struct
import sys
from pathlib import Path
from typing import Any

from PIL import Image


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
            bands = [b.point(lambda v, m=m: v * m // 255) for b, m in zip(im.split(), (cr, cg, cb, ca))]
            im = Image.merge("RGBA", bands)
        # layer pos is the sprite centre relative to the anchor
        parts.append((im, L["x"] - im.width // 2, L["y"] - im.height // 2))
    if not parts:
        return Image.new("RGBA", (1, 1)), 0, 0
    x0 = min(x for _, x, _ in parts)
    y0 = min(y for _, _, y in parts)
    x1 = max(x + im.width for im, x, _ in parts)
    y1 = max(y + im.height for im, _, y in parts)
    canvas = Image.new("RGBA", (x1 - x0, y1 - y0))
    for im, x, y in parts:
        canvas.alpha_composite(im, (x - x0, y - y0))
    return canvas, -x0, -y0


def cmd_sprite(spr_path, act_path, out_prefix, pal_path=None):
    pal = Path(pal_path).read_bytes() if pal_path else None
    sprites, n_pal = load_spr(Path(spr_path).read_bytes(), pal)
    actions = load_act(Path(act_path).read_bytes())

    cells = []
    uniq = {}
    for ai, a in enumerate(actions):
        for fi, f in enumerate(a["frames"]):
            im, ox, oy = compose(f, sprites, n_pal)
            key = (im.size, im.tobytes(), ox, oy)
            if key in uniq:
                uniq[key].append((ai, fi))
                continue
            uniq[key] = [(ai, fi)]
            cells.append((ai, fi, im, ox, oy))
    alias = {users[0]: users[1:] for users in uniq.values()}

    # shelf-pack into a power-of-two-wide atlas (GLES2 on the Miyoo wants POT)
    width = 512 if sum(c[2].width for c in cells) > 512 else 256
    x = y = shelf = 0
    rects = []
    for c in sorted(range(len(cells)), key=lambda i: -cells[i][2].height):
        im = cells[c][2]
        if x + im.width > width:
            x, y, shelf = 0, y + shelf, 0
        rects.append((c, x, y))
        x += im.width + 1
        shelf = max(shelf, im.height + 1)
    height = 1 << math.ceil(math.log2(max(1, y + shelf)))
    atlas = Image.new("RGBA", (width, height))
    meta_frames = {}
    for c, px, py in rects:
        ai, fi, im, ox, oy = cells[c]
        atlas.alpha_composite(im, (px, py))
        rect = {"x": px, "y": py, "w": im.width, "h": im.height, "ox": ox, "oy": oy}
        for k in [(ai, fi)] + alias[(ai, fi)]:
            meta_frames[k] = rect

    meta = {
        "atlas": Path(out_prefix).name + ".png",
        "size": [width, height],
        "actions": [
            {"delay_ms": round(a["delay"], 1), "frames": [meta_frames[(ai, fi)] for fi in range(len(a["frames"]))]}
            for ai, a in enumerate(actions)
        ],
    }
    Path(out_prefix).parent.mkdir(parents=True, exist_ok=True)
    atlas.save(out_prefix + ".png", optimize=True)
    Path(out_prefix + ".json").write_text(json.dumps(meta, separators=(",", ":")))
    print(f"{out_prefix}: {len(sprites)} spr frames, {len(actions)} actions, {len(cells)} unique frames, atlas {width}x{height}, max frame {max(c[2].width for c in cells)}x{max(c[2].height for c in cells)}")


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


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["sprite"] and len(a) >= 4:
        cmd_sprite(a[1], a[2], a[3], a[a.index("--pal") + 1] if "--pal" in a else None)
    elif a[:1] == ["gat"] and len(a) == 3:
        cmd_gat(a[1], a[2])
    else:
        sys.exit(__doc__)
