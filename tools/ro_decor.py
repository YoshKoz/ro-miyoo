#!/usr/bin/env python3
"""Render RO map decor (trees, bushes, props) to billboard sprites and write a placement file.

The map converter ignores the .rsm 3D models that the .rsw places on a map, so a converted map has
no trees and its ground lightmap shows their shadows as dark blocks. This tool fills that gap:

  ro_decor.py <rawmaps/MAP/manifest.json> --out assets [--ppu 5.2] [--prefix 나무잡초꽃/ ...]

Reads the models and textures that `extract-grf.mjs --maps` already unpacked (see the manifest),
renders each distinct model once, orthographically, from the south at a fixed pitch, and writes:

  <out>/decor/<map>/<n>.png  one RGBA billboard per model type
  <out>/maps/<map>.rdec      placements (format below)

.rdec, little-endian:
  "RDE2", u16 n_types, u16 n_inst
  n_types x { u16 w, h, ax, ay, flags, fw_x100, fd_x100 }
      PNG size and foot anchor in pixels (decor/<index>.png); flags bit 0 = flat model; fw/fd = the model's
      footprint in cells (only for flat models, which are drawn as a ground-plane quad instead of a billboard)
  n_inst  x { u16 type, f32 x, f32 y, u16 scale_x100 }   x,y in GAT cells (the .rmap grid)

Flat models (flower beds, floor blocks, tree bases, graves: h < FLAT_RATIO of the footprint) are rendered from
directly above and drawn lying on the ground, because the client draws them as 3D geometry on the ground plane:
as a billboard they read as a patch of lawn pasted over the pavement.

Verified against the ground lightmap: tree centres sit in the darkened cells only with
  gat_x = gnd_w + x/5,  gat_y = gnd_h - z/5   (RSW x,z; gnd_w/gnd_h = GND cells)
"""
import argparse
import json
import math
import struct
import sys
from pathlib import Path
from typing import Any, cast

import numpy as np
from PIL import Image

# RSW v2.1 model record as written by the 0x300 client: the file and node names are 80 bytes,
# not the 40 of the public spec. Found empirically (see docs/progress.md), so scan for records.
RSW_REC = 252
RSW_FILE, RSW_POS, RSW_ROT, RSW_SCALE = 56, 216, 228, 240
# RSW yaw (degrees about the vertical axis) -> this renderer's turn direction; checked against the GAT walls
YAW_SIGN = 1
# instance turns are rounded to this step so a map keeps a few billboards per model, not one per placement
YAW_STEP = 45
# near-round models (trees, grass, flowers) look the same from every side: one billboard each
ROUND_PREFIXES = ("나무잡초꽃/",)
# A model is laid on the ground when it is flatter than it is wide in either direction and no taller than this many
# cells: a flower bed (8x8x0.6), a floor block (8x0.3x0.24), a tree base, a fallen grave. A bush that is 3 cells
# tall, or a bar partition that is a zero-depth vertical panel, stays a billboard.
FLAT_MAX_HEIGHT = 1.2
# .rdec type flag: the image is a plan view that lies on the ground
DEC_FLAT = 1


class Reader:
    def __init__(self, d):
        self.d, self.p = d, 0

    def take(self, fmt: str) -> Any:
        """Read one field: a number for a single-value format, a tuple when fmt names several."""
        v = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        return cast(Any, next(iter(v)) if len(v) == 1 else v)

    def raw(self, n):
        v = self.d[self.p:self.p + n]
        self.p += n
        return v

    def name(self, n=40):
        return self.raw(n).split(b"\0")[0].decode("cp949", "replace")


