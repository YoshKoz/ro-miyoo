#!/usr/bin/env python3
"""Tests for tools/asset_gate.py. Synthetic bytes only; no client data needed.

Run: python3 tools/test_asset_gate.py
"""
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import asset_gate  # noqa: E402

W, H = 40, 30


def rmap():
    return b"RMAP" + struct.pack("<HH", W, H) + b"\0" * 16


def rinfo():
    return b"RINF"


def type_rec(w=16, h=32, ax=8, ay=30, flags=0, fw=0, fd=0):
    return struct.pack("<7H", w, h, ax, ay, flags, fw, fd)


def rde3(types, insts):
    return b"RDE3" + struct.pack("<HH", len(types), len(insts)) + b"".join(types) + b"".join(insts)


def rde4(types, insts):
    """types: (views, records-without-views)."""
    body = b"".join(struct.pack("<H", v) + b"".join(recs) for v, recs in types)
    return b"RDE4" + struct.pack("<HH", len(types), len(insts)) + body + b"".join(insts)


def inst(typ=0, x=5.0, y=6.0, scale=100, lift=0):
    return struct.pack("<HffHh", typ, x, y, scale, lift)


class Decor(unittest.TestCase):
    def check(self, blob):
        return asset_gate.rdec_class(blob, W, H)

    def test_current_versions_pass(self):
        self.assertEqual(self.check(rde3([type_rec()], [inst()]))[0], asset_gate.OK)
        self.assertEqual(self.check(rde4([(8, [type_rec()] * 8)], [inst()]))[0], asset_gate.OK)

    def test_rde2_is_legacy_not_malformed(self):
        verdict, detail = self.check(b"RDE2" + struct.pack("<HH", 1, 0) + type_rec())
        self.assertEqual(verdict, asset_gate.LEGACY)
        self.assertIn("regenerate", detail)

    def test_truncation_and_length_mismatch(self):
        good = rde3([type_rec()], [inst()])
        self.assertEqual(self.check(good[:-1])[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(good + b"\0")[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(b"RDE3")[0], asset_gate.MALFORMED)

    def test_bad_view_count_and_flat_multi_view(self):
        self.assertEqual(self.check(rde4([(7, [type_rec()] * 7)], []))[0], asset_gate.MALFORMED)
        flat = type_rec(flags=asset_gate.DEC_FLAT, fw=100, fd=100)
        self.assertEqual(self.check(rde4([(8, [flat] * 8)], []))[0], asset_gate.MALFORMED)

    def test_type_and_instance_bounds(self):
        self.assertEqual(self.check(rde3([type_rec(w=8, h=8, ax=9, ay=8)], []))[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(rde3([type_rec(flags=0x80)], []))[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(rde3([type_rec(flags=asset_gate.DEC_FLAT)], []))[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(rde3([type_rec()], [inst(x=W + 1)]))[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(rde3([type_rec()], [inst(typ=2)]))[0], asset_gate.MALFORMED)
        self.assertEqual(self.check(rde3([type_rec()], [inst(scale=0)]))[0], asset_gate.MALFORMED)

    def test_unknown_magic(self):
        self.assertEqual(self.check(b"RDE1" + b"\0" * 8)[0], asset_gate.MALFORMED)


class MapSet(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.conv = Path(self.tmp.name)
        (self.conv / "maps").mkdir()

    def tearDown(self):
        self.tmp.cleanup()

    def put(self, name, **files):
        for ext, blob in files.items():
            (self.conv / "maps" / (name + ext)).write_bytes(blob)

    def test_installed_partial_missing(self):
        self.put("a", **{".rmap": rmap(), ".rinfo": rinfo()})
        self.put("b", **{".rmap": rmap()})
        rows = {r["map"]: r["status"] for r in asset_gate.build_report(self.conv, ["a", "b", "c"])["maps"]}
        self.assertEqual(rows, {"a": "INSTALLED", "b": "PARTIAL", "c": "MISSING"})

    def test_stale_rde2_keeps_the_set_incomplete(self):
        self.put("a", **{".rmap": rmap(), ".rinfo": rinfo(), ".rdec": b"RDE2" + struct.pack("<HH", 1, 0) + type_rec()})
        report = asset_gate.build_report(self.conv, ["a"])
        self.assertEqual(report["counts"]["INSTALLED"], 1)     # the map loads, so it is installed
        self.assertEqual(report["decor_bad"], 1)               # but its decor is stale
        self.assertEqual(report["status"], "ASSET_GATE_INCOMPLETE")

    def test_complete_set(self):
        self.put("a", **{".rmap": rmap(), ".rinfo": rinfo(), ".rdec": rde3([type_rec()], [inst()])})
        self.assertEqual(asset_gate.build_report(self.conv, ["a"])["status"], "ASSET_GATE_COMPLETE")


if __name__ == "__main__":
    unittest.main(verbosity=2)
