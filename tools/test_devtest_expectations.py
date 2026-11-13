#!/usr/bin/env python3
"""The old Bash IFS parser is retired; assert exact whole-inventory semantics."""
import unittest
from device_evidence import parse_save, validate_shop


class ShopExpectationTests(unittest.TestCase):
    def state(self, inv):
        return {"map": "prt_in", "gold": 10, "inv": inv}

    def test_empty_inventory(self):
        validate_shop("S05", self.state({}), self.state({}), 50)

    def test_nonempty_inventory_rejected(self):
        with self.assertRaises(ValueError):
            validate_shop("S05", self.state({}), self.state({"501": 1}), 50)

    def test_extra_inventory_is_not_a_substring_match(self):
        parsed = parse_save("dump map=prt_in zeny=10 hp=44/44 pos=1,2 inv=0:501x1 \n")
        self.assertEqual(parsed["inv"], {"501": 1})
        with self.assertRaises(ValueError):
            validate_shop("S05", self.state({}), parsed, 50)


if __name__ == "__main__":
    unittest.main()
