# /// script
# requires-python = ">=3.11"
# dependencies = ["pyyaml>=6"]
# ///
"""Build the engine's game databases from rAthena (pre-renewal) plus the RO client's BGM table.

  uv run tools/ro_db.py --rathena <dir> --mp3table <mp3nametable.txt> --conv data/conv MAP [MAP ...]

<dir> is an rAthena checkout at the pinned commit (docs/sources.md). Spawns, warps and shops come from the script
files the pre-renewal map server loads (npc/pre-re/scripts_main.conf, the same chain tools/ro_world.py builds the
catalogue from), plus npc/re/warps/cities/<map>.txt for RENEWAL_LAYOUT. Without that conf <dir> may be a staged
subset (db/pre-re/*.yml, npc/**/*.txt; files found by name), but then every *.txt is read and spawns or warps
from files left out (quests, mobs/citycleaners.txt) are missing. Each MAP must already be converted
(data/conv/maps/MAP.rmap).

Writes, all little-endian:
  data/conv/db/mobs.rdb   "RMOB" u16 n, n x MOB
      MOB = u16 id, char name[24], char sprite[24], u16 level, u32 hp, u16 atk1, atk2, def, mdef,
            u8 str agi vit int dex luk, u32 base_exp, job_exp, u16 walk_ms, attack_delay, attack_motion,
            damage_motion, u8 range, skill_range, chase_range, size, race, element, element_level, u32 mode, u8 n_drops,
            8 x (u16 item_id, u16 rate per 10000)
  data/conv/db/items.rdb  "RIT2" u16 n, n x ITEM_V2 (84 bytes; engine also accepts legacy "RITM" 41-byte records)
      ITEM_V2 = u16 id, char name[24], u8 type, u16 hp_min, hp_max, sp_min, sp_max, u32 buy, u16 weight,
                u8 equip_flags, equip_slot, weapon_lv, weapon_class, slots, matk_pct,
                i16 atk_def, u16 view_id, i8 b_str..b_luk[6], i16 b_hp, b_sp, u64 job_mask,
                i8 b_hp_pct, b_sp_pct, b_hit, b_flee, b_cri, b_def, b_mdef, card_race, card_ele, card_size, card_bonus_pct,
                i16 flat_atk, flat_matk
      type: 0 etc, 1 healing, 2 usable, 3 weapon, 4 armor, 5 card, 6 other
  data/conv/maps/MAP.rinfo "RINF" char bgm[16], u16 n_spawn, n_spawn x SPAWN, u16 n_warp, n_warp x WARP,
                           u16 n_npc, n_npc x NPC
      SPAWN = u16 mob_id, count, x, y, xs, ys, u32 delay1_ms, delay2_ms   (x = y = 0: anywhere on the map)
      WARP  = u16 x, y, xs, ys, char dest[16], u16 dest_x, dest_y
              (dest_y bit 15 set: the destination is not among the given maps, so its height is unknown and
              dest_y is rAthena's y; the engine flips it once that map exists, or reports it as not converted)
      NPC   = u16 x, y, u8 dir (RO 0..7), char name[24], char sprite[24], u8 n_shop, n_shop x u16 item_id
              (shop NPCs from npc/merchants/shops.txt; sprite = lowercase e_job_types name from src/map/npc.hpp)
  Cell coordinates are engine cells: column = rAthena x, row = map height - 1 - rAthena y (row 0 = north).
  data/conv/db/sprites.txt  monster sprite names (lowercase AegisName) the maps need, one per line.
  data/conv/db/npc_sprites.txt  NPC sprite names, one per line.
  data/conv/db/item_ids.txt  item ids of items.rdb, one per line (for the icon extraction).
  data/conv/db/bgm.txt  BGM file names the maps play, one per line.

Mode bits are rAthena's e_mode (src/common/mmo.hpp); Ai codes map through MONSTER_TYPE_xx (src/map/mob.hpp).
Every warp of the given maps is kept, also those leading to maps outside the given list.
"""
import argparse
import json
import re
import struct
import sys
from pathlib import Path

import yaml

from ro_mob_scan import collect_spawns
from ro_regions import MULTI_MAP_RE
from ro_world import RENEWAL_LAYOUT, SCRIPT_ROOT, definitions, load_chain

