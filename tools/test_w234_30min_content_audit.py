#!/usr/bin/env python3
"""Offline regression checks for the W2/W3/W4 30-minute controller."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch

SRC = Path(__file__).with_name("w234_30min_content_audit.py")
spec = importlib.util.spec_from_file_location("w234", SRC)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class AuditRunnerTests(unittest.TestCase):
    def make_runner(self, folder):
        base = Path(folder)
        work = base / "fake_work"
        (work / "assets/maps").mkdir(parents=True)
        args = SimpleNamespace(repo=base, output=base / "output",
                               minutes=5, frame_ms=11500, ref="HEAD")
        runner = module.Runner(args)
        runner.work = work
        return runner, work

    def test_inventory_and_asset_header_validation(self):
        with tempfile.TemporaryDirectory() as td:
            r, work = self.make_runner(td)
            (work / "assets/maps/prontera.rmap").write_bytes(b"RMAP" + b"\0" * 8)
            (work / "assets/maps/prontera.rdec").write_bytes(b"RDE4" + b"\0" * 8)
            names = r.inventory()
            self.assertEqual(names, ["prontera"])
            r.asset_integrity()
            evidence = r.results["assets"]["integrity"]
            self.assertEqual(evidence["header_checked"], 2)
            self.assertEqual(evidence["header_failed"], 0)
            self.assertEqual(evidence["remaining_not_run"], 0)
            self.assertEqual(r.results["device"], "NOT_RUN")

    def test_corrupted_asset_creates_roadmap_work_package(self):
        with tempfile.TemporaryDirectory() as td:
            r, work = self.make_runner(td)
            (work / "assets/maps/prontera.rmap").write_bytes(b"NOPE")
            r.asset_integrity()
            self.assertEqual(r.results["assets"]["integrity"]["header_failed"], 1)
            self.assertEqual(r.results["findings"][0]["roadmap_issue"], 161)

    def test_exit_code_77_is_not_run(self):
        with tempfile.TemporaryDirectory() as td:
            r, _ = self.make_runner(td)
            test = r.step("synthetic skip", ["python3", "-c", "raise SystemExit(77)"])
            self.assertEqual(test["status"], "NOT_RUN")

    def test_nonzero_process_is_failure(self):
        with tempfile.TemporaryDirectory() as td:
            r, _ = self.make_runner(td)
            test = r.step("synthetic fail", ["python3", "-c", "raise SystemExit(3)"])
            self.assertEqual(test["status"], "FAIL")

    def test_issues_generate_handoff_not_premature_pass(self):
        with tempfile.TemporaryDirectory() as td:
            r, _ = self.make_runner(td)
            r.results["source_sha"] = "testrevision"
            module.output_issue(r.results["findings"], 160, "Memory pressure",
                "Map exceeds device limit", "Fix cache and retest", "sample")
            r.write_handoff()
            t = (r.out / "AGENT_HANDOFF.md").read_text()
            self.assertIn("issue #160", t)
            self.assertIn("Qwen", t)
            self.assertNotIn("PASS", t)

    def test_deadline_and_invalid_marker(self):
        with tempfile.TemporaryDirectory() as td:
            r, _ = self.make_runner(td)
            r.end = r.start - 1
            status = r.step("expired", ["python3", "-c", "print('not executed')"])
            self.assertEqual(status["status"], "NOT_RUN")

if __name__ == "__main__":
    unittest.main()
