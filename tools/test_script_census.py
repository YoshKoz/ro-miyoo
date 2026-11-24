#!/usr/bin/env python3
"""Unit tests for ro_script_census.py (pure stdlib, a tiny fake rAthena tree)."""

import tempfile
import unittest
from pathlib import Path

from ro_script_census import census, commands_in, strip_code

SCRIPT_CPP = """\
struct script_function buildin_func[] = {
\tBUILDIN_DEF(mes,"v*"),
\tBUILDIN_DEF(next,""),
\tBUILDIN_DEF(close,""),
\tBUILDIN_DEF(warp,"sii?"),
\tBUILDIN_DEF2(__setr,"set","rv?"),
\tBUILDIN_DEF(getitem,"vi?"),
"""

MAIN_CONF = """\
// comment line npc: npc/never.txt
import: npc/pre-re/more.conf
npc: npc/a.txt
"""

MORE_CONF = """\
npc: npc/b.txt
//npc: npc/disabled.txt
npc: npc/a.txt
"""

A_TXT = """\
// warp in a comment is not a command
prontera,150,150,4\tscript\tGuide#1\t4_M_01,{
\tmes "[Guide] { not a brace } warp";
\tnext;
\tset .@warp, 1; .@x = 2;
\tif (.@warp) {
\t\twarp "prontera",1,2;
\t}
\tclose;
}
prontera,1,1,0\tshop\tTool Dealer\t4_M_02,501:-1
prontera,2,2,0\tduplicate(Guide#1)\tGuide#2\t4_M_01
/* block comment with close;
   and mes */
"""

B_TXT = """\
function\tscript\tF_Give\t{
\tgetitem 501,1;
\treturn;
}
izlude,10,10,0\tscript\tSailor\t4_M_03,{
\tmes "Hi";
\tclose;
}
-\tscript\tFloating\t-1,{
\tend;
}
"""


class CensusTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        r = self.root = Path(self.tmp.name)
        (r / "src/map").mkdir(parents=True)
        (r / "npc/pre-re").mkdir(parents=True)
        (r / "src/map/script.cpp").write_text(SCRIPT_CPP)
        (r / "npc/pre-re/scripts_main.conf").write_text(MAIN_CONF)
        (r / "npc/pre-re/more.conf").write_text(MORE_CONF)
        (r / "npc/a.txt").write_text(A_TXT)
        (r / "npc/b.txt").write_text(B_TXT)

    def tearDown(self):
        self.tmp.cleanup()

    def rows(self, r):
        return {row["command"]: row for row in r["commands"]}

    def test_whole_tree(self):
        r = census(self.root)
        self.assertEqual(r["files"], 2)              # b.txt via the import, a.txt once, disabled one skipped
        self.assertEqual(r["scripts"], 4)            # shop and duplicate have no body
        rows = self.rows(r)
        self.assertEqual(rows["mes"]["scripts"], 2)
        self.assertEqual(rows["warp"]["uses"], 1)    # not the comment, not the string, not .@warp
        self.assertEqual(rows["set"]["scripts"], 1)  # BUILDIN_DEF2 alias name
        self.assertNotIn("return", rows)             # not in the fake command table
        self.assertEqual(r["without_commands"], 1)   # the floating script: end is not in the table
        self.assertEqual(r["commands"][-1]["complete"], 4)

    def test_maps_filter(self):
        r = census(self.root, {"izlude"})
        self.assertEqual(r["scripts"], 1)
        self.assertEqual([row["command"] for row in r["commands"]], ["close", "mes"])
        self.assertEqual(r["commands"][-1]["complete"], 1)

    def test_complete_counts_rarest_command(self):
        rows = self.rows(census(self.root, {"prontera"}))
        # The Guide needs all five commands; it is complete only at the last row.
        self.assertEqual(max(row["complete"] for row in rows.values()), 1)
        self.assertEqual(min(row["complete"] for row in rows.values()), 0)

    def test_strip_code_keeps_lines(self):
        src = 'a "x\\"y" // c\n/* 1\n2 */ b'
        self.assertEqual(strip_code(src), 'a "" \n\n b')

    def test_assignment_is_not_a_command(self):
        self.assertEqual(commands_in("warp = 1; warp == 2; warp;", {"warp"})["warp"], 2)


if __name__ == "__main__":
    unittest.main()
