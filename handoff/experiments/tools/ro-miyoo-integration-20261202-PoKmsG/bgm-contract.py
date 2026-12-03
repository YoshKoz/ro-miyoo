import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

TOOL = Path('/home/g14/projects/ro-miyoo-integration-20261202/tools/bgm_coverage.py')

class BgmContract(unittest.TestCase):
    def test_valid_gaps_duplicate_rows_and_ambiguous_names(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t)
            c, m, bgm = p / "world.json", p / "mp3nametable.txt", p / "BGM"
            c.write_text(json.dumps({"maps": {name: {"status": "content"} for name in
                ("stable", "conflict", "absent", "unmapped", "pvp_room", "caseclash")}}))
            m.write_bytes(b"// client format test\r\n"
                          b"stable.rsw#bgm\\\\01.mp3#\r\nSTABLE.RSW#BGM/01.MP3#\r\n"
                          b"conflict.rsw#BGM/01.mp3#\r\nconflict.rsw#BGM/02.mp3#\r\n"
                          b"absent.rsw#BGM/03.mp3#\r\npvp_room.rsw#BGM/04.mp3#\r\n"
                          b"caseclash.rsw#BGM/05.mp3#+\r\n")
            bgm.mkdir()
            for name in ("01.MP3", "02.mp3", "05.MP3", "05.mp3"):
                (bgm / name).touch()
            cmd = [sys.executable, str(TOOL), "--catalog", str(c), "--mp3table", str(m), "--bgm-dir", str(bgm)]
            result = subprocess.run(cmd, check=True, capture_output=True, text=True)
            out = json.loads(result.stdout)
            self.assertEqual(out["by_map"], {"absent": ["03.mp3"], "caseclash": ["05.mp3"],
                "conflict": ["01.mp3", "02.mp3"], "stable": ["01.mp3"], "unmapped": []})
            self.assertEqual(out["counts"], {"maps": 5, "covered_maps": 1, "unique_tracks": 4,
                "local_mp3s": 4, "maps_without_mapping": 1, "missing_tracks": 1, "ambiguous_maps": 2})
            self.assertEqual(out["missing_tracks"], ["03.mp3"])
            self.assertEqual(out["maps_with_ambiguous_mapping"], ["caseclash", "conflict"])
            self.assertEqual(out["by_track"]["01.mp3"], {"maps": ["conflict", "stable"], "local_files": ["01.MP3"]})
            self.assertEqual(subprocess.check_output(cmd, text=True), result.stdout)
            m.write_bytes(m.read_bytes() + b"bad row\n")
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("invalid map-to-MP3 row", result.stderr)
            self.assertEqual(result.stdout, "")
            m.unlink()
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("mp3nametable.txt", result.stderr)
            self.assertEqual(result.stdout, "")

if __name__ == "__main__":
    unittest.main(verbosity=2)
