import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from tools import mapcheck


import mapcheck

class TestMapcheck(unittest.TestCase):
    def test_check_conv_no_spawns(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    "empty_map": {
                        "spawns": [],
                        "warps_out": [],
                        "shops": [],
                    }
                },
            }
            (maps_dir / "empty_map.rinfo").write_bytes(b"")
            orig_read = mapcheck.read_rinfo
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read

            self.assertEqual(errors, [])
            self.assertEqual(len(rows), 1)
            self.assertEqual(rows[0]["mobs_missing"], [])

    def test_check_conv_renewal_layout(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    "renewal_test_map": {
                        "spawns": [],
                        "warps_out": [[10, 10, 'missing_dest', 20, 20]],
                        "shops": [],
                    }
                },
            }
            (maps_dir / "renewal_test_map.rinfo").write_bytes(b"")
            orig_read = mapcheck.read_rinfo
            orig_renewal_layout = mapcheck.RENEWAL_LAYOUT
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                mapcheck.RENEWAL_LAYOUT.add("renewal_test_map")
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read
                mapcheck.RENEWAL_LAYOUT = orig_renewal_layout

            self.assertEqual(errors, [])
            self.assertEqual(len(rows), 1)
            self.assertEqual(rows[0]['warps_dropped'], {})
            self.assertEqual(rows[0]['warps_layout'], {'missing_dest': 1})

    def test_check_conv_missing_rinfo_omitted(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    "unconverted_map": {
                        "spawns": [],
                        "warps_out": [],
                        "shops": [],
                    }
                },
            }
            orig_read = mapcheck.read_rinfo
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read

            self.assertEqual(rows, [])
            self.assertEqual(errors, [])

    def test_check_conv_unlisted_rinfo_adds_error(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    # "extra_map": {
                    #     "spawns": [],
                    #     "warps_out": [],
                    #     "shops": [],
                    # }
                },
            }
            (maps_dir / "extra_map.rinfo").write_text("")
            orig_read = mapcheck.read_rinfo
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read

            self.assertTrue(any('extra_map' in e for e in errors))
            self.assertEqual(rows, [])

    def test_check_conv_unknown_mob_in_mobs_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    "unknown_mob_map": {
                        "spawns": [[9999, 1]],
                        "warps_out": [],
                        "shops": [],
                    }
                },
            }
            (maps_dir / "unknown_mob_map.rinfo").write_bytes(b"")
            orig_read = mapcheck.read_rinfo
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read

            self.assertEqual(errors, [])
            self.assertEqual(len(rows), 1)
            self.assertIn(9999, rows[0]['mobs_missing'])

    def test_check_conv_warps_dropped_when_dest_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            conv_dir = Path(tmp)
            maps_dir = conv_dir / "maps"
            maps_dir.mkdir(parents=True, exist_ok=True)
            cat = {
                "reference": {"rathena_commit": "abc1234", "grf_sha256": "deadbeef"},
                "totals": {"maps_content": 1},
                "maps": {
                    "wmap": {
                        "spawns": [],
                        "warps_out": [[1, 1, 'nowhere', 2, 2]],
                        "shops": [],
                    }
                },
            }
            (maps_dir / "wmap.rinfo").write_bytes(b"")
            orig_read = mapcheck.read_rinfo
            try:
                mapcheck.read_rinfo = lambda p: {"warps": [], "spawns": [], "shops": 0}
                rows, errors = mapcheck.check_conv(cat, conv_dir)
            finally:
                mapcheck.read_rinfo = orig_read

            self.assertEqual(errors, [])
            self.assertEqual(len(rows), 1)
            self.assertEqual(rows[0]['warps_dropped'], {'nowhere': 1})

if __name__ == "__main__":
    unittest.main()
