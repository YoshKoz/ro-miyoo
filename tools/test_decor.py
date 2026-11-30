#!/usr/bin/env python3
"""Tests for tools/ro_decor.py — where map decor and walls land on screen.

Decor placement bugs survived every engine check because the positions were right and the drawing was wrong:
billboards were rendered at a perspective pitch while the ground is a plan view (footprints at half depth), the RSM
offset matrix was applied transposed, and the GND's own walls were never drawn. These tests pin each of those on
small synthetic inputs, no client data needed.

Run: python3 tools/test_decor.py   (needs numpy + pillow; build.sh test runs it through uv when they are missing)
"""
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import contextlib
import io
import json
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import ro_decor

PPU = 5.2


def node(verts, faces, offm=(1, 0, 0, 0, 1, 0, 0, 0, 1), **kw):
    n = {"name": "n", "parent": "", "tex": [0], "offm": list(offm), "offt": [0, 0, 0], "pos": [0, 0, 0],
         "angle": 0.0, "axis": [0, 0, 0], "scale": [1, 1, 1], "verts": verts,
         "tv": [(0.5, 0.5)] * 3, "faces": [(f, (0, 1, 2), 0) for f in faces], "quat": None}
    n.update(kw)
    return n


def opaque_box(im):
    a = np.array(im)[..., 3]
    ys, xs = np.nonzero(a)
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


