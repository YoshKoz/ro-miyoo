#!/usr/bin/env python3
"""Regression tests for local pre-push selection and cache invalidation."""
import multiprocessing
import os
from pathlib import Path
import sys
import tempfile
import time
import unittest

from prepush_ci import FULL_JOBS, _exclusive_lock, make_cache_key, select_jobs


def _hold_lock(path, events, worker_id):
    with _exclusive_lock(Path(path)):
        started = time.monotonic()
        events.put(("start", worker_id, started))
        time.sleep(0.15)
        events.put(("end", worker_id, time.monotonic()))


class TestSelection(unittest.TestCase):
    def test_documentation_only_changes_run_lint(self):
        self.assertEqual(
            select_jobs(["docs/local-ci.md", "README.md"]),
            (("lint", "lint", ""),),
        )

    def test_non_documentation_changes_run_every_job(self):
        for path in ("engine/core.c", "tools/board.py", ".gitattributes", ".github/workflows/lint.yml"):
            with self.subTest(path=path):
                self.assertEqual(select_jobs([path]), FULL_JOBS)

    def test_uncertain_base_and_empty_diff_run_every_job(self):
        self.assertEqual(select_jobs(["docs/local-ci.md"], base_known=False), FULL_JOBS)
        self.assertEqual(select_jobs([]), FULL_JOBS)

    def test_pull_requests_always_run_every_job(self):
        self.assertEqual(
            select_jobs(["docs/local-ci.md"], event_name="pull_request"),
            FULL_JOBS,
        )


class TestCacheKey(unittest.TestCase):
    def key(self, **overrides):
        identity = {
            "commit": "a" * 40,
            "workflow_fingerprint": "workflow-a",
            "test_inputs_fingerprint": "inputs-a",
            "toolchain_fingerprint": "toolchain-a",
            "runner_fingerprint": "runner-a",
            "jobs": FULL_JOBS,
        }
        identity.update(overrides)
        return make_cache_key(**identity)

    def test_identical_inputs_reuse_the_same_key(self):
        self.assertEqual(self.key(), self.key())

    def test_commit_workflows_test_inputs_toolchain_and_runner_invalidate(self):
        baseline = self.key()
        for changed in (
            {"commit": "b" * 40},
            {"workflow_fingerprint": "workflow-b"},
            {"test_inputs_fingerprint": "inputs-b"},
            {"toolchain_fingerprint": "toolchain-b"},
            {"runner_fingerprint": "runner-b"},
            {"jobs": (("lint", "lint", ""),)},
        ):
            with self.subTest(changed=changed):
                self.assertNotEqual(baseline, self.key(**changed))


@unittest.skipUnless(sys.platform.startswith("linux") and os.name == "posix", "requires WSL/Linux flock")
class TestConcurrencyLock(unittest.TestCase):
    def test_only_one_process_holds_a_validation_lock_at_a_time(self):
        with tempfile.TemporaryDirectory() as directory:
            path = str(Path(directory, "same-validation.lock"))
            events = multiprocessing.Queue()
            workers = [
                multiprocessing.Process(target=_hold_lock, args=(path, events, worker_id))
                for worker_id in range(2)
            ]
            for worker in workers:
                worker.start()
            for worker in workers:
                worker.join(timeout=5)
                self.assertEqual(worker.exitcode, 0)
            messages = [events.get(timeout=1) for _ in range(4)]
            intervals_by_worker = {}
            for kind, worker_id, timestamp in messages:
                intervals_by_worker.setdefault(worker_id, {})[kind] = timestamp
            intervals = sorted(
                (values["start"], values["end"])
                for values in intervals_by_worker.values()
            )
            self.assertEqual(len(intervals), 2)
            self.assertGreaterEqual(intervals[1][0], intervals[0][1])


if __name__ == "__main__":
    unittest.main()
