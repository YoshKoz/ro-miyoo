import unittest
from pathlib import Path
import struct
import tempfile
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
        # Test case 1: Invalid item 999 and high rate 1002
        findings = audit.binary_findings(
            [(1002, "poring", 129, ((999, 10001),))],
            [909]
        )
        self.assertEqual(findings, {"missing_loot_item", "rate_too_high"})

        # Test case 2: Two repeated valid 909 loot entries yields []
        findings = audit.binary_findings(
            [(1002, "poring", 129, ((909, 1), (909, 10000)))],
            [909]
        )
        self.assertEqual(set(finding["code"] for finding in findings), set())


if __name__ == "__main__":
    unittest.main()
END_REVIEW
