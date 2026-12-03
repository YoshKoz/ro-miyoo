#!/usr/bin/env python3
"""Offline safety/selftest suite (no GPU, no Podman, no actual RO assets)."""
from __future__ import annotations
import copy,json,tempfile,unittest,subprocess
from pathlib import Path
from unittest.mock import patch
import autofix


class AutofixMockTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='autofix-test-')
        self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)
        self.override=patch.object(autofix,'ROOT',self.root)
        self.override.start();self.addCleanup(self.override.stop)
        self.src=self.root/'swift-fake';self.src.mkdir()
        for folder in ('candidate','baseline'):
            (self.src/folder/'tools').mkdir(parents=True)
            (self.src/folder/'tools'/'mapcheck.py').write_text('def x():\n    return 1\n')
            (self.src/folder/'tools'/'region_gate.py').write_text('def y():\n    return 2\n')
            (self.src/folder/'AGENTS.md').write_text('# no shell allowed\n')
        self.maps=self.root/'maps';self.maps.mkdir()
        for n in ('a','b','c'):
            (self.maps/(n+'.rinfo')).write_bytes(b'RINF')
            (self.maps/(n+'.rmap')).write_bytes(b'RMAP')
        (self.src/'candidate.patch').write_text('dummy candidate patch\n')
        review={'result':{'verdict':'REQUEST_CHANGES','blocking_findings':['Missing deterministic FIFO handling']}}
        autofix.save(self.src/'inkling_review.json',review)
        self.source_state={'run':str(self.src.resolve()),'repo':str(self.root),'maps_dir':str(self.maps),
                           'stage':'INKLING_REQUESTS_CHANGES','review_verdict':'REQUEST_CHANGES',
                           'reviewer_controls_pass':3,'checks':{
                               **{k:{'status':'PASS'} for k in autofix.CHECK_KEYS},'scope':'PASS'},
                           'pin':'abc', 'patch_sha256':autofix.sha(self.src/'candidate.patch'),
                           'candidate_sha256':{k:autofix.sha(self.src/'candidate'/k) for k in autofix.core.TARGETS}}
        autofix.save(self.src/'state.json',self.source_state)

    def prepare(self):
        self.assertEqual(autofix.prepare(self.src),0)
        made=[x for x in self.root.iterdir() if x.name.startswith('autofix-')]
        self.assertEqual(len(made),1)
        return made[0]

    def test_preflight_validates_patch_integrity(self):
        (self.src/'candidate.patch').write_text('tampered')
        with self.assertRaisesRegex(RuntimeError,'patch modified'):
            autofix.source_preflight(self.src)

    def test_preflight_rejects_nonaccepted_state(self):
        self.source_state['reviewer_controls_pass']=2
        autofix.save(self.src/'state.json',self.source_state)
        with self.assertRaisesRegex(RuntimeError,'3/3'):
            autofix.source_preflight(self.src)

    def test_original_file_unchanged_and_copy_independent(self):
        session=self.prepare()
        (session/'work'/'tools'/'mapcheck.py').write_text('def x():\n    return 8\n')
        self.assertEqual((self.src/'candidate'/'tools'/'mapcheck.py').read_text(),'def x():\n    return 1\n')
        self.assertEqual(autofix.load(session/'autofix-state.json')['stage'],'PREPARED')

    def test_scope_violation_is_blocked(self):
        session=self.prepare()
        state=autofix.load(session/'autofix-state.json');state['stage']='RED_CONFIRMED'
        autofix.save(session/'autofix-state.json',state)
        def edit_extra(work,session,review):
            (work/'tools'/'mapcheck.py').write_text('def x():\n    return 8\n')
            (work/'tools'/'region_gate.py').write_text('def y():\n    return 9\n')
            return {'status':'PASS'}
        with patch.object(autofix.core,'health',return_value=16384),patch.object(autofix,'run_swift_aider',side_effect=edit_extra):
            self.assertEqual(autofix.repair(session),2)
        self.assertEqual(autofix.load(session/'autofix-state.json')['stage'],'REPAIR_BLOCKED')

    def test_red_gate_does_not_consume_gpu_on_unexpected_result(self):
        session=self.prepare()
        data={'status':'PASS','exit':0,'tests_ran':True,'malformed_test_mentioned':True,'failures':[],'errors':[]}
        with patch.object(autofix,'regression_container',return_value=data):
            self.assertEqual(autofix.red(session),2)
        self.assertEqual(autofix.load(session/'autofix-state.json')['stage'],'RED_UNEXPECTED')

    def test_successful_staged_repair_test_review_creates_draft(self):
        session=self.prepare()
        red_data={'status':'FAIL','exit':1,'tests_ran':True,
                  'malformed_test_mentioned':True,'failures':['test_malformed_rinfo_never_claims_complete_reachability', 'test_truncated_rinfo_fails_without_crash'],'errors':[]}
        with patch.object(autofix,'regression_container',return_value=red_data):
            self.assertEqual(autofix.red(session),0)
        def edit_good(work,session,review):
            (work/'tools'/'mapcheck.py').write_text('def x():\n    return 3\n')
            return {'status':'PASS','exit':0,'limit':None,'changed':True}
        with patch.object(autofix.core,'health',return_value=16384),patch.object(autofix,'run_swift_aider',side_effect=edit_good):
            self.assertEqual(autofix.repair(session),0)
        green_data={'status':'PASS','exit':0,'tests_ran':True,'failures':[],'errors':[]}
        with patch.object(autofix,'regression_container',return_value=green_data),patch.object(autofix.core,'podman',return_value={'status':'PASS'}):
            self.assertEqual(autofix.test(session),0)
        review_result={'result':{'verdict':'APPROVE','blocking_findings':[],'nonblocking':[],'test_gaps':[]}}
        controls=[{'pass':True}]*3
        with patch.object(autofix.core,'health',return_value=16384),patch.object(autofix,'reviewer_checks',return_value=controls),patch.object(autofix.core,'ask_inkling',return_value=review_result):
            self.assertEqual(autofix.review(session),0)
        self.assertTrue((session/'PR_DRAFT.md').is_file())
        patch_text=(session/'repaired-candidate.patch').read_text()
        self.assertIn('--- /dev/null\n+++ b/tools/test_travel_audit.py\n',patch_text)
        git_check=subprocess.run(['git','apply','--check',str(session/'repaired-candidate.patch')],
                                 cwd=session/'baseline',capture_output=True,text=True)
        self.assertEqual(git_check.returncode,0,git_check.stderr)
        self.assertEqual(autofix.load(session/'autofix-state.json')['stage'],'APPROVED')
        self.assertEqual((self.src/'candidate'/'tools'/'mapcheck.py').read_text(),'def x():\n    return 1\n')

    def test_reviewer_control_failure_fails_closed(self):
        session=self.prepare();state=autofix.load(session/'autofix-state.json')
        state['stage']='TESTS_PASS'
        # trust hash snapshot for simulated tested code
        test_file=session/'work'/autofix.TEST_DEST
        test_file.write_bytes((autofix.HERE/'test_travel_audit.py').read_bytes())
        (session/'repaired-candidate.patch').write_text('some diff')
        state['sha256']={'patch':autofix.sha(session/'repaired-candidate.patch'),
                         'files':{name:autofix.sha(session/'work'/name) for name in (*autofix.core.TARGETS,autofix.TEST_DEST)},
                         'trusted_test':autofix.sha(autofix.HERE/'test_travel_audit.py')}
        autofix.save(session/'autofix-state.json',state)
        with patch.object(autofix.core,'health',return_value=16384),patch.object(autofix,'reviewer_checks',return_value=[{'pass':True},{'pass':True},{'pass':False}]):
            self.assertEqual(autofix.review(session),3)
        self.assertFalse((session/'PR_DRAFT.md').exists())
        self.assertEqual(autofix.load(session/'autofix-state.json')['stage'],'REVIEWER_UNRELIABLE')


if __name__=='__main__':unittest.main(verbosity=2)
