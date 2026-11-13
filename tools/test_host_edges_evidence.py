#!/usr/bin/env python3
"""Mutation tests for inventory/economy evidence, independent of the game."""
import contextlib
import copy
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

from check_host_edges import validate

SOURCE = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else None


class EdgeEvidenceGate(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.run = "normal"
        self.result = json.loads((SOURCE / "normal-result.json").read_text())
        self.events = [json.loads(line) for line in
                       (SOURCE / "normal-trace.jsonl").read_text().splitlines()]

    def gate(self, *, reject=True, rc=0):
        (self.root / f"{self.run}-result.json").write_text(json.dumps(self.result))
        (self.root / f"{self.run}-trace.jsonl").write_text(
            "\n".join(json.dumps(event) for event in self.events))
        with contextlib.redirect_stdout(io.StringIO()):
            if reject:
                with self.assertRaises((AssertionError, KeyError, OSError, TypeError, ValueError)):
                    validate(self.root, rc, "stack", self.run)
            else:
                validate(self.root, rc, "stack", self.run)

    def test_real_result_is_accepted(self):
        self.gate(reject=False)

    def test_wrong_balance_is_rejected(self):
        self.events[-1]["gold"] += 25
        self.gate()

    def test_wrong_stack_is_rejected(self):
        self.events[-1]["potions"] = 1
        self.gate()

    def test_wrong_slot_count_is_rejected(self):
        self.events[-1]["slots"] = 24
        self.gate()

    def test_wrong_hp_is_rejected(self):
        self.events[-1]["hp"] = 14
        self.gate()

    def test_unexpected_movement_is_rejected(self):
        self.events[-1]["x"] += 6
        self.gate()

    def test_missing_observation_is_rejected(self):
        self.events = []
        self.gate()

    def test_old_other_case_is_rejected(self):
        self.result["case"] = "poor"
        self.gate()

    def test_old_other_run_is_rejected(self):
        self.result["run"] = "reload-1"
        self.gate()

    def test_incomplete_result_is_rejected(self):
        self.result["status"] = "BLOCKED"
        self.gate()

    def test_missing_check_is_rejected(self):
        self.result["checks"].pop()
        self.gate()

    def test_duplicate_check_is_rejected(self):
        self.result["checks"].append(copy.deepcopy(self.result["checks"][0]))
        self.gate()

    def test_driver_failure_is_rejected(self):
        self.gate(rc=1)

    def test_real_cold_result_is_accepted(self):
        self.run = "reload-1"
        self.result = json.loads((SOURCE / "reload-1-result.json").read_text())
        self.events = [json.loads(line) for line in
                       (SOURCE / "reload-1-trace.jsonl").read_text().splitlines()]
        self.gate(reject=False)

    def test_boolean_schema_is_rejected(self):
        self.result["schema"] = True
        self.gate()


if __name__ == "__main__":
    if SOURCE is None:
        sys.exit("usage: test_host_edges_evidence.py <successful-stack-case-directory>")
    unittest.main()
