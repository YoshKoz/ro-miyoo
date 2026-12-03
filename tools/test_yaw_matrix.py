#!/usr/bin/env python3
"""Unit tests for tools/ro_yaw_matrix.py.

The last test drives a fake ro_host through the real subprocess path, so the flags this tool passes
are pinned to the flags engine/main.c parses: a changed contract fails here, not on a real run.
"""
import contextlib
import io
import json
import os
import stat
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ro_yaw_matrix as ym

FAKE_HOST = r'''#!/usr/bin/env python3
"""Stand-in for build/ro_host: refuses to run unless the matrix passes the real flag set."""
import sys
from pathlib import Path

argv = sys.argv
def arg(name):
    return argv[argv.index(name) + 1] if name in argv else None

for required in ("--map", "--assets", "--save-path", "--new", "--no-perf", "--yaw",
                 "--perf-ms", "--run-ms", "--shot"):
    if arg(required) is None:
        print("fake host: missing %s" % required, file=sys.stderr)
        sys.exit(3)
perf_ms, run_ms = int(arg("--perf-ms")), int(arg("--run-ms"))
if run_ms <= perf_ms:
    print("fake host: run-ms must exceed perf-ms", file=sys.stderr)
    sys.exit(4)

yaw = int(arg("--yaw"))
map_name = Path(arg("--map")).stem
print("map %s 20x20, 3 monsters, 1 warps, bgm -" % map_name)
print("perf t=0s fps=900.0 worst_frame=3ms VmRSS=24000 kB VmHWM=%d kB MemAvailable=900000 kB mons=3 map=%s yaw=%d"
      % (25000 + yaw, map_name, yaw))
print("prof t=0s ms/frame: tick=0.05 draw=%0.2f (clear=0.05 ground=0.40 shadow=0.05 sprite=0.30 hud=0.10 text=0.05) "
      "copy=0.10 present=0.05 | busy_max=2.0ms busy>16.7ms=0/12 ticks/frame=0.05 text_renders=1 "
      "cells/frame=420 sprites/frame=24.0 ground_submits/frame=1.0" % (1.0 + 0.01 * yaw))

shot = Path(arg("--shot"))
buf = bytearray(b"P6\n640 480\n255\n")
for y in range(480):
    for x in range(640):
        buf += bytes((((x + yaw * 8) * 3) & 254, (y * 5) & 255, ((x + y) * 2) & 254))
shot.write_bytes(buf)
print("shot %s: ok" % shot)
print("exit: 0 s, avg fps=900.0, peak VmHWM=%d kB" % (25000 + yaw))
'''


