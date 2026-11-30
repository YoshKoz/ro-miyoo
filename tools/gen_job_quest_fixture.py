#!/usr/bin/env python3
"""Generate a compiled rAthena-syntax Job Guild Hall fixture for engine/test_job_quests.c (#163, #164, #165).

Covers all 6 1st-class guilds (Swordman, Mage, Archer, Acolyte, Merchant, Thief), Expanded classes
(Taekwon, Ninja, Gunslinger, Super Novice), 2nd-class advancement (Knight..Assassin), and
Valkyrie Transcendent Rebirth (Lord Knight..Assassin Cross) through real compiled .rnpc bytecode.
"""
from __future__ import annotations

import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ro_npc  # noqa: E402

MAP_W = MAP_H = 24

COMMANDS = [
    "mes", "next", "close", "close2", "select", "prompt", "menu", "warp", "strcharinfo",
    "countitem", "delitem", "getitem", "rand", "checkweight", "getexp", "percentheal", "heal",
    "savepoint", "openstorage", "enablenpc", "disablenpc", "hideonnpc", "hideoffnpc",
    "jobchange", "getskilllv", "checkquest", "setquest", "changequest", "completequest", "erasequest",
    "getcharid", "playerattached", "strnpcinfo", "checkre", "getitemname", "compare",
    "setarray", "getarraysize", "callfunc", "getarg", "return", "end", "goto",
]

SCRIPT_CPP = "".join(f'\tBUILDIN_DEF({c},"*"),\n' for c in COMMANDS) + '\tBUILDIN_DEF2(__setr,"set","rv?"),\n'

CONSTANTS = """\
\texport_constant2("Job_Novice", 0);
\texport_constant2("Job_Swordman", 1);
\texport_constant2("Job_Mage", 2);
\texport_constant2("Job_Archer", 3);
\texport_constant2("Job_Acolyte", 4);
\texport_constant2("Job_Merchant", 5);
\texport_constant2("Job_Thief", 6);
\texport_constant2("Job_Knight", 7);
\texport_constant2("Job_Priest", 8);
\texport_constant2("Job_Wizard", 9);
\texport_constant2("Job_Blacksmith", 10);
\texport_constant2("Job_Hunter", 11);
\texport_constant2("Job_Assassin", 12);
\texport_constant2("Job_SuperNovice", 23);
\texport_constant2("Job_Gunslinger", 24);
\texport_constant2("Job_Ninja", 25);
\texport_constant2("Job_Taekwon", 4046);
\texport_constant2("Job_Lord_Knight", 4008);
\texport_constant2("Job_High_Priest", 4009);
\texport_constant2("Job_High_Wizard", 4010);
\texport_constant2("Job_Whitesmith", 4011);
\texport_constant2("Job_Sniper", 4012);
\texport_constant2("Job_Assassin_Cross", 4013);
\texport_parameter("Zeny", SP_ZENY);
\texport_parameter("BaseLevel", SP_BASELEVEL);
\texport_parameter("JobLevel", SP_JOBLEVEL);
\texport_parameter("Class", SP_CLASS);
\texport_parameter("BaseJob", SP_BASEJOB);
\texport_parameter("BaseClass", SP_BASECLASS);
\texport_parameter("Upper", SP_UPPER);
\texport_parameter("SkillPoint", SP_SKILLPOINT);
"""

NPC_HPP = """\
enum e_job_types
{
\tJT_4_M_JOB_KNIGHT1 = 73,
\tJT_4_F_02 = 91,
\tJT_4_M_03 = 85,
\tJT_4_F_VALKYRIE = 811,
};
"""

ITEM_DB = """\
Body:
  - Id: 501
    AegisName: Red_Potion
    Name: Red Potion
  - Id: 909
    AegisName: Jellopy
    Name: Jellopy
"""

MAIN_CONF = "npc: npc/job_guilds.txt\n"

