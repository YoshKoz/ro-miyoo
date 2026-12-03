"""Local-only Git integration checks: raced approved Atlas commit is replayed safely.

No network, no Podman, no actual LLM. All Git operations use a temporary bare remote.
"""
from __future__ import annotations

import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import runner


class RaceRecovery(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name)
        self.remote = self.base/'remote.git'
        self.orig = self.base/'original'
        self.other = self.base/'other'
        self.run = self.base/'session'
        self.run.mkdir()
        runner.cmd(['git','init','--bare',str(self.remote)])
        runner.cmd(['git','init','-b','main',str(self.orig)])
        runner.cmd(['git','-C',str(self.orig),'remote','add','origin',str(self.remote)])
        (self.orig/'tools').mkdir()
        (self.orig/'build.sh').write_text('#!/bin/bash\n    python3 tools/test_world_graph.py\n')
        (self.orig/'tools'/'test_world_graph.py').write_text('pass\n')
        (self.orig/'README.md').write_text('base\n')
        self.commit(self.orig, 'init')
        runner.git(self.orig,'push','origin','main')
        runner.fresh_main(self.orig)
        runner.cmd(['git','clone','-b','main',str(self.remote),str(self.other)])
        self.t={'id':'ATLAS-02','module':'atlas_graph'}
        self.oldbase=runner.git(self.orig,'rev-parse','HEAD')
        self.work=self.run/'original-work'
        runner.cmd(['git','-C',str(self.orig),'worktree','add','--detach',str(self.work),'origin/main'])
        self.expected,self.source,self.test=runner.prepare(self.work,self.t)
        self.candidate=b'def analyze(nodes):\n    """Deterministic graph calculation."""\n    return {name: index for index, name in enumerate(sorted(set(nodes)))}\n'
        (self.work/self.source).write_bytes(self.candidate)
        runner.guard(self.work,self.expected,self.source,self.test)
        self.commit(self.work,'candidate',paths=[self.source,self.test,'build.sh'])
        self.candidate_commit=runner.git(self.work,'rev-parse','HEAD')
        self.bump_main('owner unrelated change')

    def commit(self,work,message,paths=None):
        command=['git','-C',str(work),'add', '--']+(paths or ['.'])
        runner.cmd(command)
        runner.cmd(['git','-C',str(work),'-c','user.name=Tester',
                    '-c','user.email=tester@example.invalid','commit','-m',message])

    def bump_main(self,message,additional_file=None):
        if additional_file is None:
            file=self.other/'README.md'
            file.write_text(file.read_text()+message+'\n')
        else:
            file=self.other/additional_file
            file.parent.mkdir(parents=True,exist_ok=True)
            file.write_text('other implementation\n')
        self.commit(self.other,message)
        runner.git(self.other,'push','origin','main')

    def execute(self,review_verdict='APPROVE',review_side_effect=None):
        def reviewer(_diff,_run,_label):
            if review_side_effect:
                review_side_effect()
            return {'verdict':review_verdict,'blocking_findings':[] if review_verdict=='APPROVE' else ['fix the implementation']}
        with mock.patch.object(runner,'in_podman',return_value=(True,0,'PASS')) as podman, \
             mock.patch.object(runner,'sample_real_maps',return_value='PASS'), \
             mock.patch.object(runner,'start_server',return_value=(None,None)), \
             mock.patch.object(runner,'stop_server'), \
             mock.patch.object(runner,'reviewer_negative_control') as neg, \
             mock.patch.object(runner,'review',side_effect=reviewer) as review, \
             mock.patch.object(runner,'identity',return_value=('Tester','tester@example.invalid')):
            value=runner.republish_approved_after_main_move(
                self.orig,self.work,self.oldbase,self.expected,self.source,self.test,
                self.t,self.run,None,time.monotonic()+3600,max_races=3)
        return value,podman,neg,review

    def test_candidate_revalidated_and_published_over_new_main(self):
        new_sha,podman,neg,review=self.execute()
        self.assertEqual(new_sha,runner.remote_main(self.orig))
        self.assertEqual(runner.git(self.orig,'show',f'{new_sha}:{self.source}').encode(),self.candidate.rstrip(b'\n'))
        self.assertEqual(podman.call_count,2)
        self.assertEqual(neg.call_count,1)
        self.assertEqual(review.call_count,1)
        self.assertEqual(runner.git(self.orig,'rev-parse',f'{new_sha}^'),runner.git(self.other,'rev-parse','HEAD'))
        self.assertTrue((self.run/'race-recovery-1').exists())

    def test_another_owner_commit_during_review_retries_without_swift(self):
        seen=[False]
        def move():
            if not seen[0]:
                seen[0]=True
                self.bump_main('second concurrent owner commit')
        sha,podman,neg,review=self.execute(review_side_effect=move)
        self.assertEqual(sha,runner.remote_main(self.orig))
        self.assertEqual(podman.call_count,4)
        self.assertEqual(review.call_count,2)
        self.assertEqual(neg.call_count,2)

    def test_new_source_file_from_other_writer_hard_blocks(self):
        self.bump_main('other agent implements graph',additional_file=self.source)
        with self.assertRaisesRegex(RuntimeError,'OTHER_AGENT_CREATED_SOURCE'):
            self.execute()
        runner.fresh_main(self.orig)
        self.assertNotEqual(runner.remote_main(self.orig),self.candidate_commit)

    def test_reviewer_requests_changes_never_pushes(self):
        before=runner.remote_main(self.orig)
        with self.assertRaisesRegex(RuntimeError,'REVIEW_NOT_APPROVED'):
            self.execute(review_verdict='REQUEST_CHANGES')
        self.assertEqual(before,runner.remote_main(self.orig))

    def test_old_approved_candidate_tamper_hard_blocks(self):
        (self.work/self.test).write_bytes(b'changed trusted fixture\n')
        with self.assertRaisesRegex(RuntimeError,'TRUSTED_TEST_OR_HOOK_CHANGED'):
            self.execute()
        self.assertEqual(runner.remote_main(self.orig),runner.git(self.other,'rev-parse','HEAD'))

    def test_race_budget_exhaustion_does_not_push(self):
        before=runner.remote_main(self.orig)
        def constantly_move():
            self.bump_main('more unrelated owner work')
        with self.assertRaisesRegex(RuntimeError,'UPSTREAM_MOVED_TOO_OFTEN'):
            with mock.patch.object(runner,'in_podman',return_value=(True,0,'PASS')), \
                 mock.patch.object(runner,'sample_real_maps',return_value='PASS'), \
                 mock.patch.object(runner,'start_server',return_value=(None,None)), \
                 mock.patch.object(runner,'stop_server'), \
                 mock.patch.object(runner,'reviewer_negative_control'), \
                 mock.patch.object(runner,'review',side_effect=lambda *_: (constantly_move() or {'verdict':'APPROVE','blocking_findings':[]})), \
                 mock.patch.object(runner,'identity',return_value=('Tester','tester@example.invalid')):
                runner.republish_approved_after_main_move(
                    self.orig,self.work,self.oldbase,self.expected,self.source,self.test,
                    self.t,self.run,None,time.monotonic()+3600,max_races=2)
        self.assertNotEqual(before,runner.remote_main(self.orig))
        self.assertFalse((self.run/'race-recovery-3').exists())
        found=runner.cmd(['git','-C',str(self.orig),'cat-file','-e',f'origin/main:{self.source}'],check=False)
        self.assertNotEqual(found.returncode,0)


if __name__=='__main__':
    unittest.main()
