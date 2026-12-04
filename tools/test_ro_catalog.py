#!/usr/bin/env python3
"""Unit tests for the content catalogue and its acceptance gates.

Synthetic fixtures only: no converted assets, no SDL, no network. Run with
`python3 tools/test_ro_catalog.py`.
"""
from __future__ import annotations

import json
import struct
import tempfile
import unittest
from pathlib import Path

import ro_accept
import ro_catalog as rc


def rdb_items(path: Path, rows: list[tuple[int, str, int]]) -> None:
    b = bytearray(b"RITM" + struct.pack("<H", len(rows)))
    for iid, name, typ in rows:
        b += struct.pack("<H", iid) + name.encode().ljust(24, b"\0")
        b += bytes([typ]) + struct.pack("<HHHHIH", 0, 0, 0, 0, 0, 0)
    path.write_bytes(b)


def rdb_mobs(path: Path, rows: list[tuple[int, str, str, list[tuple[int, int]]]]) -> None:
    b = bytearray(b"RMOB" + struct.pack("<H", len(rows)))
    for mid, name, sprite, drops in rows:
        b += struct.pack("<H", mid) + name.encode().ljust(24, b"\0")
        b += sprite.encode().ljust(24, b"\0")
        b += struct.pack("<HI", 1, 50) + struct.pack("<HHHH", 7, 9, 2, 3)
        b += bytes([5, 5, 5, 5, 5, 5]) + struct.pack("<II", 10, 0)
        b += struct.pack("<HHHH", 160, 864, 576, 432)
        b += bytes([1, 1, 8, 1, 0, 0, 0]) + struct.pack("<I", 0x81)
        b += bytes([len(drops)])
        for _ in range(8):
            item, rate = drops.pop(0) if drops else (0, 0)
            b += struct.pack("<HH", item, rate)
    path.write_bytes(b)


def rmap(path: Path, w: int, h: int) -> None:
    path.write_bytes(b"RMAP" + struct.pack("<HH", w, h) + bytes([0]) * (w * h))


def rinfo(path: Path, spawns: list[tuple], warps: list[tuple], npcs: list[tuple]) -> None:
    b = bytearray(b"RINF" + "12.mp3".encode().ljust(16, b"\0"))
    b += struct.pack("<H", len(spawns))
    for mob, count, x, y, xs, ys in spawns:
        b += struct.pack("<HHHHHHII", mob, count, x, y, xs, ys, 5000, 5000)
    b += struct.pack("<H", len(warps))
    for x, y, xs, ys, dest, dx, dy in warps:
        b += struct.pack("<HHHH", x, y, xs, ys) + dest.encode().ljust(16, b"\0")
        b += struct.pack("<HH", dx, dy)
    b += struct.pack("<H", len(npcs))
    for x, y, name, sprite, shop in npcs:
        b += struct.pack("<HH", x, y) + bytes([0])
        b += name.encode().ljust(24, b"\0") + sprite.encode().ljust(24, b"\0")
        b += bytes([len(shop)])
        for item in shop:
            b += struct.pack("<H", item)
    path.write_bytes(b)


class CatalogueTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.conv = root / "data" / "conv"
        maps = self.conv / "maps"
        db = self.conv / "db"
        sprites = self.conv / "sprites"
        icons = self.conv / "icons"
        for d in (maps, db, sprites, icons):
            d.mkdir(parents=True)

        rdb_items(db / "items.rdb", [(501, "Red Potion", 1)])
        rdb_mobs(db / "mobs.rdb", [(1002, "Poring", "poring", [(501, 1000)])])
        for name in ("a", "b"):
            rmap(maps / f"{name}.rmap", 4, 4)
            (maps / f"{name}.rgnd").write_bytes(b"RGND")
            (maps / f"{name}_ground.png").write_bytes(b"PNG")
        npc = [(0, 0, "Tool Dealer", "1_m_01", [501])]
        rinfo(maps / "a.rinfo", [(1002, 1, 0, 0, 0, 0)], [(1, 1, 0, 0, "b", 2, 2)], npc)
        rinfo(maps / "b.rinfo", [], [(2, 2, 0, 0, "a", 1, 1)], [])
        for name in ("poring.png", "poring.rspr", "npc_1_m_01.png", "npc_1_m_01.rspr"):
            (sprites / name).write_bytes(b"x")
        (icons / "501.png").write_bytes(b"x")

        self.root = root
        self.cat = root / "catalog.json"
        self.doc = rc.build_catalog(self.conv, self.root, start_map="a")
        self.cat.write_text(json.dumps(self.doc), encoding="utf-8")

    def errors(self, doc=None) -> list[str]:
        errs, _warn = rc.validate(doc or self.doc, self.conv, self.root)
        return [m for _eid, m in errs]

    def test_bootstrap_and_validate(self) -> None:
        ids = {e["id"] for e in self.doc["entries"]}
        self.assertTrue({"map:a", "map:b", "warp:a:1x1", "warp:b:2x2", "spawn:a:0",
                         "npc:a:tool-dealer", "mob:1002", "item:501", "drop:1002:501"} <= ids)
        self.assertEqual(self.errors(), [])

    def test_dangling_dependency_fails(self) -> None:
        doc = json.loads(json.dumps(self.doc))
        doc["entries"] = [e for e in doc["entries"] if e["id"] != "item:501"]
        self.assertTrue(any("dangling dependency item:501" in m for m in self.errors(doc)))

    def test_warp_to_missing_map_fails(self) -> None:
        doc = json.loads(json.dumps(self.doc))
        for e in doc["entries"]:
            if e["id"] == "warp:a:1x1":
                e["attrs"]["dest"] = "nowhere"
        self.assertTrue(any("is not a converted map" in m for m in self.errors(doc)))

    def test_warp_landing_on_blocked_cell_fails(self) -> None:
        raw = bytearray((self.conv / "maps" / "b.rmap").read_bytes())
        raw[8 + 2 * 4 + 2] = 1  # cell (2,2) -> wall
        (self.conv / "maps" / "b.rmap").write_bytes(raw)
        self.assertTrue(any("is not walkable" in m for m in self.errors()))

    def test_no_route_back_fails(self) -> None:
        doc = json.loads(json.dumps(self.doc))
        doc["entries"] = [e for e in doc["entries"] if e["id"] != "warp:b:2x2"]
        self.assertTrue(any("no route back" in m for m in self.errors(doc)))

    def test_accept_groups_failure_on_right_map(self) -> None:
        doc = json.loads(json.dumps(self.doc))
        doc["entries"] = [e for e in doc["entries"] if e["id"] != "warp:b:2x2"]
        res = ro_accept.accept(doc, self.conv, self.root)
        verdicts = {r["map"]: r["verdict"] for r in res["rows"]}
        self.assertEqual(verdicts, {"a": "PASS", "b": "FAIL"})

    def test_drift_detects_stale_catalogue(self) -> None:
        doc = json.loads(json.dumps(self.doc))
        doc["entries"][0]["name"] = "changed by hand"
        self.assertNotEqual(json.dumps(doc, sort_keys=True),
                            json.dumps(rc.build_catalog(self.conv, self.root, start_map="a"), sort_keys=True))

    def test_provisional_source_is_a_warning_not_an_error(self) -> None:
        errs, warns = rc.validate(self.doc, self.conv, self.root)
        self.assertEqual(errs, [])
        self.assertTrue(any("provisional" in m for _eid, m in warns))


if __name__ == "__main__":
    unittest.main()
