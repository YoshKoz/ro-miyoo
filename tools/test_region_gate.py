#!/usr/bin/env python3
"""Region gate on synthetic .rmap/.rinfo files: each check must be able to fail."""
import contextlib
import io
import json
import struct
import tempfile
import unittest
from pathlib import Path

import region_gate


def rmap(path, rows):
    """rows: strings, '.' walkable, '#' blocked; row 0 = north, as the converter writes it."""
    cells = bytes(0 if c == "." else 1 for row in rows for c in row)
    path.write_bytes(b"RMAP" + struct.pack("<HH", len(rows[0]), len(rows)) + cells)


def rinfo(path, warps=(), spawns=0, npcs=()):
    b = b"RINF" + b"12.mp3".ljust(16, b"\0") + struct.pack("<H", spawns) + b"\0" * 20 * spawns
    b += struct.pack("<H", len(warps))
    for x, y, dest, dx, dy, *extent in warps:
        xs, ys = extent or (0, 0)
        b += region_gate.WARP.pack(x, y, xs, ys, dest.encode().ljust(16, b"\0"), dx, dy)
    b += struct.pack("<H", len(npcs))
    for shop_items in npcs:
        b += struct.pack("<HHB", 1, 1, 0) + b"npc".ljust(24, b"\0") + b"4_m_01".ljust(24, b"\0")
        b += struct.pack("<B", len(shop_items)) + b"".join(struct.pack("<H", i) for i in shop_items)
    path.write_bytes(b)


OPEN = ["....", "....", "...."]
# Two rooms split by a wall: a warp into the right room does not reach the left room's door.
ROOMS = ["..#..", "..#..", "..#.."]