class Decor(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.tex = Path(cls.tmp.name) / "t.png"
        Image.new("RGBA", (4, 4), (200, 100, 50, 255)).save(cls.tex)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_ground_footprint_keeps_its_depth(self):
        # a 20x10 unit floor plate (RO y = 0): in the plan-view ground it covers 20*ppu x 10*ppu px, and a billboard
        # must too, or the model drifts off the cells the GAT blocks (the 30-degree pitch drew it 10*ppu*0.5 deep)
        v = [[-10, 0, -5], [10, 0, -5], [10, 0, 5], [-10, 0, 5]]
        model = {"textures": ["t"], "nodes": [node(v, [(0, 1, 2), (0, 2, 3)])]}
        im, (ax, ay), _ = ro_decor.render_model(model, lambda _n: self.tex, PPU)
        x0, y0, x1, y1 = opaque_box(im)
        self.assertAlmostEqual(x1 - x0, 20 * PPU, delta=2)
        self.assertAlmostEqual(y1 - y0, 10 * PPU, delta=2)
        # the anchor is the plate's centre: the RSW position lands on its own cell
        self.assertAlmostEqual(ax, (x0 + x1) / 2, delta=1.5)
        self.assertAlmostEqual(ay, (y0 + y1) / 2, delta=1.5)

    def test_height_goes_straight_up(self):
        # a vertical 10x10 panel standing on the ground (RO y points down: -10 is up) on the RSW position's line
        v = [[-5, 0, 0], [5, 0, 0], [5, -10, 0], [-5, -10, 0]]
        model = {"textures": ["t"], "nodes": [node(v, [(0, 1, 2), (0, 2, 3)])]}
        im, (_ax, ay), _ = ro_decor.render_model(model, lambda _n: self.tex, PPU)
        _x0, y0, _x1, y1 = opaque_box(im)
        self.assertAlmostEqual(y1, ay, delta=1.5)                       # its foot is on the anchor row
        self.assertAlmostEqual(y1 - y0, 10 * PPU * ro_decor.HEIGHT_K, delta=2)

    def test_offset_matrix_is_column_major(self):
        # roBrowser reads the node's 3x3 into a column-major mat3: v' = A^T v for the 9 floats read row by row.
        # Applying A (the transposed reading) turned axis-swapping models 90 degrees.
        a = np.array([[0, 0, 1], [0, 1, 0], [-1, 0, 0]], dtype=float)   # not symmetric: A != A^T
        v = [[1, 2, 3], [4, 5, 6], [7, 8, 9]]
        model = {"textures": ["t"], "nodes": [node(v, [(0, 1, 2)], offm=a.reshape(-1))]}
        got = ro_decor.model_vertices(model)[0]
        np.testing.assert_allclose(got, np.array(v) @ a)

    def test_instance_yaw_turns_counter_clockwise_in_ro_space(self):
        # a point east of the centre, yawed 90 degrees by RSM.createInstance's rotateY, ends up south (RO z = north)
        v = [[-10, 0, 0], [10, 0, 0], [10, -1, 0]]
        model = {"textures": ["t"], "nodes": [node(v, [(0, 1, 2)])]}
        east = ro_decor.instance_vertices(model, (0, 90, 0))[0][1]
        np.testing.assert_allclose(east[:2], [0, -10], atol=1e-6)

    def test_view_cardinals_keep_world_anchor_and_screen_rotation(self):
        # An off-centre floor triangle: east/north/south cannot be confused.
        verts = np.array([[3., 1., 0.], [9., 1., 0.], [3., 3., 0.]])
        tex = np.array(Image.open(self.tex))
        for step, expected in [(0, (5., -1.7)), (2, (1.7, 5.)),
                               (4, (-5., 1.7)), (6, (-1.7, -5.))]:
            im, (ax, ay), _ = ro_decor.render_tris([(verts, np.zeros((3, 2)), tex, None)], 10, view_step=step)
            ys, xs = np.nonzero(np.array(im)[..., 3])
            # Off-centre geometry must keep an external anchor, not be recentered.
            self.assertAlmostEqual((xs.mean() - ax) / 10, expected[0], delta=.25)
            self.assertAlmostEqual((ys.mean() - ay) / 10, expected[1], delta=.25)

    def test_camera_changes_do_not_rotate_height(self):
        verts = np.array([[-2., 0., 0.], [2., 0., 0.], [0., 0., 10.]])
        tex = np.array(Image.open(self.tex))
        for step in (0, 1, 3, 4, 5, 7):
            im, (_ax, ay), _ = ro_decor.render_tris([(verts, np.zeros((3, 2)), tex, None)], 10, view_step=step)
            ys, _ = np.nonzero(np.array(im)[..., 3])
            self.assertGreater(ay - ys.min(), 10 * ro_decor.HEIGHT_K * 8)

    def test_reject_double_rotated_flat_and_invalid_steps(self):
        with self.assertRaises(ValueError): ro_decor.render_tris([], 5, flat=True, view_step=1)
        for step in (-1, 8, True, .5):
            with self.assertRaises(ValueError): ro_decor.render_tris([], 5, view_step=step)

    def test_cli_versions_views_files_and_shared_world_scale(self):
        # Exercise the actual serialization/main loop with original tiny geometry;
        # mock only the legacy client parsers, not rendering or view serialization.
        model = {"textures": ["t"], "nodes": [node([[-20, 0, -5], [20, 0, -5], [0, -20, 8]], [(0, 1, 2)])]}
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); manifest = root / "manifest.json"
            (root / "model").write_bytes(b"original synthetic parser input")
            (root / "map.rsw").write_bytes(b"original synthetic parser input")
            manifest.write_text(json.dumps({"map": "synthetic", "models": {"프론테라/test.rsm": "model"},
                "textures": {"t": str(self.tex)}, "files": {"gnd": "unused", "rsw": "map.rsw", "gat": "unused"}}))
            for views in (1, 8):
                out = root / str(views)
                with patch.object(sys, "argv", ["ro_decor", str(manifest), "--out", str(out), "--views", str(views), "--ppu", "40"]), \
                     patch.object(ro_decor, "parse_rsm", return_value=model), \
                     patch.object(ro_decor, "gnd_heights", return_value=(40, 40, np.zeros((40, 40)))), \
                     patch.object(ro_decor, "rsw_models", return_value=[("프론테라/test.rsm", (0, 0, 0), (0, 0, 0), (1, 1, 1))]), \
                     patch.object(ro_decor, "gnd_walls", return_value=[]), \
                     patch.object(ro_decor, "gat_blocked", return_value=None), \
                     contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                    self.assertEqual(ro_decor.main(), 0)
                blob = (out / "maps/synthetic.rdec").read_bytes()
                self.assertEqual(blob[:4], b"RDE3" if views == 1 else b"RDE4")
                self.assertEqual(struct.unpack_from("<HH", blob, 4), (1, 1))
                self.assertEqual(len(list((out / "decor/synthetic").glob("*.png"))), views)
                off = 8 if views == 1 else 10
                if views == 8: self.assertEqual(struct.unpack_from("<H", blob, 8)[0], 8)
                for v in range(views):
                    w, h, ax, ay, *_ = struct.unpack_from("<7H", blob, off + v * 14)
                    self.assertLessEqual(max(w, h), 2048 if views == 1 else 1024)
                    self.assertTrue(0 <= ax <= w and 0 <= ay <= h)
                self.assertEqual(len(blob), off + views * 14 + 14)


def gnd_bytes(heights, front):
    """A 1-wide, 3-deep GND (rows south -> north) with one texture and one tile; front[y] puts that tile on the
    north edge of row y."""
    w, h = 1, len(heights)
    b = bytearray(b"GRGN" + bytes([1, 7]) + struct.pack("<IIf", w, h, 10.0))
    b += struct.pack("<II", 1, 80) + b"t".ljust(80, b"\0")
    b += struct.pack("<Iiii", 0, 8, 8, 1)                               # no lightmaps
    b += struct.pack("<I", 1) + struct.pack("<8f", 0, 1, 0, 1, 0, 0, 1, 1) + struct.pack("<Hh4B", 0, -1, 255, 255, 255, 255)
    for y in range(h):
        hh = heights[y]
        up = 0 if hh is not None else -1
        b += struct.pack("<4f", *([hh or 0.0] * 4)) + struct.pack("<3i", up, 0 if front[y] else -1, -1)
    return bytes(b)


