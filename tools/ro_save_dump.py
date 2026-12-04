#!/usr/bin/env python3
"""Print map, zeny, HP, job, equipment, position, tick and inventory of ro-miyoo saves.

Independent of the engine and of any map/asset file, so a reviewer can check
fixture -> result deltas from a dossier on any host. Layout: ro_save()/ro_load()
in engine/core.c; constants are read from core.h, so RO_NAME_LEN, RO_MAX_INV and
RO_SAVE_VERSION follow the engine instead of being hardcoded here.

Every version the engine can still load is understood (v2..v11); the tool never
refuses a save the game would accept. A save newer than the newest layout this
tool knows is dumped from its stable prefix and flagged.

Every line ends with a layout= field that tells upstream saves from foreign ones
without guessing: "upstream-v10" and "upstream-v11" are files this engine writes,
"foreign-trailing-bytes" is a file with bytes after the last field this version
defines (for example the G14 layouts that reused the names v9 and v10), and
"newer-than-tool" is a version this tool does not know.

Usage: tools/ro_save_dump.py save.dat [...]
"""
import os
import re
import struct
import sys

HDR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "engine", "core.h")

# Newest save layout described here. A higher version number parses the same
# prefix (the fields below are appended in version order) and is flagged.
KNOWN_VERSION = 10   # v10 adds the early-game quest fields before the inventory

RO_MAX_STORAGE_DEFAULT = 32
RO_QUEST_TARGET_DEFAULT = 10

# RoJobId (engine/ro_jobs.h): the pre-renewal jobs this build can produce.
JOB_NAMES = {0: "Novice", 1: "Swordman", 2: "Mage", 3: "Archer",
             4: "Acolyte", 5: "Merchant", 6: "Thief", 7: "Knight"}

# v2 stored item *types*, not ids (engine/core.c v2_item()).
V2_ITEMS = {0: 0, 1: 501, 2: 503}


# Permanent RoVarScope values in engine/npcvm.h.
NPC_SCOPES = {3: "char", 4: "account", 5: "global"}

# Version 11 trailer (docs/save-migration.md): u16 chunk_count, then per chunk
# u16 tag, u32 payload_length, payload. The limits are RO_SAVE_MAX_CHUNKS and
# RO_SAVE_MAX_CHUNK_LEN in engine/core.h.
V11 = 11
CHUNK_TAGS = {1: "skills", 2: "cards", 3: "pet"}
MAX_CHUNKS = 32
MAX_CHUNK_LEN = 65536


def const(src, name):
    return int(re.search(r"#define %s\s+(\d+)" % name, src).group(1))


class TruncatedError(Exception):
    """Raised when the save payload ends before a field can be read."""


class Reader:
    """Little-endian cursor over the file bytes (mirrors Io in engine/core.c)."""

    def __init__(self, b):
        self.b, self.o = b, 0

    def take(self, fmt):
        size = struct.calcsize("<" + fmt)
        if self.o + size > len(self.b):
            raise TruncatedError(
                "need %d bytes at offset %d, only %d available" % (
                    size, self.o, len(self.b) - self.o))
        v = struct.unpack_from("<" + fmt, self.b, self.o)
        self.o += size
        return v[0] if len(v) == 1 else v

    def read_bytes(self, n):
        if self.o + n > len(self.b):
            raise TruncatedError(
                "need %d bytes at offset %d, only %d available" % (
                    n, self.o, len(self.b) - self.o))
        raw = self.b[self.o:self.o + n]
        self.o += n
        return raw

    def name(self, n):
        return self.read_bytes(n).split(b"\0", 1)[0].decode("ascii", "replace")


def read_npc_vars(r, name_len):
    # Save point, monsters and ground items precede the variable count in v9.
    r.read_bytes(name_len + struct.calcsize("<HH"))
    r.read_bytes(r.take("H") * struct.calcsize("<HffIBI"))
    r.read_bytes(r.take("H") * struct.calcsize("<Hff"))

    variables = []
    for _ in range(r.take("H")):
        scope, index, length = r.take("BIB")
        name = r.read_bytes(length).decode("ascii", "backslashreplace")
        is_string = r.take("B")
        if is_string == 1:
            value = repr(r.read_bytes(r.take("B")).decode("utf-8", "surrogateescape"))
        elif is_string == 0:
            value = str(r.take("i"))
        else:
            raise ValueError("invalid NPC variable type %d" % is_string)
        if scope not in NPC_SCOPES:
            raise ValueError("invalid NPC variable scope %d" % scope)
        variables.append("%s:%s[%d]=%s" % (NPC_SCOPES[scope], name, index, value))
    return variables