JOB_GUILDS_TXT = """\
jobhall,4,16,4\tscript\tSwordman Guild#jh::G_Swo\t4_M_JOB_KNIGHT1,{
\tmes "[Swordman Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tif (checkquest(3001) == -1) {
\t\tsetquest 3001;
\t\tmes "Bring 1 Jellopy to prove your resolve.";
\t\tclose;
\t}
\tif (countitem(909) < 1) { mes "Need 1 Jellopy."; close; }
\tdelitem 909, 1;
\tcompletequest 3001;
\tjobchange Job_Swordman;
\tmes "You are now a Swordman!";
\tclose;
}

jobhall,8,16,4\tscript\tMage Guild#jh::G_Mag\t4_F_02,{
\tmes "[Mage Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tsetquest 3002;
\tcompletequest 3002;
\tjobchange Job_Mage;
\tmes "You are now a Mage!";
\tclose;
}

jobhall,12,16,4\tscript\tArcher Guild#jh::G_Arc\t4_M_03,{
\tmes "[Archer Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tsetquest 3003;
\tcompletequest 3003;
\tjobchange Job_Archer;
\tmes "You are now an Archer!";
\tclose;
}

jobhall,16,16,4\tscript\tAcolyte Guild#jh::G_Aco\t4_F_02,{
\tmes "[Acolyte Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tsetquest 3004;
\tcompletequest 3004;
\tjobchange Job_Acolyte;
\tmes "You are now an Acolyte!";
\tclose;
}

jobhall,4,10,4\tscript\tMerchant Guild#jh::G_Mer\t4_M_03,{
\tmes "[Merchant Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tsetquest 3005;
\tcompletequest 3005;
\tjobchange Job_Merchant;
\tmes "You are now a Merchant!";
\tclose;
}

jobhall,8,10,4\tscript\tThief Guild#jh::G_Thi\t4_M_03,{
\tmes "[Thief Guild]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tsetquest 3006;
\tcompletequest 3006;
\tjobchange Job_Thief;
\tmes "You are now a Thief!";
\tclose;
}

jobhall,12,10,4\tscript\tExpanded Master#jh::G_Exp\t4_M_JOB_KNIGHT1,{
\tmes "[Expanded Master]";
\tif (Class != Job_Novice || JobLevel < 10) { mes "Need Novice JLv 10."; close; }
\tswitch (select("Taekwon:Ninja:Gunslinger:Super Novice")) {
\tcase 1: jobchange Job_Taekwon; mes "Welcome, Taekwon!"; close;
\tcase 2: jobchange Job_Ninja; mes "Welcome, Ninja!"; close;
\tcase 3: jobchange Job_Gunslinger; mes "Welcome, Gunslinger!"; close;
\tcase 4:
\t\tif (BaseLevel < 45) { mes "Need Base Level 45."; close; }
\t\tjobchange Job_SuperNovice;
\t\tmes "Welcome, Super Novice!";
\t\tclose;
\t}
}

jobhall,16,10,4\tscript\tSecond Master#jh::G_2nd\t4_M_JOB_KNIGHT1,{
\tmes "[Second Class Master]";
\tif (JobLevel < 40 || Upper != 0) { mes "Need 1st class JLv 40+."; close; }
\tif (Class == Job_Swordman) { jobchange Job_Knight; mes "Promoted to Knight!"; close; }
\tif (Class == Job_Mage) { jobchange Job_Wizard; mes "Promoted to Wizard!"; close; }
\tif (Class == Job_Archer) { jobchange Job_Hunter; mes "Promoted to Hunter!"; close; }
\tif (Class == Job_Acolyte) { jobchange Job_Priest; mes "Promoted to Priest!"; close; }
\tif (Class == Job_Merchant) { jobchange Job_Blacksmith; mes "Promoted to Blacksmith!"; close; }
\tif (Class == Job_Thief) { jobchange Job_Assassin; mes "Promoted to Assassin!"; close; }
\tmes "Not eligible.";
\tclose;
}

jobhall,12,6,4\tscript\tValkyrie#jh::G_Valk\t4_F_VALKYRIE,{
\tmes "[Valkyrie]";
\tif (Upper == 1) {
\t\tmes "Reborn hero, BaseClass=" + BaseClass + " Upper=" + Upper;
\t\tclose;
\t}
\tif (BaseLevel < 99 || JobLevel < 50) { mes "Need Base Lv 99 and Job Lv 50."; close; }
\tif (Class == Job_Knight) { setquest 3100; completequest 3100; jobchange Job_Lord_Knight; mes "Ascended to Lord Knight!"; close; }
\tif (Class == Job_Wizard) { jobchange Job_High_Wizard; mes "Ascended to High Wizard!"; close; }
\tif (Class == Job_Hunter) { jobchange Job_Sniper; mes "Ascended to Sniper!"; close; }
\tif (Class == Job_Priest) { jobchange Job_High_Priest; mes "Ascended to High Priest!"; close; }
\tif (Class == Job_Blacksmith) { jobchange Job_Whitesmith; mes "Ascended to Whitesmith!"; close; }
\tif (Class == Job_Assassin) { jobchange Job_Assassin_Cross; mes "Ascended to Assassin Cross!"; close; }
\tmes "Only 2nd classes may transcend.";
\tclose;
}
"""