def parse_rsm(data):
    """GRSM v1.x: textures + nodes (vertices, texcoords, faces, transform). Animation is ignored.
    RSM 2.x (a different layout, newer clients) raises ValueError and the model is skipped."""
    r = Reader(data)
    if r.raw(4) != b"GRSM":
        raise ValueError("not an RSM file")
    ver = r.take("B") * 10 + r.take("B")
    if ver >= 20:
        raise ValueError(f"RSM {ver // 10}.{ver % 10} not supported")
    r.take("i"); r.take("i")                       # anim length, shade type
    if ver >= 14:
        r.take("B")                                # alpha
    r.raw(16)
    textures = [r.name() for _ in range(r.take("i"))]
    r.name()                                       # main node
    nodes = []
    for _ in range(r.take("i")):
        n = {"name": r.name(), "parent": r.name()}
        n["tex"] = [r.take("i") for _ in range(r.take("i"))]
        n["offm"] = [r.take("f") for _ in range(9)]
        n["offt"] = [r.take("f") for _ in range(3)]
        n["pos"] = [r.take("f") for _ in range(3)]  # child nodes: offset from the parent (roBrowser Model.js)
        n["angle"] = r.take("f")
        n["axis"] = [r.take("f") for _ in range(3)]
        n["scale"] = [r.take("f") for _ in range(3)]
        n["verts"] = [[r.take("f") for _ in range(3)] for _ in range(r.take("i"))]
        tv = []
        for _ in range(r.take("i")):
            if ver >= 12:
                r.take("I")
            tv.append((r.take("f"), r.take("f")))
        n["tv"] = tv
        faces = []
        for _ in range(r.take("i")):
            v = r.take("3H"); t = r.take("3H"); tid = r.take("H"); r.take("H"); r.take("i")
            if ver >= 12:
                r.take("i")
            faces.append((v, t, tid))
        n["faces"] = faces
        if ver >= 15:
            r.raw(16 * r.take("i"))                # position keyframes (RSM 1.5+ only, roBrowser Model.js)
        r.raw(20 * r.take("i"))                    # rotation keyframes
        nodes.append(n)
    return {"textures": textures, "nodes": nodes}


def node_transform(n):
    """(3x3, translation) of node n in its parent's space: T(pos) R(angle, axis) S(scale); the root node has no pos."""
    m = np.diag(np.array(n["scale"], dtype=np.float64))
    ax = np.array(n["axis"])
    L = np.linalg.norm(ax)
    if L > 1e-6 and abs(n["angle"]) > 1e-6:
        x, y, z = ax / L
        c, s = math.cos(n["angle"]), math.sin(n["angle"])
        R = np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                      [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                      [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])
        m = R @ m
    return m, (np.zeros(3) if not n["parent"] else np.array(n["pos"], dtype=np.float64))


def node_vertices(n, nodes):
    """Model-space vertices of node n: its own offset matrix, then its transform and every ancestor's. Child nodes
    used to be drawn at the root's origin, which pulled multi-part models (signs, lamps, stalls) apart."""
    w = np.array(n["verts"], dtype=np.float64) @ np.array(n["offm"]).reshape(3, 3).T + np.array(n["offt"])
    seen = set()
    while n is not None and n["name"] not in seen:
        seen.add(n["name"])
        m, t = node_transform(n)
        w = w @ m.T + t
        n = nodes.get(n["parent"]) if n["parent"] and n["parent"] != n["name"] else None
    return w                                       # +y is up


def model_extent(path) -> tuple[float, float, float]:
    """(width, depth, height) of a model in RO cells, from its own bounding box."""
    model = parse_rsm(Path(path).read_bytes())
    nodes = {n["name"]: n for n in model["nodes"]}
    v = np.vstack([node_vertices(n, nodes) for n in model["nodes"]])
    ext = (v.max(axis=0) - v.min(axis=0)) / 5.0
    return float(ext[0]), float(ext[2]), float(ext[1])