class Walls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        d = Path(cls.tmp.name)
        Image.new("RGB", (4, 4), (120, 120, 120)).save(d / "t.png")
        cls.tex = staticmethod(lambda _n: d / "t.png")
        # floor (0) to the south, a rim 30 units up (RO y -30), void to the north; the wall tile sits on the
        # floor row's north edge
        cls.gnd = d / "w.gnd"
        cls.gnd.write_bytes(gnd_bytes([0.0, -30.0, None], [True, False, False]))

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_outer_wall_is_drawn_on_its_line(self):
        blocked = np.zeros((6, 2), bool)
        blocked[2:, :] = True                                           # rim and void are not walkable
        runs = ro_decor.gnd_walls(self.gnd, self.tex, blocked)
        self.assertEqual(len(runs), 1)
        e, n, _foot, tris = runs[0]
        self.assertEqual((e, n), (5.0, 10.0))                           # centre of the cell, on the row-1 line
        up = np.vstack([t[0] for t in tris])[:, 2]
        self.assertAlmostEqual(up.max(), 30.0)

    def test_wall_over_walkable_floor_is_skipped(self):
        # the same rise with a walkable cell behind it is a wall between two rooms: drawing it would bury that room
        blocked = np.zeros((6, 2), bool)
        blocked[2:4, :] = True
        self.assertEqual(ro_decor.gnd_walls(self.gnd, self.tex, blocked), [])


def _engine_rgb565(arr: np.ndarray) -> np.ndarray:
    """Mirror of engine/render.c surf_from_rgba() (KEY = 0xF81F)."""
    r = (arr[..., 0].astype(np.uint16) >> 3) << 11
    g = (arr[..., 1].astype(np.uint16) >> 2) << 5
    b = (arr[..., 2].astype(np.uint16) >> 3)
    px = r | g | b
    opaque = arr[..., 3] >= 128
    px = np.where(opaque & (px == 0xF81F), np.uint16(0xF81E), px)
    return np.where(opaque, px, np.uint16(0xF81F))


class DecorStorage(unittest.TestCase):
    def test_rgb565_exact_saves_space_and_preserves_engine_pixels(self):
        rng = np.random.default_rng(42)
        arr = rng.integers(0, 256, size=(96, 96, 4), dtype=np.uint8)
        arr[:32, :, 3] = 0          # transparent sky
        arr[32:40, :, 3] = 127      # below engine alpha threshold -> transparent
        arr[40:, :, 3] = 255        # opaque billboard body
        arr[50, 50] = [255, 0, 255, 255]  # opaque magenta edge case
        im = Image.fromarray(arr, "RGBA")
        with tempfile.TemporaryDirectory() as tmp:
            p_raw = Path(tmp) / "raw.png"
            p_opt = Path(tmp) / "opt.png"
            im.save(p_raw)
            written = ro_decor.save_decor_png(im, p_opt, rgb565_exact=True)
            self.assertEqual(written, p_opt.stat().st_size)
            self.assertLess(written, p_raw.stat().st_size)
            rt = np.array(Image.open(p_opt).convert("RGBA"))
            self.assertEqual(rt.shape, arr.shape)
            np.testing.assert_array_equal(_engine_rgb565(arr), _engine_rgb565(rt))

    def test_lossless_rgba_mode_is_bit_exact_for_palette_and_opaque_rgb(self):
        with tempfile.TemporaryDirectory() as tmp:
            # 1) <=256-colour textured RGBA with transparency -> indexed P+tRNS, exact RGBA round-trip
            rng = np.random.default_rng(7)
            palette = np.array([[0, 0, 0, 0], [211, 137, 63, 255], [45, 99, 181, 200], [90, 170, 80, 255]], dtype=np.uint8)
            arr = palette[rng.integers(0, len(palette), size=(64, 64))]
            p1 = Path(tmp) / "pal.png"
            ro_decor.save_decor_png(Image.fromarray(arr, "RGBA"), p1, rgb565_exact=False)
            with Image.open(p1) as im_p:
                self.assertEqual(im_p.mode, "P")
                rt1 = np.array(im_p.convert("RGBA"))
            np.testing.assert_array_equal(arr, rt1)

            # 2) Fully opaque image -> exact RGBA round-trip
            arr2 = np.full((32, 32, 4), 255, dtype=np.uint8)
            arr2[:, :, 0] = np.arange(32, dtype=np.uint8)[None, :] * 8
            arr2[:, :, 1] = np.arange(32, dtype=np.uint8)[:, None] * 8
            p2 = Path(tmp) / "opaque.png"
            ro_decor.save_decor_png(Image.fromarray(arr2, "RGBA"), p2, rgb565_exact=False)
            with Image.open(p2) as im_o:
                rt2 = np.array(im_o.convert("RGBA"))
            np.testing.assert_array_equal(arr2, rt2)


if __name__ == "__main__":
    unittest.main(verbosity=1)
