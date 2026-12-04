#!/usr/bin/env python3
"""Generate a self-contained two-map fixture with compiled rAthena-syntax NPC scripts for engine/test_quests.c (#163, #164).

  python3 tools/gen_quest_fixture.py <out_dir>

Builds:
  <out_dir>/conv/maps/town.rmap, town.rinfo, town.rnpc  (Kafra, Innkeeper, Hollgrehenn Refiner, Swordman Master)
  <out_dir>/conv/maps/field.rmap, field.rinfo           (1 Poring spawn dropping Jellopy 909 + return warp)
  <out_dir>/conv/db/mobs.rdb, items.rdb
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
    "isequipped", "getequipisequiped", "getequipid", "getequipname", "getequiprefinerycnt",
    "getequipisenableref", "getequipweaponlv", "getequippercentrefinery",
    "successrefitem", "failedrefitem", "getbrokenid", "getiteminfo",
    "checkriding", "checkfalcon", "checkcart", "gettimetick",
    "getcharid", "playerattached", "strnpcinfo", "checkre", "getitemname", "compare",
    "sc_start", "sc_end", "getitem2", "delitem2", "countitem2", "itemskill",
    "monster", "killmonster", "mobcount", "getlook", "setlook", "npctalk", "sleep2",
    "setarray", "getarraysize", "callfunc", "getarg", "return", "end", "goto",
    "input", "deletearray", "getequiprefinecost", "getequiparmorlv", "downrefitem",
    "ismounting", "soundeffectall", "basicskillcheck", "getbattleflag", "implode",
    "close3", "disable_items", "enable_items",
    "getequipcardid", "getequipcardcnt", "getitemslots",
]

SCRIPT_CPP = "".join(f'\tBUILDIN_DEF({c},"*"),\n' for c in COMMANDS) + '\tBUILDIN_DEF2(__setr,"set","rv?"),\n'

CONSTANTS = """\
\texport_constant2("EQI_ACC_L", 0);
\texport_constant2("EQI_ACC_R", 1);
\texport_constant2("EQI_SHOES", 2);
\texport_constant2("EQI_GARMENT", 3);
\texport_constant2("EQI_HEAD_LOW", 4);
\texport_constant2("EQI_HEAD_MID", 5);
\texport_constant2("EQI_HEAD_TOP", 6);
\texport_constant2("EQI_ARMOR", 7);
\texport_constant2("EQI_HAND_L", 8);
\texport_constant2("EQI_HAND_R", 9);
\texport_constant2("PLAYTIME", 1);
\texport_constant2("HUNTING", 2);
\texport_constant2("Job_Novice", 0);
\texport_constant2("Job_Swordman", 1);
\texport_constant2("ITEMINFO_BUY", 0);
\texport_constant2("ITEMINFO_SELL", 1);
\texport_constant2("ITEMINFO_WEIGHT", 6);
\texport_constant2("SC_ALL", -1);
\texport_constant2("SC_BLESSING", 10);
\texport_constant2("SC_INCREASEAGI", 12);
\texport_constant2("LOOK_HAIR_COLOR", 6);
\texport_constant2("LOOK_CLOTHES_COLOR", 7);
\texport_parameter("Zeny", SP_ZENY);
\texport_parameter("BaseLevel", SP_BASELEVEL);
\texport_parameter("JobLevel", SP_JOBLEVEL);
\texport_parameter("Class", SP_CLASS);
\texport_parameter("SkillPoint", SP_SKILLPOINT);
"""

NPC_HPP = """\
enum e_job_types
{
\tJT_4_F_KAFRA1 = 117,
\tJT_4_F_02 = 91,
\tJT_4_M_03 = 85,
\tJT_4_M_JOB_KNIGHT1 = 73,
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
  - Id: 1010
    AegisName: Phracon
    Name: Phracon
  - Id: 1201
    AegisName: Knife
    Name: Knife
  - Id: 2301
    AegisName: Cotton_Shirt
    Name: Cotton Shirt
"""

MAIN_CONF = "npc: npc/quests_e2e.txt\n"

QUESTS_TXT = """\
town,6,12,4\tscript\tKafra Employee#prt::Kafra\t4_F_KAFRA1,{
\tmes "[Kafra Employee]";
\tmes "Welcome to the Kafra Corporation.";
\tnext;
\tswitch (select("Save:Use Storage:Teleport to Field (600 z):Cancel")) {
\tcase 1:
\t\tsavepoint "town", 6, 10;
\t\tmes "Your Respawn Point has been saved.";
\t\tclose;
\tcase 2:
\t\tmes "Opening your Kafra Storage.";
\t\tclose2;
\t\topenstorage;
\t\tend;
\tcase 3:
\t\tif (Zeny < 600) {
\t\t\tmes "Not enough Zeny.";
\t\t\tclose;
\t\t}
\t\tZeny -= 600;
\t\tclose2;
\t\twarp "field", 6, 12;
\t\tend;
\tcase 4:
\t\tmes "Thank you.";
\t\tclose;
\t}
}