def write_fake_host(path: Path) -> Path:
    path.write_text(FAKE_HOST, encoding="utf-8")
    path.chmod(path.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    return path


def make_ppm(path: Path, *, width=640, height=480, yaw=0) -> Path:
    buf = bytearray(b"P6\n%d %d\n255\n" % (width, height))
    for y in range(height):
        for x in range(width):
            buf += bytes((((x + yaw * 8) * 3) & 254, (y * 5) & 255, ((x + y) * 2) & 254))
    path.write_bytes(buf)
    return path


class TestFrameChecks(unittest.TestCase):
    def test_inspect_ppm_detects_valid_and_key_leak(self):
        with tempfile.TemporaryDirectory() as td:
            p = make_ppm(Path(td) / "ok.ppm")
            res = ym.inspect_ppm(p)
            self.assertTrue(res["visual_ok"])
            self.assertEqual(res["key_leaks_sampled"], 0)
            self.assertGreaterEqual(res["quantized_colors"], 64)

            buf = bytearray(p.read_bytes())
            hdr = len(b"P6\n640 480\n255\n")
            buf[hdr:hdr + 3] = bytes((255, 0, 255))
            p.write_bytes(buf)
            bad = ym.inspect_ppm(p)
            self.assertFalse(bad["visual_ok"])
            self.assertGreater(bad["key_leaks_sampled"], 0)

    def test_frame_hash_is_byte_identical_for_equal_frames(self):
        """The per-cell hash identifies the exact pixels; a one-pixel change must move it."""
        with tempfile.TemporaryDirectory() as td:
            a = make_ppm(Path(td) / "a.ppm")
            b = make_ppm(Path(td) / "b.ppm")
            self.assertEqual(ym.inspect_ppm(a)["sha256"], ym.inspect_ppm(b)["sha256"])

            buf = bytearray(a.read_bytes())
            hdr = len(b"P6\n640 480\n255\n")
            buf[hdr + 1] = (buf[hdr + 1] + 7) & 255
            a.write_bytes(buf)
            self.assertNotEqual(ym.inspect_ppm(a)["sha256"], ym.inspect_ppm(b)["sha256"])

    def test_truncated_and_headerless_frames_raise(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "bad.ppm"
            p.write_bytes(b"P6\n640 480\n255\n" + b"\0\0")
            with self.assertRaises(ValueError):
                ym.inspect_ppm(p)
            p.write_bytes(b"not a ppm")
            with self.assertRaises(ValueError):
                ym.inspect_ppm(p)


class TestCellLog(unittest.TestCase):
    LOG = """\
perf t=0s fps=1200.0 worst_frame=18ms VmRSS=26000 kB VmHWM=27500 kB MemAvailable=88000 kB mons=0 map=prontera yaw=3
prof t=0s ms/frame: tick=0.05 draw=1.80 (clear=0.05 ground=0.90 shadow=0.05 sprite=0.60 hud=0.10 text=0.10) copy=0.10 present=0.05 | busy_max=9.5ms busy>16.7ms=0/110 ticks/frame=0.05 text_renders=2 cells/frame=420 sprites/frame=24.0 ground_submits/frame=1.0
perf t=0s fps=2400.0 worst_frame=4ms VmRSS=26100 kB VmHWM=27800 kB MemAvailable=88000 kB mons=0 map=prontera yaw=3
prof t=0s ms/frame: tick=0.02 draw=0.42 (clear=0.02 ground=0.18 shadow=0.02 sprite=0.15 hud=0.03 text=0.02) copy=0.05 present=0.02 | busy_max=1.1ms busy>16.7ms=0/220 ticks/frame=0.03 text_renders=0 cells/frame=420 sprites/frame=24.0 ground_submits/frame=1.0
shot /tmp/frame.ppm: ok
exit: 0 s, avg fps=1800.0, peak VmHWM=27800 kB
"""

    def test_prefers_steady_state_window_and_flags_bad_diag(self):
        d = ym.parse_cell_log(self.LOG)
        self.assertTrue(d["shot_ok"])
        self.assertEqual(d["bad_diagnostics"], [])
        self.assertEqual(d["peak_VmHWM_kB"], 27800)
        self.assertAlmostEqual(d["prof"]["draw_ms"], 0.42)
        self.assertIsNone(d["mapload_ms"])   # absent on a build without the telemetry line
        self.assertEqual(len(ym.parse_cell_log(self.LOG + "no ground mesh for prontera.rmap\n")["bad_diagnostics"]), 1)

    def test_mapload_line_is_used_when_present(self):
        d = ym.parse_cell_log("mapload kind=initial map=prontera total_ms=28.4\n" + self.LOG)
        self.assertAlmostEqual(d["mapload_ms"], 28.4)


class TestSummary(unittest.TestCase):
    @staticmethod
    def cells(maps=6, yaws=4, mapload=None):
        out = []
        for mi in range(maps):
            for yaw in range(yaws):
                out.append({
                    "map": f"map_{mi}", "yaw": yaw, "ok": True, "exit_code": 0,
                    "draw_ms": 0.2 * (mi + 1) + 0.01 * yaw,
                    "tick_ms": 0.02, "ground_ms": 0.1 * (mi + 1), "shadow_ms": 0.01,
                    "sprite_ms": 0.08 * (mi + 1), "hud_ms": 0.01, "text_ms": 0.0,
                    "busy_max_ms": 1.0, "frames": 200, "cells_per_frame": 400.0,
                    "sprites_per_frame": 10.0 * (mi + 1),
                    "peak_VmRSS_kB": 20000 + mi * 1000, "peak_VmHWM_kB": 21000 + mi * 1500,
                    "mapload_ms": mapload, "mons": mi * 5,
                    "frame_sha256": f"hash_{mi}_{yaw}", "non_black_pct": 85.0,
                    "quantized_colors": 120, "key_leaks_sampled": 0, "bad_diagnostics": [],
                })
        return out

    def test_ranks_top5(self):
        s = ym.summarize_matrix(self.cells(), yaws_expected=4)
        self.assertTrue(s["totals"]["all_passed"])
        self.assertEqual(len(s["top5_by_draw_ms"]), 5)
        self.assertEqual(s["top5_by_draw_ms"][0]["map"], "map_5")
        self.assertEqual(s["top5_by_peak_rss"][0]["map"], "map_5")

    def test_missing_mapload_is_not_run_not_zero(self):
        s = ym.summarize_matrix(self.cells(), yaws_expected=4)
        self.assertEqual(s["claims"]["map_load_timing"], "NOT_RUN")
        self.assertIsNone(s["maps"][0]["median_mapload_ms"])
        with_load = ym.summarize_matrix(self.cells(mapload=20.0), yaws_expected=4)
        self.assertEqual(with_load["claims"]["map_load_timing"], "PASS")
        self.assertEqual(with_load["maps"][0]["median_mapload_ms"], 20.0)

    def test_visual_and_device_claims_stay_not_run(self):
        s = ym.summarize_matrix(self.cells(), yaws_expected=4)
        self.assertEqual(s["claims"]["pixel_and_art_review"], "NOT_RUN")
        self.assertEqual(s["claims"]["miyoo_physical_hardware"], "NOT_RUN")

    def test_a_map_short_of_the_yaw_count_fails_even_if_every_cell_passed(self):
        s = ym.summarize_matrix(self.cells(yaws=4), yaws_expected=16)
        self.assertFalse(s["totals"]["all_passed"])


class TestNotRun(unittest.TestCase):
    def run_main(self, argv):
        err = io.StringIO()
        with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
            rc = ym.main(argv)
        return rc, err.getvalue()

    def test_missing_binary_assets_and_maps_are_not_run(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            assets = root / "assets"
            (assets / "maps").mkdir(parents=True)
            rc, err = self.run_main(["--bin", str(root / "no_host"), "--assets", str(assets)])
            self.assertEqual(rc, 77)
            self.assertIn("NOT RUN", err)

            host = write_fake_host(root / "host")
            rc, err = self.run_main(["--bin", str(host), "--assets", str(root / "absent")])
            self.assertEqual(rc, 77)
            self.assertIn("missing", err)

            rc, err = self.run_main(["--bin", str(host), "--assets", str(assets)])
            self.assertEqual(rc, 77)
            self.assertIn("no .rmap", err)

    def test_a_map_name_outside_the_set_is_not_run(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            assets = root / "assets"
            (assets / "maps").mkdir(parents=True)
            (assets / "maps" / "present.rmap").write_bytes(b"RMAP")
            host = write_fake_host(root / "host")
            rc, err = self.run_main(["--bin", str(host), "--assets", str(assets), "--maps", "absent"])
            self.assertEqual(rc, 77)
            self.assertIn("not in the set", err)

    def test_run_ms_must_exceed_perf_ms(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            assets = root / "assets"
            (assets / "maps").mkdir(parents=True)
            (assets / "maps" / "present.rmap").write_bytes(b"RMAP")
            host = write_fake_host(root / "host")
            rc, err = self.run_main(["--bin", str(host), "--assets", str(assets), "--run-ms", "90", "--perf-ms", "90"])
            self.assertEqual(rc, 77)
            self.assertIn("--run-ms must exceed --perf-ms", err)


class TestEndToEndCell(unittest.TestCase):
    def test_one_map_yields_four_distinct_cells(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            assets = root / "assets"
            (assets / "maps").mkdir(parents=True)
            (assets / "fonts").mkdir()
            (assets / "fonts" / "ro_font.ttf").write_bytes(b"font")
            (assets / "maps" / "prontera.rmap").write_bytes(b"RMAP")
            host = write_fake_host(root / "host")
            out_json = root / "report.json"
            rc = ym.main(["--bin", str(host), "--assets", str(assets), "--yaws", "4",
                          "--perf-ms", "60", "--run-ms", "150", "--json", str(out_json)])
            self.assertEqual(rc, 0)
            report = json.loads(out_json.read_text())
            self.assertEqual(report["totals"]["maps"], 1)
            self.assertEqual(report["totals"]["passed_runs"], 4)
            self.assertEqual(report["totals"]["unique_frames"], 4)   # every camera step renders differently
            self.assertEqual(report["maps"][0]["unique_yaw_frames"], 4)
            self.assertAlmostEqual(report["maps"][0]["max_draw_ms"], 1.03)
            self.assertTrue(report["cells"][0]["frames"] >= 1)


if __name__ == "__main__":
    unittest.main()
