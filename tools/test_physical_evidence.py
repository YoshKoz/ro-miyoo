"""Run: python3 -m unittest discover -s tools -p test_physical_evidence.py"""
import copy
import json
import tempfile
import unittest
from pathlib import Path

from check_physical_evidence import check


class EvidenceTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        (self.root / "log.txt").write_text("test evidence", encoding="utf-8")
        self.data = {
            "build": {"commit": "a" * 40, "binary_sha256": "b" * 64},
            "tester": "tester", "device": "device", "cpu_policy": "ondemand",
            "volume": "10",
            "checks": [
                {"id": f"P{i:02}", "status": "PASS", "session": "s1",
                 "start_s": 0, "end_s": 120, "physical_confirmed": True,
                 "observation": "observed", "evidence": ["log.txt"]}
                for i in range(1, 7)
            ],
        }

    def run_check(self, data=None):
        path = self.root / "result.json"
        path.write_text(json.dumps(self.data if data is None else data), encoding="utf-8")
        return check(path)

    def test_complete(self):
        self.assertEqual(self.run_check(), ([], 0))

    def test_functional_failure_still_complete(self):
        self.data["checks"][0]["status"] = "FAIL"
        self.assertEqual(self.run_check(), ([], 1))

    def test_incomplete(self):
        for mutate in (
            lambda d: d["checks"].pop(),
            lambda d: d["checks"][0].update(status="OPEN"),
            lambda d: d["checks"][0].update(physical_confirmed=False),
            lambda d: d["checks"][0].update(evidence=["missing"]),
            lambda d: d["checks"][0].update(evidence=["../outside"]),
            lambda d: d["checks"][0].update(observation=""),
            lambda d: d["checks"][0].update(id="P02"),
            lambda d: d["checks"][2].update(end_s=119),
            lambda d: d["build"].update(commit="unknown"),
            lambda d: d["checks"][0].update(start_s=float("nan")),
        ):
            data = copy.deepcopy(self.data)
            mutate(data)
            self.assertTrue(self.run_check(data)[0])

    def test_empty_file(self):
        (self.root / "log.txt").write_text("", encoding="utf-8")
        self.assertTrue(self.run_check()[0])

    def test_invalid_schema(self):
        with self.assertRaises(ValueError):
            self.run_check([])


if __name__ == "__main__":
    unittest.main()
