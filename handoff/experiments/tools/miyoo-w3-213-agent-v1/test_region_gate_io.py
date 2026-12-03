#!/usr/bin/env python3
"""Issue #213: immutable synthetic I/O and malformed-catalogue regression gates.

Uses the genuine RMAP/RINF binary headers and no proprietary client content.
"""
from __future__ import annotations

import contextlib
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
import region_gate  # noqa: E402


def valid_rmap() -> bytes:
    return b"RMAP" + struct.pack("<HH", 3, 3) + b"\x00" * 9


def valid_rinfo() -> bytes:
    # Header, BGM[16], spawn-count=0, warp-count=0, NPC-count=0.
    return b"RINF" + b"\x00" * 16 + struct.pack("<HHH", 0, 0, 0)


def valid_catalog() -> dict:
    return {"maps": {"town": {
        "warps_out": [], "spawns": [], "shops": [], "npcs": {},
    }}}


class RegionGateIOTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.maps = self.root / "maps"
        self.maps.mkdir()
        (self.maps / "town.rmap").write_bytes(valid_rmap())
        (self.maps / "town.rinfo").write_bytes(valid_rinfo())
        self.catalog = self.root / "catalog.json"
        self.catalog.write_text(json.dumps(valid_catalog()), encoding="utf-8")

    def gate(self, catalog: Path | None = None):
        return region_gate.gate(self.maps, "town", ["town"], catalog or self.catalog)

    def assert_reported_failure(self, report, check, expected):
        self.assertEqual(report["verdict"], "FAIL", report)
        section = report["checks"][check]
        self.assertEqual(section["verdict"], "FAIL", section)
        detail = " ".join(section.get("failures", [])) + " " + section.get("reason", "")
        self.assertIn(expected, detail)

    def test_valid_synthetic_map_and_catalog_pass(self):
        report = self.gate()
        self.assertEqual(report["verdict"], "PASS", report)
        self.assertTrue(all(c["verdict"] == "PASS" for c in report["checks"].values()))

    def test_missing_catalog_retains_not_run_semantics(self):
        report = self.gate(self.root / "missing.json")
        self.assertEqual(report["verdict"], "NOT RUN", report)
        self.assertEqual(report["checks"]["catalog"]["verdict"], "NOT RUN")

    def test_unreadable_rmap_reports_files_failure(self):
        with mock.patch.object(region_gate, "read_rmap", side_effect=PermissionError("town.rmap: permission denied")):
            report = self.gate()
        self.assert_reported_failure(report, "files", "town.rmap")

    def test_unreadable_rinfo_reports_files_failure(self):
        with mock.patch.object(region_gate, "read_rinfo", side_effect=PermissionError("town.rinfo: permission denied")):
            report = self.gate()
        self.assert_reported_failure(report, "files", "town.rinfo")

    def test_map_removed_between_stat_and_read_reports_files_failure(self):
        with mock.patch.object(region_gate, "read_rmap", side_effect=FileNotFoundError("town.rmap: gone during read")):
            report = self.gate()
        self.assert_reported_failure(report, "files", "town.rmap")

    def test_malformed_catalog_json_reports_catalog_failure(self):
        self.catalog.write_text('{"maps":', encoding="utf-8")
        report = self.gate()
        self.assert_reported_failure(report, "catalog", "catalog")

    def test_empty_existing_catalog_reports_failure(self):
        self.catalog.write_bytes(b"")
        report = self.gate()
        self.assert_reported_failure(report, "catalog", "catalog")

    def test_catalog_permission_denied_reports_failure(self):
        with mock.patch.object(region_gate, "catalog_counts", side_effect=PermissionError("catalog.json: permission denied")):
            report = self.gate()
        self.assert_reported_failure(report, "catalog", "permission denied")

    def test_catalog_removed_during_read_reports_failure(self):
        with mock.patch.object(region_gate, "catalog_counts", side_effect=FileNotFoundError("catalog.json: gone during read")):
            report = self.gate()
        self.assert_reported_failure(report, "catalog", "gone during read")

    def test_cli_malformed_catalog_writes_error_json_without_traceback(self):
        self.catalog.write_text("{invalid JSON", encoding="utf-8")
        report_path = self.root / "report.json"
        args = ["--maps-dir", str(self.maps), "--catalog", str(self.catalog),
                "--start", "town", "--out", str(report_path), "town"]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as err:
            exit_code = region_gate.main(args)
        self.assertEqual(exit_code, 1)
        self.assertNotIn("Traceback", err.getvalue())
        self.assertTrue(report_path.is_file())
        result = json.loads(report_path.read_text(encoding="utf-8"))
        self.assert_reported_failure(result, "catalog", "catalog")

    def test_cli_valid_catalog_existing_exit_and_report(self):
        report_path = self.root / "report.json"
        args = ["--maps-dir", str(self.maps), "--catalog", str(self.catalog),
                "--start", "town", "--out", str(report_path), "town"]
        with contextlib.redirect_stdout(io.StringIO()):
            exit_code = region_gate.main(args)
        self.assertEqual(exit_code, 0)
        self.assertEqual(json.loads(report_path.read_text(encoding="utf-8"))["verdict"], "PASS")


if __name__ == "__main__":
    unittest.main()
