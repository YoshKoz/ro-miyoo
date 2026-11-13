#!/usr/bin/env python3
"""Negative tests of the evidence gate, using the successful real host run."""
import contextlib
import copy
import io
import json
from pathlib import Path
import tempfile
import unittest
import sys

from check_host_loop import validate

SOURCE = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else None


class EvidenceGate(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.result = json.loads((SOURCE / "result.json").read_text())
        self.trace = (SOURCE / "trace.jsonl").read_text()

    def check_gate(self, *, rc=0, reject=True):
        (self.root / "result.json").write_text(json.dumps(self.result))
        (self.root / "trace.jsonl").write_text(self.trace)
        with contextlib.redirect_stdout(io.StringIO()):
            if reject:
                with self.assertRaises((AssertionError, ValueError, KeyError, OSError, TypeError)):
                    validate(self.root, rc, "none")
            else:
                validate(self.root, rc, "none")

    def test_real_success_is_accepted(self):
        self.check_gate(reject=False)

    def test_nonzero_game_driver_is_rejected(self):
        self.check_gate(rc=1)

    def test_timeout_is_rejected(self):
        self.check_gate(rc=124)

    def test_missing_checkpoint_is_rejected(self):
        self.result["checks"].pop()
        self.check_gate()

    def test_duplicate_checkpoint_is_rejected(self):
        self.result["checks"].append(copy.deepcopy(self.result["checks"][0]))
        self.check_gate()

    def test_empty_checks_do_not_pass_vacuously(self):
        self.result["checks"] = []
        self.check_gate()

    def test_failed_assertion_cannot_claim_pass(self):
        self.result["checks"][0]["passed"] = False
        self.check_gate()

    def test_blocked_is_not_success(self):
        self.result["status"] = "BLOCKED"
        self.check_gate()

    def test_string_false_is_not_a_boolean(self):
        self.result["checks"][0]["passed"] = "false"
        self.check_gate()

    def test_unknown_schema_is_rejected(self):
        self.result["schema"] = 999
        self.check_gate()

    def test_device_label_cannot_be_claimed(self):
        self.result["environment"] = "miyoo"
        self.check_gate()

    def test_missing_result_is_rejected(self):
        with self.assertRaises(OSError):
            validate(self.root, 0, "none")

    def test_truncated_trace_is_rejected(self):
        self.trace = self.trace[:-20]
        self.check_gate()

    def test_missing_warp_in_trace_is_rejected(self):
        lines = self.trace.splitlines()
        self.trace = "\n".join(line for line in lines if '"map":"field"' not in line)
        self.check_gate()

    def test_wrong_final_balance_is_rejected(self):
        lines = [json.loads(line) for line in self.trace.splitlines()]
        lines[-1]["gold"] = 1000
        self.trace = "\n".join(json.dumps(line) for line in lines)
        self.check_gate()


class ColdEvidenceGate(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.result = json.loads((SOURCE / "reload-result.json").read_text())
        self.events = [json.loads(line) for line in
                       (SOURCE / "reload-trace.jsonl").read_text().splitlines()]

    def gate(self, *, reject=True, rc=0):
        (self.root / "reload-result.json").write_text(json.dumps(self.result))
        (self.root / "reload-trace.jsonl").write_text(
            "\n".join(json.dumps(event) for event in self.events))
        with contextlib.redirect_stdout(io.StringIO()):
            if reject:
                with self.assertRaises((AssertionError, ValueError, KeyError, OSError, TypeError)):
                    validate(self.root, rc, "verify-reload")
            else:
                validate(self.root, rc, "verify-reload")

    def test_real_reload_is_accepted(self):
        self.gate(reject=False)

    def test_reload_wrong_gold_is_rejected(self):
        self.events[-1]["gold"] = 1000
        self.gate()

    def test_reload_wrong_potion_count_is_rejected(self):
        self.events[-1]["potions"] = 99
        self.gate()

    def test_reload_empty_trace_is_rejected(self):
        self.events = []
        self.gate()

    def test_reload_wrong_map_is_rejected(self):
        self.events[-1]["map"] = "store"
        self.gate()

    def test_reload_missing_checkpoint_is_rejected(self):
        self.result["checks"].pop()
        self.gate()

    def test_reload_duplicate_checkpoint_is_rejected(self):
        self.result["checks"].append(copy.deepcopy(self.result["checks"][0]))
        self.gate()

    def test_reload_driver_error_is_rejected(self):
        self.gate(rc=1)


if __name__ == "__main__":
    if SOURCE is None:
        sys.exit("usage: test_host_evidence.py <successful-case-directory>")
    unittest.main()