# src/map/mob.hpp @ 1ca3e77009
AI_MODE = {
    "01": 0x81, "02": 0x83, "03": 0x1089, "04": 0x3885, "05": 0x2085, "06": 0, "07": 0x108B, "08": 0x7085,
    "09": 0x3095, "10": 0x84, "11": 0x84, "12": 0x2085, "13": 0x308D, "17": 0x91, "19": 0x3095, "20": 0x3295,
    "21": 0x3695, "24": 0xA1, "25": 0x1, "26": 0xB695, "27": 0x8084,
}
SIZE = {"Small": 0, "Medium": 1, "Large": 2}
RACE = {r: i for i, r in enumerate(["Formless", "Undead", "Brute", "Plant", "Insect", "Fish", "Demon", "Demihuman",
                                     "Angel", "Dragon"])}
ELEM = {e: i for i, e in enumerate(["Neutral", "Water", "Earth", "Fire", "Wind", "Poison", "Holy", "Dark", "Ghost",
                                     "Undead"])}
ITYPE = {"Etc": 0, "Ammo": 0, "Healing": 1, "Usable": 2, "DelayConsume": 2, "Delayconsume": 2,
         "Cash": 2, "Weapon": 3, "Armor": 4, "Card": 5}

# AG-OM-01: RIT2 equipment & card constants matching engine/core.h & engine/ro_jobs.h
IFLAG_EQUIP = 0x01
IFLAG_TWO_HANDED = 0x02
IFLAG_REFINEABLE = 0x04
IFLAG_CARD = 0x08
IFLAG_CARD_WEAPON = 0x10

SUBTYPE_WCLASS = {
    "Dagger": 1, "1hSword": 2, "2hSword": 3, "1hSpear": 4, "2hSpear": 5,
    "1hAxe": 6, "2hAxe": 6, "Staff": 7, "2hStaff": 7, "Bow": 8, "Katar": 9,
    "Mace": 10, "Book": 11, "Knuckle": 12, "Musical": 13, "Whip": 14,
}
TWO_HAND_SUBTYPES = {"2hSword", "2hSpear", "2hAxe", "2hStaff", "Bow", "Katar",
                     "Huuma", "Rifle", "Shotgun", "Gatling", "Grenade"}

# Mapping rAthena item_db_equip.yml Jobs keys -> RoJobId bits (0..38)
JOB_BITS = {
    "Novice": [0], "Swordman": [1], "Mage": [2], "Archer": [3], "Acolyte": [4],
    "Merchant": [5], "Thief": [6],
    "Knight": [7, 21], "Wizard": [8, 22], "Hunter": [9, 23], "Priest": [10, 24],
    "Blacksmith": [11, 25], "Assassin": [12, 26], "Crusader": [13, 27], "Monk": [14, 28],
    "Sage": [15, 29], "Rogue": [16, 30], "Alchemist": [17, 31],
    "BardDancer": [18, 19, 32, 33], "SuperNovice": [20],
    "Taekwon": [34], "StarGladiator": [35], "SoulLinker": [36], "Ninja": [37], "Gunslinger": [38],
}
ALL_JOBS_MASK = (1 << 39) - 1
TRANS_JOBS_MASK = sum(1 << j for j in range(21, 34))

RACE_SCRIPT = {
    "RC_Formless": 0, "RC_Undead": 1, "RC_Brute": 2, "RC_Plant": 3, "RC_Insect": 4,
    "RC_Fish": 5, "RC_Demon": 6, "RC_DemiHuman": 7, "RC_Angel": 8, "RC_Dragon": 9,
}
ELE_SCRIPT = {
    "Ele_Neutral": 0, "Ele_Water": 1, "Ele_Earth": 2, "Ele_Fire": 3, "Ele_Wind": 4,
    "Ele_Poison": 5, "Ele_Holy": 6, "Ele_Dark": 7, "Ele_Ghost": 8, "Ele_Undead": 9,
}
SIZE_SCRIPT = {"Size_Small": 0, "Size_Medium": 1, "Size_Large": 2}
# Mode bits in Modes: (rAthena mob_db.yml spells them out by name)
MODE_BITS = {"CanMove": 0x1, "Looter": 0x2, "Aggressive": 0x4, "Assist": 0x8, "CastSensorIdle": 0x10,
             "NoRandomWalk": 0x20, "NoCast": 0x40, "CanAttack": 0x80, "CastSensorChase": 0x200, "ChangeChase": 0x400,
             "Angry": 0x800, "ChangeTargetMelee": 0x1000, "ChangeTargetChase": 0x2000, "TargetWeak": 0x4000,
             "RandomTarget": 0x8000, "Mvp": 0x80000, "KnockBackImmune": 0x200000,
             "Detector": 0x2000000, "StatusImmune": 0x4000000}
