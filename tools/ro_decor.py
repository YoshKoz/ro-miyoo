#!/usr/bin/env python3
"""Render RO map decor (trees, bushes, props) to billboard sprites and write a placement file.

The map converter ignores the .rsm 3D models that the .rsw places on a map, so a converted map has
no trees and its ground lightmap shows their shadows as dark blocks. This tool fills that gap:

  ro_decor.py <rawmaps/MAP/manifest.json> --out assets [--ppu 5.2] [--prefix 나무잡초꽃/ ...]

Reads the models and textures that `extract-grf.mjs --maps` already unpacked (see the manifest),
renders each distinct model once and writes:

  <out>/decor/<map>/<n>.png  one RGBA billboard per model type
  <out>/maps/<map>.rdec      placements (format below)

.rdec, little-endian:
  "RDE3", u16 n_types, u16 n_inst
  n_types x { u16 w, h, ax, ay, flags, fw_x100, fd_x100 }
      PNG size and foot anchor in pixels (decor/<index>.png); flags bit 0 = flat model; fw/fd = the model's
      footprint in cells (only for flat models, which are drawn as a ground-plane quad instead of a billboard)
  n_inst  x { u16 type, f32 x, f32 y, u16 scale_x100, i16 lift }
      x,y in GAT cells (the .rmap grid); lift = screen px the model sits above the ground (a lamp on a wall, a
      pot on a table), at scale 1

Models are transformed the way the client does it (roBrowser src/Loaders/Model.js): per node T(pos) R S, the
offset matrix as stored (column-major), the instance's Z/X/Y rotation and scale, and the model's bounding box
centre (bottom for height) on the RSW position. The engine draws the ground as a plan view, so billboards use
the matching oblique projection: a point on the ground lands exactly on its cell and height goes straight up
the screen. A 30-degree perspective pitch squashed every footprint to half its depth, which pulled walls,
stalls and furniture off the cells the GAT blocks.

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
# instance turns are rounded to this step so a map keeps a few billboards per model, not one per placement
YAW_STEP = 15
# near-round models (trees, grass, flowers) look the same from every side: one billboard each
ROUND_PREFIXES = ("나무잡초꽃/",)
# A model is laid on the ground when it is flatter than it is wide in either direction and no taller than this many
# cells: a flower bed (8x8x0.6), a floor block (8x0.3x0.24), a tree base, a fallen grave. A bush that is 3 cells
# tall, or a bar partition that is a zero-depth vertical panel, stays a billboard.
FLAT_MAX_HEIGHT = 1.2
# .rdec type flag: the image is a plan view that lies on the ground
DEC_FLAT = 1
# screen px of height per px of ground depth: the view looks down at 60 degrees, as the billboards always did
HEIGHT_K = math.cos(math.radians(30))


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
    """GRSM v1.x: textures + nodes (vertices, texcoords, faces, transform). Animation is ignored except the first
    rotation keyframe, which the client uses as the node's rest pose. RSM 2.x (a different layout, newer clients)
    raises ValueError and the model is skipped."""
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
    main = r.name()
    nodes = []
    for _ in range(r.take("i")):
        n = {"name": r.name(), "parent": r.name()}
        n["tex"] = [r.take("i") for _ in range(r.take("i"))]
        n["offm"] = [r.take("f") for _ in range(9)]
        n["offt"] = [r.take("f") for _ in range(3)]
        n["pos"] = [r.take("f") for _ in range(3)]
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
        keys = [r.take("i4f") for _ in range(r.take("i"))]
        n["quat"] = keys[0][1:] if keys else None  # (frame, qx, qy, qz, qw)
        nodes.append(n)
    return {"textures": textures, "nodes": nodes, "main": main}


def _rot(angle, axis):
    """4x4 rotation about axis (gl-matrix mat4.rotate)."""
    m = np.eye(4)
    ax = np.array(axis, dtype=np.float64)
    L = np.linalg.norm(ax)
    if L < 1e-6 or abs(angle) < 1e-9:
        return m
    x, y, z = ax / L
    c, s = math.cos(angle), math.sin(angle)
    m[:3, :3] = [[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                 [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                 [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]]
    return m


def _quat(q):
    m = np.eye(4)
    x, y, z, w = np.array(q, dtype=np.float64) / (np.linalg.norm(q) or 1.0)
    m[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                 [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                 [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return m


def _trans(t):
    m = np.eye(4)
    m[:3, 3] = t
    return m


def _scale(s):
    return np.diag([s[0], s[1], s[2], 1.0])


def model_vertices(model):
    """Per node, its vertices in model space (RO axes: x east, y down, z north), as roBrowser's
    RSM.Node.calcBoundingBox computes them: parent matrix * T(pos) * R (first rotation keyframe if any) * S, then,
    for the vertices only, T(offset) unless the model has a single node, and the stored 3x3 read column-major."""
    nodes = model["nodes"]
    by_name = {n["name"]: n for n in nodes}
    only = len(nodes) == 1
    mats = {}

    def node_matrix(n, depth=0):
        if n["name"] in mats:
            return mats[n["name"]]
        p = by_name.get(n["parent"]) if n["parent"] and n["parent"] != n["name"] and depth < 64 else None
        m = (node_matrix(p, depth + 1) if p is not None else np.eye(4)) @ _trans(n["pos"])
        m = m @ (_quat(n["quat"]) if n["quat"] else _rot(n["angle"], n["axis"])) @ _scale(n["scale"])
        mats[n["name"]] = m
        return m

    out = []
    for n in nodes:
        m = node_matrix(n)
        if not only:
            m = m @ _trans(n["offt"])
        off = np.eye(4)
        off[:3, :3] = np.array(n["offm"], dtype=np.float64).reshape(3, 3).T
        m = m @ off
        v = np.array(n["verts"], dtype=np.float64).reshape(-1, 3)
        out.append(v @ m[:3, :3].T + m[:3, 3])
    return out


def instance_vertices(model, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0)):
    """Per node, vertices relative to the RSW position, as (east, north, up) in RO world units. The client puts the
    model's bounding-box centre (x, z) and its bottom (max y; RO's y points down) on the position, then applies the
    instance's Z, X, Y rotation and scale (roBrowser RSM.createInstance)."""
    per = model_vertices(model)
    allv = np.vstack(per)
    lo, hi = allv.min(axis=0), allv.max(axis=0)
    c = np.array([(lo[0] + hi[0]) / 2, hi[1], (lo[2] + hi[2]) / 2])
    m = (_rot(math.radians(rot[2]), (0, 0, 1)) @ _rot(math.radians(rot[0]), (1, 0, 0))
         @ _rot(math.radians(rot[1]), (0, 1, 0)) @ _scale(scale))[:3, :3]
    return [np.stack([w[:, 0], w[:, 2], -w[:, 1]], axis=1) for w in ((v - c) @ m.T for v in per)]