def read_chunks(r):
    """The version 11 trailer as one text token per chunk, in file order."""
    count = r.take("H")
    if count > MAX_CHUNKS:
        raise ValueError("the v11 trailer declares %d chunks" % count)
    chunks, seen = [], set()
    for _ in range(count):
        tag, length = r.take("H"), r.take("I")
        if length > MAX_CHUNK_LEN:
            raise ValueError("chunk 0x%04x declares %d bytes" % (tag, length))
        payload = Reader(r.read_bytes(length))
        name = CHUNK_TAGS.get(tag, "unknown")
        prefix = "duplicate-" if tag in seen else ""
        seen.add(tag)
        if name == "skills":
            points, active, n = payload.take("H"), payload.take("H"), payload.take("H")
            levels = ",".join("%dx%d" % (payload.take("H"), payload.take("B")) for _ in range(n)) or "-"
            text = "points=%d,active=%d,levels=%s" % (points, active, levels)
        elif name == "cards":
            ids = [payload.take("H") for _ in range(8)]
            text = "weapon=%s,armor=%s" % (",".join(map(str, ids[:4])), ",".join(map(str, ids[4:])))
        elif name == "pet":
            text = "egg=%d,intimacy=%d,hunger=%d" % (
                payload.take("H"), payload.take("H"), payload.take("H"))
        else:
            text = "tag=0x%04x,len=%d" % (tag, length)
        chunks.append("%s%s:%s" % (prefix, name, text))
    return chunks