def render_model(path, tex_path, ppu, yaw_deg=0.0, pitch_deg=30.0, pad=2):
    """Z-buffered orthographic render, the model turned yaw_deg about the vertical axis (the RSW instance rotation).
    Returns (RGBA image, (anchor_x, anchor_y), (footprint_w, footprint_d)) or None; the anchor is the model's pivot,
    the centre of its unturned bounding box, which is the point the RSW position places. pitch_deg=90 is the plan
    view used for flat models, which are drawn lying on the ground."""
    model = parse_rsm(Path(path).read_bytes())
    nodes = {n["name"]: n for n in model["nodes"]}
    cache, tris = {}, []
    for n in model["nodes"]:
        w = node_vertices(n, nodes)
        for vi, ti, tid in n["faces"]:
            name = model["textures"][n["tex"][tid] if tid < len(n["tex"]) else 0].replace("\\", "/")
            if name not in cache:
                p = tex_path(name)
                cache[name] = np.array(Image.open(p).convert("RGBA")) if p else None
            uv = np.array([n["tv"][t] for t in ti]) if n["tv"] else np.zeros((3, 2))
            tris.append((w[list(vi)], uv, cache[name]))
    if not tris:
        return None
    allv = np.vstack([t[0] for t in tris])
    cx = (allv[:, 0].min() + allv[:, 0].max()) / 2
    cz = (allv[:, 2].min() + allv[:, 2].max()) / 2
    y0 = allv[:, 1].min()
    pit = math.radians(pitch_deg)
    cy, sy = math.cos(math.radians(yaw_deg)), math.sin(math.radians(yaw_deg))

    def project(p):
        x0, y, z0 = p[:, 0] - cx, p[:, 1] - y0, p[:, 2] - cz
        x, z = x0 * cy + z0 * sy * YAW_SIGN, z0 * cy - x0 * sy * YAW_SIGN
        return x * ppu, -(y * math.cos(pit) + z * math.sin(pit)) * ppu, -z * math.cos(pit) + y * math.sin(pit)

    pts = [project(t[0]) for t in tris]
    minx = min(p[0].min() for p in pts) - pad
    miny = min(p[1].min() for p in pts) - pad
    W = math.ceil(max(p[0].max() for p in pts) + pad - minx)
    H = math.ceil(max(p[1].max() for p in pts) + pad - miny)
    img = np.zeros((H, W, 4), np.uint8)
    zbuf = np.full((H, W), -1e9)
    for (_, uv, tex), (sx, sy, dp) in zip(tris, pts):
        if tex is None:
            continue
        sx, sy = sx - minx, sy - miny
        xa, xb = max(0, math.floor(sx.min())), min(W - 1, math.ceil(sx.max()))
        ya, yb = max(0, math.floor(sy.min())), min(H - 1, math.ceil(sy.max()))
        d = (sy[1] - sy[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sy[0] - sy[2])
        if xb < xa or yb < ya or abs(d) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(xa, xb + 1) + 0.5, np.arange(ya, yb + 1) + 0.5)
        l0 = ((sy[1] - sy[2]) * (gx - sx[2]) + (sx[2] - sx[1]) * (gy - sy[2])) / d
        l1 = ((sy[2] - sy[0]) * (gx - sx[2]) + (sx[0] - sx[2]) * (gy - sy[2])) / d
        l2 = 1 - l0 - l1
        inside = (l0 >= -1e-4) & (l1 >= -1e-4) & (l2 >= -1e-4)
        if not inside.any():
            continue
        z = l0 * dp[0] + l1 * dp[1] + l2 * dp[2]
        u = (l0 * uv[0, 0] + l1 * uv[1, 0] + l2 * uv[2, 0]) % 1.0
        v = (l0 * uv[0, 1] + l1 * uv[1, 1] + l2 * uv[2, 1]) % 1.0
        th, tw = tex.shape[:2]
        c = tex[np.clip((v * th).astype(int), 0, th - 1), np.clip((u * tw).astype(int), 0, tw - 1)]
        win = inside & (c[..., 3] > 128) & (z > zbuf[ya:yb + 1, xa:xb + 1])
        zbuf[ya:yb + 1, xa:xb + 1][win] = z[win]
        img[ya:yb + 1, xa:xb + 1][win] = c[win]
    # the anchor is the model's foot in image px; W/H are ceil'd and minx/miny rounded, so it can land a pixel
    # or two outside the bitmap. ro_rdec_parse rejects the whole map for that, so clamp it to the image.
    ax = min(max(round(-minx), 0), W)
    ay = min(max(round(-miny), 0), H)
    return Image.fromarray(img, "RGBA"), (ax, ay), (float(allv[:, 0].max() - allv[:, 0].min()) / 5.0,
                                                     float(allv[:, 2].max() - allv[:, 2].min()) / 5.0)


def rsw_models(d):
    """Model placements [(file, (x, y, z), (rx, ry, rz) degrees, scale)] from a 0x300-client RSW v2.1 (records
    scanned, not walked)."""
    out, p = [], 200
    while p < len(d) - RSW_REC:
        if d[p:p + 4] == b"\x01\x00\x00\x00":
            fn = d[p + RSW_FILE:p + RSW_FILE + 80].split(b"\0")[0]
            if fn.lower().endswith(b".rsm"):
                pos = struct.unpack_from("<3f", d, p + RSW_POS)
                rot = struct.unpack_from("<3f", d, p + RSW_ROT)
                sc = struct.unpack_from("<3f", d, p + RSW_SCALE)
                if all(abs(x) < 5000 for x in pos + sc):
                    out.append((fn.decode("cp949", "replace").replace("\\", "/"), pos, rot, sc))
                    p += RSW_REC
                    continue
        p += 1
    return out


