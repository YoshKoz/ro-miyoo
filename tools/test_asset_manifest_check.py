#!/usr/bin/env python3
"""Synthetic positive and negative tests for the asset lock checker."""
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import asset_manifest_check as checker

TOOLS = Path(__file__).resolve().parent
SCRIPT = TOOLS / "asset_manifest_check.py"


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class AssetManifestTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.assets = self.root / "assets"
        self.assets.mkdir()
        (self.assets / "maps").mkdir()
        self.files = {
            "maps/town.rmap": b"RMAP synthetic",
            "maps/town.rinfo": b"RINF synthetic",
        }
        for relative, content in self.files.items():
            (self.assets / relative).write_bytes(content)
        self.lock = {
            "schemaVersion": 1,
            "status": "ACCEPTED",
            "assetSet": {
                "id": "test-set",
                "revision": "1",
                "matchingGitCommit": "a" * 40,
                "grfSha256": "b" * 64,
                "rathenaCommit": "c" * 40,
                "rathenaWorkingTreeClean": True,
                "extractor": {"version": "test-1", "sha256": "d" * 64},
                "converterVersion": "converter-1",
                "requiredMapFormats": [".rmap", ".rinfo"],
                "maps": [{"name": "town"}],
                "outputChecksums": [
                    {"path": path, "sha256": digest(content)}
                    for path, content in self.files.items()
                ],
                "missingAssets": [],
                "optionalAssets": [],
                "deviatingAssets": [],
                "acceptedAiCorrections": [],
                "verification": {"date": "2026-12-01", "identity": "test", "status": "PASS"},
            },
        }

    def test_synthetic_complete_set_passes(self) -> None:
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual((status, errors), ("PASS", []))

    def test_blocked_lock_is_not_a_pass(self) -> None:
        blocked = {
            "schemaVersion": 1,
            "status": "BLOCKED",
            "blockingReasons": ["conflicting candidates"],
        }
        status, messages = checker.verify_manifest(blocked, self.assets)
        self.assertEqual(status, "BLOCKED")
        self.assertIn("conflicting candidates", messages)

    def test_cli_returns_blocked_exit_code_for_current_lock(self) -> None:
        lock_path = self.root / "blocked.json"
        lock_path.write_text(json.dumps({
            "schemaVersion": 1,
            "status": "BLOCKED",
            "blockingReasons": ["no accepted set"],
        }), encoding="utf-8")
        result = subprocess.run(
            [sys.executable, str(SCRIPT), "--manifest", str(lock_path),
             "--asset-root", str(self.assets)],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, 2)
        self.assertIn("BLOCKED", result.stderr)

    def test_changed_output_hash_fails(self) -> None:
        (self.assets / "maps/town.rmap").write_bytes(b"changed")
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual(status, "FAIL")
        self.assertTrue(any("SHA-256 mismatch" in error for error in errors))

    def test_missing_required_output_fails(self) -> None:
        (self.assets / "maps/town.rinfo").unlink()
        self.lock["assetSet"]["outputChecksums"] = [
            record for record in self.lock["assetSet"]["outputChecksums"]
            if not record["path"].endswith(".rinfo")
        ]
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual(status, "FAIL")
        self.assertTrue(any("required map output missing" in error for error in errors))

    def test_unregistered_extra_output_fails(self) -> None:
        (self.assets / "maps/extra.rmap").write_bytes(b"extra")
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual(status, "FAIL")
        self.assertTrue(any("unregistered asset file" in error for error in errors))

    def test_path_traversal_is_rejected(self) -> None:
        self.lock["assetSet"]["outputChecksums"][0]["path"] = "../outside.rmap"
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual(status, "FAIL")
        self.assertTrue(any("unsafe output path" in error for error in errors))

    def test_dirty_source_checkout_cannot_be_accepted(self) -> None:
        self.lock["assetSet"]["rathenaWorkingTreeClean"] = False
        status, errors = checker.verify_manifest(self.lock, self.assets)
        self.assertEqual(status, "FAIL")
        self.assertTrue(any("WorkingTreeClean" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
