#!/usr/bin/env python3
"""Issue #208: RINF parser/CLI failure-mode regressions (synthetic data only).

The fixtures follow tools/ro_db.py's exact RINF layout. They contain no GRF,
commercial client bytes, or private save files. The expected RED cases are
intentionally committed before the local agent's production-code patch.
"""
from __future__ import annotations

import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
import mapcheck  # noqa: E402


def rinfo(*, spawns=(), warps=(), npcs=()) -> bytes:
    """Use the genuine converter's SPAWN(20), WARP(28), NPC(54+n*2)."""
    blob = bytearray(b"RINF" + b"\0" * 16)
    blob += struct.pack("<H", len(spawns))
    for spawn in spawns:
        blob += struct.pack("<6H2I", *spawn)
    blob += struct.pack("<H", len(warps))
    for dest in warps:
        d = dest.encode("ascii")[:15].ljust(16, b"\0")
        blob += struct.pack("<4H", 1, 2, 1, 1) + d + struct.pack("<HH", 5, 6)
    blob += struct.pack("<H", len(npcs))
    for shop_items in npcs:
        blob += struct.pack("<HHB", 3, 4, 2)
        blob += b"merchant\0".ljust(24, b"\0")
        blob += b"4_f_02\0".ljust(24, b"\0")
        blob += struct.pack("<B", len(shop_items))
        blob += struct.pack(f"<{len(shop_items)}H", *shop_items)
    return bytes(blob)


def catalog() -> dict:
    return {
        "maps": {
            "town": {
                "warps_out": [[1, 2, "town", 5, 6]],
                "spawns": [[1002, 2]],
                "shops": [["merchant"]],
            },
        },
        "totals": {"maps_content": 1},
        "reference": {"rathena_commit": "fixture", "grf_sha256": ""},
    }


class TestMapcheckRinfo(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "town.rinfo"

    def write(self, data: bytes) -> Path:
        self.path.write_bytes(data)
        return self.path

    def test_valid_real_format_records(self) -> None:
        self.write(rinfo(spawns=[(1002, 2, 0, 0, 4, 5, 1000, 2000)],
                         warps=["town", "field"], npcs=[[501, 502], []]))
        got = mapcheck.read_rinfo(self.path)
        self.assertEqual(got, {"spawns": [[1002, 2]], "warps": ["town", "field"], "shops": 2})

    def test_invalid_magic_rejected(self) -> None:
        self.write(b"RINX" + b"\0" * 50)
        with self.assertRaisesRegex(ValueError, "RINF"):
            mapcheck.read_rinfo(self.path)

    def test_truncated_spawn_reports_context(self) -> None:
        full = rinfo(spawns=[(1002, 2, 0, 0, 4, 5, 1000, 2000)])
        self.write(full[:22 + 15])
        with self.assertRaisesRegex(ValueError, "(?i)truncat.*spawn|spawn.*truncat"):
            mapcheck.read_rinfo(self.path)

    def test_truncated_warp_reports_context(self) -> None:
        full = rinfo(warps=["town"])
        self.write(full[:24 + 25])
        with self.assertRaisesRegex(ValueError, "(?i)truncat.*warp|warp.*truncat"):
            mapcheck.read_rinfo(self.path)

    def test_truncated_npc_header_is_not_indexerror(self) -> None:
        full = rinfo(npcs=[[501]])
        self.write(full[:26 + 53])
        with self.assertRaisesRegex(ValueError, "(?i)truncat.*NPC|NPC.*truncat"):
            mapcheck.read_rinfo(self.path)

    def test_truncated_shop_item_ids_report_context(self) -> None:
        full = rinfo(npcs=[[501, 502]])
        self.write(full[:-1])
        with self.assertRaisesRegex(ValueError, "(?i)truncat.*(NPC|shop)|(NPC|shop).*truncat"):
            mapcheck.read_rinfo(self.path)

    def test_full_record_with_trailing_bytes_is_rejected(self) -> None:
        self.write(rinfo() + b"JUNK")
        with self.assertRaisesRegex(ValueError, "trailing"):
            mapcheck.read_rinfo(self.path)

    def test_unreadable_rinfo_does_not_crash_audit(self) -> None:
        folder = Path(self.temp.name) / "conv" / "maps"
        folder.mkdir(parents=True)
        (folder / "town.rinfo").write_bytes(rinfo())
        with mock.patch.object(Path, "read_bytes", side_effect=PermissionError("permission denied")):
            rows, errors = mapcheck.check_conv(catalog(), folder.parent)
        self.assertEqual(rows, [])
        self.assertTrue(any("permission denied" in e for e in errors), errors)

    def test_cli_writes_json_error_instead_of_traceback(self) -> None:
        conv = Path(self.temp.name) / "conv"
        (conv / "maps").mkdir(parents=True)
        (conv / "maps" / "town.rinfo").write_bytes(rinfo(npcs=[[501]])[:26 + 53])
        catfile = Path(self.temp.name) / "catalog.json"
        catfile.write_text(json.dumps(catalog()), encoding="utf-8")
        output = Path(self.temp.name) / "out.json"
        cmd = [sys.executable, str(TOOLS / "mapcheck.py"), "--catalog", str(catfile),
               "--conv", str(conv), "--json", str(output)]
        proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=15)
        self.assertEqual(proc.returncode, 1, proc.stderr)
        self.assertNotIn("Traceback", proc.stderr)
        self.assertTrue(output.exists(), "Expected explicit JSON error report")
        obj = json.loads(output.read_text(encoding="utf-8"))
        self.assertEqual(obj["rows"], [])
        self.assertTrue(any("town.rinfo" in e for e in obj["errors"]), obj)

    def test_cli_valid_fixture_writes_existing_json_schema(self) -> None:
        conv = Path(self.temp.name) / "conv"
        (conv / "maps").mkdir(parents=True)
        (conv / "maps" / "town.rinfo").write_bytes(rinfo(
            spawns=[(1002, 2, 0, 0, 4, 5, 1000, 2000)], warps=["town"], npcs=[[501]]))
        catfile = Path(self.temp.name) / "catalog.json"
        catfile.write_text(json.dumps(catalog()), encoding="utf-8")
        output = Path(self.temp.name) / "out.json"
        cmd = [sys.executable, str(TOOLS / "mapcheck.py"), "--catalog", str(catfile),
               "--conv", str(conv), "--json", str(output)]
        proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=15)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        obj = json.loads(output.read_text(encoding="utf-8"))
        self.assertEqual(obj["mode"], "conv")
        self.assertEqual(obj["errors"], [])
        self.assertEqual(obj["rows"][0]["map"], "town")
        self.assertEqual(obj["rows"][0]["warps"], [1, 1])
        self.assertEqual(obj["rows"][0]["spawns"], [1, 1])
        self.assertEqual(obj["rows"][0]["shops"], [1, 1])


if __name__ == "__main__":
    unittest.main()
