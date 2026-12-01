#!/usr/bin/env python3
"""Synthetic positive and negative tests for Git asset-storage policy."""
from __future__ import annotations

import hashlib
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import check_asset_storage as policy


class AssetStorageTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.lock = {
            "schemaVersion": 1,
            "status": "BLOCKED",
            "assetSet": {
                "id": "test-set",
                "revision": "1",
                "matchingGitCommit": "a" * 40,
                "grfSha256": "b" * 64,
                "rathenaCommit": "c" * 40,
                "rathenaWorkingTreeClean": True,
                "extractor": {"version": "test-1", "sha256": "d" * 64},
                "converterVersion": "converter-1",
                "requiredMapFormats": [".rmap"],
                "maps": [{"name": "town"}],
                "outputChecksums": [{"path": "maps/town.rmap", "sha256": "e" * 64}],
                "missingAssets": [],
                "optionalAssets": [],
                "deviatingAssets": [],
                "acceptedAiCorrections": [],
                "verification": {"identity": "test", "status": "PASS"},
            },
        }

    def write_patch(self, name: str = "asset-patches/fix.patch", data: bytes = b"map correction") -> str:
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        return digest

    def test_no_asset_payload_needs_no_repository_visibility_decision(self) -> None:
        errors = policy.validate_asset_files(self.root, ["README.md"], "unknown", self.lock)
        self.assertEqual(errors, [])

    def test_private_registered_small_patch_passes(self) -> None:
        digest = self.write_patch()
        self.lock["status"] = "ACCEPTED"
        self.lock["assetSet"]["acceptedAiCorrections"] = [
            {"path": "asset-patches/fix.patch", "sha256": digest}
        ]
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "private", self.lock
        )
        self.assertEqual(errors, [])

    def test_public_repository_rejects_asset_payload(self) -> None:
        self.write_patch()
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "public", self.lock
        )
        self.assertTrue(any("private repository" in error for error in errors))

    def test_unknown_visibility_rejects_asset_payload(self) -> None:
        self.write_patch()
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "unknown", self.lock
        )
        self.assertTrue(any("private repository" in error for error in errors))

    def test_unaccepted_or_unregistered_patch_fails(self) -> None:
        self.write_patch()
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "private", self.lock
        )
        self.assertTrue(any("ACCEPTED" in error for error in errors))
        self.assertTrue(any("checksum is missing" in error for error in errors))

    def test_accepted_status_without_source_identity_fails(self) -> None:
        self.write_patch()
        sparse_lock = {
            "schemaVersion": 1,
            "status": "ACCEPTED",
            "assetSet": {
                "acceptedAiCorrections": [
                    {"path": "asset-patches/fix.patch", "sha256": hashlib.sha256(
                        b"map correction"
                    ).hexdigest()}
                ]
            },
        }
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "private", sparse_lock
        )
        self.assertTrue(any("matchingGitCommit" in error for error in errors))
        self.assertTrue(any("grfSha256" in error for error in errors))

    def test_patch_hash_mismatch_fails(self) -> None:
        self.write_patch()
        self.lock["status"] = "ACCEPTED"
        self.lock["assetSet"]["acceptedAiCorrections"] = [
            {"path": "asset-patches/fix.patch", "sha256": "0" * 64}
        ]
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "private", self.lock
        )
        self.assertTrue(any("checksum differs" in error for error in errors))

    def test_source_data_grf_and_saves_are_never_allowed(self) -> None:
        for path in ("data.grf", "assets/data.grf", "asset-patches/data.grf", "save.dat"):
            with self.subTest(path=path):
                errors = policy.validate_asset_files(self.root, [path], "private", self.lock)
                self.assertTrue(errors)

    def test_generated_asset_directories_are_not_git_locations(self) -> None:
        for path in ("data/maps/prontera.rmap", "assets/maps/prontera.rmap"):
            with self.subTest(path=path):
                errors = policy.validate_asset_files(self.root, [path], "private", self.lock)
                self.assertTrue(any("not a Git location" in error for error in errors))

    def test_client_format_outside_asset_patch_directory_fails(self) -> None:
        for path in ("misc/prontera.rmap", "playtest-results/prontera.rmap"):
            with self.subTest(path=path):
                errors = policy.validate_asset_files(self.root, [path], "private", self.lock)
                self.assertTrue(
                    any("must be reviewed under asset-patches" in error for error in errors)
                )

    def test_lfs_filter_and_pointer_are_rejected(self) -> None:
        digest = self.write_patch(data=b"version https://git-lfs.github.com/spec/v1\n")
        self.lock["status"] = "ACCEPTED"
        self.lock["assetSet"]["acceptedAiCorrections"] = [
            {"path": "asset-patches/fix.patch", "sha256": digest}
        ]
        errors = policy.validate_asset_files(
            self.root, ["asset-patches/fix.patch"], "private", self.lock,
            {"asset-patches/fix.patch"},
        )
        self.assertTrue(any("Git LFS filters" in error for error in errors))
        self.assertTrue(any("LFS pointer" in error for error in errors))

    def test_file_size_limit_is_enforced(self) -> None:
        self.write_patch(data=b"123456")
        with patch.object(policy, "MAX_ASSET_FILE_BYTES", 5):
            errors = policy.validate_asset_files(
                self.root, ["asset-patches/fix.patch"], "private", self.lock
            )
        self.assertTrue(any("per-file limit" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
