#!/usr/bin/env python3
"""Tests for tools/ro_save_dump.py — the reviewer's independent save reader.

The engine writes v2..v10 saves and keeps loading all of them (ro_load in
engine/core.c), so the dump tool must read every one of those. These tests build
each layout from the engine's own write order and check the fields the tool
prints, plus the cases it must refuse or flag.

Run: python3 tools/test_save_dump.py   (build.sh test runs it too)
"""
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import ro_save_dump  # noqa: E402

SRC = (ROOT / "engine" / "core.h").read_text()
NAME_LEN = ro_save_dump.const(SRC, "RO_NAME_LEN")
MAX_INV = ro_save_dump.const(SRC, "RO_MAX_INV")
SAVE_VERSION = ro_save_dump.const(SRC, "RO_SAVE_VERSION")
RO_MAX_STORAGE = ro_save_dump.const(SRC, "RO_MAX_STORAGE")


def player_block(ver, *, monsters=(), ground=(), job=1, bash=7, eq_w=1116, eq_a=2312, watk=60, adef=8,
                 extra=(2104, 2220, 2501, 2401, 2628), storage=((504, 12), (607, 3)),
                 quest_state=1, quest_kills=4):
    """The player block in ro_save() order, trimmed to what `ver` had."""
    b = struct.pack("<IIff", 1000, 3, 320.0, 480.0)      # tick, kills, x, y
    b += struct.pack("<B", 0)                            # facing
    b += struct.pack("<HH", 12, 15)                      # level, job level
    b += struct.pack("<I", 42)                           # exp
    b += struct.pack("<6H", 10, 10, 10, 10, 10, 10)      # stats
    b += struct.pack("<III", 100, 30, 888)               # hp, sp, gold
    if ver >= 3:
        b += struct.pack("<H", 5)                        # status points
    if ver >= 4:
        b += struct.pack("<BB", 2, 4)                    # body_pal, head_pal
    if ver >= 5:
        b += struct.pack("<HH", watk, adef)              # weapon ATK, armour DEF
    if ver >= 6:
        b += struct.pack("<BI B HH", job, 99, bash, eq_w, eq_a)
    if ver >= 7:
        b += struct.pack("<5H", *extra)      # shield, head, garment, foot, accessory
    if ver >= 8:
        b += struct.pack("<BBHHBB", 7, 4, 4023, 4003, 3, 1)   # refines, cards, endow, sitting
        b += struct.pack("<4H", 120, 7, 30, 0)                 # poison, stun, blind, curse ticks
        st = list(storage) + [(0, 0)] * (RO_MAX_STORAGE - len(storage))
        b += b"".join(struct.pack("<HH", i, n) for i, n in st)
    if ver >= 10:
        b += struct.pack("<B", quest_state)         # quest_state
        b += struct.pack("<H", quest_kills)         # quest_kills
    for i in range(MAX_INV):
        if ver >= 3:
            b += struct.pack("<HH", 504 if i == 0 else 0, 2 if i == 0 else 0)
        else:
            b += struct.pack("<BH", 2 if i == 0 else 0, 2 if i == 0 else 0)
    if ver >= 3:
        b += b"prt_fild08".ljust(NAME_LEN, b"\0")
        b += struct.pack("<HH", 100, 100)                # save point x, y
        b += struct.pack("<H", len(monsters))
        b += b"".join(struct.pack("<HffIBI", *m) for m in monsters)
        b += struct.pack("<H", len(ground))
        b += b"".join(struct.pack("<Hff", *item) for item in ground)
    else:
        b += b"\0\0"  # v2 uses byte counts for monsters and ground items.
    return b


def save_bytes(ver, *, variables=(), **kw):
    b = b"ROMS" + struct.pack("<I", ver)
    if ver >= 3:
        b += b"prt_fild08".ljust(NAME_LEN, b"\0")
    b += player_block(ver, **kw)
    if ver >= 9:
        b += struct.pack("<H", len(variables))
        for scope, index, name, value in variables:
            b += struct.pack("<BIB", scope, index, len(name)) + name
            if isinstance(value, bytes):
                b += struct.pack("<BB", 1, len(value)) + value
            else:
                b += struct.pack("<Bi", 0, value)
    return b


