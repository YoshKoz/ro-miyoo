#!/usr/bin/env python3
from __future__ import annotations

import unittest

import check_asset_storage as policy


class AssetStorageTests(unittest.TestCase):
    def test_code_and_non_payload_metadata_are_allowed(self) -> None:
        errors = policy.validate_tracked_paths([
            "README.md",
            "engine/core.c",
            "tools/ro_assets.sh",
            "config/assets.lock.json",
            "docs/sources.md",
        ])
        self.assertEqual(errors, [])

    def test_asset_patch_directory_is_never_allowed(self) -> None:
        paths = (
            "asset-patches/fix.patch",
            "asset-patches/map.rmap",
            "asset-patches/note.txt",
        )
        for path in paths:
            with self.subTest(path=path):
                errors = policy.validate_tracked_paths([path])
                self.assertTrue(any("must stay outside Git" in error for error in errors))

    def test_source_and_derived_asset_directories_are_rejected(self) -> None:
        paths = (
            "data/maps/town.rmap",
            "assets/sprites/poring.png",
            "data.grf",
            "assets/data.grf",
            "misc/data.gpf",
            "misc/assets/opaque.bin",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assertTrue(policy.validate_tracked_paths([path]))

    def test_known_client_formats_are_rejected_anywhere(self) -> None:
        paths = (
            "misc/prontera.rmap",
            "playtest-results/prontera.rmap",
            "sprites/poring.png",
            "audio/theme.ogg",
            "fonts/client.ttf",
        )
        for path in paths:
            with self.subTest(path=path):
                errors = policy.validate_tracked_paths([path])
                self.assertTrue(any("client game data" in error for error in errors))

    def test_only_approved_documentation_screenshots_are_allowed(self) -> None:
        self.assertEqual(
            policy.validate_tracked_paths(sorted(policy.DOCUMENTATION_SCREENSHOTS)),
            [],
        )
        errors = policy.validate_tracked_paths(["docs/media/new-gameplay.png"])
        self.assertTrue(any("client game data" in error for error in errors))

    def test_saves_and_credentials_are_rejected(self) -> None:
        paths = ("save.dat", "save.dat.s1", ".env", "keys/client.pem", "id_ed25519")
        for path in paths:
            with self.subTest(path=path):
                self.assertTrue(policy.validate_tracked_paths([path]))

    def test_unsafe_paths_are_rejected(self) -> None:
        paths = ("../data.grf", "/absolute/data.grf", "folder\\data.grf")
        for path in paths:
            with self.subTest(path=path):
                errors = policy.validate_tracked_paths([path])
                self.assertTrue(any("unsafe tracked path" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
