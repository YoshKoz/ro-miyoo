#!/usr/bin/env python3
"""Synthetic tests for the read-only local music audit."""
import json
from pathlib import Path
import tempfile
import unittest

import bgm_coverage


class CoverageTest(unittest.TestCase):
    def test_audit_reports_missing_ambiguous_and_shared_tracks(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            catalog = root / "world.json"
            table = root / "mp3nametable.txt"
            tracks = root / "BGM"
            tracks.mkdir()
            names = ("harbor", "harbor-in", "hill", "field", "grove", "pvp_room")
            catalog.write_text(json.dumps({"maps": {name: {"status": "content"} for name in names}}))
            table.write_text("// sample\nharbor.rsw#bgm/A.mp3#+\nharbor-in.rsw#BGM\\A.MP3#\n"
                             "hill.rsw#bgm/B.mp3#\nfield.rsw#bgm/C.mp3#\nfield.rsw#bgm/D.mp3#\n")
            for name in ("A.MP3", "C.mp3", "duplicate.mp3"):
                (tracks / name).touch()

            report = bgm_coverage.audit(catalog, table, tracks)
            self.assertEqual(report["counts"]["maps"], 5)
            self.assertEqual(report["counts"]["covered_maps"], 2)
            self.assertEqual(report["by_track"]["a.mp3"]["maps"], ["harbor", "harbor-in"])
            self.assertEqual(report["maps_without_mapping"], ["grove"])
            self.assertEqual(report["maps_with_ambiguous_mapping"], ["field"])
            self.assertEqual(report["missing_tracks"], ["b.mp3", "d.mp3"])

    def test_rejects_malformed_row_with_location(self):
        with self.assertRaisesRegex(ValueError, "music.txt:2: invalid"):
            bgm_coverage.client_table("music.txt", b"// comment\nharbor.rsw#missing\n")


if __name__ == "__main__":
    unittest.main()
