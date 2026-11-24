#!/usr/bin/env python3
"""Unit tests for ro_world.py and mapcheck.py (pure stdlib, synthetic rAthena tree)."""

import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mapcheck
import ro_world

FILES = {
    "conf/maps_athena.conf": (
        "//------------------------- Normal Maps ---------------------------\n"
        "map: prontera\nmap: prt_fild08\nmap: izlude\n"
        "// --- Ep4.0 Turtle Island ---\n// -- dunno --\nmap: tur_dun01\nmap: empty_map\n"
    ),
    "npc/pre-re/scripts_main.conf": (
        "npc: npc/other/Global_Functions.txt\n"
        "import: npc/pre-re/scripts_warps.conf\n"
        "//npc: npc/re/warps/cities/izlude.txt\n"
        "npc: npc/pre-re/mobs/fields/prontera.txt\n"
        "npc: npc/quests/quests_prontera.txt\n"
        "npc: npc/merchants/shops.txt\n"
    ),
    "npc/pre-re/scripts_warps.conf": (
        "npc: npc/pre-re/warps/fields/prontera_fild.txt\n"
        "npc: npc/pre-re/warps/cities/prontera.txt\n"
        "npc: npc/missing.txt\n"
    ),
    "npc/other/Global_Functions.txt": "function\tscript\tF_Test\t{\n\treturn;\n}\n",
    # not in the chain: must never count
    "npc/re/warps/cities/izlude.txt": "izlude,1,1,0\twarp\tre_only\t1,1,prontera,5,5\n",
    "npc/pre-re/warps/fields/prontera_fild.txt": (
        "prt_fild08,371,212,0\twarp\tprt08izl\t1,1,izlude,35,78\n"
        "prt_fild08,170,378,0\twarp\tprt08prt\t2,2,prontera,156,26\n"
        "prt_fild08,233,16,0\twarp\tprt08moc\t1,1,moc_fild01,238,378\n"
    ),
    "npc/pre-re/warps/cities/prontera.txt": (
        "prontera,156,22,0\twarp\tprt2fild08\t2,2,prt_fild08,170,375\n"
        "prontera,10,10,0\twarp\t#empty\t\t1,1,izlude,3,3\t/*trailing comment*/\n"
    ),
    "npc/pre-re/mobs/fields/prontera.txt": (
        "prt_fild08,0,0\tmonster\tPoring\t1002,70,5000,0,0\n"
        "prt_fild08,0,0,0,0\tboss_monster\tBaphomet\t1039,1\n"
    ),
    "npc/quests/quests_prontera.txt": (
        'prontera,100,100,4\tscript\tQuest Guy\t86,{\n'
        '\tmes "a { brace in a string";\n'
        "\t// izlude,1,1,0\twarp\tnope\t1,1,prontera,1,1\n"
        "\tclose;\n}\n"
        "/*\nprontera,1,2,0\twarp\tdisabled\t1,1,izlude,1,1\n*/\n"
        "prontera,101,100,4\tduplicate(Quest Guy)\tQuest Guy#2\t86\n"
        "-\tscript\tFloating\t-1,{\n\tend;\n}\n"
        "tur_dun01,5,5,4\tscript\tTurtle\t86,{\n\tend;\n}\n"
    ),
    "npc/merchants/shops.txt": "prontera,73,134,3\tshop\tTool Dealer#prt\t83,501:-1,502:-1\n",
    "db/pre-re/mob_db.yml": "Body:\n  - Id: 1002\n    AegisName: PORING\n  - Id: 1039\n    AegisName: BAPHOMET\n",
    "db/pre-re/item_db_usable.yml": "Body:\n  - Id: 501\n  - Id: 502\n",
}


def make_tree(root: Path) -> None:
    for rel, text in FILES.items():
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8")


def rinfo(spawns, warps, shops) -> bytes:
    b = b"RINF" + b"\0" * 16 + struct.pack("<H", len(spawns))
    for mob, count in spawns:
        b += struct.pack("<HHHHHHII", mob, count, 0, 0, 0, 0, 0, 0)
    b += struct.pack("<H", len(warps))
    for dest in warps:
        b += struct.pack("<HHHH", 1, 1, 1, 1) + dest.encode().ljust(16, b"\0") + struct.pack("<HH", 1, 1)
    b += struct.pack("<H", len(shops))
    for items in shops:
        b += struct.pack("<HHB", 1, 1, 0) + b"n".ljust(24, b"\0") + b"s".ljust(24, b"\0")
        b += struct.pack("<B", len(items)) + struct.pack(f"<{len(items)}H", *items)
    return b


class WorldTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        make_tree(cls.root)
        cls.cat = ro_world.build(cls.root)
        cls.maps = cls.cat["maps"]

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_chain_only_loaded_files(self):
        files, missing = ro_world.load_chain(self.root, ro_world.SCRIPT_ROOT)
        self.assertNotIn("npc/re/warps/cities/izlude.txt", files)
        self.assertEqual(missing, ["npc/missing.txt"])
        self.assertIn("missing script file: npc/missing.txt", self.cat["errors"])

    def test_warps(self):
        fild = self.maps["prt_fild08"]
        self.assertEqual([w[2] for w in fild["warps_out"]], ["izlude", "prontera", "moc_fild01"])
        # empty field and trailing comment parse; disabled and in-body warps never count
        self.assertEqual(self.maps["prontera"]["warps_out"],
                         [[156, 22, "prt_fild08", 170, 375], [10, 10, "izlude", 3, 3]])
        self.assertEqual(self.maps["izlude"]["warps_in"], 2)
        self.assertEqual(self.cat["totals"]["warps"], 5)

    def test_spawns_npcs_shops(self):
        self.assertEqual(self.maps["prt_fild08"]["spawns"], [[1002, 70], [1039, 1]])
        p = self.maps["prontera"]
        self.assertEqual(p["npcs"], {"quests": 2, "shop": 1})   # the floating "-" script is on no map
        self.assertEqual(p["quests"], 2)
        self.assertEqual(p["shops"][0], {"name": "Tool Dealer", "type": "shop", "items": [501, 502]})
        self.assertEqual(self.cat["totals"]["npc_scripts"], 3)

    def test_status_section_region(self):
        self.assertEqual(self.maps["empty_map"]["status"], "listed")
        self.assertEqual(self.maps["tur_dun01"]["status"], "content")
        self.assertEqual(self.maps["tur_dun01"]["section"], "Ep4.0 Turtle Island")   # "-- dunno --" is no header
        self.assertEqual(self.maps["moc_fild01"]["status"], "unlisted")
        self.assertIn("map not in conf/maps_athena.conf: moc_fild01", self.cat["errors"])
        self.assertEqual(self.maps["prt_fild08"]["region"], "prontera")   # warps/fields beats mobs/fields
        self.assertEqual(self.cat["totals"]["maps_content"], 4)

    def test_unknown_ids(self):
        root = Path(self.tmp.name) / "bad"
        make_tree(root)
        (root / "db/pre-re/mob_db.yml").write_text("Body:\n  - Id: 1002\n")
        cat = ro_world.build(root)
        self.assertTrue(any(e.startswith("unknown mob 1039") for e in cat["errors"]))

    def test_dump_roundtrip(self):
        self.assertEqual(json.loads(ro_world.dump(self.cat)), json.loads(json.dumps(self.cat)))

    def test_mapcheck_slice(self):
        rows, errors = mapcheck.check_slice(self.cat, ["prontera", "prt_fild08", "izlude"])
        fild = next(r for r in rows if r["map"] == "prt_fild08")
        self.assertEqual(fild["warps"], [2, 3])
        self.assertEqual(fild["warps_dropped"], {"moc_fild01": 1})
        self.assertEqual(errors, [])

    def test_mapcheck_conv(self):
        conv = Path(self.tmp.name) / "conv"
        (conv / "maps").mkdir(parents=True)
        # ro_db.py kept only the prontera warp and dropped Baphomet
        (conv / "maps/prt_fild08.rinfo").write_bytes(rinfo([(1002, 70)], ["prontera"], []))
        (conv / "maps/prontera.rinfo").write_bytes(rinfo([], ["prt_fild08", "izlude"], [[501, 502]]))
        (conv / "maps/notacatalogmap.rinfo").write_bytes(rinfo([], [], []))
        rows, errors = mapcheck.check_conv(self.cat, conv)
        fild = next(r for r in rows if r["map"] == "prt_fild08")
        self.assertEqual(fild["warps_dropped"], {"izlude": 1, "moc_fild01": 1})
        self.assertEqual(fild["mobs_missing"], [1039])
        self.assertEqual(fild["spawns"], [1, 2])
        prt = next(r for r in rows if r["map"] == "prontera")
        self.assertEqual((prt["warps_dropped"], prt["shops"]), ({}, [1, 1]))
        self.assertEqual(errors, ["notacatalogmap: converted but not in the catalogue"])

    def test_mapcheck_bad_rinfo(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "x.rinfo"
            p.write_bytes(rinfo([], [], []) + b"\0")
            with self.assertRaises(ValueError):
                mapcheck.read_rinfo(p)


if __name__ == "__main__":
    unittest.main()
