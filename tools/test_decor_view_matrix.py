import unittest
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from decor_view_matrix import validate


class Cases(unittest.TestCase):
    def valid(self):
        return [{"id": "door", "map": "prt_in", "x": 50, "y": 30, "radius": 20}]

    def test_valid(self):
        self.assertEqual(validate(self.valid())[0]["id"], "door")

    def test_reject_unsafe_and_duplicate(self):
        for field in ("id", "map"):
            for bad in ("../escape", "/absolute", "space name", ""):
                case = self.valid(); case[0][field] = bad
                with self.assertRaises(ValueError): validate(case)
        with self.assertRaises(ValueError): validate(self.valid() * 2)

    def test_reject_missing_or_bad_coordinates(self):
        for field in ("x", "y", "radius"):
            for bad in (-1, 9000, True, 1.5, "2", None):
                case = self.valid(); case[0][field] = bad
                with self.assertRaises(ValueError): validate(case)
        with self.assertRaises(ValueError): validate([])

    @unittest.skipUnless(os.environ.get("VIS033_CACHE_HELPER"), "run bash build.sh decor-check for real cache tests")
    def test_real_cache_rotation_eviction_and_missing_views(self):
        from PIL import Image
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / "maps").mkdir(); decor = root / "decor/cache"; decor.mkdir(parents=True)
            blob = bytearray(b"RDE4" + struct.pack("<HH", 6, 0))
            for t in range(6):
                n = 8 if t in (0, 4) else 1
                blob += struct.pack("<H", n)
                for yaw in range(n):
                    blob += struct.pack("<7H", 1024, 1024, 512, 1024, 0, 0, 0)
                    if t == 4 and yaw == 7: continue
                    size = (2, 2) if t == 5 else (1024, 1024)
                    Image.new("RGB", size, (24 + yaw * 24, 80, 100)).save(decor / (f"{t}-{yaw}.png" if n == 8 else f"{t}.png"))
            (root / "maps/cache.rdec").write_bytes(blob)
            p = subprocess.run([os.environ["VIS033_CACHE_HELPER"], str(root)], capture_output=True, text=True)
            print(p.stdout, end=""); print(p.stderr, end="")
            self.assertEqual(p.returncode, 0)
            self.assertIn("7.png missing or size mismatch", p.stderr)
            self.assertIn("5.png missing or size mismatch", p.stderr)


class TestSixteenYawCapture(unittest.TestCase):
    def test_real_capture_schedule_has_sixteen_distinct_yaws(self):
        """Mock the runner, not the camera count; no game assets or real visual PASS."""
        import contextlib
        import io
        import json
        from unittest.mock import patch
        from types import SimpleNamespace
        import sys
        import decor_view_matrix as matrix

        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            assets = root / "assets"
            (assets / "maps").mkdir(parents=True)
            (assets / "fonts").mkdir()
            (assets / "maps/prontera.rmap").write_bytes(b"map")
            (assets / "fonts/ro_font.ttf").write_bytes(b"font")
            host, helper = root / "host", root / "helper"
            host.write_bytes(b"host")
            helper.write_bytes(b"helper")
            cases = root / "cases.json"
            cases.write_text(json.dumps([{"id": "one", "map": "prontera",
                                         "x": 1, "y": 1, "radius": 1}]))
            out = root / "new-captures"
            observed = []

            def fake_run(argv, **kwargs):
                if "--shot" in argv:
                    yaw = argv[argv.index("--yaw") + 1]
                    observed.append(int(yaw))
                    Path(argv[argv.index("--shot") + 1]).write_bytes(b"ppm")
                else:
                    Path(argv[5]).write_bytes(b"save")
                return SimpleNamespace(returncode=0, stdout=b"", stderr=b"")

            argv = ["decor_view_matrix.py", "--host", str(host), "--helper", str(helper),
                    "--assets", str(assets), "--cases", str(cases), "--out", str(out)]
            with patch.object(sys, "argv", argv), patch.object(matrix.subprocess, "run", fake_run):
                with contextlib.redirect_stdout(io.StringIO()) as stdout:
                    matrix.main()
            self.assertEqual(observed, list(range(16)))
            self.assertEqual(json.loads(stdout.getvalue())["frames"], 16)
            rows = json.loads((out / "executions.json").read_text())
            self.assertEqual(len(rows), 17)  # 1 fixture + 16 captures
            self.assertTrue(all(x["exit"] == 0 for x in rows))
            self.assertEqual(len(list((out / "one").glob("*/frame.ppm"))), 16)


if __name__ == "__main__": unittest.main()
