#!/usr/bin/env python3
"""Unit tests for ro_mob_scan.py (pure stdlib)."""

import tempfile
import unittest
from pathlib import Path

from ro_mob_scan import collect_spawns, parse_mob_db_yml, scan_spawn_text


SAMPLE_SPAWN = """\
// Prontera field 08 spawns
prt_fild08,0,0\tmonster\tFabre\t1007,20
prt_fild08,0,0,0,0\tmonster\tPoring\t1002,70,5000,0,0
prt_fild08,0,0,0,0\tmonster\tDrops\t1113,20,5000,0,0
prt_fild08,0,0,0,0%TAB%monster%TAB%Lunatic%TAB%1063,30,5000,0,0
// Ignored map outside slice
gef_fild00,0,0,0,0\tmonster\tChonchon\t1011,40,5000,0,0
// Boss spawn in maze
prt_maze03,0,0,0,0\tboss_monster\tBaphomet\t1039,1,7200000,600000,0
"""

SAMPLE_MOB_DB = """\
Header:
  Type: MOB_DB
Body:
  - Id: 1002
    AegisName: PORING
    Name: Poring
  - Id: 1007
    AegisName: FABRE
    Name: Fabre
  - Id: 1063
    AegisName: LUNATIC
    Name: Lunatic
  - Id: 1113
    AegisName: DROPS
    Name: Drops
  - Id: 1039
    AegisName: BAPHOMET
    Name: Baphomet
"""


class TestMobScan(unittest.TestCase):
    def test_scan_filters_allowed_maps_and_parses_tab_tokens(self) -> None:
        parsed = scan_spawn_text(
            SAMPLE_SPAWN.splitlines(),
            allowed_maps={"prt_fild08", "prt_maze03"},
        )
        self.assertIn("prt_fild08", parsed)
        self.assertIn("prt_maze03", parsed)
        self.assertNotIn("gef_fild00", parsed)
        self.assertEqual(parsed["prt_fild08"][1002]["count"], 70)
        self.assertEqual(parsed["prt_fild08"][1063]["count"], 30)
        # `map,x,y<TAB>monster<...>` (no area) is the common rAthena form.
        self.assertEqual(parsed["prt_fild08"][1007]["count"], 20)
        self.assertTrue(parsed["prt_maze03"][1039]["boss"])

    def test_mob_db_and_collect_spawns(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            spawn_file = root / "prontera.txt"
            spawn_file.write_text(SAMPLE_SPAWN, encoding="utf-8")
            db_file = root / "mob_db.yml"
            db_file.write_text(SAMPLE_MOB_DB, encoding="utf-8")

            mob_db = parse_mob_db_yml(db_file)
            self.assertEqual(mob_db[1002]["aegis_name"], "PORING")
            self.assertEqual(mob_db[1007]["name"], "Fabre")
            self.assertEqual(mob_db[1063]["name"], "Lunatic")

            res = collect_spawns([spawn_file], {"prt_fild08"}, mob_db)
            ids = [m["id"] for m in res["unique_mobs"]]
            self.assertEqual(ids, [1002, 1007, 1063, 1113])
            poring = res["unique_mobs"][0]
            self.assertEqual(poring["aegis_name"], "PORING")
            self.assertEqual(poring["total_amount"], 70)
            self.assertEqual(poring["maps"], ["prt_fild08"])


if __name__ == "__main__":
    unittest.main()
