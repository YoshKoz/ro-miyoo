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


if __name__ == "__main__": unittest.main()