MAX_WARPS = 128      # engine/core.h RO_MAX_WARPS; a map with more is rejected by the engine
RA_ROW = 0x8000      # dest_y flag: rAthena row, destination height unknown here
STARTER_ITEMS = ["Red_Potion", "Orange_Potion", "Yellow_Potion", "White_Potion", "Blue_Potion", "Wing_Of_Fly", "Wing_Of_Butterfly"]


def npc_job_names(root: Path) -> dict[int, str]:
    """e_job_types in src/map/npc.hpp: value -> sprite name (JT_ dropped, lowercase)."""
    out, val = {}, -1
    for f in find(root, "npc.hpp"):
        s = f.read_text(encoding="utf-8", errors="replace")
        body = s[s.index("enum e_job_types"):]
        body = body[:body.index("};")]
        for line in body.splitlines():
            m = re.match(r"\s*([A-Z][A-Z0-9_]+)\s*(?:=\s*(\d+))?\s*,", line)
            if m:
                val = int(m.group(2)) if m.group(2) else val + 1
                if m.group(1).startswith("JT_"):
                    out.setdefault(val, m.group(1)[3:].lower())
    return out


def find(root: Path, name: str) -> list[Path]:
    return sorted(p for p in root.rglob(name) if p.is_file())


def cstr(s: str, n: int) -> bytes:
    b = s.encode("ascii", "replace")[: n - 1]
    return b + b"\0" * (n - len(b))


def load_yaml_body(path: Path) -> list[dict]:
    return yaml.safe_load(path.read_text(encoding="utf-8")).get("Body") or []


def npc_sources(root: Path) -> list[Path]:
    """Script files to read: the map server's load chain when <root> is a checkout, else every *.txt."""
    if not (root / SCRIPT_ROOT).is_file():
        return find(root, "*.txt")
    files, missing = load_chain(root, SCRIPT_ROOT)
    if missing:
        raise SystemExit(f"{SCRIPT_ROOT} loads files that are not there: {', '.join(missing)}")
    renewal = [f"npc/re/warps/cities/{m}.txt" for m in sorted(RENEWAL_LAYOUT)]
    for rel in renewal:
        if not (root / rel).is_file():
            raise SystemExit(f"renewal layout warps missing: {rel}")
    re_shops = "npc/re/merchants/shops.txt"
    if RENEWAL_LAYOUT and (root / re_shops).is_file():
        renewal.append(re_shops)
    return [root / rel for rel in files + renewal]


def rmap_height(conv: Path, m: str) -> tuple[int, int]:
    b = (conv / "maps" / f"{m}.rmap").read_bytes()
    if b[:4] != b"RMAP":
        raise SystemExit(f"{m}.rmap: not an RMAP file")
    return struct.unpack_from("<HH", b, 4)


def parse_heal(script: str) -> tuple[int, int, int, int]:
    """itemheal <hp>,<sp>; where each is N or rand(a,b)."""
    m = re.search(r"itemheal\s+(rand\((\d+),(\d+)\)|(\d+))\s*,\s*(rand\((\d+),(\d+)\)|(\d+))", script or "")
    if not m:
        return 0, 0, 0, 0
    hp = (int(m.group(2)), int(m.group(3))) if m.group(2) else (int(m.group(4)),) * 2
    sp = (int(m.group(6)), int(m.group(7))) if m.group(6) else (int(m.group(8)),) * 2
    return hp[0], hp[1], sp[0], sp[1]


def clamp_i8(v: int) -> int:
    return max(-128, min(127, v))


def clamp_i16(v: int) -> int:
    return max(-32768, min(32767, v))


