import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import supervisor
import agent


class SupervisorTests(unittest.TestCase):
    def test_classification(self):
        self.assertEqual(supervisor.classify('MODEL_ERROR',2,''),'MODEL_ERROR')
        self.assertEqual(supervisor.classify('STEP_LIMIT',1,''),'STEP_LIMIT')
        self.assertEqual(supervisor.classify('FINISHED',0,''),'FINISHED')
        self.assertEqual(supervisor.classify(None,2,'refusing unsafe resume'),'SAFETY_STOP')

    def test_maintenance_stages_but_does_not_install(self):
        with tempfile.TemporaryDirectory() as d:
            folder=Path(d)
            original=folder/'agent.py'
            original.write_text('VALUE = 1\n')
            patch='diff --git a/agent.py b/agent.py\n--- a/agent.py\n+++ b/agent.py\n@@ -1 +1 @@\n-VALUE = 1\n+VALUE = 2\n'
            out=folder/'suggestion.patch'
            result=supervisor.stage_patch(patch,original,out)
            self.assertTrue(result['staged'],result)
            self.assertEqual(original.read_text(),'VALUE = 1\n')
            self.assertEqual(out.read_text(),patch)

    def test_maintenance_rejects_unsafe_file_target(self):
        with tempfile.TemporaryDirectory() as d:
            folder=Path(d)
            source=folder/'agent.py'
            source.write_text('VALUE = 1\n')
            diff='diff --git a/config.json b/config.json\n--- a/config.json\n+++ b/config.json\n@@ -1 +1 @@\n-a\n+b\n'
            outcome=supervisor.stage_patch(diff,source,folder/'patch')
            self.assertFalse(outcome['staged'])
            self.assertFalse((folder/'patch').exists())

    def test_model_invalid_then_valid_recovers(self):
        attempts=iter(['', '{"tool":"list","path":"."}'])
        old=agent.model_chat
        try:
            agent.model_chat=lambda *args: next(attempts)
            action=agent.next_action('host','model',[{'role':'user','content':'go'}],4096,1)
            self.assertEqual(action['tool'],'list')
        finally:
            agent.model_chat=old

    def test_model_fails_boundedly(self):
        old=agent.model_chat
        try:
            agent.model_chat=lambda *args: ''
            with self.assertRaises(ValueError):
                agent.next_action('host','model',[],4096,1,max_attempts=3)
        finally:
            agent.model_chat=old


if __name__=='__main__':
    unittest.main()