def gnd_size(path):
    d = Path(path).read_bytes()
    if d[:4] != b"GRGN":
        raise ValueError("not a GND file")
    return struct.unpack_from("<II", d, 6)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", help="rawmaps/<map>/manifest.json written by extract-grf.mjs --maps")
    ap.add_argument("--out", default="assets", help="assets dir (writes decor/<map>/ and maps/<map>.rdec)")
    ap.add_argument("--ppu", type=float, default=5.2, help="pixels per RO world unit (5.2 = 52 px GND cell)")
    ap.add_argument("--prefix", action="append", default=None,
                    help="only models whose path starts with this (default: 나무잡초꽃/ 외부소품/ 프론테라/ 내부소품/)")
    ap.add_argument("--exclude", action="append", default=None,
                    help="skip models whose path contains this (default: 이즈루드, big buildings that read wrong as a billboard)")
    a = ap.parse_args()
    # trees, outdoor props, Prontera's buildings and walls, indoor props; a fixed south camera makes a billboard of a
    # building read the way the RO client shows it
    prefixes = a.prefix or ["나무잡초꽃/", "외부소품/", "프론테라/", "내부소품/"]
    excludes = a.exclude or ["이즈루드"]

    mpath = Path(a.manifest)
    man = json.loads(mpath.read_text(encoding="utf-8"))
    root = mpath.parent
    models = {k.lower(): root / v for k, v in man["models"].items()}
    textures = {k.replace("\\", "/").lower(): root / v for k, v in man["textures"].items()}
    tex_path = lambda n: textures.get(n.lower())
    gw, gh = gnd_size(root / man["files"]["gnd"])
    inst = rsw_models((root / man["files"]["rsw"]).read_bytes())

    types, sprites, placed = {}, [], []
    skipped = {}
    flat_cache = {}   # model path -> (is_flat, footprint_w, footprint_d)
    for name, pos, rot, sc in inst:
        # a flat model is drawn from above and laid on the ground, so its instance rotation is baked as 0: the quad
        # the renderer draws is axis-aligned and a rotated bed only differs by its own outline
        mpath = models.get(name.lower())
        if mpath is not None and mpath not in flat_cache:
            try:
                w, d, h = model_extent(mpath)
            except (ValueError, struct.error, IndexError):
                w = d = h = 0.0
            flat_cache[mpath] = (h <= FLAT_MAX_HEIGHT and h < min(w, d), w, d)
        flat = flat_cache.get(mpath, (False, 0.0, 0.0))[0] if mpath else False
        yaw = 0 if (flat or name.startswith(ROUND_PREFIXES)) else round(rot[1] / YAW_STEP) * YAW_STEP % 360
        key = (name.lower(), yaw)
        if (not any(name.startswith(p) for p in prefixes) or any(e in name for e in excludes)
                or key[0] not in models):
            skipped[name] = skipped.get(name, 0) + 1
            continue
        if key not in types:
            try:
                res = render_model(models[key[0]], tex_path, a.ppu, yaw, 90.0 if flat else 30.0)
            except (ValueError, struct.error, IndexError) as e:
                print(f"skip {name}: {e}", file=sys.stderr)
                res = None
            if res is None:
                skipped[name] = skipped.get(name, 0) + 1
                continue
            types[key] = len(sprites)
            sprites.append((name, res, DEC_FLAT if flat else 0))
        placed.append((types[key], gw + pos[0] / 5.0, gh - pos[2] / 5.0, max(1, round(sc[0] * 100))))

    out = Path(a.out)
    ddir = out / "decor" / man["map"]
    ddir.mkdir(parents=True, exist_ok=True)
    (out / "maps").mkdir(parents=True, exist_ok=True)
    n_flat = 0
    for i, (name, (im, anchor, foot), flags) in enumerate(sprites):
        im.save(ddir / f"{i}.png")
        n_flat += 1 if flags & DEC_FLAT else 0
        print(f"decor/{man['map']}/{i}.png {im.size[0]}x{im.size[1]} anchor {anchor}"
              f"{' flat %.2fx%.2f cells' % foot if flags & DEC_FLAT else ''}  {name}")
    blob = bytearray(b"RDE2" + struct.pack("<HH", len(sprites), len(placed)))
    for _, (im, anchor, foot), flags in sprites:
        blob += struct.pack("<7H", im.size[0], im.size[1], anchor[0], anchor[1], flags,
                            min(round(foot[0] * 100), 65535), min(round(foot[1] * 100), 65535))
    for t, x, y, s in placed:
        blob += struct.pack("<Hff", t, x, y) + struct.pack("<H", min(s, 65535))
    dest = out / "maps" / f"{man['map']}.rdec"
    dest.write_bytes(bytes(blob))
    print(f"{dest}: {len(sprites)} types ({n_flat} flat), {len(placed)} instances; skipped {sum(skipped.values())} "
          f"({', '.join(f'{k} x{v}' for k, v in sorted(skipped.items())[:6])})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