def encode_job_mask(e: dict) -> int:
    jobs = e.get("Jobs")
    if not jobs:
        mask = ALL_JOBS_MASK
    else:
        mask = ALL_JOBS_MASK if jobs.get("All") else 0
        for name, on in jobs.items():
            if name == "All":
                continue
            bits = JOB_BITS.get(name)
            if not bits:
                continue
            if name == "BardDancer":
                sub = e.get("SubType", "")
                gender = e.get("Gender", "")
                if sub == "Musical" or gender == "Male":
                    bits = [18, 32]
                elif sub == "Whip" or gender == "Female":
                    bits = [19, 33]
            bit_mask = sum(1 << b for b in bits)
            mask = (mask | bit_mask) if on else (mask & ~bit_mask)
    classes = e.get("Classes")
    if classes and classes.get("Upper") and not classes.get("Normal", True):
        mask &= TRANS_JOBS_MASK
    return mask


def parse_item_bonuses(script: str) -> dict:
    out = {
        "str": 0, "agi": 0, "vit": 0, "int": 0, "dex": 0, "luk": 0,
        "hp": 0, "sp": 0, "hp_pct": 0, "sp_pct": 0, "atk": 0, "matk": 0, "matk_pct": 0,
        "hit": 0, "flee": 0, "cri": 0, "def": 0, "mdef": 0,
        "race": -1, "ele": -1, "size": -1, "bonus_pct": 0,
    }
    if not script:
        return out
    stat_map = {
        "bStr": "str", "bAgi": "agi", "bVit": "vit", "bInt": "int", "bDex": "dex", "bLuk": "luk",
        "bMaxHP": "hp", "bMaxSP": "sp", "bMaxHPrate": "hp_pct", "bMaxSPrate": "sp_pct",
        "bBaseAtk": "atk", "bAtk": "atk", "bMatk": "matk", "bMatkRate": "matk_pct", "bHit": "hit",
        "bFlee": "flee", "bCritical": "cri", "bDef": "def", "bMdef": "mdef",
    }
    for m in re.finditer(r"\bbonus\s+(b[A-Za-z0-9]+)\s*,\s*(-?\d+)\s*;", script):
        key, val = m.group(1), int(m.group(2))
        if key == "bAllStats":
            for sk in ("str", "agi", "vit", "int", "dex", "luk"):
                out[sk] += val
        elif key in stat_map:
            out[stat_map[key]] += val
    for m in re.finditer(r"\bbonus2\s+(bAddRace|bAddEle|bAddSize)\s*,\s*([A-Za-z0-9_]+)\s*,\s*(-?\d+)\s*;", script):
        btype, target, val = m.group(1), m.group(2), int(m.group(3))
        if val <= 0 or out["bonus_pct"]:
            continue
        if btype == "bAddRace" and target in RACE_SCRIPT and out["race"] < 0:
            out["race"], out["bonus_pct"] = RACE_SCRIPT[target], val
        elif btype == "bAddEle" and target in ELE_SCRIPT and out["ele"] < 0:
            out["ele"], out["bonus_pct"] = ELE_SCRIPT[target], val
        elif btype == "bAddSize" and target in SIZE_SCRIPT and out["size"] < 0:
            out["size"], out["bonus_pct"] = SIZE_SCRIPT[target], val
    return out


def encode_item_v1(e: dict) -> bytes:
    hp0, hp1, sp0, sp1 = parse_heal(e.get("Script", ""))
    itype = ITYPE.get(e.get("Type", "Etc"), 6)
    return struct.pack("<H", e["Id"]) + cstr(e["Name"], 24) + struct.pack(
        "<BHHHHIH", itype, hp0, hp1, sp0, sp1, e.get("Buy", 0), e.get("Weight", 0)
    )


