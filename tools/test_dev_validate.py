#!/usr/bin/env python3
"""Exercise the validator without compiling the game or staging client files."""
import json
import os
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import dev_validate as validate


class ValidationTests(unittest.TestCase):
    def test_results_and_reports(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            env = validate.build_env()
            results = []
            for code, required, expected in [
                (0, True, "PASS"), (3, True, "FAIL"),
                (77, False, "NOT RUN"), (77, True, "BLOCKED"),
            ]:
                name = f"check-{len(results)}"
                message = f"{name}: NOT RUN" if code == 77 else "evidence"
                command = [sys.executable, "-c", f"print({message!r}); raise SystemExit({code})"]
                row = validate.run_check(out, env, name, command, "test", required)
                self.assertEqual((row["status"], row["exit_code"]), (expected, code))
                self.assertEqual((out / row["log"]).read_text(), message + "\n")
                results.append(row)
            missing = validate.run_check(out, env, "missing", ["unused"], "test",
                                         required=True, unavailable="missing dependency")
            self.assertEqual((missing["status"], missing["log"]), ("BLOCKED", None))
            self.assertEqual(validate.exit_code([results[0], results[2]]), 0)
            for row in (results[1], results[3], missing):
                self.assertEqual(validate.exit_code([row]), 1)
            # Content returns the failed-check count, which can coincide with 77.
            command = [sys.executable, "-c", "print('FAIL content'); raise SystemExit(77)"]
            row = validate.run_check(out, env, "content", command, "test", required=True)
            self.assertEqual((row["status"], row["exit_code"]), ("FAIL", 77))
            self.assertEqual(validate.write_report(out, "host", {}, results), 1)
            report = json.loads((out / "report.json").read_text())
            self.assertEqual(report["checks"], results)
            self.assertIn("[log](check-0.log)", (out / "summary.md").read_text())

    def test_mode_and_missing_inputs(self):
        with tempfile.TemporaryDirectory() as temp, \
             patch.object(validate, "ROOT", Path(temp)), \
             patch.object(validate.shutil, "which", return_value="/tool"), \
             patch.object(validate.subprocess, "run", return_value=SimpleNamespace(returncode=0, stdout="prontera prt_fild01")):
            # Control only actual build invocations while retaining planner and status handling.
            env = validate.build_env()
            repo = {"head": "test"}
            for mode, expected in [("host", "NOT RUN"), ("content", "BLOCKED")]:
                rows = validate.validate(Path(temp), mode, repo, env)
                by_name = {row["name"]: row for row in rows}
                self.assertEqual(by_name["core"]["status"], "PASS")
                self.assertEqual(by_name["arm"]["status"], "NOT RUN")
                for name in ("content", "ui", "shops"):
                    self.assertEqual(by_name[name]["status"], expected)
                    self.assertIsNone(by_name[name]["exit_code"])

    def test_existing_diagnostics(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            env = validate.build_env()
            skip = "test_decor: NOT RUN (optional dependency)"
            command = [sys.executable, "-c", f"print({skip!r})"]
            row = validate.run_check(out, env, "core", command, "test", required=True)
            self.assertEqual(row["reported_skips"], [skip])
            self.assertEqual(row["status"], "PASS")
            diagnostic = "LeakSanitizer has encountered a fatal error."
            command = [sys.executable, "-c", f"print({diagnostic!r}); raise SystemExit(1)"]
            row = validate.run_check(out, env, "core", command, "test", required=True)
            self.assertEqual((row["status"], row["exit_code"]), ("BLOCKED", 1))
            self.assertEqual(validate.exit_code([row]), 1)
            # Content returns the failed-check count, which can coincide with 77.
            command = [sys.executable, "-c", "print('FAIL content'); raise SystemExit(77)"]
            row = validate.run_check(out, env, "content", command, "test", required=True)
            self.assertEqual((row["status"], row["exit_code"]), ("FAIL", 77))

    def test_sensitive_env_not_forwarded(self):
        with patch.dict(os.environ, {"GH_TOKEN": "secret", "RO_DATA": "/private"}):
            env = validate.build_env()
        self.assertNotIn("GH_TOKEN", env)
        self.assertNotIn("RO_DATA", env)
        self.assertIn("-Werror", env["EXTRA_CFLAGS"])


if __name__ == "__main__":
    unittest.main()
