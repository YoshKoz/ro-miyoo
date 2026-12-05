# /// script
# requires-python = ">=3.11"
# dependencies = ["pyyaml>=6"]
# ///
"""PIPE-032: synthetic CLI/selection regressions. Run with the converter's PyYAML interpreter."""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import ro_db
from ro_mob_scan import DEFAULT_MAPS

ROOT = Path(__file__).resolve().parent.parent
FALLBACK = (1002, 1008, 1063, 1113)  # Poring, Pupa, Lunatic, Drops


class Pipeline(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.ra = self.root / "rathena"
        self.conv = self.root / "conv"
        self.maps = ["prontera", "prt_fild08"]
        (self.ra / "db/pre-re").mkdir(parents=True)
        (self.conv / "maps").mkdir(parents=True)
        for name in DEFAULT_MAPS:
            (self.conv / "maps" / (name + ".rmap")).write_bytes(b"RMAP" + struct.pack("<HH", 4, 4) + bytes(16))
        self.mp3 = self.root / "mp3.txt"
        self.mp3.write_text("")
        self.catalog(FALLBACK)
        for name in ["item_db_usable.yml", "item_db_etc.yml", "item_db_equip.yml"]:
            (self.ra / "db/pre-re" / name).write_text(json.dumps({"Body": []}))

    def catalog(self, ids):
        entries = [{"Id": n, "Name": "FixtureMob" + str(n), "AegisName": "FIXTURE_" + str(n)} for n in ids]
        (self.ra / "db/pre-re/mob_db.yml").write_text(json.dumps({"Body": entries}))

    def scripts(self, text):
        path = self.ra / "npc/pre-re/mobs/fixture.txt"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        return path

    def cli(self, *options):
        args = [sys.executable, *(["-O"] if sys.flags.optimize else []), str(ROOT / "tools/ro_db.py"),
                "--rathena", str(self.ra), "--mp3table", str(self.mp3), "--conv", str(self.conv), *options, *self.maps]
        result = subprocess.run(args, cwd=self.root, capture_output=True, text=True,
                                env={**os.environ, "PYTHONDONTWRITEBYTECODE": "1"})
        print("CLI", json.dumps(args), "exit", result.returncode, flush=True)
        return result

    def mob_count(self):
        data = (self.conv / "db/mobs.rdb").read_bytes()
        self.assertEqual(data[:4], b"RMOB")
        return struct.unpack_from("<H", data, 4)[0]

    def preserve_marker(self):
        path = self.conv / "db/mobs.rdb"
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(b"existing output must survive a refused conversion")
        return path, path.read_bytes()

    def test_four_mob_catalogue_without_scripts_has_no_invented_spawns(self):
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.mob_count(), 4)
        self.assertEqual((self.conv / "db/sprites.txt").read_text().splitlines(), ["fixture_" + str(n) for n in FALLBACK])
        self.assertIn("fallback", result.stderr.lower())
        for name in self.maps:
            self.assertEqual(struct.unpack_from("<H", (self.conv / "maps" / (name + ".rinfo")).read_bytes(), 20)[0], 0)

    def test_present_but_empty_npc_tree_is_refused_before_overwrite(self):
        (self.ra / "npc").mkdir()
        path, before = self.preserve_marker()
        result = self.cli()
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(path.read_bytes(), before)

    def test_scanner_parser_disagreement_is_refused_before_overwrite(self):
        # Accepted by the standalone scanner, unsupported by the converter's tab-only records.
        self.scripts("prontera,1,1 monster Fixture 1002,3\n")
        path, before = self.preserve_marker()
        result = self.cli()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("disagree", result.stderr)
        self.assertEqual(path.read_bytes(), before)
        self.assertFalse((self.conv / "maps/prontera.rinfo").exists())

    def test_unknown_selected_mob_is_not_hidden_by_fallback(self):
        self.scripts("prontera,1,1\tmonster\tFixture\t1999,2\n")
        result = self.cli()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("1999", result.stderr)
        self.assertNotIn("fallback", result.stderr.lower())

    def test_filtering_and_repeated_id_amounts(self):
        self.scripts("prontera,1,1\tmonster\tOne\t1002,2\nprontera,2,1\tmonster\tTwo\t1002,3\n"
                     "prt_fild08,1,1\tboss_monster\tThree\t1063,4\noutside,1,1\tmonster\tIgnore\t1999,5\n")
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.mob_count(), 2)
        self.assertEqual((self.conv / "db/sprites.txt").read_text().splitlines(), ["fixture_1002", "fixture_1063"])
        data = (self.conv / "maps/prontera.rinfo").read_bytes()
        self.assertEqual(struct.unpack_from("<H", data, 20)[0], 2)
        self.assertEqual(sum(struct.unpack_from("<H", data, 22 + n * 20 + 2)[0] for n in range(2)), 5)

    def warps(self, m):
        data = (self.conv / "maps" / (m + ".rinfo")).read_bytes()
        p = 20
        p += 2 + 20 * struct.unpack_from("<H", data, p)[0]
        n = struct.unpack_from("<H", data, p)[0]
        rows = []
        for i in range(n):
            x, y, xs, ys = struct.unpack_from("<4H", data, p + 2 + 28 * i)
            dest = data[p + 2 + 28 * i + 8:p + 2 + 28 * i + 24].rstrip(b"\0").decode()
            dx, dy = struct.unpack_from("<HH", data, p + 2 + 28 * i + 24)
            rows.append((x, y, dest, dx, dy))
        return rows

    def test_warps_outside_the_list_are_kept_with_their_rathena_row(self):
        path = self.ra / "npc/pre-re/warps/fixture.txt"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("prontera,1,2,0\twarp\tin\t1,1,prt_fild08,2,1\n"
                        "prontera,3,0,0\twarp\tout\t1,1,geffen,119,40\n")
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        # Both maps are 4x4: row = 3 - y. A warp to an unconverted map keeps y with bit 15 set.
        self.assertEqual(self.warps("prontera"), [(1, 1, "prt_fild08", 2, 2), (3, 3, "geffen", 119, 0x8000 | 40)])
        self.assertIn("not converted yet): 1", result.stdout)

    def test_existing_scripts_without_target_spawns_stay_empty(self):
        self.scripts("outside,1,1\tmonster\tIgnore\t1999,5\n")
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.mob_count(), 0)
        self.assertNotIn("fallback", result.stderr.lower())

    def test_quantity_disagreement_is_checked_even_when_id_matches(self):
        path = self.scripts("prontera,1,1\tmonster\tFixture\t1002,3\n")
        with self.assertRaisesRegex(SystemExit, "disagree"):
            ro_db.select_mob_ids([path], ["prontera"], {"prontera": [(1002, 2, 1, 2, 0, 0, 0, 0)]}, True)

    def test_binary_range_failure_preserves_existing_outputs(self):
        self.scripts("prontera,1,1\tmonster\tFixture\t1002,65536\n")
        path, before = self.preserve_marker()
        result = self.cli()
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(path.read_bytes(), before)

    def test_flat_script_layout_uses_real_selection_without_fallback(self):
        (self.ra / "spawns.txt").write_text("prontera,1,1\tmonster\tFixture\t1002,2\n")
        self.assertFalse((self.ra / "npc").exists())
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.mob_count(), 1)
        self.assertNotIn("fallback", result.stderr.lower())

    def test_whole_catalogue_selection_keeps_requested_order_and_excludes_pvp(self):
        path = self.scripts("prontera,1,1\tmonster\tA\t1002,1\n"
                            "island-in,1,1\tmonster\tB\t1003,1\n"
                            "pvp_room,1,1\tmonster\tC\t1004,1\n")
        catalogue = {"maps": {m: {"status": "content"} for m in ("prontera", "island-in", "pvp_room")}}
        self.assertEqual(ro_db.extend_mob_ids([1002, 1005], [path], catalogue), [1002, 1005, 1003])

    def test_fourteen_maps_have_deterministic_catalogue_and_amounts(self):
        self.maps = list(DEFAULT_MAPS[:14])
        self.catalog(range(2000, 2014))
        self.scripts("".join(f"{name},1,1\tmonster\tFixture\t{2000+i},{i+1}\n" for i, name in enumerate(self.maps)))
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.mob_count(), 14)
        self.assertEqual((self.conv / "db/sprites.txt").read_text().splitlines(), [f"fixture_{n}" for n in range(2000, 2014)])
        for i, name in enumerate(self.maps):
            data = (self.conv / "maps" / (name + ".rinfo")).read_bytes()
            self.assertEqual(struct.unpack_from("<H", data, 20)[0], 1)
            self.assertEqual(struct.unpack_from("<HH", data, 22), (2000+i, i+1))

    def test_renewal_layout_uses_re_shops_for_izlude(self):
        (self.ra / "src/map").mkdir(parents=True, exist_ok=True)
        (self.ra / "src/map/npc.hpp").write_text("enum e_job_types {\n\tJT_4_M_01 = 53,\n};\n")
        (self.ra / "db/pre-re/item_db_usable.yml").write_text(
            json.dumps({"Body": [{"Id": 512, "Name": "Apple", "AegisName": "Apple", "Type": "Healing", "Buy": 15}]})
        )
        (self.ra / "npc/pre-re").mkdir(parents=True, exist_ok=True)
        (self.ra / "npc/pre-re/scripts_main.conf").write_text("npc: npc/pre-re/merchants/shops.txt\n")
        (self.ra / "npc/pre-re/merchants").mkdir(parents=True, exist_ok=True)
        (self.ra / "npc/pre-re/merchants/shops.txt").write_text(
            "izlude,1,1,4\tshop\tOldFruit#iz\t53,512:-1\n"
            "prontera,2,2,4\tshop\tPrtShop\t53,512:-1\n"
        )
        (self.ra / "npc/re/warps/cities").mkdir(parents=True, exist_ok=True)
        (self.ra / "npc/re/warps/cities/izlude.txt").write_text("")
        (self.ra / "npc/re/merchants").mkdir(parents=True, exist_ok=True)
        (self.ra / "npc/re/merchants/shops.txt").write_text(
            "izlude,3,2,4\tshop\tNewFruit#iz\t53,512:-1\n"
            "prontera,0,0,4\tshop\tRePrtShop\t53,512:-1\n"
        )
        self.maps = ["prontera", "izlude"]
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        # Parse shops from izlude.rinfo and prontera.rinfo
        def read_shops(m):
            data = (self.conv / "maps" / (m + ".rinfo")).read_bytes()
            p = 20
            p += 2 + 20 * struct.unpack_from("<H", data, p)[0]
            p += 2 + 28 * struct.unpack_from("<H", data, p)[0]
            n = struct.unpack_from("<H", data, p)[0]
            p += 2
            out = []
            for _ in range(n):
                x, y = struct.unpack_from("<HH", data, p)
                name = data[p + 5:p + 29].split(b"\0")[0].decode()
                n_items = data[p + 53]
                out.append((x, y, name))
                p += 54 + 2 * n_items
            return out
        self.assertEqual(read_shops("izlude"), [(3, 1, "NewFruit")])
        self.assertEqual(read_shops("prontera"), [(2, 1, "PrtShop")])


    def test_rit2_full_equip_and_card_encoding(self):
        (self.ra / "db/pre-re/item_db_equip.yml").write_text(json.dumps({"Body": [
            {
                "Id": 1163, "AegisName": "Claymore", "Name": "Claymore", "Type": "Weapon",
                "SubType": "2hSword", "Buy": 74000, "Weight": 2500, "Attack": 180,
                "WeaponLevel": 3, "Slots": 0, "Refineable": True,
                "Jobs": {"Knight": True, "Crusader": True}, "Locations": {"Both_Hand": True},
            },
            {
                "Id": 5013, "AegisName": "Lord_Kaho_Horn", "Name": "Lord Kaho's Horn", "Type": "Armor",
                "Buy": 20, "Weight": 100, "Defense": 5, "View": 99,
                "Locations": {"Head_Top": True},
                "Script": "bonus bStr,5;\nbonus bLuk,20;\nbonus bMaxSP,40;\n",
            },
        ]}))
        (self.ra / "db/pre-re/item_db_etc.yml").write_text(json.dumps({"Body": [
            {
                "Id": 4005, "AegisName": "Santa_Poring_Card", "Name": "Santa Poring Card",
                "Type": "Card", "Buy": 20, "Weight": 10, "Locations": {"Right_Hand": True},
                "Script": "bonus2 bAddEle,Ele_Dark,20;\n",
            },
        ]}))
        result = self.cli("--full-items")
        self.assertEqual(result.returncode, 0, result.stderr)
        data = (self.conv / "db/items.rdb").read_bytes()
        self.assertEqual(data[:4], b"RIT2")
        n = struct.unpack_from("<H", data, 4)[0]
        self.assertEqual(n, 3)
        self.assertEqual(len(data), 6 + n * 84)
        recs = {}
        for i in range(n):
            rec = data[6 + i * 84 : 6 + (i + 1) * 84]
            iid = struct.unpack_from("<H", rec, 0)[0]
            recs[iid] = rec
        # Claymore: flags(equip|2h|refineable)=7, slot=1, wlv=3, wclass=3, atk=180, job_mask includes Knight(7)/LK(21)/Crus(13)/Pal(27)
        c = recs[1163]
        self.assertEqual(c[41], ro_db.IFLAG_EQUIP | ro_db.IFLAG_TWO_HANDED | ro_db.IFLAG_REFINEABLE)
        self.assertEqual((c[42], c[43], c[44]), (3, 3, 3))
        self.assertEqual(struct.unpack_from("<h", c, 47)[0], 180)
        jmask = struct.unpack_from("<Q", c, 61)[0]
        self.assertTrue((jmask & (1 << 7)) and (jmask & (1 << 21)) and not (jmask & (1 << 2)))
        # Lord Kaho's Horn: slot=4 (Head), def=5, view=99, +5 STR, +20 LUK, +40 MaxSP
        h = recs[5013]
        self.assertEqual(h[42], 6)
        self.assertEqual(struct.unpack_from("<hH", h, 47), (5, 99))
        self.assertEqual((struct.unpack_from("<b", h, 51)[0], struct.unpack_from("<b", h, 56)[0]), (5, 20))
        self.assertEqual(struct.unpack_from("<h", h, 59)[0], 40)
        # Santa Poring Card: flags(card|card_weapon), ele=7 (Dark), bonus_pct=20
        sc = recs[4005]
        self.assertEqual(sc[41], ro_db.IFLAG_CARD | ro_db.IFLAG_CARD_WEAPON)
        self.assertEqual((struct.unpack_from("<b", sc, 77)[0], struct.unpack_from("<b", sc, 79)[0]), (7, 20))


if __name__ == "__main__":
    unittest.main()