town,10,12,4\tscript\tInnkeeper#prt::Inn\t4_F_02,{
\tmes "[Innkeeper]";
\tmes "Would you like to rest for 5000 Zeny?";
\tnext;
\tswitch (select("Rest - 5000 Zeny:Cancel")) {
\tcase 1:
\t\tif (Zeny < 5000) {
\t\t\tmes "You need 5000 Zeny.";
\t\t\tclose;
\t\t}
\t\tZeny -= 5000;
\t\theal 0, 0;
\t\tmes "Your HP and SP have been restored.";
\t\tclose;
\tcase 2:
\t\tmes "Come again.";
\t\tclose;
\t}
}

town,14,12,4\tscript\tHollgrehenn#prt::Refiner\t4_M_03,{
\tmes "[Hollgrehenn]";
\tif (getbrokenid(1) > 0) {
\t\tmes "Repair your broken gear first.";
\t\tclose;
\t}
\tif (!getequipisequiped(EQI_HAND_R)) {
\t\tmes "Equip a weapon first.";
\t\tclose;
\t}
\t.@id = getequipid(EQI_HAND_R);
\t.@lv = getequipweaponlv(EQI_HAND_R);
\t.@ref = getequiprefinerycnt(EQI_HAND_R);
\t.@rate = getequippercentrefinery(EQI_HAND_R);
\t.@phracon_price = getiteminfo(1010, ITEMINFO_BUY);
\tmes getequipname(EQI_HAND_R) + " +" + .@ref + " Lv" + .@lv + " rate " + .@rate + "% ore " + .@phracon_price;
\tnext;
\tswitch (select("Refine Weapon (50 z + Phracon):Force Break Test:Cancel")) {
\tcase 1:
\t\tif (!getequipisenableref(EQI_HAND_R) || Zeny < 50 || countitem(1010) < 1) {
\t\t\tmes "Missing Zeny or Phracon.";
\t\t\tclose;
\t\t}
\t\tZeny -= 50;
\t\tdelitem 1010, 1;
\t\tsuccessrefitem EQI_HAND_R;
\t\tmes "Clang! Refined to +" + getequiprefinerycnt(EQI_HAND_R) + ".";
\t\tclose;
\tcase 2:
\t\tfailedrefitem EQI_HAND_R;
\t\tmes "Oh no, it shattered!";
\t\tclose;
\tcase 3:
\t\tclose;
\t}
}

town,18,12,4\tscript\tSwordman Master#prt::Master\t4_M_JOB_KNIGHT1,{
\tmes "[Swordman Master]";
\tif (Class == Job_Swordman && checkquest(1001) == 2) {
\t\tmes "Welcome back, Swordman!";
\t\tclose;
\t}
\tif (SkillPoint != 0) {
\t\tmes "Spend your skill points first.";
\t\tclose;
\t}
\tif (getskilllv("NV_BASIC") < 9 || getskilllv("AL_HOLYLIGHT") != 0) {
\t\tmes "Basic Skill check failed.";
\t\tclose;
\t}
\tif (checkriding() || checkfalcon() || checkcart()) {
\t\tmes "Remove mount or cart first.";
\t\tclose;
\t}
\t.@q = checkquest(1001);
\tif (.@q == -1) {
\t\tmes "Prove your mettle: hunt a Poring and bring 1 Jellopy.";
\t\tnext;
\t\tif (select("Accept Trial:Decline") == 2) {
\t\t\tmes "Return when ready.";
\t\t\tclose;
\t\t}
\t\tsetquest 1001;
\t\t@trial_start = gettimetick(2);
\t\tmes "Hunt in the field and return.";
\t\tclose;
\t}
\tif (checkquest(1001, HUNTING) != 2) {
\t\tmes "You have not defeated a monster yet.";
\t\tclose;
\t}
\tif (checkquest(1001, PLAYTIME) != 2) {
\t\tmes "Wait longer.";
\t\tclose;
\t}
\tif (countitem(909) < 1) {
\t\tmes "Bring me 1 Jellopy.";
\t\tclose;
\t}
\tdelitem 909, 1;
\tcompletequest 1001;
\tjobchange Job_Swordman;
\tgetexp 100, 50;
\tmes "Congratulations! You are now a Swordman!";
\tclose;
}

town,10,16,4\tscript\tProntera Buffer#prt::Buffer\t4_F_02,{
\tnpctalk "Blessings of Rune-Midgarts!";
\tmes "[Prontera Buffer]";
\tmes "Map: " + strcharinfo(3);
\tsc_end SC_ALL;
\tsc_start SC_BLESSING, 120000, 10;
\tsc_start SC_INCREASEAGI, 120000, 10;
\titemskill "HP_ASSUMPTIO", 5;
\tsetlook LOOK_CLOTHES_COLOR, 3;
\tsetlook LOOK_HAIR_COLOR, 2;
\tgetitem2 501, 2, 1, 0, 0, 0, 0, 0, 0;
\tsleep2 100;
\tif (countitem2(501, 1, 0, 0, 0, 0, 0, 0) >= 1) {
\t\tdelitem2 501, 1, 1, 0, 0, 0, 0, 0, 0;
\t}
\tmes "Look " + getlook(LOOK_CLOTHES_COLOR) + "/" + getlook(LOOK_HAIR_COLOR);
\tclose;
}

