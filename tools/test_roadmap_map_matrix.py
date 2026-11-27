#!/usr/bin/env python3
"""Unit tests for ROADMAP W2/W3/W4 evidence queue; needs no proprietary assets."""
import importlib.util
import tempfile
import unittest
from pathlib import Path

MODULE = Path(__file__).with_name("roadmap_map_matrix.py")
spec = importlib.util.spec_from_file_location("roadmap_map_matrix", MODULE)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

CAT = {"maps": {
    "prontera": {"status": "content", "region": "prontera",
                 "spawns": [[1261, 1]], "warps_out": [[1,2,"prt_in",3,4]]},
    "prt_fild08": {"status": "content", "region": "prontera",
                   "spawns": [[1002, 70], [1008, 20]], "warps_out": []},
    "unused": {"status": "listed", "spawns": [], "warps_out": []},
}}

class MapPlanTests(unittest.TestCase):
    def test_explicit_map_never_claims_pass(self):
        with tempfile.TemporaryDirectory() as td:
            out = mod.plan(CAT, Path(td), ["prontera"])
            self.assertEqual(out["map_count"], 1)
            self.assertEqual(out["camera_cells"], 16)
            self.assertEqual(out["monster_spawn_lines"], 1)
            self.assertTrue(all(c["host_render"] == "NOT_RUN"
                                and c["visual"] == "NOT_RUN"
                                and c["device"] == "NOT_RUN"
                                for c in out["maps"][0]["camera_steps"]))
            self.assertEqual(out["maps"][0]["ram_peak_device_mib"], None)
            self.assertEqual(out["maps"][0]["missing_required_files"],
                             [".rmap", ".rinfo"])

    def test_converted_only_and_all_catalog(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "maps"
            p.mkdir()
            (p / "prontera.rmap").write_bytes(b"RMAP")
            (p / "prontera.rinfo").write_bytes(b"RINF")
            out = mod.plan(CAT, Path(td), [])
            self.assertEqual(out["map_count"], 1)
            self.assertEqual(out["maps"][0]["missing_required_files"], [])
            self.assertEqual(out["maps"][0]["asset_load"], "NOT_RUN")
            out_all = mod.plan(CAT, Path(td), [], all_catalog=True)
            self.assertEqual(out_all["map_count"], 2)
            self.assertEqual(out_all["camera_cells"], 32)

    def test_reject_unknown_map(self):
        with tempfile.TemporaryDirectory() as td:
            with self.assertRaisesRegex(ValueError, "Unknown"):
                mod.plan(CAT, Path(td), ["not_real"])

    def test_all_16_steps_have_8_sprite_directions(self):
        with tempfile.TemporaryDirectory() as td:
            out = mod.plan(CAT, Path(td), ["prontera"])
            self.assertEqual([x["sprite_dir"] for x in out["maps"][0]["camera_steps"]],
                             [0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7])

if __name__ == "__main__":
    unittest.main()
