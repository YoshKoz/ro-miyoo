#!/usr/bin/env python3
"""Tests for tools/ro_npc.py (pure stdlib, a tiny fake rAthena tree), and the fixture for engine/test_npcvm.c.

    python3 tools/test_ro_npc.py                 # unit tests
    python3 tools/test_ro_npc.py --fixture DIR   # write DIR/testmap.rmap + .rinfo + .rnpc for engine/test_npcvm.c
"""

import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ro_npc  # noqa: E402

SCRIPT_CPP = ("".join(f"\tBUILDIN_DEF({c},\"*\"),\n" for c in [
    "mes", "next", "close", "close2", "select", "menu", "warp", "strcharinfo", "countitem", "getitem", "setarray",
    "getarraysize", "copyarray", "callfunc", "getarg", "return", "end", "goto", "guildopenstorage", "rand", "enablenpc", "disablenpc",
    "playerattached", "checkcart", "checkriding", "getskilllv", "getcharid",
    "input", "deletearray", "getequiprefinecost", "getequiparmorlv", "downrefitem", "ismounting", "soundeffectall",
    "basicskillcheck", "getbattleflag", "implode", "close3", "disable_items", "enable_items",
    "getequipcardid", "getequipcardcnt", "getitemslots",
    "checkquest", "setquest", "completequest", "attachrid", "charat", "countstr", "delchar", "detachrid",
    "donpcevent", "eaclass", "explode", "getd", "getgmlevel", "getguildname", "getmapxy", "getnpcid",
    "getpartnerid", "getpartymember", "getstrlen", "gettime", "initnpctimer",
    "isbegin_quest", "isloggedin", "logmes", "marriage", "mercenary_get_faith", "mercenary_set_faith",
    "npcskill", "openmail", "progressbar", "refineui", "repair", "resetskill", "setcart", "setriding",
    "skill", "sprintf", "stopnpctimer", "strtoupper", "substr", "vip_status", "wedding", "notarealcommand"])
    + "\tBUILDIN_DEF2(__setr,\"set\",\"rv?\"),\n")

CONSTANTS = """\
\texport_constant(SC_BLESSING);
\texport_constant2("MAX_LEVEL", 99);
\texport_parameter("Zeny",SP_ZENY);
"""
STATUS_HPP = "enum sc_type : int16 {\n\tSC_NONE = -1,\n\tSC_STONE = 0,\n\tSC_BLESSING = 10,\n};\n"
NPC_HPP = "enum e_job_types\n{\n\tJT_WARPNPC = 45,\n\tJT_4_M_01 = 50,\n\tJT_HIDDEN_NPC = 111,\n};\n"
ITEM_DB = "Body:\n  - Id: 501\n    AegisName: Red_Potion\n    Name: Red Potion\n"
MAIN_CONF = "npc: npc/test.txt\n"