def cstr(s: str, n: int) -> bytes:
    b = s.encode("ascii")[: n - 1]
    return b + b"\0" * (n - len(b))


def write_rmap(path: Path) -> None:
    cells = bytearray(MAP_W * MAP_H)
    for x in range(MAP_W):
        cells[0 * MAP_W + x] = 1
        cells[(MAP_H - 1) * MAP_W + x] = 1
    for y in range(MAP_H):
        cells[y * MAP_W + 0] = 1
        cells[y * MAP_W + (MAP_W - 1)] = 1
    path.write_bytes(b"RMAP" + struct.pack("<HH", MAP_W, MAP_H) + bytes(cells))


def write_rinfo(path: Path) -> None:
    blob = b"RINF" + b"\0" * 16 + struct.pack("<HHH", 0, 0, 0)
    path.write_bytes(blob)


def write_dbs(db_dir: Path) -> None:
    db_dir.mkdir(parents=True, exist_ok=True)
    mrec = bytearray(130)
    struct.pack_into("<H", mrec, 0, 1002)
    mrec[2:26] = cstr("Poring", 24)
    mrec[26:50] = cstr("poring", 24)
    struct.pack_into("<HI4H6B2I2H", mrec, 50, 1, 50, 7, 10, 0, 5, 1, 1, 1, 0, 6, 30, 2, 1, 400, 1872)
    mrec[86:93] = bytes([1, 10, 12, 1, 3, 1, 1])
    struct.pack_into("<I", mrec, 93, 0x83)
    mrec[97] = 1
    struct.pack_into("<HH", mrec, 98, 909, 10000)
    (db_dir / "mobs.rdb").write_bytes(b"RMOB" + struct.pack("<H", 1) + bytes(mrec))

    items = [
        (501, "Red Potion", 1, 45, 65, 0, 0, 50, 70),
        (909, "Jellopy", 0, 0, 0, 0, 0, 6, 10),
    ]
    ibuf = bytearray(b"RITM" + struct.pack("<H", len(items)))
    for iid, name, ty, hp1, hp2, sp1, sp2, price, wt in items:
        rec = bytearray(41)
        struct.pack_into("<H", rec, 0, iid)
        rec[2:26] = cstr(name, 24)
        rec[26] = ty
        struct.pack_into("<4HIH", rec, 27, hp1, hp2, sp1, sp2, price, wt)
        ibuf += rec
    (db_dir / "items.rdb").write_bytes(bytes(ibuf))


def build(out_dir: Path) -> Path:
    ra = out_dir / "rathena"
    conv = out_dir / "conv"
    (ra / "src/map").mkdir(parents=True, exist_ok=True)
    (ra / "db/pre-re").mkdir(parents=True, exist_ok=True)
    (ra / "npc/pre-re").mkdir(parents=True, exist_ok=True)
    (conv / "maps").mkdir(parents=True, exist_ok=True)

    (ra / "src/map/script.cpp").write_text(SCRIPT_CPP, encoding="utf-8")
    (ra / "src/map/script_constants.hpp").write_text(CONSTANTS, encoding="utf-8")
    (ra / "src/map/status.hpp").write_text("enum sc_type : int16 { SC_NONE = -1 };\n", encoding="utf-8")
    (ra / "src/map/npc.hpp").write_text(NPC_HPP, encoding="utf-8")
    (ra / "db/pre-re/item_db_etc.yml").write_text(ITEM_DB, encoding="utf-8")
    (ra / "npc/pre-re/scripts_main.conf").write_text(MAIN_CONF, encoding="utf-8")
    (ra / "npc/job_guilds.txt").write_text(JOB_GUILDS_TXT, encoding="utf-8")

    write_rmap(conv / "maps/jobhall.rmap")
    write_rinfo(conv / "maps/jobhall.rinfo")
    write_dbs(conv / "db")

    report = out_dir / "report.json"
    rc = ro_npc.main(["--rathena", str(ra), "--conv", str(conv), "--report", str(report), "jobhall"])
    if rc != 0:
        raise SystemExit(rc)
    return conv / "maps/jobhall.rmap"


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: gen_job_quest_fixture.py <out_dir>", file=sys.stderr)
        return 2
    build(Path(sys.argv[1]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
