#!/usr/bin/env python3
import json, tempfile, unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import runner

class ReviewOnlyRetryTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.run=Path(self.tmp.name).resolve()/'swift-20261130-test'
        self.run.mkdir()
        (self.run/'candidate').mkdir()
        hashes={}
        for p in runner.TARGETS:
            file=self.run/'candidate'/p
            file.parent.mkdir(parents=True,exist_ok=True)
            file.write_text('def f():\n    return True\n')
            hashes[p]=runner.sha(file)
        (self.run/'candidate.patch').write_text('--- a/tools/mapcheck.py\n+++ b/tools/mapcheck.py\n@@ -1 +1,2 @@\n-foo\n+bar\n'+'#' * 100)
        self.original=[{'id':'broken_multiplicity','pass':True},{'id':'broken_gate','pass':True},{'id':'good_gate','pass':False}]
        (self.run/'reviewer_controls.json').write_text(json.dumps(self.original))
        self.state={'run':str(self.run),'stage':'REVIEWER_UNRELIABLE',
                    'checks':{'preflight':{'status':'PASS'},'baseline':{'status':'PASS'},'scope':'PASS','oracle':{'status':'PASS'},'regression':{'status':'PASS'}},
                    'candidate_sha256':hashes,'patch_sha256':runner.sha(self.run/'candidate.patch')}
        (self.run/'state.json').write_text(json.dumps(self.state))
        self.args=SimpleNamespace(run=self.run,retry_controls=True)
    def ask(self,system,prompt,max_tokens):
        if 'Counter(set(expected))' in prompt or 'return identity or runtime or startup' in prompt:
            return {'result':{'verdict':'REQUEST_CHANGES','blocking_findings':['bug']},'usage':{}}
        return {'result':{'verdict':'APPROVE','blocking_findings':[]},'usage':{}}
    def test_corrected_controls_then_patch_review(self):
        with patch.object(runner,'health',return_value=16384),patch.object(runner,'ask_inkling',side_effect=self.ask) as client:
            rc=runner.review(self.args)
        self.assertEqual(rc,0)
        st=json.loads((self.run/'state.json').read_text())
        self.assertEqual(st['stage'],'HOST_ACCEPTED_REVIEWED_DEVICE_NOT_RUN')
        self.assertEqual(st['review_retry_count'],1)
        self.assertEqual(json.loads((self.run/'reviewer_controls_original.json').read_text()),self.original)
        self.assertEqual(json.loads((self.run/'state_before_review_retry.json').read_text()),self.state)
        self.assertTrue(all(x['pass'] for x in json.loads((self.run/'reviewer_controls.json').read_text())))
        self.assertEqual(client.call_count,4)
    def test_actual_review_request_changes_preserves_block(self):
        calls=[]
        def reject(system,prompt,max_tokens):
            calls.append(prompt)
            r=self.ask(system,prompt,max_tokens)
            if 'DIFF:' in prompt:
                r={'result':{'verdict':'REQUEST_CHANGES','blocking_findings':['specific flaw']},'usage':{}}
            return r
        with patch.object(runner,'health',return_value=16384),patch.object(runner,'ask_inkling',side_effect=reject):
            rc=runner.review(self.args)
        self.assertEqual(rc,2)
        self.assertEqual(json.loads((self.run/'state.json').read_text())['stage'],'INKLING_REQUESTS_CHANGES')
    def test_reject_modified_patch_without_archiving(self):
        (self.run/'candidate.patch').write_text('changed')
        with patch.object(runner,'health',return_value=16384):
            with self.assertRaisesRegex(RuntimeError,'diff changed'):
                runner.review(self.args)
        self.assertFalse((self.run/'reviewer_controls_original.json').exists())
    def test_requires_existing_failed_review(self):
        self.state['stage']='SWIFT_PASS_REVIEW_PENDING'
        (self.run/'state.json').write_text(json.dumps(self.state))
        with self.assertRaisesRegex(RuntimeError,'retry only allowed'):
            runner.review(self.args)
    def test_requires_original_independent_pass(self):
        self.state['checks']['oracle']['status']='FAIL'
        (self.run/'state.json').write_text(json.dumps(self.state))
        with self.assertRaisesRegex(RuntimeError,'independent trusted checks PASS'):
            runner.review(self.args)
    def test_good_gate_contract_uses_boolean_probes(self):
        import inspect
        src=inspect.getsource(runner.review)
        self.assertIn('guaranteed bool values supplied by three independently executed, trusted probes',src)
        self.assertIn('startup=True means a REAL device startup was already observed',src)
if __name__=='__main__':unittest.main(verbosity=2)
