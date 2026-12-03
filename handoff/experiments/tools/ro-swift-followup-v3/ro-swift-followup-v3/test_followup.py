#!/usr/bin/env python3
"""Local-only tests for orchestration/reporting; no model or Podman needed."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from tasks import TASKS, inject
from calibrate import MUTANTS

BASE=Path(__file__).parent


class FollowupTests(unittest.TestCase):
    def test_six_independent_new_test_methods(self):
        self.assertEqual(len(TASKS),6)
        names=[]
        for task in TASKS:
            self.assertTrue(task['id'].startswith('D'))
            fixture='import unittest\nclass IdentityTests(unittest.TestCase):\n    pass\n\nclass RuntimeTests(unittest.TestCase):\n    pass\n'
            code=inject(fixture,task)
            compile(code,'<new regression>','exec')
            self.assertIn('self.assertFalse(',code)
            self.assertIn('self.assertTrue(',code)
            names.append(task['method'].split('def ')[1].split('(')[0])
        self.assertEqual(len(set(names)),6)

    def test_swift_only_coder_rotation(self):
        text=(BASE/'runner.py').read_text()
        self.assertIn("for coder in ('swift',):",text)
        self.assertNotIn("for coder in ('qwen','swift','deepseek'):",text)
        self.assertNotIn("for coder in ('qwen', 'swift', 'deepseek'):",text)
        self.assertIn("'swift': ('qwen',)",text)

    def test_maximum_workload_and_single_reviewer(self):
        code=(BASE/'runner.py').read_text()
        self.assertIn("p.add_argument('--minutes',type=int,default=31)",code)
        self.assertIn("p.add_argument('--max-minutes',type=int,default=38)",code)
        self.assertIn("p.add_argument('--coder-seconds',type=int,default=150)",code)
        self.assertNotIn("'gemma': ('qwen',)", code)
        self.assertNotIn("for reviewer in ('gemma','qwen')", (BASE/'calibrate.py').read_text())

    def test_full_queue_has_absolute_45min_watchdog(self):
        shell=(BASE/'queue.sh').read_text()
        worker=(BASE/'after_lock.sh').read_text()
        self.assertIn('timeout --signal=TERM --kill-after=10s 2690s bash',shell)
        self.assertIn('BUDGET_START=$(date +%s)',worker)
        self.assertIn('python3 -u "$APP/runner.py" --minutes 31 --max-minutes 38 --coder-seconds 150',worker)
        self.assertIn('timeout --signal=TERM --kill-after=10s',worker)

    def test_queue_never_interrupts_previous_test_or_queue(self):
        script = (BASE/'queue.sh').read_text()
        worker = (BASE/'after_lock.sh').read_text()
        self.assertIn('flock -n 8', script)
        self.assertIn('flock -x 9', script)
        self.assertIn('ALREADY_QUEUED', script)
        self.assertIn('ORIGINAL_ENDED', script)
        self.assertNotIn('cancel_pending', script)
        self.assertNotIn('pkill', script)
        self.assertNotIn('cancel_pending', worker)
        self.assertIn('ORIGINAL_REPORT_READY', worker)
        self.assertLess(worker.index('ORIGINAL_REPORT_READY'), worker.index('SWIFT_START'))

    def test_known_bad_mutations_are_distinct(self):
        self.assertEqual(len(MUTANTS),3)
        for label,needle,mutation in MUTANTS:
            self.assertNotEqual(needle,mutation)
            compile('def f():\n    '+mutation+'\n        pass\n', '<mutant>', 'exec')

    def test_previous_report_has_reviewers_and_caveats(self):
        with tempfile.TemporaryDirectory() as root:
            env=dict(os.environ, HOME=root)
            old=Path(root)/'ro-miyoo-crossbench'/'sample-state'
            old.mkdir(parents=True)
            (old/'attempts'/'r01-C01-swift').mkdir(parents=True)
            (old/'attempts'/'r01-C01-swift'/'result.json').write_text(json.dumps({
                'id':'r01-C01-swift','task':'C01',
                'reviews':[{'reviewer':'qwen','decision':'ACCEPT'},{'reviewer':'gemma','decision':'ACCEPT'}]}))
            (old/'meta.json').write_text(json.dumps({'commit':'a'*40, 'source':'/tmp/sample-ro-miyoo'}))
            (old/'summary.json').write_text(json.dumps({
                'session':{'commit':'a'*40},'elapsed_minutes':125,'outcome':'COMPLETE_MIN_DURATION',
                'by_model':{'swift':{'attempts':1,'verified_candidates':1,'passed_two_reviews':1,'failures':{}}},
                'trials':[{'id':'r01-C01-swift','task':'C01','coder':'swift','status':'PASS_REVIEWED'}]}))
            output=Path(root)/'report.md'
            r=subprocess.run([sys.executable,str(BASE/'report_previous.py'),'--state',str(old),'--output',str(output)],
                             env=env,capture_output=True,text=True,timeout=10)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            report=output.read_text()
            self.assertIn('gemma',report)
            self.assertIn('qwen',report)
            self.assertIn('1 |',report)
            self.assertIn('bewijst **niet**',report)

if __name__=='__main__':
    unittest.main(verbosity=2)