def dump(path, name_len, max_inv, max_storage=RO_MAX_STORAGE_DEFAULT,
         quest_target=RO_QUEST_TARGET_DEFAULT):
    try:
        with open(path, "rb") as f:
            b = f.read()
    except OSError as e:
        return "%s: %s" % (path, e)
    if len(b) < 4:
        return "%s: truncated ROMS header" % path
    if b[:4] != b"ROMS":
        return "%s: not a ROMS save" % path
    if len(b) < 8:
        return "%s: truncated ROMS header" % path
    ver = struct.unpack_from("<I", b, 4)[0]
    if ver < 2:
        return "%s: save version %d is older than v2 (not loadable)" % (path, ver)
    r = Reader(b)
    try:
        r.take("4s")                     # magic
        r.take("I")                      # version, read above
        map_name = r.name(name_len) if ver >= 3 else "(v2: map from the load path)"
        tick = r.take("I")
        kills = r.take("I")
        x = r.take("f")
        y = r.take("f")
        r.take("B")                      # facing
        level = r.take("H")
        job_level = r.take("H")
        exp = r.take("I")
        for _ in range(6):               # str agi vit int dex luk
            r.take("H")
        hp = r.take("I")
        sp = r.take("I")
        gold = r.take("I")
        if ver >= 3:
            r.take("H")                  # status points
        if ver >= 4:
            r.take("B")                  # body colour
            r.take("B")                  # head colour
        watk = adef = None
        if ver >= 5:
            watk = r.take("H")
            adef = r.take("H")
        job = jexp = bash = eq_w = eq_a = None
        if ver >= 6:
            job = r.take("B")
            jexp = r.take("I")
            bash = r.take("B")
            eq_w = r.take("H")
            eq_a = r.take("H")
        extra = None
        if ver >= 7:
            # v7: shield, headgear, garment, footgear, accessory (RO_EQUIP_SHIELD..RO_EQUIP_ACC)
            extra = [r.take("H") for _ in range(5)]
        v8 = None
        if ver >= 8:
            # v8: refinement, compounded cards, weapon endow, sitting, ailment ticks, then Kafra storage
            v8 = {"refine_weapon": r.take("B"), "refine_armor": r.take("B"),
                  "card_weapon": r.take("H"), "card_armor": r.take("H"),
                  "weapon_ele": r.take("B"), "sitting": r.take("B"),
                  "ailments": [r.take("H") for _ in range(4)]}
            storage = []
            for _ in range(max_storage):
                sid, sn = r.take("H"), r.take("H")
                if sid:
                    storage.append("%dx%d" % (sid, sn))
            v8["storage"] = storage
        quest = None
        if ver >= 10:
            # v10: early-game quest (kill Porings for the Culvert Guard)
            quest = {"quest_state": r.take("B"), "quest_kills": r.take("H")}
        inv = []
        for i in range(max_inv):
            item = r.take("H") if ver >= 3 else V2_ITEMS.get(r.take("B"), 0)
            n = r.take("H")
            if item:
                inv.append("%d:%dx%d" % (i, item, n))
        npc_vars = read_npc_vars(r, name_len) if 9 <= ver <= V11 else None
        chunks = None
        if ver == V11:                      # a newer version may add fields before the trailer
            chunks = read_chunks(r)
    except TruncatedError as e:
        return "%s: truncated save payload (%s)" % (path, e)
    except struct.error as e:
        return "%s: truncated save payload (%s)" % (path, e)
    except ValueError as e:
        return "%s: invalid save payload (%s)" % (path, e)

    out = ["%s: v%d map=%s zeny=%d hp=%d sp=%d lv=%d jlv=%d exp=%d" % (
        os.path.basename(path), ver, map_name, gold, hp, sp, level, job_level, exp)]
    if job is not None:
        out.append("job=%s(%d) jexp=%d bash=%d" % (
            JOB_NAMES.get(job, "unknown"), job, jexp, bash))
    if watk is not None:
        out.append("atk=%d def=%d" % (watk, adef))
        if eq_w:
            out.append("weapon=%d" % eq_w)
        if eq_a:
            out.append("armor=%d" % eq_a)
        if extra is not None:
            for name, sid in zip(("shield", "head", "garment", "foot", "acc"), extra):
                if sid:
                    out.append("%s=%d" % (name, sid))
    if v8 is not None:
        out.append("refine=+%d/+%d cards=%d,%d ele=%d%s" % (
            v8["refine_weapon"], v8["refine_armor"], v8["card_weapon"], v8["card_armor"],
            v8["weapon_ele"], " sitting" if v8["sitting"] else ""))
        if any(v8["ailments"]):
            out.append("ailments=poison:%d stun:%d blind:%d curse:%d" % tuple(v8["ailments"]))
        if v8["storage"]:
            out.append("storage=%s" % " ".join(v8["storage"]))
    if quest is not None:
        state_names = {0: "not-started", 1: "in-progress", 2: "complete"}
        out.append("quest=%s %d/%d" % (
            state_names.get(quest["quest_state"], "unknown"), quest["quest_kills"], quest_target))
    out.append("pos=%.0f,%.0f tick=%d kills=%d inv=%s" % (
        x, y, tick, kills, " ".join(inv) if inv else "-"))
    if npc_vars is not None:
        out.append("npc_vars=%s" % (" ".join(npc_vars) if npc_vars else "-"))
        # CDX-06 compatibility: also offer the compact numeric-scope view.
        scope_numbers = {"char": 3, "account": 4, "global": 5}
        numeric_vars = []
        for entry in npc_vars:
            scope_name, _, rest = entry.partition(":")
            if scope_name in scope_numbers:
                numeric_vars.append("%d:%s" % (scope_numbers[scope_name], rest))
        out.append("vars=%s" % (" ".join(numeric_vars) if numeric_vars else "-"))
    if ver > KNOWN_VERSION:
        out.append("(note: version %d is newer than this tool's v%d layout; "
                   "fields added after v%d are not shown)" % (
                       ver, KNOWN_VERSION, KNOWN_VERSION))
    if ver > V11:
        layout = "newer-than-tool"
    elif ver < 9:
        layout = "upstream-v%d" % ver          # no variable block: trailing bytes cannot be told apart
    elif r.o != len(b):
        layout = "foreign-trailing-bytes"      # bytes after the last field this version defines
    else:
        layout = "upstream-v%d" % ver
    out.append("layout=%s" % layout)
    if chunks is not None:
        out.append("chunks=%s" % (" ".join(chunks) if chunks else "-"))
    return " ".join(out)


def main():
    if len(sys.argv) < 2:
        print("usage: tools/ro_save_dump.py save.dat [...]", file=sys.stderr)
        return 2
    with open(HDR) as f:
        src = f.read()
    name_len, max_inv = const(src, "RO_NAME_LEN"), const(src, "RO_MAX_INV")
    max_storage = const(src, "RO_MAX_STORAGE")
    m = re.search(r"#define RO_QUEST_PORING_TARGET\s+(\d+)", src)
    quest_target = int(m.group(1)) if m else RO_QUEST_TARGET_DEFAULT
    for path in sys.argv[1:]:
        print(dump(path, name_len, max_inv, max_storage, quest_target))
    return 0


if __name__ == "__main__":
    sys.exit(main())
