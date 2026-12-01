#!/usr/bin/env python3
"""Classify a converted map set the way the engine will actually load it.

The engine accepts only `RDE3`/`RDE4` decoration files (engine/assets.c:
`ro_rdec_parse`) and reads a map as a pair of `.rmap` (walk grid) plus
`.rinfo` (spawns, warps, NPCs). Older `RDE2` files still on disk from an
earlier converter pass are therefore *not* a map that renders with decor:
they are a map whose decorations the engine silently drops. This tool makes
that difference explicit instead of counting the file as present.

Read-only: nothing under data/ or assets/ is written or moved.

  tools/asset_gate.py --conv data/conv --maps "prontera prt_fild08 prt_in"
  tools/asset_gate.py --conv assets --maps-file assets/maps.wanted.txt --json gate.json

Per map it reports INSTALLED, PARTIAL (a required companion is missing) or
MISSING, and every decoration file it finds is classified OK,
LEGACY_UNSUPPORTED (`RDE2`, regenerate it) or MALFORMED (a converter bug).

Exit codes keep the two different claims apart:

  0  ASSET_GATE_COMPLETE      every wanted map installed, no legacy/malformed decor
  3  ASSET_GATE_INCOMPLETE    every check ran, and the set is short (the runner is fine)
  2  could not run            bad arguments or no maps/ directory

So a build log may say `RUNNER_EXECUTION_PASS` (rc 0 or 3) while the set is not
complete. A gate run is never a visual or device verdict: it reads file formats.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

MAX_ASSET_BYTES = 32 * 1024 * 1024
MAX_DECOR_TYPES = 1024
MAX_DECOR_INST = 4096
MAX_DECOR_LIFT = 2000
DEC_FLAT, DEC_WALL = 1, 2
# The engine needs the walk grid and the map's spawn/warp/NPC block; ground and
# decor are optional (a map without them loads, it just draws no ground art).
REQUIRED = (".rmap", ".rinfo")

OK, LEGACY, MALFORMED = "OK", "LEGACY_UNSUPPORTED", "MALFORMED"


def rmap_size(path):
    """(w, h) from the RMAP header, or None when the header is not an RMAP."""
    with path.open("rb") as f:
        b = f.read(8)
    if len(b) < 8 or b[:4] != b"RMAP":
        return None
    return struct.unpack_from("<HH", b, 4)


def rdec_class(b, max_x, max_y):
    """Mirror engine/assets.c ro_rdec_parse: (verdict, detail)."""
    if len(b) < 8:
        return MALFORMED, "shorter than the 8-byte header"
    if len(b) > MAX_ASSET_BYTES:
        return MALFORMED, "larger than the 32 MiB asset cap"
    magic = b[:4]
    if magic == b"RDE2":
        return LEGACY, "RDE2 layout, engine reads RDE3/RDE4 only: regenerate from the GRF"
    if magic not in (b"RDE3", b"RDE4"):
        return MALFORMED, "not an RDE3/RDE4 file (%r)" % magic
    directional = magic == b"RDE4"
    nt, ni = struct.unpack_from("<HH", b, 4)
    if not 1 <= nt <= MAX_DECOR_TYPES:
        return MALFORMED, "n_types %d outside 1..%d" % (nt, MAX_DECOR_TYPES)
    if ni > MAX_DECOR_INST:
        return MALFORMED, "n_inst %d above %d" % (ni, MAX_DECOR_INST)
    if not directional and len(b) != 8 + nt * 14 + ni * 14:
        return MALFORMED, "RDE3 length %d != 8 + %d*14 + %d*14" % (len(b), nt, ni)
    q = 8
    flags0 = []
    for k in range(nt):
        views = 1
        if directional:
            if len(b) - q < 2:
                return MALFORMED, "type %d: truncated views field" % k
            (views,) = struct.unpack_from("<H", b, q)
            q += 2
            if views not in (1, 8, 16):
                return MALFORMED, "type %d: views %d not 1, 8 or 16" % (k, views)
        for v in range(views):
            if len(b) - q < 14:
                return MALFORMED, "type %d view %d: truncated record" % (k, v)
            w, h, ax, ay, flags, fw, fd = struct.unpack_from("<7H", b, q)
            q += 14
            if not w or not h or w > 2048 or h > 2048 or ax > w or ay > h:
                return MALFORMED, "type %d view %d: %dx%d anchor %d,%d out of bounds" % (k, v, w, h, ax, ay)
            if flags & ~(DEC_FLAT | DEC_WALL):
                return MALFORMED, "type %d view %d: unknown flags 0x%x" % (k, v, flags)
            if (flags & DEC_FLAT) and (not fw or not fd or fw > 2000 or fd > 2000):
                return MALFORMED, "type %d view %d: flat model without a usable footprint" % (k, v)
            if views > 1 and (flags & DEC_FLAT):
                return MALFORMED, "type %d view %d: a flat model cannot have multiple views" % (k, v)
            if directional and (w > 1024 or h > 1024):
                return MALFORMED, "type %d view %d: %dx%d above the 1024 directional cap" % (k, v, w, h)
            if v:
                if flags != flags0[k]:
                    return MALFORMED, "type %d view %d: flags differ from view 0" % (k, v)
            else:
                flags0.append(flags)
    if len(b) - q != ni * 14:
        return MALFORMED, "%d bytes after the types, expected %d instances * 14" % (len(b) - q, ni)
    for k in range(ni):
        typ, x, y, scale, lift = struct.unpack_from("<HffHh", b, q)
        q += 14
        if typ >= nt:
            return MALFORMED, "instance %d: type %d >= n_types %d" % (k, typ, nt)
        if not (0 <= x <= max_x and 0 <= y <= max_y):
            return MALFORMED, "instance %d: position %.1f,%.1f outside the %dx%d map" % (k, x, y, max_x, max_y)
        if not 1 <= scale <= 1000 or not -MAX_DECOR_LIFT <= lift <= MAX_DECOR_LIFT:
            return MALFORMED, "instance %d: scale %d lift %d out of range" % (k, scale, lift)
    return OK, "%s, %d types, %d instances" % (magic.decode(), nt, ni)


def inspect_map(conv, name):
    """One map's status and its per-file findings."""
    maps = conv / "maps"
    row = {"map": name, "status": "MISSING", "missing": [], "decor": []}
    have = {ext: (maps / (name + ext)).is_file() for ext in (".rmap", ".rinfo", ".rgnd", ".rdec")}
    row["missing"] = [ext for ext in REQUIRED if not have[ext]]
    if have[".rmap"] and have[".rinfo"]:
        row["status"] = "INSTALLED"
    elif any(have.values()):
        row["status"] = "PARTIAL"
    if have[".rmap"]:
        size = rmap_size(maps / (name + ".rmap"))
        row["rmap"] = "RMAP %dx%d" % size if size else "MALFORMED header"
    if have[".rdec"]:
        size = rmap_size(maps / (name + ".rmap")) if have[".rmap"] else None
        verdict, detail = rdec_class((maps / (name + ".rdec")).read_bytes(), size[0] if size else 0,
                                    size[1] if size else 0)
        row["decor"].append({"file": name + ".rdec", "verdict": verdict, "detail": detail})
    return row