class SaveDump(unittest.TestCase):
    def dump(self, data, name="t.dat"):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / name
            p.write_bytes(data)
            return ro_save_dump.dump(str(p), NAME_LEN, MAX_INV)

    def test_v6_shows_job_and_equipment(self):
        out = self.dump(save_bytes(6))
        for want in ("v6", "map=prt_fild08", "zeny=888", "hp=100", "sp=30",
                     "lv=12", "jlv=15", "job=Swordman(1)", "jexp=99", "bash=7",
                     "atk=60", "def=8", "weapon=1116", "armor=2312",
                     "pos=320,480", "tick=1000", "kills=3", "0:504x2"):
            self.assertIn(want, out, out)

    def test_v8_shows_refine_cards_and_storage(self):
        out = self.dump(save_bytes(8))
        for want in ("v8", "refine=+7/+4", "cards=4023,4003", "ele=3", "sitting",
                     "ailments=poison:120 stun:7 blind:30 curse:0", "storage=504x12 607x3",
                     "weapon=1116", "shield=2104"):
            self.assertIn(want, out, out)

    def test_v10_shows_quest_state(self):
        out = self.dump(save_bytes(10))
        for want in ("v10", "quest=in-progress 4/10", "storage=504x12 607x3",
                     "weapon=1116", "0:504x2"):
            self.assertIn(want, out, out)
        # the quest field must not shift the inventory: the first slot still reads
        self.assertIn("inv=0:504x2", out, out)

    def test_v10_complete_quest(self):
        out = self.dump(save_bytes(10, quest_state=2, quest_kills=10))
        self.assertIn("quest=complete 10/10", out, out)

    def test_v8_has_no_quest(self):
        out = self.dump(save_bytes(8))
        self.assertNotIn("quest=", out)

    def test_v9_shows_permanent_npc_variables_after_map_state(self):
        data = save_bytes(9, monsters=[(1002, 20.0, 30.0, 50, 0, 0)],
                          ground=[(504, 24.0, 36.0)],
                          variables=[(3, 4, b"quest_stage", -7),
                                     (4, 0, b"title$", b"Guild member"),
                                     (5, 2, b"label$", b"")])
        out = self.dump(data)
        self.assertIn("0:504x2", out)
        self.assertIn("npc_vars=char:quest_stage[4]=-7 account:title$[0]='Guild member' "
                      "global:label$[2]=''", out)
        self.assertIn("vars=3:quest_stage[4]=-7 4:title$[0]='Guild member' 5:label$[2]=''", out)
        self.assertIn("npc_vars=-", self.dump(save_bytes(9)))

    def test_v9_rejects_each_prefix_of_the_npc_variables_block(self):
        complete = save_bytes(9, variables=[(3, 1, b"quest", -2),
                                            (5, 3, b"label$", b"town")])
        start = len(save_bytes(9)) - 2
        for end in range(start, len(complete)):
            with self.subTest(end=end):
                out = self.dump(complete[:end])
                self.assertIn("truncated save payload", out)
                self.assertNotIn("npc_vars=", out)

    def test_v10_shows_quest_and_persistent_script_state(self):
        data = save_bytes(10, quest_state=2, quest_kills=10,
                          variables=[(3, 0, b"story_step", -7)])
        out = self.dump(data)
        self.assertIn("quest=complete 10/10", out)
        self.assertIn("npc_vars=char:story_step[0]=-7", out)

    def test_v7_has_no_v8_state(self):
        out = self.dump(save_bytes(7))
        self.assertIn("v7", out)
        self.assertNotIn("refine=", out)
        self.assertNotIn("storage=", out)

    def test_v7_shows_all_seven_slots(self):
        out = self.dump(save_bytes(7))
        for want in ("v7", "weapon=1116", "armor=2312", "shield=2104", "head=2220",
                     "garment=2501", "foot=2401", "acc=2628"):
            self.assertIn(want, out, out)

    def test_v6_has_no_additional_slots(self):
        out = self.dump(save_bytes(6))
        self.assertIn("v6", out)
        self.assertNotIn("shield=", out)   # v6 saves no shield/head/... ids

    def test_v5_shows_no_job_block(self):
        out = self.dump(save_bytes(5))
        self.assertIn("v5", out)
        self.assertIn("atk=60", out)
        self.assertIn("def=8", out)
        self.assertNotIn("job=", out)      # v5 has no job fields
        self.assertNotIn("weapon=", out)   # v5 has no equipped item ids

    def test_v4_has_no_equipment_fields(self):
        out = self.dump(save_bytes(4))
        self.assertIn("v4", out)
        self.assertNotIn("atk=", out)
        self.assertNotIn("job=", out)

    def test_v3_has_no_colours_or_equipment(self):
        out = self.dump(save_bytes(3))
        self.assertIn("v3", out)
        self.assertIn("zeny=888", out)

    def test_v2_uses_item_types_and_no_map_name(self):
        out = self.dump(save_bytes(2))
        self.assertIn("v2", out)
        self.assertIn("map=(v2: map from the load path)", out)
        self.assertIn("0:503x2", out)      # v2 type 2 = Yellow Potion (503)
        self.assertNotIn("job=", out)

    def test_newer_version_is_flagged_not_refused(self):
        out = self.dump(save_bytes(SAVE_VERSION + 1))
        self.assertIn("v%d" % (SAVE_VERSION + 1), out)
        self.assertIn("newer than this tool's v%d layout" % ro_save_dump.KNOWN_VERSION, out)
        self.assertIn("job=Swordman(1)", out)

    def test_refuses_non_saves_and_v1(self):
        self.assertIn("not a ROMS save", self.dump(b"NOPE" + b"\0" * 32))
        self.assertIn("older than v2", self.dump(b"ROMS" + struct.pack("<I", 1) + b"\0" * 32))

    def test_tool_layout_matches_engine_version(self):
        """The tool must at least understand the version the engine writes."""
        self.assertLessEqual(SAVE_VERSION, ro_save_dump.KNOWN_VERSION,
                             "engine writes v%d but tools/ro_save_dump.py only knows v%d"
                             % (SAVE_VERSION, ro_save_dump.KNOWN_VERSION))


if __name__ == "__main__":
    unittest.main(verbosity=2)
