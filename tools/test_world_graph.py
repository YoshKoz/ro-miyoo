#!/usr/bin/env python3
"""Unit and regression tests for tools/world_graph.py (#161)."""
from __future__ import annotations

import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
REPO_ROOT = TOOLS_DIR.parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import world_graph as wg  # noqa: E402


def make_catalog(entries: dict) -> dict:
    maps = {}
    for name, cfg in entries.items():
        maps[name] = {
            "section": "Test",
            "region": cfg.get("region", "test"),
            "status": cfg.get("status", "content"),
            "warps_out": cfg.get("warps_out", []),
            "warps_in": 0,
            "spawns": cfg.get("spawns", []),
            "shops": cfg.get("shops", []),
            "npcs": cfg.get("npcs", {}),
            "quests": 0,
        }
    return {"schema": 1, "maps": maps}


def write_rmap(path: Path, w: int, h: int, blocked: set[tuple[int, int]] = frozenset()) -> None:
    cells = bytearray(w * h)
    for x, y in blocked:
        cells[y * w + x] = 1  # WALL
    path.write_bytes(b"RMAP" + struct.pack("<HH", w, h) + bytes(cells))


def write_rinfo(path: Path, warps: list[tuple[int, int, int, int, str, int, int]]) -> None:
    blob = bytearray(b"RINF" + b"\0" * 16 + struct.pack("<H", 0))
    blob += struct.pack("<H", len(warps))
    for x, y, xs, ys, dest, dx, dy in warps:
        d = dest.encode("ascii")[:15]
        d = d + b"\0" * (16 - len(d))
        blob += struct.pack("<4H", x, y, xs, ys) + d + struct.pack("<HH", dx, dy)
    blob += struct.pack("<H", 0)
    path.write_bytes(bytes(blob))


class WorldGraphTests(unittest.TestCase):
    def test_synthetic_slice_ring_and_oneway_trap(self) -> None:
        cat = make_catalog({
            "town": {
                "region": "prontera",
                "warps_out": [[10, 10, "field_a", 2, 2]],
                "npcs": {"cities": 5},
            },
            "field_a": {
                "region": "prontera",
                "warps_out": [
                    [2, 2, "town", 10, 10],
                    [20, 20, "field_b", 1, 1],
                    [25, 25, "trap_map", 5, 5],
                ],
                "spawns": [[1002, 10]],
            },
            "field_b": {
                "region": "geffen",
                "warps_out": [[1, 1, "field_a", 20, 20]],
                "spawns": [[1002, 5], [1007, 8]],
            },
            "trap_map": {
                "region": "morocc",
                "warps_out": [],
                "spawns": [[1918, 20]],
            },
            "island": {
                "region": "island",
                "warps_out": [],
            },
        })

        rep = wg.analyze_catalog(cat, "town", ["town", "field_a"])
        self.assertEqual(rep["reachable_count"], 2)
        self.assertEqual(rep["unreachable"], [])
        self.assertEqual(rep["internal_warps"], 2)
        self.assertEqual(rep["external_warps"], 2)
        self.assertEqual(rep["one_way_edges"], [])
        self.assertFalse(wg.has_strict_failure(rep))

        ring = {r["map"]: r for r in rep["next_ring"]}
        self.assertEqual(set(ring.keys()), {"field_b", "trap_map"})
        self.assertTrue(ring["field_b"]["has_return"])
        self.assertEqual(ring["field_b"]["new_mobs_added"], 1)
        self.assertFalse(ring["trap_map"]["has_return"])
        self.assertEqual(ring["trap_map"]["warps_back"], 0)

        # Including trap_map inside the slice triggers a one-way edge failure.
        rep_trap = wg.analyze_catalog(cat, "town", ["town", "field_a", "trap_map"])
        self.assertEqual(len(rep_trap["one_way_edges"]), 1)
        self.assertEqual(rep_trap["one_way_edges"][0]["to"], "trap_map")
        self.assertTrue(wg.has_strict_failure(rep_trap))

        # Including disconnected island triggers unreachable failure.
        rep_island = wg.analyze_catalog(cat, "town", ["town", "field_a", "island"])
        self.assertEqual(rep_island["unreachable"], ["island"])
        self.assertTrue(wg.has_strict_failure(rep_island))

    def test_capacity_warning_on_mob_defs(self) -> None:
        spawns = [[1000 + i, 1] for i in range(wg.ENGINE_LIMITS["RO_MAX_MOB_DEFS"] + 1)]
        cat = make_catalog({"crowded": {"spawns": spawns}})
        rep = wg.analyze_catalog(cat, "crowded", ["crowded"])
        self.assertEqual(rep["capacity"]["unique_mobs"], wg.ENGINE_LIMITS["RO_MAX_MOB_DEFS"] + 1)
        self.assertTrue(any("RO_MAX_MOB_DEFS" in w for w in rep["capacity"]["warnings"]))

    def test_converted_maps_walkable_reach_and_return(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            d = Path(td)
            write_rmap(d / "town.rmap", 16, 16)
            write_rmap(d / "field.rmap", 16, 16)
            write_rinfo(d / "town.rinfo", [(8, 8, 1, 1, "field", 4, 4)])
            write_rinfo(d / "field.rinfo", [(4, 4, 1, 1, "town", 8, 8), (12, 12, 1, 1, "outside", 1, 1)])

            rep = wg.analyze_converted(d, "town")
            self.assertEqual(rep["reachable_count"], 2)
            self.assertEqual(rep["internal_warps"], 2)
            self.assertEqual(rep["external_warps"], 1)
            self.assertFalse(wg.has_strict_failure(rep))

            # Now remove return warp from field -> strict failure on return path.
            write_rinfo(d / "field.rinfo", [])
            rep_bad = wg.analyze_converted(d, "town")
            self.assertTrue(rep_bad["failures"]["return"])
            self.assertTrue(wg.has_strict_failure(rep_bad))

    def test_real_catalog_default_slice_and_full_world(self) -> None:
        cat_path = REPO_ROOT / "catalog" / "world.json"
        if not cat_path.is_file():
            self.skipTest("catalog/world.json absent")
        cat = json.loads(cat_path.read_text(encoding="utf-8"))
        default_maps = wg.default_slice_maps(REPO_ROOT)
        self.assertEqual(len(default_maps), 25)

        rep25 = wg.analyze_catalog(cat, "prontera", default_maps)
        self.assertEqual(rep25["reachable_count"], 25)
        self.assertEqual(rep25["unreachable"], [])
        self.assertEqual(rep25["one_way_edges"], [])
        self.assertEqual(rep25["device_runtime"], "NOT RUN")
        self.assertFalse(wg.has_strict_failure(rep25))
        ring = {r["map"]: r for r in rep25["next_ring"]}
        self.assertIn("moc_fild20", ring)
        self.assertFalse(ring["moc_fild20"]["has_return"])
        self.assertIn("gef_fild00", ring)
        self.assertTrue(ring["gef_fild00"]["has_return"])

        rep_full = wg.analyze_catalog(cat, "prontera")
        self.assertEqual(rep_full["scope_count"], 578)
        self.assertGreaterEqual(rep_full["reachable_count"], 300)
        self.assertEqual(rep_full["hub_paths"]["izlude"]["hops"], 2)
        self.assertEqual(rep_full["hub_paths"]["geffen"]["hops"], 5)


if __name__ == "__main__":
    unittest.main()