def model_extent(model) -> tuple[float, float, float]:
    """(width, depth, height) of a model in RO cells, from its own bounding box."""
    v = np.vstack(instance_vertices(model))
    ext = (v.max(axis=0) - v.min(axis=0)) / 5.0
    return float(ext[0]), float(ext[1]), float(ext[2])


def render_model(model, tex_path, ppu, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), flat=False, pad=2):
    """Z-buffered render of one model instance. A billboard is an oblique view: ground point (e, n) lands at
    (e, -n) * ppu exactly as the plan-view ground does, and height goes up the screen by HEIGHT_K. A flat model is
    a plan view centred on the position. Returns (RGBA image, (anchor_x, anchor_y), (footprint_w, footprint_d))
    or None; the anchor is the RSW position on the ground, the footprint (cells) is only meaningful when flat."""
    per = instance_vertices(model, rot, scale)
    cache, tris = {}, []
    for n, w in zip(model["nodes"], per):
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
    k = 0.0 if flat else HEIGHT_K

    def project(p):
        e, n, u = p[:, 0], p[:, 1], p[:, 2]
        return e * ppu, -(n + u * k) * ppu, u - n * k

    pts = [project(t[0]) for t in tris]
    if flat:
        # the quad is drawn centred on the position, so the plan view must be too
        hx = float(np.abs(allv[:, 0]).max()) * ppu + pad
        hy = float(np.abs(allv[:, 1]).max()) * ppu + pad
        minx, miny, W, H = -hx, -hy, max(1, math.ceil(2 * hx)), max(1, math.ceil(2 * hy))
    else:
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
    # the anchor is the position in image px; W/H are ceil'd and minx/miny rounded, so it can land a pixel
    # or two outside the bitmap. ro_rdec_parse rejects the whole map for that, so clamp it to the image.
    ax = min(max(round(-minx), 0), W)
    ay = min(max(round(-miny), 0), H)
    return Image.fromarray(img, "RGBA"), (ax, ay), (W / ppu / 5.0, H / ppu / 5.0)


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