def build_report(conv, wanted):
    rows = [inspect_map(conv, m) for m in wanted]
    decor = [d for r in rows for d in r["decor"]]
    counts = {s: sum(1 for r in rows if r["status"] == s) for s in ("INSTALLED", "PARTIAL", "MISSING")}
    bad_decor = [d for d in decor if d["verdict"] != OK]
    complete = counts["INSTALLED"] == len(rows) and not bad_decor
    return {
        "conv": str(conv),
        "desired": len(rows),
        "status": "ASSET_GATE_COMPLETE" if complete else "ASSET_GATE_INCOMPLETE",
        "counts": counts,
        "decor_checked": len(decor),
        "decor_bad": len(bad_decor),
        "maps": rows,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--conv", required=True, type=Path, help="converted root (holds maps/)")
    ap.add_argument("--maps", default="", help="wanted maps, space separated")
    ap.add_argument("--maps-file", type=Path, help="file with one wanted map per line")
    ap.add_argument("--json", type=Path, help="write the full report here")
    a = ap.parse_args()
    wanted = a.maps.split()
    if a.maps_file:
        wanted += [ln.strip() for ln in a.maps_file.read_text().splitlines() if ln.strip() and not ln.startswith("#")]
    wanted = list(dict.fromkeys(wanted))
    if not wanted:
        print("asset_gate: no maps requested", file=sys.stderr)
        return 2
    if not (a.conv / "maps").is_dir():
        print("asset_gate: %s has no maps/ directory" % a.conv, file=sys.stderr)
        return 2
    report = build_report(a.conv, wanted)
    for r in report["maps"]:
        extra = ""
        if r["status"] == "PARTIAL":
            extra = " missing " + ",".join(r["missing"])
        elif r["status"] == "MISSING":
            extra = " not converted"
        print("%-9s %s%s" % (r["status"], r["map"], extra))
        for d in r["decor"]:
            if d["verdict"] != OK:
                print("          %s: %s %s" % (d["verdict"], d["file"], d["detail"]))
    c = report["counts"]
    print("%s: %d desired, %d installed, %d partial, %d missing, decor %d checked / %d bad" % (
        report["status"], report["desired"], c["INSTALLED"], c["PARTIAL"], c["MISSING"],
        report["decor_checked"], report["decor_bad"]))
    if a.json:
        a.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return 0 if report["status"] == "ASSET_GATE_COMPLETE" else 3


if __name__ == "__main__":
    sys.exit(main())