town,14,16,4\tscript\tCulvert Recruiter#prt::Culvert\t4_M_JOB_KNIGHT1,{
\tmes "[Culvert Recruiter]";
\tif (checkquest(2001) == 2) {
\t\tmes "Culvert access granted!";
\t\tclose;
\t}
\tif (checkquest(2001) == -1) {
\t\tsetquest 2001;
\t\tmonster "this", 15, 16, "Culvert Poring", 1002, 1;
\t\tmes "Defeat the spawned trial Poring! Remaining: " + mobcount("this", "");
\t\tclose;
\t}
\tif (mobcount("this", "") > 0) {
\t\tmes "Trial monster still alive!";
\t\tclose;
\t}
\tkillmonster "this", "";
\tcompletequest 2001;
\tgetexp 50, 25;
\tmes "Trial cleared! Culvert unlocked!";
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


def write_rinfo(path: Path, spawns: list, warps: list) -> None:
    blob = bytearray(b"RINF" + b"\0" * 16 + struct.pack("<H", len(spawns)))
    for s in spawns:
        blob += struct.pack("<6H2I", *s)
    blob += struct.pack("<H", len(warps))
    for x, y, xs, ys, dest, dx, dy in warps:
        blob += struct.pack("<4H", x, y, xs, ys) + cstr(dest, 16) + struct.pack("<HH", dx, dy)
    blob += struct.pack("<H", 0)
    path.write_bytes(bytes(blob))


def write_dbs(db_dir: Path) -> None:
    db_dir.mkdir(parents=True, exist_ok=True)
    # RMOB: Poring (1002), drops 100% Jellopy (909)
    blob = bytearray(b"RMOB" + struct.pack("<H", 1))
    blob += struct.pack("<H", 1002) + cstr("Poring", 24) + cstr("poring", 24)
    blob += struct.pack("<HIHHHH", 1, 50, 7, 10, 0, 5)
    blob += struct.pack("<6B", 1, 1, 1, 0, 6, 30)
    blob += struct.pack("<IIHHHH", 20, 10, 400, 1872, 672, 480)
    blob += struct.pack("<7BI", 1, 10, 12, 1, 3, 1, 1, 0x83)
    blob += struct.pack("<B", 1) + struct.pack("<HH", 909, 10000) + struct.pack("<HH", 0, 0) * 7
    (db_dir / "mobs.rdb").write_bytes(bytes(blob))

    # RITM: 501 Red Potion, 909 Jellopy, 1010 Phracon, 1201 Knife, 2301 Cotton Shirt
    items = [
        (501, "Red Potion", 1, 45, 65, 0, 0, 50, 70),
        (909, "Jellopy", 0, 0, 0, 0, 0, 6, 10),
        (1010, "Phracon", 0, 0, 0, 0, 0, 200, 200),
        (1201, "Knife", 3, 0, 0, 0, 0, 50, 400),
        (2301, "Cotton Shirt", 4, 0, 0, 0, 0, 10, 100),
    ]
    iblob = bytearray(b"RITM" + struct.pack("<H", len(items)))
    for iid, name, itype, hp0, hp1, sp0, sp1, buy, weight in items:
        iblob += struct.pack("<H", iid) + cstr(name, 24)
        iblob += struct.pack("<BHHHHIH", itype, hp0, hp1, sp0, sp1, buy, weight)
    (db_dir / "items.rdb").write_bytes(bytes(iblob))


def build(out: Path) -> None:
    ra = out / "ra"
    conv = out / "conv"
    maps = conv / "maps"
    maps.mkdir(parents=True, exist_ok=True)
    for rel, text in {
        "src/map/script.cpp": SCRIPT_CPP,
        "src/map/script_constants.hpp": CONSTANTS,
        "src/map/npc.hpp": NPC_HPP,
        "db/pre-re/item_db_usable.yml": ITEM_DB,
        "npc/pre-re/scripts_main.conf": MAIN_CONF,
        "npc/quests_e2e.txt": QUESTS_TXT,
    }.items():
        p = ra / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8")

    write_rmap(maps / "town.rmap")
    write_rmap(maps / "field.rmap")
    write_rinfo(maps / "town.rinfo", [], [(20, MAP_H - 1 - 12, 1, 1, "field", 4, MAP_H - 1 - 12)])
    write_rinfo(
        maps / "field.rinfo",
        [(1002, 1, 10, MAP_H - 1 - 12, 0, 0, 60000, 0)],
        [(3, MAP_H - 1 - 12, 1, 1, "town", 18, MAP_H - 1 - 10)],
    )
    write_dbs(conv / "db")

    rep = out / "npc_report.json"
    rc = ro_npc.main(["--rathena", str(ra), "--conv", str(conv), "--report", str(rep), "town"])
    if rc != 0:
        raise SystemExit(f"ro_npc failed with rc={rc}")


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <out_dir>", file=sys.stderr)
        return 2
    build(Path(sys.argv[1]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
