#!/usr/bin/env python3
"""Tests for tools/ro_regions.py and tools/ro_assets.sh --region profiles (#161)."""
from __future__ import annotations

import json
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ro_regions  # noqa: E402


class RegionProfilesTests(unittest.TestCase):
    def test_prontera_matches_ro_assets_default(self) -> None:
        res = subprocess.run(
            ["bash", str(ROOT / "tools" / "ro_assets.sh"), "--list-maps"],
            capture_output=True, text=True, check=True,
        )
        got = [line.strip() for line in res.stdout.splitlines() if line.strip()]
        self.assertEqual(tuple(got), ro_regions.REGIONS["prontera"])
        self.assertEqual(len(got), 25)

    def test_ro_assets_region_flag(self) -> None:
        res = subprocess.run(
            ["bash", str(ROOT / "tools" / "ro_assets.sh"), "--list-maps", "--region", "geffen"],
            capture_output=True, text=True, check=True,
        )
        got = [line.strip() for line in res.stdout.splitlines() if line.strip()]
        self.assertEqual(tuple(got), ro_regions.REGIONS["geffen"])
        self.assertIn("geffen", got)
        self.assertIn("gef_dun02", got)

        bad = subprocess.run(
            ["bash", str(ROOT / "tools" / "ro_assets.sh"), "--list-maps", "--region", "nonexistent"],
            capture_output=True, text=True,
        )
        self.assertNotEqual(bad.returncode, 0)

    def test_all_profiles_bidirectional_and_reachable_in_catalog(self) -> None:
        cat_path = ROOT / "catalog" / "world.json"
        if not cat_path.is_file():
            self.skipTest("catalog/world.json absent")
        cat = json.loads(cat_path.read_text(encoding="utf-8"))
        for name, mlist in ro_regions.REGIONS.items():
            self.assertEqual(len(mlist), len(set(mlist)), f"duplicate map in {name}")
            rep = ro_regions.verify_profile(cat, name)
            self.assertTrue(rep["ok"], f"region {name} failed: {rep}")
            self.assertEqual(rep["reachable"], len(mlist))
            self.assertEqual(rep["one_way"], [])
            # moc_fild20 is a known one-way trap and must never sneak into a static-warp profile
            self.assertNotIn("moc_fild20", mlist)

        # Midgard connects all 6 core Rune-Midgarts cities without one-way traps
        mid = set(ro_regions.REGIONS["midgard"])
        for city in ("prontera", "izlude", "geffen", "payon", "aldebaran", "alberta"):
            self.assertIn(city, mid)
        self.assertEqual(len(mid), 68)

        # Glast Heim, Juno, and full 213-map single-player World SCC all verify with 0 one-way traps
        self.assertIn("glast_01", ro_regions.REGIONS["glastheim"])
        self.assertIn("yuno", ro_regions.REGIONS["juno"])
        wrep = ro_regions.verify_profile(cat, "world")
        self.assertTrue(wrep["ok"], f"world profile failed: {wrep}")
        self.assertGreaterEqual(wrep["reachable"], 200)
        self.assertEqual(wrep["one_way"], [])
        world_set = set(ro_regions.resolve_region("world", cat))
        for city in ("prontera", "geffen", "payon", "aldebaran", "alberta", "glast_01", "yuno",
                     "einbroch", "lighthalzen", "hugel", "rachel"):
            self.assertIn(city, world_set)
        self.assertNotIn("moc_fild20", world_set)


class AllSinglePlayerMaps(unittest.TestCase):
    def test_selects_disconnected_content_without_changing_world_scc(self):
        from ro_regions import all_sp_maps, resolve_region

        catalog = {"maps": {
            "prontera": {"status": "content", "warps": []},
            "island": {"status": "content", "warps": []},
            "pvp_room": {"status": "content", "warps": []},
            "unlisted": {"status": "listed", "warps": []},
        }}
        self.assertEqual(all_sp_maps(catalog), ("prontera", "island"))
        self.assertEqual(resolve_region("world", catalog), ("prontera",))


if __name__ == "__main__":
    unittest.main()
