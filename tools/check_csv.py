#!/usr/bin/env python3
"""Check that every row of each CSV has as many fields as its header.

Usage: tools/check_csv.py file.csv [...]   (exit 1 on any mismatch)
"""
import csv
import sys

bad = 0
for path in sys.argv[1:]:
    with open(path, newline="") as f:
        rows = list(csv.reader(f))
    if not rows:
        print(f"{path}: empty")
        bad += 1
        continue
    n = len(rows[0])
    for i, row in enumerate(rows[1:], start=2):
        if len(row) != n:
            print(f"{path}:{i}: {len(row)} fields, header has {n}")
            bad += 1
    print(f"{path}: {len(rows) - 1} rows x {n} columns")
sys.exit(1 if bad else 0)
