#!/usr/bin/env python3
"""Render RO map decor (trees, bushes, props) to billboard sprites and write a placement file.

The map converter ignores the .rsm 3D models that the .rsw places on a map, so a converted map has
no trees and its ground lightmap shows their shadows as dark blocks. This tool fills that gap:

  ro_decor.py <rawmaps/MAP/manifest.json> --out assets [--ppu 5.2] [--prefix 나무잡초꽃/ ...]

Reads the models and textures that `extract-grf.mjs --maps` already unpacked (see the manifest),
renders each distinct transformed model at 16 camera directions (--views) and writes:

  <out>/decor/<map>/<n>-<yaw>.png  one RGBA billboard per direction (0..15)
  <out>/decor/<map>/<n>.png        one image for flat/near-round types
  <out>/maps/<map>.rdec      placements (format below)

.rdec, little-endian (default RDE4):
  "RDE4", u16 n_types, u16 n_inst
  n_types x { u16 views (1, 8 or 16), views x the 14-byte record below }
  n_inst x the unchanged instance record below
  --views 1 writes the legacy layout:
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
import io
import json
import math
import struct
import sys
from pathlib import Path
from typing import Any, cast

import numpy as np
from PIL import Image

# RSW v2.1 model record as written by the 0x300 client: the file and node names are 80 bytes,
# not the 40 of the public spec. Found empirically, so scan for records.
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
# .rdec type flag: a GND wall run, drawn see-through while the player stands behind it
DEC_WALL = 2
# screen px of height per px of ground depth: the view looks down at 60 degrees, as the billboards always did
HEIGHT_K = math.cos(math.radians(30))
# a GND front tile rising at least this many world units is a wall; lower ones (steps, a dais) stay flat ground
WALL_MIN = 10.0
# GND cells per wall billboard: keeps a field's long cliff under ro_rdec_parse's 2048 px width limit
MAX_WALL_RUN = 16
# largest bitmap side ro_rdec_parse accepts
MAX_BITMAP = 2048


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


def render_model(model, tex_path, ppu, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), flat=False, pad=2, view_step=0,
                 n_views=8):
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
            tris.append((w[list(vi)], uv, cache[name], None))
    return render_tris(tris, ppu, flat, pad, view_step, n_views)


def render_tris(tris, ppu, flat=False, pad=2, view_step=0, n_views=8):
    """Rasterise [(3x3 east/north/up verts relative to the anchor, 3x2 uv, RGBA texture, rgb tint or None)] the way
    render_model describes."""
    if type(view_step) is not int or not 0 <= view_step < n_views or n_views not in (8, 16):
        raise ValueError("view_step must be 0..n_views-1 (8 or 16 views)")
    if flat and view_step:
        raise ValueError("flat ground quads rotate in the engine, not in the converter")
    if not tris:
        return None
    allv = np.vstack([t[0] for t in tris])
    k = 0.0 if flat else HEIGHT_K

    def project(p):
        e, n, u = p[:, 0], p[:, 1], p[:, 2]
        # Same clockwise screen-space turn as view.h: world +y is south,
        # while model +n is north. Rotate after the complete instance transform.
        if n_views == 8:   # the exact table the 8-view assets were made with
            c = (1, math.sqrt(.5), 0, -math.sqrt(.5), -1, -math.sqrt(.5), 0, math.sqrt(.5))[view_step]
            s = (0, math.sqrt(.5), 1, math.sqrt(.5), 0, -math.sqrt(.5), -1, -math.sqrt(.5))[view_step]
        else:              # 22.5-degree steps, the same angles as view.h's RO_VIEW_COS/SIN
            c, s = math.cos(view_step * math.pi / 8), math.sin(view_step * math.pi / 8)
        e, n = c * e + s * n, c * n - s * e
        return e * ppu, -(n + u * k) * ppu, u - n * k

    pts = [project(t[0]) for t in tris]
    if flat:
        # the quad is drawn centred on the position, so the plan view must be too
        hx = float(np.abs(allv[:, 0]).max()) * ppu + pad
        hy = float(np.abs(allv[:, 1]).max()) * ppu + pad
        minx, miny, W, H = -hx, -hy, max(1, math.ceil(2 * hx)), max(1, math.ceil(2 * hy))
    else:
        # Include the world origin even when all geometry lies to one side.
        # Clamping an external anchor into a tightly cropped image moves the model.
        minx = min(0.0, min(p[0].min() for p in pts)) - pad
        miny = min(0.0, min(p[1].min() for p in pts)) - pad
        W = math.ceil(max(0.0, max(p[0].max() for p in pts)) + pad - minx)
        H = math.ceil(max(0.0, max(p[1].max() for p in pts)) + pad - miny)
    img = np.zeros((H, W, 4), np.uint8)
    zbuf = np.full((H, W), -1e9)
    for (_, uv, tex, tint), (sx, sy, dp) in zip(tris, pts):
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
        if tint is not None:
            c = c.copy()
            c[..., :3] = (c[..., :3].astype(np.uint32) * tint // 255).astype(np.uint8)
        zbuf[ya:yb + 1, xa:xb + 1][win] = z[win]
        img[ya:yb + 1, xa:xb + 1][win] = c[win]
    # The bounds include the world origin; rounding cannot move its ground anchor.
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


def gat_blocked(path):
    """blocked[y][x] for a GAT (cell type != walkable), row 0 = south like the GND."""
    d = Path(path).read_bytes()
    if d[:4] != b"GRAT":
        raise ValueError("not a GAT file")
    w, h = struct.unpack_from("<II", d, 6)
    t = np.frombuffer(d, dtype="<u4", count=w * h * 5, offset=14).reshape(h, w, 5)[..., 4]
    return t != 0


def gnd_walls(path, tex_path, blocked):
    """The GND's own walls as billboard runs: [(east, north, foot_up, tris)], east/north in world units from the map's
    south-west corner, tris as render_tris takes them relative to (east, north, foot_up). The ground converter only
    draws the top tiles in plan view, so a room's walls (vertical front tiles between a floor cell and a raised rim)
    were never drawn and rooms showed black where the client shows a wall. Only south-facing front walls are drawn,
    capped by their rim cell: a right wall is edge-on in this view and a north-facing wall is turned away, and their
    rims are already on the plan-view ground. Quads follow roBrowser src/Loaders/Ground.js."""
    r = Reader(Path(path).read_bytes())
    if r.raw(4) != b"GRGN":
        raise ValueError("not a GND file")
    r.raw(2)
    w, h = r.take("II")
    r.raw(4)
    n_tex, name_len = r.take("II")
    names = [r.raw(name_len).split(b"\0")[0].decode("cp949", "replace").replace("\\", "/") for _ in range(n_tex)]
    n_lm, lx, ly, lc = r.take("Iiii")
    per = lx * ly * lc
    lm = r.raw(n_lm * per * 4)
    tiles = []
    for _ in range(r.take("I")):
        u, v = r.take("4f"), r.take("4f")
        tex, light = r.take("Hh")
        b, g, rr, _a = r.take("4B")
        shade = 255
        if 0 <= light < n_lm:
            sh = lm[light * per * 4: light * per * 4 + lx * ly]
            shade = 128 + sum(sh) // max(1, len(sh)) // 2   # as tools/ro_convert.py lights the floor
        tiles.append((u, v, names[tex] if tex < n_tex else None,
                      np.array([rr, g, b], dtype=np.uint32) * shade // 255))
    hgt = np.zeros((h, w, 4))
    tid = np.zeros((h, w, 3), dtype=np.int64)
    for i in range(w * h):
        hgt[i // w, i % w] = r.take("4f")
        tid[i // w, i % w] = r.take("3i")

    texcache = {}

    def texture(name):
        if name not in texcache:
            p = tex_path(name) if name else None
            t = np.array(Image.open(p).convert("RGBA")) if p else None
            if t is not None:   # the client's 24-bit BMPs key out pure magenta
                t[(t[..., 0] > 250) & (t[..., 1] < 5) & (t[..., 2] > 250), 3] = 0
            texcache[name] = t
        return texcache[name]

    def quad(pts, uvs, tile):
        """two triangles of a quad given as [p0, p1, p2, p3] (east, north, RO y) with matching uvs"""
        u, v, name, tint = tiles[tile]
        tex = texture(name)
        if tex is None:
            return []
        p = [np.array([e, n, -yy]) for e, n, yy in pts]
        uv = [(u[k], v[k]) for k in uvs]
        return [(np.array([p[0], p[1], p[2]]), np.array([uv[0], uv[1], uv[2]]), tex, tint),
                (np.array([p[0], p[2], p[3]]), np.array([uv[0], uv[2], uv[3]]), tex, tint)]

    def top(x, y):
        a = hgt[y, x]
        return quad([(x * 10, y * 10, a[0]), ((x + 1) * 10, y * 10, a[1]), ((x + 1) * 10, (y + 1) * 10, a[3]),
                     (x * 10, (y + 1) * 10, a[2])], [0, 1, 3, 2], tid[y, x, 0])

    # RO y points down: higher ground has the smaller y. A step lower than a wall stays part of the flat ground.
    raised = lambda hi, lo: hi.mean() < lo.mean() - WALL_MIN
    # line (GND row of the wall's foot line) -> x -> (foot RO y, tris)
    lines: dict[int, dict[int, list]] = {}

    def add(line, x, foot, tris):
        slot = lines.setdefault(line, {}).setdefault(x, [foot, []])
        slot[0] = max(slot[0], foot)
        slot[1] += tris

    for y in range(h):
        for x in range(w):
            a = hgt[y, x]
            if tid[y, x, 1] >= 0 and y + 1 < h:
                b = hgt[y + 1, x]
                # a rise to another walkable floor is not drawn: both floors lie flat on the plan-view ground, so its
                # face would cover the lower room's neighbour instead of standing behind it
                # and only where the face covers nothing walkable on screen: a wall between two rooms would bury the far
                # room's floor (it rises HEIGHT_K * its height up the screen), and that floor never showed black
                rise = (a[[2, 3]].mean() - b[[0, 1]].mean()) * HEIGHT_K
                g0, g1 = 2 * y + 2, min(2 * y + 2 + math.ceil(rise / 5.0), blocked.shape[0])
                if raised(b[[0, 1]], a[[2, 3]]) and blocked[g0:g1, 2 * x:2 * x + 2].all():
                    face = quad([(x * 10, (y + 1) * 10, a[2]), ((x + 1) * 10, (y + 1) * 10, a[3]),
                                 ((x + 1) * 10, (y + 1) * 10, b[1]), (x * 10, (y + 1) * 10, b[0])],
                                [0, 1, 3, 2], tid[y, x, 1])
                    cap = top(x, y + 1) if tid[y + 1, x, 0] >= 0 else []
                    add(y + 1, x, max(a[2], a[3]), face + cap)

    runs = []
    for line, cells in sorted(lines.items()):
        xs = sorted(cells)
        start = 0
        for i in range(1, len(xs) + 1):
            if i == len(xs) or xs[i] != xs[i - 1] + 1 or i - start == MAX_WALL_RUN:
                run = xs[start:i]
                foot = max(cells[x][0] for x in run)
                e, n = (run[0] + run[-1] + 1) * 5.0, line * 10.0
                tris = [(t[0] - np.array([e, n, -foot]), t[1], t[2], t[3]) for x in run for t in cells[x][1]]
                if tris:
                    runs.append((e, n, -foot, tris))
                start = i
    return runs


def save_decor_png(im: Image.Image, dest: Path, *, rgb565_exact: bool = True) -> int:
    """Write a decor billboard PNG using the smallest valid encoding compatible with stb_image/engine/render.c.

    When rgb565_exact is True (default), zeroes only the sub-RGB565 low bits and non-binary alpha levels that
    engine/render.c surf_from_rgba() discards on load (alpha < 128 -> transparent; alpha >= 128 -> RGB565),
    preserving 100% bit-exact RGB565 pixels while cutting storage ~32% on real maps. Picks the smallest valid
    PNG among RGBA, opaque RGB, and indexed P+tRNS (when <= 256 unique colours).
    """
    arr = np.array(im.convert("RGBA"), dtype=np.uint8)
    if rgb565_exact:
        trans = arr[..., 3] < 128
        arr[trans] = 0
        arr[~trans, 0] &= 0xF8
        arr[~trans, 1] &= 0xFC
        arr[~trans, 2] &= 0xF8
        arr[~trans, 3] = 255
    else:
        arr[arr[..., 3] == 0] = 0

    im_norm = Image.fromarray(arr, "RGBA")
    candidates: list[bytes] = []

    buf = io.BytesIO()
    im_norm.save(buf, format="PNG", compress_level=9)
    candidates.append(buf.getvalue())

    has_alpha = bool((arr[..., 3] != 255).any())
    if not has_alpha:
        buf = io.BytesIO()
        im_norm.convert("RGB").save(buf, format="PNG", compress_level=9)
        candidates.append(buf.getvalue())

    packed = np.ascontiguousarray(arr).view(np.uint32).reshape(-1)
    uniq, inv = np.unique(packed, return_inverse=True)
    if len(uniq) <= 256:
        u8 = uniq.view(np.uint8).reshape(-1, 4)
        # Put transparent / partial-alpha entries first so the PNG tRNS chunk stays minimal.
        order = np.argsort(u8[:, 3], kind="stable")
        u8 = u8[order]
        remap = np.empty(len(order), dtype=np.uint8)
        remap[order] = np.arange(len(order), dtype=np.uint8)
        idx = remap[inv].reshape(arr.shape[:2])
        pim = Image.fromarray(idx, mode="P")
        pim.putpalette(u8[:, :3].reshape(-1).tolist())
        trns_idx = np.where(u8[:, 3] < 255)[0]
        buf = io.BytesIO()
        if len(trns_idx) > 0:
            trns_len = int(trns_idx.max()) + 1
            pim.save(buf, format="PNG", compress_level=9, transparency=bytes(u8[:trns_len, 3].tolist()))
        else:
            pim.save(buf, format="PNG", compress_level=9)
        candidates.append(buf.getvalue())

    best = min(candidates, key=len)
    dest.write_bytes(best)
    return len(best)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("manifest", help="rawmaps/<map>/manifest.json written by extract-grf.mjs --maps")
    ap.add_argument("--out", default="assets", help="assets dir (writes decor/<map>/ and maps/<map>.rdec)")
    ap.add_argument("--ppu", type=float, default=5.2, help="pixels per RO world unit (5.2 = 52 px GND cell)")
    ap.add_argument("--views", type=int, choices=(1, 8, 16), default=16,
                    help="camera views (16 = every 22.5-degree camera step); 1 writes legacy RDE3")
    ap.add_argument("--lossless-rgba", action="store_true",
                    help="preserve full 8-bit RGBA channels instead of RGB565-exact engine pre-masking")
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
    shrunk = {}   # type key -> the factor its bitmap was rendered smaller by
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
            steps = range(a.views) if a.views > 1 and not flat and not name.startswith(ROUND_PREFIXES) else range(1)
            nv = max(a.views, 8)
            try:
                results = [render_model(model, tex_path, a.ppu, tilt, rel, flat, view_step=v, n_views=nv) for v in steps]
                if any(r is None for r in results):
                    raise ValueError("empty model")
                # One shared PPU factor for every direction: no view-dependent world scale.
                limit = 1024 if a.views > 1 else MAX_BITMAP
                largest = max(max(r[0].size) for r in results)
                shrink = min(1.0, limit / largest * 0.98) if largest > limit else 1.0
                if shrink < 1.0:
                    results = [render_model(model, tex_path, a.ppu * shrink, tilt, rel, flat, view_step=v, n_views=nv)
                               for v in steps]
            except (ValueError, struct.error, IndexError) as e:
                print(f"skip {name}: {e}", file=sys.stderr)
                skipped[name] = skipped.get(name, 0) + 1
                continue
            types[key] = len(sprites)
            sprites.append((name, results, DEC_FLAT if flat else 0))
            shrunk[key] = 1.0 if flat else shrink
        cx = min(max(int((pos[0] + gw * 5) / 10), 0), gw - 1)
        cy = min(max(int((pos[2] + gh * 5) / 10), 0), gh - 1)
        lift = (alt[cy, cx] - pos[1]) * HEIGHT_K * a.ppu   # RO y points down: a higher model has a smaller y
        placed.append((types[key], gw + pos[0] / 5.0, gh - pos[2] / 5.0, max(1, round(u * 100 / shrunk[key])),
                       max(-32768, min(32767, round(lift)))))

    walls, same = 0, {}
    for e, n, _foot, tris in gnd_walls(root / man["files"]["gnd"], tex_path, gat_blocked(root / man["files"]["gat"])):
        steps = range(a.views)
        results = [render_tris(tris, a.ppu, view_step=v, n_views=max(a.views, 8)) for v in steps]
        if any(r is None for r in results):
            continue
        largest = max(max(r[0].size) for r in results)
        limit = 1024 if a.views > 1 else MAX_BITMAP
        shrink = min(1.0, limit / largest * 0.98) if largest > limit else 1.0
        if shrink < 1.0:
            results = [render_tris(tris, a.ppu * shrink, view_step=v, n_views=max(a.views, 8)) for v in steps]
        key = tuple((im.size, anchor, im.tobytes()) for im, anchor, _ in results)
        if key not in same:
            same[key] = len(sprites)
            sprites.append(("(gnd wall)", results, DEC_WALL))
        placed.append((same[key], e / 5.0, (gh * 10 - n) / 5.0, round(100 / shrink), 0))
        walls += 1
    print(f"gnd walls: {walls} runs, {len(same)} types", file=sys.stderr)

    out = Path(a.out)
    ddir = out / "decor" / man["map"]
    ddir.mkdir(parents=True, exist_ok=True)
    (out / "maps").mkdir(parents=True, exist_ok=True)
    n_flat = 0
    if len(sprites) > 1024 or len(placed) > 4096:
        raise ValueError("decor exceeds engine type/instance limits")
    blob = bytearray((b"RDE4" if a.views > 1 else b"RDE3") + struct.pack("<HH", len(sprites), len(placed)))
    for i, (name, results, flags) in enumerate(sprites):
        n_flat += bool(flags & DEC_FLAT)
        if a.views > 1:
            blob += struct.pack("<H", len(results))
        for view, (im, anchor, foot) in enumerate(results):
            filename = f"{i}-{view}.png" if len(results) > 1 else f"{i}.png"
            save_decor_png(im, ddir / filename, rgb565_exact=not a.lossless_rgba)
            print(f"decor/{man['map']}/{filename} {im.width}x{im.height} anchor {anchor}  {name}")
            blob += struct.pack("<7H", im.width, im.height, *anchor, flags,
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
