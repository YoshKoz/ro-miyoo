#!/usr/bin/env python3
"""Host-only regression for the actual devtest shop-row parser; never uses SSH."""
from pathlib import Path
import re
import subprocess
import unittest

SOURCE = (Path(__file__).resolve().parent / "devtest.sh").read_text()
READER = re.search(r"IFS='(.)' read -r id fx map keys expect", SOURCE)
ROWS = re.findall(r'^\s*"(S0[1-6].*)"$', SOURCE, re.MULTILINE)


def parsed_expectation(row):
    if READER is None:
        raise ValueError("shop reader not found")
    return subprocess.check_output(
        ["bash", "-c",
         'IFS="$1" read -r id fx map keys expect <<< "$2"; printf "%s" "$expect"',
         "shop-parser", READER.group(1), row], text=True)


def matches(expectation, output):
    # Same Bash matcher as shops(), including its delimiter appended to the dump.
    return subprocess.run(
        ["bash", "-c",
         'IFS=";" read -ra parts <<< "$1"; '
         'for part in "${parts[@]}"; do '
         'case "$2|" in *"$part"*) ;; *) exit 1 ;; esac; done',
         "shop-match", expectation, output], check=False).returncode == 0


class ShopExpectationTests(unittest.TestCase):
    def test_all_six_rows_preserve_their_expectations(self):
        self.assertEqual(len(ROWS), 6)
        for row in ROWS:
            with self.subTest(row=row[:3]):
                expected = row.split(READER.group(1), 4)[4]
                self.assertEqual(parsed_expectation(row), expected)

    def test_s05_accepts_empty_inventory(self):
        row = next(row for row in ROWS if row.startswith("S05"))
        self.assertTrue(matches(parsed_expectation(row), "zeny=10 hp=44/44 inv="))

    def test_s05_rejects_nonempty_inventory(self):
        row = next(row for row in ROWS if row.startswith("S05"))
        self.assertFalse(matches(parsed_expectation(row),
                                 "zeny=10 hp=44/44 inv=0:501x1 "))


if __name__ == "__main__":
    unittest.main()
