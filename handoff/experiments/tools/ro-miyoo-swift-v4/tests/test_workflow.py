import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import agent
import supervisor

class Workflow(unittest.TestCase):
    def state(self):
        s={'history': [], 'tests': [],'step':1}
        agent.init_workflow(s)
        return s
    def test_existing_run_migrated(self):
        s=self.state()
        s['history']=[{'role':'assistant','content':'{"tool":"read","path":"core.c"}'} for _ in range(10)]
        s.pop('workflow_version')
        agent.init_workflow(s)
        self.assertEqual(s['discovery_lookups'],8)
        self.assertIsNotNone(agent.workflow_guard(s,'read'))
        self.assertIsNone(agent.workflow_guard(s,'focus'))
    def test_focused_budget(self):
        s=self.state()
        s['phase']='FOCUSED'
        s['focused_lookups']=5
        self.assertIsNotNone(agent.workflow_guard(s,'search'))
        self.assertIsNone(agent.workflow_guard(s,'test'))
        self.assertIsNone(agent.workflow_guard(s,'patch'))
    def test_focus_requires_concrete_details(self):
        s=self.state()
        bad={'tool':'focus','target':'x','hypothesis':'short','evidence':'short','verification':'short'}
        with self.assertRaises(ValueError):
            agent.execute(Path('/tmp'),bad,{},s)
        good={'tool':'focus','target':'ro_skill_sp_cost for RO_SKILL_BASH','hypothesis':'Bash SP costs do not match the cast path','evidence':'core.c has two related functions at distinct offsets','verification':'Run build and compare the skill test'}
        result=agent.execute(Path('/tmp'),good,{},s)
        self.assertTrue(result['focus_saved'])
        self.assertEqual(s['phase'],'FOCUSED')
    def test_no_patch_without_focus_or_baseline(self):
        s=self.state()
        result=agent.execute(Path('/tmp'),{'tool':'patch','diff':'diff --git a/a b/a'}, {},s)
        self.assertIn('patch_denied',result)
        s['focus']={'target':'dummy'}
        result=agent.execute(Path('/tmp'),{'tool':'patch','diff':'diff --git a/a b/a'}, {},s)
        self.assertIn('baseline',result['patch_denied'])
    def test_blocker_is_not_controller_error(self):
        self.assertEqual(supervisor.classify('BLOCKED',1,''),'BLOCKED')
    def test_blocker_evidence(self):
        s=self.state()
        result=agent.execute(Path('/tmp'),{'tool':'blocked','reason':'Unable to confirm a genuine defect from inspected code', 'evidence':'No failing regression test was observed in the available suite'}, {},s)
        self.assertTrue(result['requested_blocked'])
        self.assertIn('reason',s['blocker'])
    def test_repeated_focus_guard(self):
        s=self.state()
        s['focus_history']=[{},{}]
        self.assertIsNotNone(agent.workflow_guard(s,'focus'))

if __name__=='__main__':unittest.main()