def gnd_heights(path):
    """(w, h, alt) for a GND: alt[y][x] = mean corner altitude of cell (x, y), RO y-down units, row 0 = south."""
    r = Reader(Path(path).read_bytes())
    if r.raw(4) != b"GRGN":
        raise ValueError("not a GND file")
    r.raw(2)
    w, h = r.take("II")
    r.raw(4)
    n_tex, name_len = r.take("II")
    r.raw(n_tex * name_len)
    n_lm, lx, ly, lc = r.take("Iiii")
    r.raw(n_lm * lx * ly * lc * 4)
    r.raw(40 * r.take("I"))
    alt = np.zeros((h, w))
    for i in range(w * h):
        alt[i // w, i % w] = sum(r.take("4f")) / 4
        r.raw(12)
    return w, h, alt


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
    gw, gh, alt = gnd_heights(root / man["files"]["gnd"])
    inst = rsw_models((root / man["files"]["rsw"]).read_bytes())

    types, sprites, placed = {}, [], []
    skipped = {}
    parsed = {}   # model path -> (model, is_flat) or None
    for name, pos, rot, sc in inst:
        mp = models.get(name.lower())
        if (not any(name.startswith(p) for p in prefixes) or any(e in name for e in excludes) or mp is None):
            skipped[name] = skipped.get(name, 0) + 1
            continue
        if mp not in parsed:
            try:
                model = parse_rsm(mp.read_bytes())
                w, d, h = model_extent(model)
                parsed[mp] = (model, h <= FLAT_MAX_HEIGHT and h < min(w, d))
            except (ValueError, struct.error, IndexError) as e:
                print(f"skip {name}: {e}", file=sys.stderr)
                parsed[mp] = None
        if parsed[mp] is None:
            skipped[name] = skipped.get(name, 0) + 1
            continue
        model, flat = parsed[mp]
        yaw = 0 if name.startswith(ROUND_PREFIXES) else round(rot[1] / YAW_STEP) * YAW_STEP % 360
        tilt = (round(rot[0] / 5) * 5 % 360, yaw, round(rot[2] / 5) * 5 % 360)
        # the engine scales a billboard uniformly; the rest of a non-uniform scale is baked into the type. A flat
        # quad is drawn at its footprint, so its whole scale is baked. Mirrored walls carry a negative x scale.
        u = 1.0 if flat else max(abs(sc[0]), 0.01)
        rel = tuple(round(s / u, 2) for s in sc)
        key = (name.lower(), tilt, rel, flat)
        if key not in types:
            try:
                res = render_model(model, tex_path, a.ppu, tilt, rel, flat)
            except (ValueError, struct.error, IndexError) as e:
                print(f"skip {name}: {e}", file=sys.stderr)
                res = None
            if res is None:
                skipped[name] = skipped.get(name, 0) + 1
                continue
            types[key] = len(sprites)
            sprites.append((name, res, DEC_FLAT if flat else 0))
        cx = min(max(int((pos[0] + gw * 5) / 10), 0), gw - 1)
        cy = min(max(int((pos[2] + gh * 5) / 10), 0), gh - 1)
        lift = (alt[cy, cx] - pos[1]) * HEIGHT_K * a.ppu   # RO y points down: a higher model has a smaller y
        placed.append((types[key], gw + pos[0] / 5.0, gh - pos[2] / 5.0, max(1, round(u * 100)),
                       max(-32768, min(32767, round(lift)))))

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
    blob = bytearray(b"RDE3" + struct.pack("<HH", len(sprites), len(placed)))
    for _, (im, anchor, foot), flags in sprites:
        blob += struct.pack("<7H", im.size[0], im.size[1], anchor[0], anchor[1], flags,
                            min(round(foot[0] * 100), 65535), min(round(foot[1] * 100), 65535))
    for t, x, y, s, lift in placed:
        blob += struct.pack("<Hff", t, x, y) + struct.pack("<Hh", min(s, 65535), lift)
    dest = out / "maps" / f"{man['map']}.rdec"
    dest.write_bytes(bytes(blob))
    print(f"{dest}: {len(sprites)} types ({n_flat} flat), {len(placed)} instances; skipped {sum(skipped.values())} "
          f"({', '.join(f'{k} x{v}' for k, v in sorted(skipped.items())[:6])})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
