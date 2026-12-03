    def test_atlas_visibility(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            assets = Path(tmpdir)
            assets.mkdir()
            sprites_dir = assets / "sprites"
            sprites_dir.mkdir()

            # Write poring.rspr
            rspr_data = b"RSPR" + struct.pack("<3H", 1, 1, 24)
            # 24 entries of (HH, 4H4h)
            entry = struct.pack("<HH", 100, 1) + struct.pack("<4H4h", 0, 0, 1, 1, 0, 0, 0, 0)
            rspr_data += entry * 24
            (sprites_dir / "poring.rspr").write_bytes(rspr_data)

            # Write poring.png (1x1 RGBA with alpha 127)
            img = Image.new("RGBA", (1, 1), (0, 0, 0, 127))
            img.save(sprites_dir / "poring.png")

            # Run audit
            rows, errors, not_tested = audit.audit_sprites(assets, [(1002, "poring", 129, ())])

            # Assert initial state
            self.assertEqual(rows[0]["directions_checked"], 24)
            self.assertEqual(rows[0]["directions_missing"], 24)
            self.assertTrue(len(errors) > 0)

            # Overwrite fixture PNG with alpha 128
            img2 = Image.new("RGBA", (1, 1), (0, 0, 0, 128))
            img2.save(sprites_dir / "poring.png")

            # Re-run audit
            rows, errors, not_tested = audit.audit_sprites(assets, [(1002, "poring", 129, ())])

            # Assert fixed state
            self.assertEqual(rows[0]["directions_missing"], 0)
            self.assertEqual(errors, [])

            # Unlink fixture PNG
            (sprites_dir / "poring.png").unlink()

            # Re-run audit
            rows, errors, not_tested = audit.audit_sprites(assets, [(1002, "poring", 129, ())])

            # Assert not_tested is nonempty
            self.assertTrue(len(not_tested) > 0)
