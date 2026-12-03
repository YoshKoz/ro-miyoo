import contextlib
import io
import json
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ro_monster_audit as audit


class TestRoMonsterAudit(unittest.TestCase):
    def test_read_items(self):
        for magic, size in [(b"RITM", 41), (b"RIT2", 80)]:
            with tempfile.TemporaryDirectory() as tmpdir:
                path = Path(tmpdir) / "items.bin"
                # magic (4 bytes) + struct.pack("<HH", 1, 909) (4 bytes) + padding
                payload = magic + struct.pack("<HH", 1, 909) + bytes(size - 2)
                path.write_bytes(payload)
                self.assertEqual(audit.read_items(path), [909])

                # Append one byte to trigger ValueError
                with open(path, "ab") as f:
                    f.write(b"\x00")
                with self.assertRaises(ValueError):
                    audit.read_items(path)

    def test_binary_findings(self):
        # Test case 1: Invalid item 999 and high rate 10001
        findings = audit.binary_findings(
            [(1002, "poring", 129, ((999, 10001),))],
            [909]
        )
        self.assertEqual(set(finding["code"] for finding in findings), {"missing_loot_item", "rate_too_high"})

        # Test case 2: Two repeated valid 909 loot entries yields []
        findings = audit.binary_findings(
            [(1002, "poring", 129, ((909, 1), (909, 10000)))],
            [909]
        )
        self.assertEqual(set(finding["code"] for finding in findings), set())


    def test_atlas_visibility(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            assets = Path(tmpdir)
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

    def test_blocked_spawn_area(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            path = Path(tmpdir) / "prt_fild06.rinfo"
            path.write_bytes(b"RINF" + bytes(16) + struct.pack("<H6H2IHH", 1, 1080, 15, 1, 1, 0, 0, 900000, 450000, 0, 0))
            grid = (3, 3, bytes(9))
            findings = audit.spawn_area_findings(path, grid)
            self.assertEqual([f["code"] for f in findings], ["spawn_area_blocked"])
            data = bytearray(grid[2])
            data[4] = 1
            self.assertEqual(audit.spawn_area_findings(path, (3, 3, bytes(data))), [])

    def test_plant_spawn_diagnostic_fully_blocked(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            path = Path(tmpdir) / "prt_fild06.rinfo"
            path.write_bytes(b"RINF" + bytes(16) + struct.pack("<H6H2IHH", 1, 1080, 15, 1, 1, 0, 0, 900000, 450000, 0, 0))
            grid = (3, 3, bytes(9))
            diag = audit.plant_spawn_diagnostic(path, grid, mob_id=1080)
            self.assertEqual(diag["result"], "cannot_be_placed")
            self.assertEqual(diag["requested_count"], 15)
            self.assertEqual(diag["observed_count"], 0)
            self.assertEqual(diag["spawn_coords"], (1, 1))
            self.assertEqual(diag["area_bounds"], (1, 1, 1, 1))
            self.assertEqual(diag["grid_size"], (3, 3))
            self.assertEqual(diag["walkable_cells"], 0)
            self.assertEqual(diag["passability"], "fully_blocked")
            self.assertIn("prt_fild06.rinfo", diag["provenance"]["source"])
            self.assertEqual(diag["provenance"]["format"], "RINF")

def run_audit(argv):
    """Call the tool's main() with an explicit argv; return (exit code, stderr)."""
    old_argv = sys.argv
    err = io.StringIO()
    try:
        sys.argv = ["ro_monster_audit.py"] + argv
        with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
            rc = audit.main()
    finally:
        sys.argv = old_argv
    return rc, err.getvalue()


class TestCommandLine(unittest.TestCase):
    def test_unreadable_inputs_exit_2_and_write_no_verdict(self):
        """Nothing is proven about a set whose catalogue cannot be read: exit 2, not 0 and not 1."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "assets" / "db").mkdir(parents=True)
            (root / "assets" / "maps").mkdir(parents=True)
            out = root / "report.json"
            rc, _ = run_audit(["--assets", str(root / "assets"), "--catalog", str(root / "absent.json"),
                               "--rathena", str(root / "no-rathena"), "--json", str(out)])
            self.assertEqual(rc, 2)
            report = json.loads(out.read_text())
            self.assertEqual([e["code"] for e in report["errors"]], ["input_error"])
            self.assertIn("inputs", report)

    def test_a_report_path_that_exists_is_refused(self):
        """Evidence is not overwritten: an existing report path is an error, not a silent replace."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "assets" / "db").mkdir(parents=True)
            (root / "assets" / "maps").mkdir(parents=True)
            catalog = root / "catalog.json"
            catalog.write_text(json.dumps({"maps": {}}), encoding="utf-8")
            out = root / "report.json"
            out.write_text("keep me", encoding="utf-8")
            rc, err = run_audit(["--assets", str(root / "assets"), "--catalog", str(catalog),
                                 "--rathena", str(root / "no-rathena"), "--json", str(out)])
            self.assertEqual(rc, 1)
            self.assertIn("exists", err.lower() + out.read_text().lower())
            self.assertEqual(out.read_text(encoding="utf-8"), "keep me")

    def test_blocked_spawn_area_carries_the_diagnostic(self):
        """A blocked area must arrive with coordinates, walkability and provenance, not a sentence."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            maps = root / "assets" / "maps"
            maps.mkdir(parents=True)
            (root / "assets" / "db").mkdir()
            # One spawn row for mob 1080 over a 3x3 map whose every cell is blocked.
            (maps / "prt_fild06.rinfo").write_bytes(
                b"RINF" + bytes(16) + struct.pack("<H6H2I", 1, 1080, 15, 1, 1, 1, 1, 0, 0))
            # cell & 3 == 0 is GRASS (walkable); 1 is WALL, so every cell here is blocked.
            (maps / "prt_fild06.rmap").write_bytes(
                b"RMAP" + struct.pack("<HH", 3, 3) + bytes([1] * 9))
            grid = audit.region_gate.read_rmap(maps / "prt_fild06.rmap")
            self.assertEqual(list(grid[2]), [0] * 9)
            findings = audit.spawn_area_findings(maps / "prt_fild06.rinfo", grid)
            self.assertEqual([f["code"] for f in findings], ["spawn_area_blocked"])
            diag = audit.plant_spawn_diagnostic(maps / "prt_fild06.rinfo", grid)
            self.assertEqual(diag["result"], "cannot_be_placed")
            self.assertEqual(diag["area_bounds"], (0, 0, 2, 2))
            self.assertEqual(diag["walkable_cells"], 0)
            self.assertIn("provenance", diag)


if __name__ == "__main__":
    unittest.main()