class RegionGate(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def run_gate(self, start, maps, catalog=None):
        return region_gate.gate(self.dir, start, maps, catalog or self.dir / "absent.json")

    def town_and_field(self):
        rmap(self.dir / "town.rmap", OPEN)
        rmap(self.dir / "field.rmap", OPEN)
        rinfo(self.dir / "town.rinfo", [(3, 1, "field", 0, 1)], npcs=[(501, 502), ()])
        rinfo(self.dir / "field.rinfo", [(0, 0, "town", 2, 1), (3, 2, "geffen", 5, 5)], spawns=2)

    def test_two_way_region_passes_but_catalog_is_not_run(self):
        self.town_and_field()
        r = self.run_gate("town", ["town", "field"])
        self.assertEqual([c["verdict"] for n, c in r["checks"].items() if n != "catalog"], ["PASS"] * 4)
        self.assertEqual(r["checks"]["catalog"]["verdict"], "NOT RUN")
        self.assertEqual(r["verdict"], "NOT RUN")
        self.assertEqual(r["gaps"], ["field 3,2 -> geffen 5,5"])
        self.assertEqual(r["counts"]["town"], {"warps": 1, "spawns": 0, "npcs": 2, "shops": 1})

    def test_catalog_match_passes_and_mismatch_fails(self):
        self.town_and_field()
        cat = self.dir / "world.json"
        # the shape tools/ro_world.py writes: lists per item, npcs as kind -> count
        good = {"maps": {"town": {"warps_out": [[3, 1, "field", 0, 1]], "spawns": [], "npcs": {"script": 1, "shop": 1},
                                  "shops": [{}]},
                         "field": {"warps_out": [[0, 0, "town", 2, 1], [3, 2, "geffen", 5, 5], [1, 1, "geffen", 2, 2]],
                                   "spawns": [{}, {}], "npcs": {}, "shops": []}}}
        cat.write_text(json.dumps(good))
        r = self.run_gate("town", ["town", "field"], cat)
        self.assertEqual(r["verdict"], "PASS")
        # warps leaving the region and scripted NPCs are gaps, not failures
        self.assertEqual(r["gaps"], ["field 3,2 -> geffen 5,5", "town: 1 scripted NPCs not converted (#141)"])
        good["maps"]["field"]["warps_out"].append([2, 2, "town", 1, 1])
        cat.write_text(json.dumps(good))
        r = self.run_gate("town", ["town", "field"], cat)
        self.assertEqual(r["checks"]["catalog"]["failures"], ["field: warps 1 converted, 2 in catalog"])
        good["maps"]["field"]["warps_out"].pop()
        good["maps"]["field"]["spawns"].append({})
        cat.write_text(json.dumps(good))
        r = self.run_gate("town", ["town", "field"], cat)
        self.assertEqual(r["checks"]["catalog"]["failures"], ["field: spawns 2 converted, 3 in catalog"])

    def test_renewal_layout_records_warp_and_shop_count_diffs_as_gap(self):
        rmap(self.dir / "izlude.rmap", OPEN)
        rinfo(self.dir / "izlude.rinfo", [], npcs=[(501,)])
        cat = self.dir / "world.json"
        cat.write_text(json.dumps({"maps": {"izlude": {"warps_out": [[0, 0, "izlude", 1, 1]], "spawns": [],
                                                       "npcs": {"shop": 2}, "shops": [{}, {}]}}}))
        r = self.run_gate("izlude", ["izlude"], cat)
        self.assertEqual(r["verdict"], "PASS")
        self.assertTrue(any("izlude: renewal layout" in g and "1 shops" in g for g in r["gaps"]))

    def test_one_way_warp_fails_return(self):
        self.town_and_field()
        rinfo(self.dir / "field.rinfo", [])
        r = self.run_gate("town", ["town", "field"])
        self.assertEqual(r["checks"]["return"]["failures"], ["town 3,1 -> field 0,1: no way back"])

    def test_unreachable_map_fails(self):
        self.town_and_field()
        rmap(self.dir / "island.rmap", OPEN)
        rinfo(self.dir / "island.rinfo", [])
        r = self.run_gate("town", ["town", "field", "island"])
        self.assertEqual(r["checks"]["reach"]["failures"], ["island: not reachable from town"])

    def test_door_in_another_room_is_not_reachable(self):
        rmap(self.dir / "town.rmap", OPEN)
        rmap(self.dir / "inn.rmap", ROOMS)
        # Town door lands in the inn's right room; the only way out is in the left room.
        rinfo(self.dir / "town.rinfo", [(3, 1, "inn", 4, 1)])
        rinfo(self.dir / "inn.rinfo", [(0, 1, "town", 1, 1)])
        r = self.run_gate("town", ["town", "inn"])
        self.assertEqual(r["checks"]["return"]["failures"], ["town 3,1 -> inn 4,1: no way back"])

    def test_blocked_destination_and_dead_warp_area_fail(self):
        rmap(self.dir / "town.rmap", ["..#"])
        rmap(self.dir / "field.rmap", OPEN)
        rinfo(self.dir / "town.rinfo", [(2, 0, "field", 0, 0)])
        rinfo(self.dir / "field.rinfo", [(0, 0, "town", 2, 0)])
        r = self.run_gate("town", ["town", "field"])
        self.assertEqual(r["checks"]["warps"]["failures"],
                         ["town 2,0 -> field 0,0: no walkable cell in the warp area",
                          "field 0,0 -> town 2,0: destination cell blocked or off the map"])

    def test_missing_and_corrupt_files_fail(self):
        self.town_and_field()
        (self.dir / "field.rinfo").write_bytes((self.dir / "field.rinfo").read_bytes() + b"x")
        r = self.run_gate("town", ["town", "field", "gone"])
        self.assertEqual(r["checks"]["files"]["failures"],
                         ["field.rinfo: 1 trailing bytes", "gone: missing gone.rmap, gone.rinfo"])
        self.assertEqual(r["verdict"], "FAIL")

    def test_start_cell_must_be_walkable(self):
        self.town_and_field()
        rmap(self.dir / "town.rmap", ["#...", "....", "...."])
        r = self.run_gate("town:0,0", ["town", "field"])
        self.assertEqual(r["checks"]["reach"]["failures"], ["start cell town 0,0 is blocked or off the map"])

    def test_warp_area_clips_past_edge_and_accepts_walkable_perimeter(self):
        rmap(self.dir / "town.rmap", [".#", "##"])
        rmap(self.dir / "field.rmap", OPEN)
        rinfo(self.dir / "town.rinfo", [(1, 0, "field", 0, 0, 1, 1)])
        rinfo(self.dir / "field.rinfo", [(0, 0, "town", 0, 0)])
        r = self.run_gate("town:0,0", ["town", "field"])
        for check in ("files", "warps", "reach", "return"):
            self.assertEqual(r["checks"][check], {"verdict": "PASS", "failures": []})

    def test_implicit_start_uses_largest_area_instead_of_first(self):
        rmap(self.dir / "town.rmap", [".#..", "##.."])
        rmap(self.dir / "field.rmap", OPEN)
        rinfo(self.dir / "town.rinfo", [(3, 0, "field", 0, 0)])
        rinfo(self.dir / "field.rinfo", [(0, 0, "town", 3, 0)])
        self.assertEqual(self.run_gate("town", ["town", "field"])["checks"]["reach"]["verdict"], "PASS")
        self.assertEqual(self.run_gate("town:0,0", ["town", "field"])["checks"]["reach"]["failures"],
                         ["field: not reachable from town:0,0"])

    def test_declared_rmap_dimensions_must_match_cell_bytes(self):
        self.town_and_field()
        path = self.dir / "field.rmap"
        path.write_bytes(path.read_bytes()[:-1])
        r = self.run_gate("town", ["town", "field"])
        self.assertEqual(r["checks"]["files"]["failures"], ["field.rmap: 11 cells for 4x3"])
        self.assertEqual(r["verdict"], "FAIL")

    def test_truncated_shop_item_list_is_a_file_failure(self):
        rmap(self.dir / "town.rmap", OPEN)
        path = self.dir / "town.rinfo"
        rinfo(path, npcs=[(501, 502)])
        path.write_bytes(path.read_bytes()[:-1])
        r = self.run_gate("town", ["town"])
        self.assertEqual(r["checks"]["files"]["failures"], ["town.rinfo: truncated NPC record"])
        self.assertEqual(r["verdict"], "FAIL")

    def test_exit_codes(self):
        self.town_and_field()
        args = ["--maps-dir", str(self.dir), "--catalog", str(self.dir / "absent.json"), "--start", "town"]
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(region_gate.main(args + ["town", "field"]), region_gate.NOT_RUN)
            self.assertEqual(region_gate.main(args + ["town", "field", "gone"]), 1)
        self.assertIn("gap      field 3,2 -> geffen 5,5", out.getvalue())


if __name__ == "__main__":
    unittest.main()