def encode_item_v2(e: dict) -> bytes:
    base = encode_item_v1(e)
    itype = ITYPE.get(e.get("Type", "Etc"), 6)
    flags = 0
    equip_slot = 0
    weapon_lv = 0
    weapon_class = 0
    slots = max(0, min(4, int(e.get("Slots", 0) or 0)))
    atk_def = 0
    flat_atk = 0
    flat_matk = 0
    view_id = max(0, min(65535, int(e.get("View", 0) or 0)))
    job_mask = 0
    b = parse_item_bonuses(e.get("Script", ""))
    locs = e.get("Locations") or {}

    if itype in (3, 4):  # Weapon or Armor (RO_EQUIP_* from engine/core.h: 3..9)
        flags |= IFLAG_EQUIP
        if e.get("Refineable"):
            flags |= IFLAG_REFINEABLE
        sub = e.get("SubType", "")
        if itype == 3:
            equip_slot = 3  # RO_EQUIP_WEAPON
            weapon_lv = max(1, min(4, int(e.get("WeaponLevel", 1) or 1)))
            weapon_class = SUBTYPE_WCLASS.get(sub, 0)
            if locs.get("Both_Hand") or sub in TWO_HAND_SUBTYPES:
                flags |= IFLAG_TWO_HANDED
            atk_def = clamp_i16(int(e.get("Attack", 0) or 0))
        else:
            if locs.get("Armor"):
                equip_slot = 4  # RO_EQUIP_ARMOR
            elif locs.get("Left_Hand"):
                equip_slot = 5  # RO_EQUIP_SHIELD
            elif locs.get("Head_Top") or locs.get("Head_Mid") or locs.get("Head_Low"):
                equip_slot = 6  # RO_EQUIP_HEAD
            elif locs.get("Garment"):
                equip_slot = 7  # RO_EQUIP_GARMENT
            elif locs.get("Shoes"):
                equip_slot = 8  # RO_EQUIP_FOOT
            elif locs.get("Both_Accessory") or locs.get("Right_Accessory") or locs.get("Left_Accessory"):
                equip_slot = 9  # RO_EQUIP_ACC
            else:
                equip_slot = 4  # RO_EQUIP_ARMOR
            atk_def = clamp_i16(int(e.get("Defense", 0) or 0))
        flat_atk = clamp_i16(b["atk"])
        flat_matk = clamp_i16(b["matk"])
        job_mask = encode_job_mask(e)
    elif itype == 5:  # Card
        flags |= IFLAG_CARD
        if locs.get("Right_Hand") or locs.get("Both_Hand"):
            flags |= IFLAG_CARD_WEAPON
        atk_def = clamp_i16(b["atk"])
        flat_matk = clamp_i16(b["matk"])

    matk_pct = max(0, min(255, b["matk_pct"]))
    ext = struct.pack(
        "<BBBBBBhH6bhhQ11bhh",
        flags, equip_slot, weapon_lv, weapon_class, slots, matk_pct,
        atk_def, view_id,
        clamp_i8(b["str"]), clamp_i8(b["agi"]), clamp_i8(b["vit"]),
        clamp_i8(b["int"]), clamp_i8(b["dex"]), clamp_i8(b["luk"]),
        clamp_i16(b["hp"]), clamp_i16(b["sp"]),
        job_mask,
        clamp_i8(b["hp_pct"]), clamp_i8(b["sp_pct"]),
        clamp_i8(b["hit"]), clamp_i8(b["flee"]), clamp_i8(b["cri"]),
        clamp_i8(b["def"]), clamp_i8(b["mdef"]),
        b["race"], b["ele"], b["size"], clamp_i8(b["bonus_pct"]),
        flat_atk, flat_matk,
    )
    return base + ext


# Legacy CI sprite catalogue, never fabricated map spawns: Poring/Pupa/Lunatic/Drops.
FALLBACK_MOB_IDS = (1002, 1008, 1063, 1113)


def select_mob_ids(npc_files, maps, spawns, npc_tree_present):
    """Cross-check scanner IDs/amounts against the converter before touching outputs."""
    parsed = {}
    for map_name in set(maps):
        for row in spawns[map_name]:
            if len(row) != 8 or any(type(v) is not int or not 0 <= v <= limit
                                     for v, limit in zip(row, (65535,) * 6 + (4294967295,) * 2)):
                raise SystemExit(f"invalid binary spawn fields for {map_name}")
            key = (map_name, row[0])
            parsed[key] = parsed.get(key, 0) + row[1]
    if not npc_files:
        if npc_tree_present or parsed:
            raise SystemExit("NPC tree is empty or inconsistent; refusing catalogue fallback")
        print("NPC scripts absent: four-mob catalogue fallback only; no map spawns invented", file=sys.stderr)
        return list(FALLBACK_MOB_IDS)
    if any(not path.is_file() for path in npc_files):
        raise SystemExit("spawn input disappeared; refusing catalogue fallback")
    report = collect_spawns(npc_files, set(maps), {})
    scanned = {(m, mob_id): int(info["count"])
               for m, mobs in report["maps"].items() for mob_id, info in mobs.items()}
    if scanned != parsed:
        raise SystemExit("scanner and converter spawn amounts disagree; refusing inconsistent output")
    return [entry["id"] for entry in report["unique_mobs"]]


