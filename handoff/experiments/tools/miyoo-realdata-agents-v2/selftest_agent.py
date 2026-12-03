#!/usr/bin/env python3
"""Offline unit checks for token-safe, one-file-per-chat Swift Aider stages."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import runner


class AiderOrchestrationTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.work=self.root/'candidate';self.work.mkdir()
        for path in runner.TARGETS:
            file=self.work/path
            file.parent.mkdir(parents=True,exist_ok=True)
            file.write_text('def example():\n    return True\n')
        (self.work/'AGENTS.md').write_text('# Rules\n')
        self.run=self.root/'run';self.run.mkdir()

    def test_one_file_per_chat_and_no_context_reuse(self):
        calls=[]
        def fake(cmd,**kwargs):
            target=cmd[-1]
            self.assertEqual(len([s for s in cmd if s in runner.TARGETS]),1)
            self.assertEqual(cmd[-1],target)
            idx=cmd.index('--chat-history-file')
            calls.append((target,cmd[idx+1]))
            with (self.work/target).open('a') as f:f.write(f'# Fixed {target}\n')
            return 0,'Applied edit\n',None
        with patch.object(runner,'group_run',side_effect=fake):
            result=runner.run_aider(self.work,self.run,25)
        self.assertEqual(result['exit'],0)
        self.assertIsNone(result['limit'])
        self.assertEqual(len(result['stages']),2)
        self.assertTrue(all(x['status']=='PASS' for x in result['stages']))
        self.assertNotEqual(calls[0][1],calls[1][1])
        self.assertEqual([x[0] for x in calls],list(runner.TARGETS))
        self.assertIn('Applied edit',(self.run/'aider.log').read_text())

    def test_token_limit_with_exit_zero_is_error_and_does_not_run_second(self):
        fake_log='Model openai/swift-opt has hit a token limit!\nInput tokens: ~9155 of 9500\nOutput tokens: ~1236\nTotal tokens: ~10391 of 9500 -- possibly exhausted context window!\n'
        with patch.object(runner,'group_run',return_value=(0,fake_log,None)) as mocked:
            result=runner.run_aider(self.work,self.run,25)
        self.assertEqual(result['exit'],2)
        self.assertEqual(result['limit'],'TOKEN_LIMIT')
        self.assertEqual(result['stages'][0]['status'],'TOKEN_LIMIT')
        self.assertEqual(mocked.call_count,1)

    def test_zero_edits_is_fail_closed(self):
        with patch.object(runner,'group_run',return_value=(0,'No changes applied\n',None)) as mocked:
            result=runner.run_aider(self.work,self.run,25)
        self.assertEqual(result['limit'],'NO_EDIT')
        self.assertEqual(result['exit'],2)
        self.assertEqual(mocked.call_count,1)

    def test_stage_prompts_do_not_include_other_file_contract(self):
        self.assertIn('--reachable-from',runner.aider_task_for('tools/mapcheck.py'))
        self.assertNotIn('--trace-to',runner.aider_task_for('tools/mapcheck.py'))
        self.assertIn('--trace-to',runner.aider_task_for('tools/region_gate.py'))
        self.assertNotIn('--reachable-from',runner.aider_task_for('tools/region_gate.py'))
        self.assertLessEqual(runner.AIDER_METADATA_INPUT+runner.AIDER_METADATA_OUTPUT,
                             runner.AIDER_CONTEXT-1024)


if __name__=='__main__':unittest.main(verbosity=2)