TEST_TXT = """\
testmap,5,10,4\tscript\tGuide#t1::Guide\t4_M_01,{
\tmes "[Guide]";
\tmes "Hello " + strcharinfo(0) + ".";
\tnext;
\tswitch (select("Potion:Warp:^FF0000Quit^000000")) {
\tcase 1:
\t\tif (countitem(Red_Potion) >= 1) { mes "You have one."; close; }
\t\tgetitem Red_Potion, 2;
\t\tset guide_count, guide_count + 1;
\t\tmes "Take two.";
\t\tclose;
\tcase 2:
\t\tclose2;
\t\twarp "testmap", 3, 3;
\t\tend;
\t}
\tmes "Bye.";
\tclose;
OnInit:
\t.inits += 1;
\tend;
}
testmap,8,10,4\tscript\tCounter\t50,{
\tfunction F_Local;
\tcallsub L_Set, 17;
\tF_Local(4);
\tmes "calls " + @sub + " " + @local + " " + F_Local(6);
\tfor (.@i = 0; .@i < 5; .@i++) .@sum += .@i;
\tsetarray .@a[0], 10, 20, 30;
\tmes "sum " + .@sum + " size " + getarraysize(.@a) + " last " + .@a[2];
\tmes "f " + callfunc("F_Double", 21) + " " + (MAX_LEVEL - 9 == 90 ? "c" : "x");
\tif (Zeny >= 100) { Zeny -= 100; mes "paid"; }
\tclose;
L_Set:
\t@sub = getarg(0);
\treturn;
\tfunction F_Local {
\t\t@local = getarg(0);
\t\treturn @local * 2;
\t}
}
testmap,10,10,4\tscript\tBroken\t4_M_01,{
\tmes "x"
\tclose;
}
testmap,12,10,4\tscript\tGap\t4_M_01,{
\tmes "before";
\tguildopenstorage;
\tmes "after";
\tclose;
}
testmap,14,10,4\tduplicate(Counter)\tCounter#2\t4_M_01
testmap,2,10,4\tscript\tCopyArrayProbe\t4_M_01,{
\tsetarray .@nums[0], 10, 20, 30, 40;
\t.@idx = 1;
\tcopyarray @numbers[3], .@nums[.@idx++], 2;
\tmes "num " + @numbers[3] + " " + @numbers[4] + " idx " + .@idx;
\tcopyarray .@nums[1], .@nums[0], 3;
\tmes "right " + .@nums[0] + " " + .@nums[1] + " " + .@nums[2] + " " + .@nums[3];
\tcopyarray(.@nums[0], .@nums[1], 3);
\tcopyarray .@nums, .@nums, 4;
\tmes "left " + .@nums[0] + " " + .@nums[1] + " " + .@nums[2] + " " + .@nums[3];
\tsetarray .@words$[0], "one", "two", "three";
\tcopyarray .@words$[1], .@words$[0], 3;
\t.@words$[0] = "changed";
\t@strings$[4] = "stale";
\tcopyarray @strings$[2], .@words$[2], 3;
\tcopyarray .@words$[0], .@words$[1], 3;
\tmes "str " + .@words$[0] + " " + .@words$[1] + " " + .@words$[2] + " [" + @strings$[4] + "]";
\tmes "other " + @strings$[2] + " " + @strings$[3];
\tcopyarray @numbers[3], .@nums[0], 0;
\tcopyarray @numbers[3], .@nums[0], -2;
\tcopyarray @numbers[3], .@nums[0], "999999999999999999999";
\tcopyarray @numbers[3], .@nums[-1], 1;
\tcopyarray @numbers[-1], .@nums[0], 5;
\tcopyarray @numbers[3], .@nums[2147483647], 1;
\tmes "unchanged " + @numbers[3] + " " + @numbers[4];
\t.@high[2147483646] = 61;
\tsetarray .@edge[0], 9, 8;
\tcopyarray .@edge[0], .@high[2147483646], 2;
\tcopyarray .@high[2147483646], .@nums[0], 3;
\tmes "edge " + .@edge[0] + " " + .@edge[1] + " " + .@high[2147483646] + " " + getarraysize(.@high);
\t.@sparse[2147483646] = 99;
\t.@target[2] = 5;
\tcopyarray .@target, .@sparse, 2147483647;
\tmes "sparse " + .@target[2] + " " + .@target[2147483646];
\tclose;
}
testmap,18,10,4\tscript\tCopyCapacityProbe\t4_M_01,{
\tcopyarray copy_dst[0], copy_src[0], 2;
\tmes "unexpected success";
\tclose;
}
testmap,16,10,0\tscript\tTrap\tHIDDEN_NPC,1,1,{
\tend;
OnTouch:
\tmes "trap!";
\tclose;
}
othermap,1,1,0\tscript\tElsewhere\t4_M_01,{
\tend;
}
loopmap,5,5,4\tscript\tBartenderLoop\t4_M_01,{
\tmes "intro 1";
\tnext;
\tmes "intro 2";
\tnext;
\tmes "intro 3";
\tnext;
\tmes "intro 4";
\twhile (1) {
\t\tnext;
\t\tswitch (select("Opt1:Opt2:Cancel")) {
\t\tcase 1:
\t\t\tmes "one";
\t\t\tnext;
\t\t\tmes "done1";
\t\t\tcontinue;
\t\tcase 2:
\t\t\tmes "two";
\t\t\tnext;
\t\t\tmes "done2";
\t\t\tcontinue;
\t\tcase 3:
\t\t\tmes "bye";
\t\t\tclose;
\t\t}
\t}
\tend;
}
loopmap,8,5,4\tscript\tInfiniteLoop\t4_M_01,{
\twhile (1) {
\t\tswitch (select("Stay1:Stay2")) {
\t\tcase 1:
\t\t\tmes "stay1";
\t\t\tnext;
\t\t\tcontinue;
\t\tcase 2:
\t\t\tmes "stay2";
\t\t\tnext;
\t\t\tcontinue;
\t\t}
\t}
\tend;
}
loopmap,11,5,4\tscript\tLongGuideMenu\t4_M_01,{
\tset .@loop, 1;
\twhile (.@loop) {
\t\tswitch (select("Swordman Association:^0000FFSanctuary^000000:Prontera Chivalry:Weapon Shop:Tool Shop:Inn:Trading Post:Pub:Library:Job Agency:Prontera Castle:City Hall:Cancel")) {
\t\tcase 13:
\t\t\tmes "Bye.";
\t\t\tset .@loop, 0;
\t\t\tbreak;
\t\tdefault:
\t\t\tmes "Marked.";
\t\t\tnext;
\t\t\tbreak;
\t\t}
\t}
\tclose;
}
loopmap,14,5,4\tscript\tStringCommands\t4_M_01,{
\tmes "strings " + charat("abc",1) + " " + delchar("Diet",3) + " " + substr("foobar",3,5) + " " + strtoupper("MiYoo") + " " + getstrlen("abc");
\tmes "counts " + countstr("test test Test","test") + " " + countstr("cake Cake","Cake",0);
\tset .@dyn, 41;
\tmes "dynamic " + getd(".@dyn") + " / " + sprintf("%s:%d","ok",7) + " / " + sprintf("%c",65) + " / " + sprintf("%o %.1f",8,3) + " / " + sprintf("%+s","safe");
\texplode(.@parts$[0], "red:blue", ":");
\tmes "split " + implode(.@parts$, "|");
\tmes "map " + getmapxy(.@map$, .@x, .@y) + " " + .@map$ + " " + .@x + " " + .@y + " " + getmapxy(.@map$, .@x, .@y, 1) + " " + .@x + " " + .@y + " " + getmapxy(.@map$, .@x, .@y, 1, getnpcid(0));
\tsetquest 900;
\tmes "quest " + isbegin_quest(900);
\tgetpartymember 1,0;
\tmes "party " + $@partymembercount;
\tmes "offline " + getgmlevel() + " " + (getguildname() == "") + " " + getpartnerid() + " " + marriage("nobody") + " " + mercenary_get_faith() + " " + vip_status() + " " + eaclass() + " " + eaclass(9) + " " + eaclass(25) + " " + eaclass(24) + " " + (gettime(1) < 60);
\tmes "attach " + attachrid(getcharid(3)) + " " + playerattached() + " " + (getnpcid(0) > 0) + " " + isloggedin(getcharid(3),getcharid(0)) + " " + isloggedin(getcharid(3),getcharid(0)+1);
\tsetcart 1;
\tsetriding 1;
\tskill "SM_BASH",7;
\tmes "bash " + getskilllv("SM_BASH") + " cart " + checkcart() + " ride " + checkriding();
\tresetskill;
\tmes "reset " + getskilllv("SM_BASH");
\tguildopenstorage;
\tnpcskill 1,1;
\tmercenary_set_faith 5;
\tprogressbar "00FF00",1;
\trefineui;
\trepair 0;
\topenmail;
\twedding;
\tmes "offline actions continue";
\tclose;
}
loopmap,16,5,4\tscript\tDetachProbe\t4_M_01,{
\tmes "before";
\tdetachrid;
\tmes "after";
\tclose;
}
loopmap,17,5,4\tscript\tEventProbe\t4_M_01,{
\tmes "before";
\tdonpcevent "StringCommands::OnMissing";
\tmes "after";
\tclose;
}
loopmap,18,5,4\tscript\tTimerStartProbe\t4_M_01,{
\tmes "before";
\tinitnpctimer;
\tmes "after";
\tclose;
}
loopmap,19,5,4\tscript\tTimerStopProbe\t4_M_01,{
\tmes "before";
\tstopnpctimer;
\tmes "after";
\tclose;
}
loopmap,15,5,4\tscript\tCalendarProbe\t4_M_01,{
\tmes "calendar " + gettime(4);
\tclose;
}
function\tscript\tF_Double\t{
\treturn getarg(0) * 2;
}
"""

