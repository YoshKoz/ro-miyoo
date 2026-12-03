#!/usr/bin/env python3
"""Issue #212: trusted converted-map inventory tests, no private client data.

This test is injected into an ephemeral worktree *before* Swift sees the task.
The model may edit only tools/mapcheck.py; this test is immutable during the run.
"""
from __future__ import annotations

import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
import mapcheck  # noqa: E402


def catalog() -> dict:
    return {
        "maps": {
            name: {"warps_out": [], "spawns": [], "shops": []}
            for name in ("town", "field", "castle")
        },
        "totals": {"maps_content": 3},
        "reference": {"rathena_commit": "synthetic", "grf_sha256": ""},
    }


def valid_rinfo() -> bytes:
    return b"RINF" + b"\x00" * 16 + struct.pack("<HHH", 0, 0, 0)


class MapcheckInventoryTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.conv = Path(self.tmp.name) / "conv"
        self.maps = self.conv / "maps"
        self.cat = catalog()

    def write(self, name: str, suffix: str, data: bytes = b"RMAP") -> None:
        self.maps.mkdir(parents=True, exist_ok=True)
        (self.maps / (name + suffix)).write_bytes(data)

    def cli(self) -> tuple[subprocess.CompletedProcess, dict]:
        catfile = Path(self.tmp.name) / "catalog.json"
        catfile.write_text(json.dumps(self.cat), encoding="utf-8")
        out = Path(self.tmp.name) / "result.json"
        p = subprocess.run(
            [sys.executable, str(TOOLS / "mapcheck.py"), "--catalog", str(catfile),
             "--conv", str(self.conv), "--json", str(out)],
            capture_output=True, text=True, cwd=ROOT, timeout=15,
        )
        self.assertNotIn("Traceback", p.stderr, p.stderr)
        self.assertTrue(out.is_file(), f"missing JSON: {p.stderr}")
        return p, json.loads(out.read_text(encoding="utf-8"))

    def test_existing_rinfo_only_mode_remains_supported(self) -> None:
        self.write("town", ".rinfo", valid_rinfo())
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(errors, [])
        self.assertEqual([x["map"] for x in rows], ["town"])

    def test_valid_rmap_rinfo_pairs_pass(self) -> None:
        for name in ("town", "field"):
            self.write(name, ".rmap")
            self.write(name, ".rinfo", valid_rinfo())
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(errors, [])
        self.assertEqual([x["map"] for x in rows], ["field", "town"])

    def test_rmap_without_metadata_is_a_failure(self) -> None:
        self.write("town", ".rmap")
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(rows, [])
        self.assertTrue(any("town.rinfo" in error for error in errors), errors)

    def test_missing_metadata_errors_have_stable_sort_order(self) -> None:
        for name in ("town", "castle", "field"):
            self.write(name, ".rmap")
        self.write("field", ".rinfo", valid_rinfo())
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual([x["map"] for x in rows], ["field"])
        self.assertEqual(len(errors), 2, errors)
        self.assertIn("castle.rinfo", errors[0])
        self.assertIn("town.rinfo", errors[1])

    def test_empty_maps_directory_is_failure(self) -> None:
        self.maps.mkdir(parents=True)
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(rows, [])
        self.assertTrue(errors, "empty converted maps directory must not return success")

    def test_missing_maps_directory_is_failure(self) -> None:
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(rows, [])
        self.assertTrue(errors, "nonexistent converted maps directory must fail")

    def test_invalid_maps_directory_parent_is_failure(self) -> None:
        self.conv.write_text("this is not a directory", encoding="utf-8")
        rows, errors = mapcheck.check_conv(self.cat, self.conv)
        self.assertEqual(rows, [])
        self.assertTrue(errors, "invalid converted input must fail")

    def test_cli_rmap_only_fails_and_reports_json(self) -> None:
        self.write("town", ".rmap")
        p, obj = self.cli()
        self.assertEqual(p.returncode, 1, p.stdout + p.stderr)
        self.assertEqual(obj["mode"], "conv")
        self.assertEqual(obj["rows"], [])
        self.assertTrue(any("town.rinfo" in e for e in obj["errors"]), obj)

    def test_cli_empty_maps_fails_and_reports_json(self) -> None:
        self.maps.mkdir(parents=True)
        p, obj = self.cli()
        self.assertEqual(p.returncode, 1, p.stdout + p.stderr)
        self.assertEqual(obj["rows"], [])
        self.assertTrue(obj["errors"])

    def test_cli_valid_rinfo_only_preserves_json_schema(self) -> None:
        self.write("town", ".rinfo", valid_rinfo())
        p, obj = self.cli()
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        self.assertEqual(set(obj), {"mode", "rows", "errors"})
        self.assertEqual(obj["mode"], "conv")
        self.assertEqual(obj["errors"], [])
        self.assertEqual([r["map"] for r in obj["rows"]], ["town"])


if __name__ == "__main__":
    unittest.main()
