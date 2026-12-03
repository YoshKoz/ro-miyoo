#!/usr/bin/env python3
"""No model, GitHub or containers required: test controller's safety fundamentals."""
import os
import tempfile
import unittest
from pathlib import Path

from tasks import TASKS, inject
from runner import BENCH_FILES, MODEL, REVIEWERS, bounded, no_symlink_snapshot, validate_candidate, run_aider


class LocalSafetyTests(unittest.TestCase):
    def test_six_unique_real_task_specs(self):
        self.assertEqual(len(TASKS),6)
        self.assertEqual(len({t['id'] for t in TASKS}),6)
        fixture='class IdentityTests(unittest.TestCase):\n    pass\n\nclass RuntimeTests(unittest.TestCase):\n    pass\n'
        for task in TASKS:
            with self.subTest(id=task['id']):
                script=inject(fixture,task)
                compile(script,'stub.py','exec')
                self.assertIn('self.assertFalse(',script)
                self.assertIn('self.assertTrue(',script)

    def test_no_self_review(self):
        for role,reviewers in REVIEWERS.items():
            self.assertEqual(len(reviewers),1)
            self.assertNotIn(role,reviewers)
            self.assertEqual(len(set(reviewers)),1)
            for reviewer in reviewers:
                self.assertIn(reviewer,MODEL)

    def test_symlink_refused(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            (root/'file').write_text('plain')
            self.assertIn('file', no_symlink_snapshot(root))
            (root/'escape').symlink_to('/etc/passwd')
            with self.assertRaises(Exception):
                no_symlink_snapshot(root)

    def test_candidate_exact_file_gate(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            originals={x:b'abc\n' for x in BENCH_FILES}
            injected=b'deliberate test\n'
            for name in BENCH_FILES:
                p=root/name
                p.parent.mkdir(parents=True,exist_ok=True)
                p.write_bytes(injected if name=='tools/test_startup_gate.py' else originals[name])
            (root/'tools/startup_gate.py').write_bytes(b'changed\n')
            self.assertIn('changed', validate_candidate(root,originals,injected))
            (root/'tools/test_startup_gate.py').write_bytes(b'tampered')
            with self.assertRaises(ValueError):
                validate_candidate(root, originals, injected)

    def test_aider_config_does_not_use_dev_null(self):
        import inspect
        source = inspect.getsource(run_aider)
        self.assertIn("aider_cfg.write_text('{}\\n')", source)
        self.assertIn("/aider-config.yml:ro", source)
        self.assertIn('--config /aider-config.yml', source)
        self.assertNotIn('--config /dev/null', source)

    def test_bounded_timeout(self):
        with tempfile.TemporaryDirectory() as d:
            logfile=Path(d)/'timeout.log'
            rc,sec,reason=bounded(['/bin/sh','-c','sleep 10'],logfile,0.2)
            self.assertEqual(rc,124)
            self.assertEqual(reason,'TIMEOUT')
            self.assertLess(sec,7)

    def test_bounded_output_limit(self):
        with tempfile.TemporaryDirectory() as d:
            logfile=Path(d)/'cap.log'
            rc,sec,reason=bounded(['/usr/bin/python3','-c',
                'while True: print("AddressSanitizer:DEADLYSIGNAL"*5000,flush=True)'],
                logfile,4)
            self.assertNotEqual(rc,0)
            self.assertLessEqual(logfile.stat().st_size,1_048_576)

if __name__=='__main__':
    unittest.main(verbosity=2)