MAP_W = MAP_H = 20


def make_rathena(root: Path):
    files = {
        "src/map/script.cpp": SCRIPT_CPP, "src/map/script_constants.hpp": CONSTANTS, "src/map/status.hpp": STATUS_HPP,
        "src/map/npc.hpp": NPC_HPP, "db/pre-re/item_db_usable.yml": ITEM_DB,
        "npc/pre-re/scripts_main.conf": MAIN_CONF, "npc/test.txt": TEST_TXT,
    }
    for rel, text in files.items():
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        (root / rel).write_text(text, encoding="utf-8")


def make_map(maps: Path, name="testmap"):
    """An all-grass map and a .rinfo with no spawns, warps or shops (so no monsters walk into the test)."""
    maps.mkdir(parents=True, exist_ok=True)
    (maps / f"{name}.rmap").write_bytes(b"RMAP" + struct.pack("<HH", MAP_W, MAP_H) + bytes(MAP_W * MAP_H))
    (maps / f"{name}.rinfo").write_bytes(b"RINF" + bytes(16) + struct.pack("<HHH", 0, 0, 0))


def build(out: Path):
    """Fake rAthena under out/ra, map + compiled scripts under out/conv/maps. Returns the report."""
    make_rathena(out / "ra")
    make_map(out / "conv" / "maps")
    make_map(out / "conv" / "maps", "loopmap")
    rep = out / "report.json"
    rc = ro_npc.main(["--rathena", str(out / "ra"), "--conv", str(out / "conv"), "--report", str(rep), "testmap"])
    assert rc == 0
    rc_loop = ro_npc.main(["--rathena", str(out / "ra"), "--conv", str(out / "conv"), "loopmap"])
    assert rc_loop == 0
    import json
    return json.loads(rep.read_text())