def extend_mob_ids(selected, npc_files, catalogue):
    """Include pre-renewal spawns in the single-player catalogue without adding map spawns."""
    if not npc_files or any(not f.is_file() for f in npc_files):
        raise SystemExit("--all-sp-mobs requires the pre-renewal NPC script sources")
    allowed = {name for name, row in catalogue["maps"].items()
               if row.get("status") == "content" and not MULTI_MAP_RE.search(name)}
    if not allowed:
        raise SystemExit("--all-sp-mobs: no single-player content maps in the catalogue")
    report = collect_spawns(npc_files, allowed, {})
    if not report["unique_mobs"]:
        raise SystemExit("--all-sp-mobs: no single-player spawns found")
    return list(dict.fromkeys([*selected, *(row["id"] for row in report["unique_mobs"])]))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rathena", required=True, type=Path)
    ap.add_argument("--mp3table", required=True, type=Path)
    ap.add_argument("--conv", required=True, type=Path)
    ap.add_argument("--full-items", action="store_true", help="write the optional RIT2 equipment and card database")
    ap.add_argument("--all-sp-mobs", action="store_true",
                    help="include monster definitions from all single-player content maps")
    ap.add_argument("--catalog", type=Path, default=Path(__file__).resolve().parents[1] / "catalog/world.json",
                    help="world catalogue used by --all-sp-mobs")
    ap.add_argument("maps", nargs="+")
    a = ap.parse_args()
    maps = [m.lower() for m in a.maps]
    sizes = {m: rmap_height(a.conv, m) for m in maps}

    # spawns + warps from the npc scripts
    spawns = {m: [] for m in maps}
    warps = {m: [] for m in maps}
    npcs = {m: [] for m in maps}
    open_warps = 0
    npc_files = npc_sources(a.rathena)
    has_re_shops = any(f.relative_to(a.rathena).as_posix() == "npc/re/merchants/shops.txt" for f in npc_files)
    for f in npc_files:
        for parts in definitions(f.read_text(encoding="utf-8", errors="replace")):
            if len(parts) < 4:
                continue
            loc = parts[0].split(",")
            m = loc[0].strip().lower()
            if m not in maps:
                continue
            kind = parts[1].strip()
            w, h = sizes[m]
            if kind in ("monster", "boss_monster"):
                x, y = int(loc[1]), int(loc[2])
                xs = int(loc[3]) if len(loc) > 3 else 0
                ys = int(loc[4]) if len(loc) > 4 else 0
                v = [s.strip() for s in parts[3].split(",")]
                mob_id, count = int(v[0]), int(v[1])
                d1 = int(v[2]) if len(v) > 2 and v[2] else 0
                d2 = int(v[3]) if len(v) > 3 and v[3] else 0
                row = 0 if (x == 0 and y == 0) else h - 1 - y
                spawns[m].append((mob_id, count, x, row, xs, ys, d1, d2))
            elif kind == "shop":
                renewal_file = "re" in f.relative_to(a.rathena).parts
                if has_re_shops and renewal_file != (m in RENEWAL_LAYOUT):
                    continue
                name = parts[2].split("#")[0].strip()
                v = [t.strip() for t in parts[3].split(",")]
                # a job id (4_F_02 = 117), or since the newer scripts its constant name without JT_ (4_F_ALCHE_A)
                sprite_id = int(v[0]) if v[0].lstrip("-").isdigit() else v[0].lower()
                shop_items = [int(t.split(":")[0]) for t in v[1:] if t]
                d = int(loc[3]) if len(loc) > 3 else 0
                npcs[m].append((int(loc[1]), h - 1 - int(loc[2]), d, name, sprite_id, shop_items))
            elif kind in ("warp", "warp2"):
                # as npc.cpp: everything after the third tab, comments dropped ("#to_lhz\t\t1,1,..." has an empty field)
                rest = re.sub(r"/\*.*?\*/", "", "\t".join(parts[3:])).split("//")[0]
                v = [s.strip() for s in rest.split(",")]
                xs, ys, dest, dx, dy = int(v[0]), int(v[1]), v[2].lower(), int(v[3]), int(v[4])
                renewal_file = "re" in f.relative_to(a.rathena).parts
                if renewal_file != (m in RENEWAL_LAYOUT or dest in RENEWAL_LAYOUT):
                    continue
                x, y = int(loc[1]), int(loc[2])
                if dest in maps:
                    dw, dh = sizes[dest]
                    warps[m].append((x, h - 1 - y, xs, ys, dest, dx, dh - 1 - dy))
                else:
                    if not 0 <= dy < RA_ROW:
                        raise SystemExit(f"{m}: warp to {dest} {dx},{dy}: y out of range")
                    open_warps += 1
                    warps[m].append((x, h - 1 - y, xs, ys, dest, dx, RA_ROW | dy))

    # monsters used by the spawns
    # a checkout also has db/re/ and empty db/import/ files of the same names
    db_dir = a.rathena / "db" / "pre-re" if (a.rathena / "db" / "pre-re").is_dir() else a.rathena
    mob_db = {e["Id"]: e for f in find(db_dir, "mob_db.yml") for e in load_yaml_body(f)}
    used_ids = select_mob_ids(npc_files, maps, spawns, (a.rathena / "npc").exists())
    if a.all_sp_mobs:
        if not (a.rathena / SCRIPT_ROOT).is_file():
            raise SystemExit("--all-sp-mobs requires the pre-renewal script manifest")
        used_ids = extend_mob_ids(used_ids, npc_files, json.loads(a.catalog.read_text(encoding="utf-8")))

    mobs = []
    for i in used_ids:
        e = mob_db.get(i)
        if not e:
            raise SystemExit(f"mob {i} not in mob_db.yml")
        mobs.append(e)

    # items: starter consumables + drops + map shops + full pre-renewal equips & cards (AG-OM-01)
    item_db = {}
    equip_names = []
    card_names = []
    for name in ("item_db_usable.yml", "item_db_etc.yml", "item_db_equip.yml"):
        for f in find(db_dir, name):
            for e in load_yaml_body(f):
                aegis = e["AegisName"]
                item_db[aegis] = e
                if a.full_items and name == "item_db_equip.yml":
                    equip_names.append(aegis)
                elif a.full_items and e.get("Type") == "Card":
                    card_names.append(aegis)
    by_id = {e["Id"]: e for e in item_db.values()}
    shop_names = [by_id[i]["AegisName"] for m in maps for n in npcs[m] for i in n[5] if i in by_id]
    want = list(dict.fromkeys(STARTER_ITEMS + [d["Item"] for e in mobs for d in (e.get("Drops") or [])] +
                              shop_names + equip_names + card_names))
    items = [item_db[n] for n in want if n in item_db]
    known_ids = {e["Id"] for e in items}
    jobs = npc_job_names(a.rathena)
    missing_items = [n for n in want if n not in item_db]

    out_db = a.conv / "db"
    out_db.mkdir(parents=True, exist_ok=True)
    blob = bytearray(b"RMOB" + struct.pack("<H", len(mobs)))
    for e in mobs:
        mode = AI_MODE.get(str(e.get("Ai", "06")).zfill(2), 0)
        for k, on in (e.get("Modes") or {}).items():
            if k in MODE_BITS:
                mode = (mode | MODE_BITS[k]) if on else (mode & ~MODE_BITS[k])
        if e.get("Class") == "Boss":
            mode |= MODE_BITS["Detector"] | MODE_BITS["StatusImmune"] | MODE_BITS["KnockBackImmune"]
        drops = [(item_db[d["Item"]]["Id"], d["Rate"]) for d in (e.get("Drops") or []) if d["Item"] in item_db][:8]
        blob += struct.pack("<H", e["Id"]) + cstr(e["Name"], 24) + cstr(e["AegisName"].lower(), 24)
        blob += struct.pack("<HIHHHH", e.get("Level", 1), e.get("Hp", 1), e.get("Attack", 0), e.get("Attack2", 0),
                            e.get("Defense", 0), e.get("MagicDefense", 0))
        blob += struct.pack("<6B", *(min(255, e.get(k, 1 if k != "Int" else 0)) for k in ("Str", "Agi", "Vit", "Int", "Dex", "Luk")))
        blob += struct.pack("<IIHHHH", e.get("BaseExp", 0), e.get("JobExp", 0), e.get("WalkSpeed", 150),
                            e.get("AttackDelay", 0), e.get("AttackMotion", 0), e.get("DamageMotion", 0))
        blob += struct.pack("<7BI", e.get("AttackRange", 1), e.get("SkillRange", 10), e.get("ChaseRange", 12),
                            SIZE.get(e.get("Size", "Small"), 0),
                            RACE.get(e.get("Race", "Formless"), 0), ELEM.get(e.get("Element", "Neutral"), 0),
                            e.get("ElementLevel", 1), mode)
        blob += struct.pack("<B", len(drops))
        for k in range(8):
            blob += struct.pack("<HH", *(drops[k] if k < len(drops) else (0, 0)))
    (out_db / "mobs.rdb").write_bytes(bytes(blob))

    item_magic, encode_item = (b"RIT2", encode_item_v2) if a.full_items else (b"RITM", encode_item_v1)
    blob = bytearray(item_magic + struct.pack("<H", len(items)))
    for e in items:
        blob += encode_item(e)
    (out_db / "items.rdb").write_bytes(bytes(blob))
    (out_db / "sprites.txt").write_text("".join(e["AegisName"].lower() + "\n" for e in mobs), encoding="ascii", newline="\n")

    bgm = {}
    for line in a.mp3table.read_bytes().decode("euc-kr", "replace").splitlines():
        p = line.split("#")
        if len(p) >= 2 and p[0].lower().endswith(".rsw"):
            bgm[p[0].lower()[:-4]] = p[1].replace("\\", "/").split("/")[-1]
    npc_sprites = set()
    for m in maps:
        blob = bytearray(b"RINF" + cstr(bgm.get(m, ""), 16) + struct.pack("<H", len(spawns[m])))
        for s in spawns[m]:
            blob += struct.pack("<6H2I", *s)
        if len(warps[m]) > MAX_WARPS:
            raise SystemExit(f"{m}: {len(warps[m])} warps, the engine takes {MAX_WARPS} (RO_MAX_WARPS)")
        blob += struct.pack("<H", len(warps[m]))
        for x, y, xs, ys, dest, dx, dy in warps[m]:
            blob += struct.pack("<4H", x, y, xs, ys) + cstr(dest, 16) + struct.pack("<HH", dx, dy)
        blob += struct.pack("<H", len(npcs[m]))
        for x, y, d, name, sid, shop in npcs[m]:
            shop = [i for i in shop if i in known_ids][:32]
            spr = jobs.get(sid, "") if isinstance(sid, int) else (sid if sid in jobs.values() else "")
            if not spr:
                raise SystemExit(f"{m}: npc {name}: sprite id {sid} not in npc.hpp")
            npc_sprites.add(spr)
            blob += struct.pack("<HHB", x, y, d & 7) + cstr(name, 24) + cstr(spr, 24) + struct.pack("<B", len(shop))
            blob += struct.pack(f"<{len(shop)}H", *shop)
        (a.conv / "maps" / f"{m}.rinfo").write_bytes(bytes(blob))
        print(f"{m}: bgm {bgm.get(m, '-')}, {len(spawns[m])} spawn lines "
              f"({sum(s[1] for s in spawns[m])} monsters), {len(warps[m])} warps, {len(npcs[m])} shops")
    (out_db / "bgm.txt").write_text("".join(sorted({bgm[m] + "\n" for m in maps if bgm.get(m)})), encoding="ascii", newline="\n")
    (out_db / "npc_sprites.txt").write_text("".join(n + "\n" for n in sorted(npc_sprites)), encoding="ascii", newline="\n")
    (out_db / "item_ids.txt").write_text("".join(f"{e['Id']}\n" for e in items), encoding="ascii", newline="\n")
    print(f"mobs.rdb: {len(mobs)} monsters ({', '.join(e['Name'] for e in mobs)})")
    print(f"items.rdb: {len(items)} items; not in item_db: {missing_items or 'none'}; "
          f"warps to maps outside the given list (kept, not converted yet): {open_warps}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