def read_rnpc(path: Path):
    b = path.read_bytes()
    assert b[:4] == b"RNPC"
    p, strs = 8, []
    for _ in range(struct.unpack_from("<H", b, 6)[0]):
        n = struct.unpack_from("<H", b, p)[0]
        strs.append(b[p + 2:p + 2 + n].decode())
        p += 2 + n
    code_len = struct.unpack_from("<I", b, p)[0]
    p += 4 + code_len
    npcs = []
    for _ in range(struct.unpack_from("<H", b, p)[0]):
        x, y, d, ns, ss, xs, ys, click, init, touch = struct.unpack_from("<HHBHHHHIII", b, p + 2)
        npcs.append({"x": x, "y": y, "name": strs[ns], "sprite": None if ss == 0xFFFF else strs[ss], "xs": xs,
                     "ys": ys, "init": init, "touch": touch})
        p += 25
    assert p + 2 == len(b), "trailing bytes"
    return strs, npcs


class Compile(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.out = Path(cls.tmp.name)
        cls.report = build(cls.out)
        cls.strs, cls.npcs = read_rnpc(cls.out / "conv" / "maps" / "testmap.rnpc")

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_placed_npcs_rows_flipped(self):
        names = [n["name"] for n in self.npcs]
        self.assertEqual(names, ["Guide#t1::Guide", "Counter", "Gap", "Counter#2",
                                 "CopyArrayProbe", "CopyCapacityProbe", "Trap"])
        guide = self.npcs[0]
        self.assertEqual((guide["x"], guide["y"]), (5, MAP_H - 1 - 10))
        self.assertEqual(guide["sprite"], "4_m_01")
        self.assertNotEqual(guide["init"], 0xFFFFFFFF)

    def test_sprite_by_number_and_invisible(self):
        self.assertEqual(self.npcs[1]["sprite"], "4_m_01")    # 50 = JT_4_M_01
        trap = self.npcs[6]
        self.assertIsNone(trap["sprite"])
        self.assertEqual((trap["xs"], trap["ys"]), (1, 1))
        self.assertNotEqual(trap["touch"], 0xFFFFFFFF)

    def test_left_out_and_unsupported_are_reported(self):
        why = {s["script"].split()[-1]: s["why"] for s in self.report["skipped"]}
        self.assertIn("Broken", why)
        self.assertIn("expected ';'", why["Broken"])
        self.assertEqual(self.report["unsupported_commands"], {})
        self.assertEqual(self.report["maps"]["testmap"]["npcs"], 7)

    def test_sprite_list_merged(self):
        lst = (self.out / "conv" / "db" / "npc_sprites.txt").read_text().split()
        self.assertEqual(lst, ["4_m_01"])

    def test_function_compiled_once(self):
        # F_Double is called from Counter and its duplicate: one copy of the body in the code
        self.assertIn("f ", self.strs)

    def test_renewal_layout_relocates_izlude_and_skips_gm_switch(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d)
            ra = out / "ra"
            make_rathena(ra)
            (ra / "npc/pre-re/scripts_main.conf").write_text(
                "npc: npc/test.txt\nnpc: npc/iz_pre.txt\n", encoding="utf-8"
            )
            (ra / "npc/iz_pre.txt").write_text(
                "-\tscript\tMercenary_Switch\t-1,{\n\tclose;\n}\n"
                "izlude,55,74,2\tscript\tBonne#izlude\t4_M_01,{\n\tmes \"pre-re bonne\";\n\tclose;\n}\n"
                "izlude,171,127,3\tscript\tKenny#iz\t4_M_01,{\n\tmes \"kenny\";\n\tclose;\n}\n"
                "izlude,245,250,4\tduplicate(Mercenary_Switch)\tMercenary Switch#Sword\t4_M_01\n",
                encoding="utf-8",
            )
            (ra / "npc/re").mkdir(parents=True, exist_ok=True)
            (ra / "npc/re/scripts_main.conf").write_text("npc: npc/re/iz_re.txt\n", encoding="utf-8")
            (ra / "npc/re/iz_re.txt").write_text(
                "izlude,7,9,2\tscript\tBonne#izlude\t4_M_01,{\n\tmes \"re bonne\";\n\tclose;\n}\n"
                "izlude_in,6,8,5\tscript\tKenny#iz\t4_M_01,{\n\tmes \"re kenny\";\n\tclose;\n}\n",
                encoding="utf-8",
            )
            make_map(out / "conv" / "maps", "izlude")
            make_map(out / "conv" / "maps", "izlude_in")
            rep = out / "rep.json"
            rc = ro_npc.main(["--rathena", str(ra), "--conv", str(out / "conv"), "--report", str(rep),
                              "izlude", "izlude_in"])
            self.assertEqual(rc, 0)
            strs_iz, npcs_iz = read_rnpc(out / "conv" / "maps" / "izlude.rnpc")
            _, npcs_in = read_rnpc(out / "conv" / "maps" / "izlude_in.rnpc")
            # Bonne relocated to rebuilt-Izlude (7, 9) while keeping pre-re script body; GM switch skipped
            self.assertEqual([n["name"] for n in npcs_iz], ["Bonne#izlude"])
            self.assertEqual((npcs_iz[0]["x"], npcs_iz[0]["y"]), (7, MAP_H - 1 - 9))
            self.assertIn("pre-re bonne", strs_iz)
            self.assertNotIn("re bonne", strs_iz)
            # Kenny relocated indoors to izlude_in (6, 8)
            self.assertEqual([n["name"] for n in npcs_in], ["Kenny#iz"])
            self.assertEqual((npcs_in[0]["x"], npcs_in[0]["y"]), (6, MAP_H - 1 - 8))
            import json
            report = json.loads(rep.read_text())
            skipped = {s["script"].split()[-1]: s["why"] for s in report["skipped"]}
            self.assertIn("Switch#Sword", skipped)
            self.assertIn("GM-only", skipped["Switch#Sword"])


class Language(unittest.TestCase):
    """Small sources through the compiler: the constructs rAthena scripts rely on."""

    def compile(self, body):
        env = _env()
        code = ro_npc.Code()
        ro_npc.Compiler(code, env, ro_npc.lex(body), "t").body()
        env.code = code
        env.resolve_functions([])
        return code, env

    def test_octal_like_rathena(self):
        toks = ro_npc.lex("0101 0x10 10")
        self.assertEqual([t[1] for t in toks[:3]], [65, 16, 10])

    def test_sigils_and_case(self):
        self.assertEqual(ro_npc.var_scope(".@X"), (ro_npc.VS_LOCAL, ".@x", False))
        self.assertEqual(ro_npc.var_scope("$050320_ein$"), (ro_npc.VS_GLOBAL, "$050320_ein$", True))
        self.assertEqual(ro_npc.lex("$050320_x")[0][1], "$050320_x")
        with self.assertRaises(ro_npc.CompileError):
            ro_npc.var_scope("'ins")

    def test_if_condition_is_an_expression(self):
        self.compile('if (countitem(1) > 0) || (countitem(2) > 0) mes "a"; end;')

    def test_chained_assignment_and_labels(self):
        self.compile('a = b = 0; goto L_x; L_x: mes "y"; end;')

    def test_menu_and_callsub(self):
        code, _ = self.compile('menu "A",L_a,"B",-; end; L_a: callsub S_x, 1; end; S_x: return getarg(0);')
        call = code.b.index(ro_npc.OP["CALL"])
        target, argc = struct.unpack_from("<IB", code.b, call + 1)
        self.assertEqual(argc, 1)
        self.assertEqual(code.b[target:target + 7], bytes([
            ro_npc.OP["PUSH_INT"], 0, 0, 0, 0, ro_npc.OP["PUSH_INT"], 0,
        ]))

    def test_undefined_label_fails(self):
        with self.assertRaises(ro_npc.CompileError):
            self.compile("goto L_nowhere;")

    def test_return_end(self):
        self.compile("return\nend;")

    def test_global_function_by_name(self):
        code, env = self.compile('mes "" + F_Double(2); end;')
        self.assertIn("F_Double", env.fn_addr)

    def test_unknown_command_compiles_to_unsup(self):
        code, env = self.compile("notarealcommand; end;")
        self.assertEqual(env.unsup["notarealcommand"], 1)
        self.assertIn(ro_npc.OP["UNSUP"], code.b)

    def test_copyarray_compiles_two_references_and_a_count(self):
        code, env = self.compile('copyarray @Dst[4], .@Src[2], 3;')
        self.assertEqual(dict(env.unsup), {})
        op = ro_npc.OP
        self.assertEqual(code.strs, ["@dst", ".@src", "copyarray"])
        expected = b"".join((
            struct.pack("<BiBHBi", op["PUSH_INT"], ro_npc.VS_TEMP, op["PUSH_STR"], 0, op["PUSH_INT"], 4),
            struct.pack("<BiBHBi", op["PUSH_INT"], ro_npc.VS_LOCAL, op["PUSH_STR"], 1, op["PUSH_INT"], 2),
            struct.pack("<BiBHB", op["PUSH_INT"], 3, op["CMD"], 2, 7),
            bytes([op["POP"], op["END"]]),
        ))
        self.assertEqual(code.b, expected)

    def test_copyarray_rejects_non_references_and_mixed_types(self):
        for body in ('copyarray 1, .@a[0], 2;',
                     'copyarray .@a[0], "text", 2;',
                     'copyarray MaxHP, .@a[0], 2;',
                     'copyarray .@a[0], Red_Potion, 2;',
                     'copyarray .@a[0], .@text$[0], 2;',
                     'copyarray .@a[0], .@b[0];',
                     'copyarray .@a[0], .@b[0], 1, 2;',
                     'mes copyarray(.@a[0], .@b[0], 1);'):
            with self.subTest(body=body), self.assertRaises(ro_npc.CompileError):
                self.compile(body)


_ENV = None


def _env():
    global _ENV
    if _ENV is None:
        tmp = tempfile.mkdtemp()
        make_rathena(Path(tmp))
        _ENV = ro_npc.Env(Path(tmp))
        ro_npc.collect(_ENV, {"testmap"})
    _ENV.unsup.clear()
    _ENV.fn_addr, _ENV.fn_wait = {}, []
    return _ENV


class EngineAgrees(unittest.TestCase):
    """The opcode and command tables in engine/npcvm.[ch] match this compiler's."""

    def test_opcodes(self):
        h = (ROOT / "engine/npcvm.h").read_text()
        block = h[h.index("enum {\n    RO_OP_END"):]
        block = block[:block.index("RO_OP_COUNT")]
        self.assertEqual(re.findall(r"RO_OP_(\w+)", block), ro_npc.OPS)

    def test_commands(self):
        c = (ROOT / "engine/npcvm.c").read_text()
        block = c[c.index("CMD_NAMES[C_COUNT] = {"):]
        block = block[:block.index("};")]
        self.assertEqual(set(re.findall(r'"(\w+)"', block)), ro_npc.VM_COMMANDS)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--fixture":
        out = Path(sys.argv[2])
        build(out)
        print(f"npcvm fixture: {out / 'conv' / 'maps' / 'testmap.rmap'}")
        return 0
    return 0 if unittest.main(exit=False).result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
