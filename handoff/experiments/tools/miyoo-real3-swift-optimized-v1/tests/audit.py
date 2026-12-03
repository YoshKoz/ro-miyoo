#!/usr/bin/env python3
"""Offline audit; no private repository, Aider, model or Podman needed."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

HERE=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('real3runner',HERE/'runner.py')
runner=importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)


def fake_export(repo, pin, dest):
    dest.mkdir()
    for t in runner.TASKS:
        f=dest/t['path']
        f.parent.mkdir(parents=True,exist_ok=True)
        f.write_text('broken code\n')
    (dest/'AGENTS.md').write_text('Read instructions\n')


def stub_verify(work,task,td,phase,*,broad=False):
    return {'verdict':'PASS' if phase != 'baseline' else 'FAIL', 'log':str(td/phase)}


def fake_aider(work,task,td,max_seconds):
    (work/task['path']).write_text('corrected code\n')
    return {'exit':0,'timeout':False}

class Audit(unittest.TestCase):
    def test_requires_mtp_q8_profile_for_optimized_run(self):
        good=('/home/user/llama-server --model /tmp/model.gguf --alias swift-opt '
              '--host 127.0.0.1 --port 8091 --ctx-size 16384 --parallel 1 '
              '-ngl 99 --flash-attn on --cache-type-k q8_0 --cache-type-v q8_0 '
              '--spec-type draft-mtp --spec-draft-n-max 3 '
              '--reasoning-effort medium')
        good_result=mock.Mock(returncode=0,stdout='COMMAND\n'+good+'\n')
        with mock.patch.object(runner,'call',return_value=good_result):
            self.assertEqual(runner.require_optimized_swift_process(),'PASS')
        for bad in (good.replace('draft-mtp','none'),
                    good.replace('--cache-type-v q8_0','--cache-type-v f16'),
                    good.replace('--alias swift-opt','--alias inkling-test')):
            result=mock.Mock(returncode=0,stdout='COMMAND\n'+bad+'\n')
            with mock.patch.object(runner,'call',return_value=result):
                with self.assertRaises(RuntimeError):
                    runner.require_optimized_swift_process()

    def test_three_distinct_real_repository_paths(self):
        self.assertEqual(len(runner.TASKS),3)
        self.assertEqual(len({t['path'] for t in runner.TASKS}),3)
        for task in runner.TASKS:
            self.assertTrue(task['path'].startswith(('tools/','engine/')))
            self.assertTrue((HERE/'oracles'/task['oracle']).is_file())

    def test_no_model_reference_solution_is_shipped(self):
        self.assertFalse(any('reference' in p.name for p in HERE.rglob('*') if p.is_file()))

    def test_tree_detects_edit_extra_delete_and_symlink(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            (root/'source.c').write_text('a\n')
            prev=runner.tree_state(root)
            (root/'source.c').write_text('b\n')
            self.assertNotEqual(prev,runner.tree_state(root))
            prev=runner.tree_state(root)
            (root/'new.txt').write_text('x\n')
            self.assertNotEqual(prev,runner.tree_state(root))
            (root/'new.txt').unlink()
            (root/'source.c').unlink()
            (root/'source.c').symlink_to('/etc/passwd')
            self.assertNotEqual(prev,runner.tree_state(root))

    def simulate(self,*,baseline='FAIL',edit='ok',post='PASS',broad='PASS',baseline_broad='PASS'):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            def verifier(work,task,td,phase,*,broad=False,sanitizer_mode="asan-nopie"):
                verdict = ('FAIL' if baseline=='FAIL' else baseline) if phase == 'baseline' else (
                    'PASS' if phase == 'repo_regression' else post)
                if phase=='repo_regression': verdict=broad_override
                return {'verdict':verdict,'log':str(td/phase)}
            broad_override=broad
            def aid(work,task,td,max_seconds):
                if edit=='error': return {'exit':2,'timeout':False}
                if edit=='timeout': return {'exit':124,'timeout':True}
                if edit!='noedit':
                    (work/task['path']).write_text('changed\n')
                if edit=='extra': (work/'other.txt').write_text('unexpected')
                if edit=='symlink':
                    (work/task['path']).unlink()
                    (work/task['path']).symlink_to('/etc/passwd')
                return {'exit':0,'timeout':False}
            with mock.patch.object(runner,'archive_checkout',fake_export), \
                 mock.patch.object(runner,'isolated_verify',verifier), \
                 mock.patch.object(runner,'health',lambda **k:None), \
                 mock.patch.object(runner,'aider',aid):
                with contextlib.redirect_stdout(io.StringIO()):
                    return runner.run_task(root,root,'123456',runner.TASKS[0],5,baseline_broad)

    def test_happy_path(self):
        self.assertEqual(self.simulate()['result'],'PASS')

    def test_baseline_must_fail(self):
        self.assertEqual(self.simulate(baseline='PASS')['result'],'ALREADY_FIXED_OR_INVALID_BASELINE')
        self.assertEqual(self.simulate(baseline='INFRA_FAILURE')['result'],'INVALID_BASELINE_INFRA')

    def test_fail_closed_noedit_and_scope(self):
        self.assertEqual(self.simulate(edit='noedit')['result'],'SCOPE_VIOLATION_OR_NO_EDIT')
        self.assertEqual(self.simulate(edit='extra')['result'],'SCOPE_VIOLATION_OR_NO_EDIT')
        self.assertEqual(self.simulate(edit='symlink')['result'],'SCOPE_VIOLATION_OR_NO_EDIT')

    def test_model_errors(self):
        self.assertEqual(self.simulate(edit='error')['result'],'AIDER_ERROR')
        self.assertEqual(self.simulate(edit='timeout')['result'],'AIDER_TIMEOUT')

    def test_oracle_must_pass(self):
        self.assertEqual(self.simulate(post='FAIL')['result'],'ORACLE_FAIL')
        self.assertEqual(self.simulate(post='INFRA_FAILURE')['result'],'ORACLE_INFRA')

    def test_original_repo_tests_must_pass(self):
        self.assertEqual(self.simulate(baseline_broad='FAIL')['result'],'NARROW_PASS_REGRESSION_BASELINE_NOT_PASS')

    def test_patched_repo_tests_must_pass(self):
        self.assertEqual(self.simulate(broad='FAIL')['result'],'REGRESSION_FAIL')
        self.assertEqual(self.simulate(broad='INFRA_FAILURE')['result'],'REGRESSION_INFRA')

    def test_report_partial_and_complete(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            sample={'id':'A','result':'PASS','elapsed':1.2}
            runner.write_report(root,[sample],'abc','date',False)
            obj=json.loads((root/'results.json').read_text())
            self.assertFalse(obj['complete'])
            self.assertIn('PARTIAL',(root/'RESULTS.md').read_text())
            runner.write_report(root,[sample]*3,'abc','date',False)
            self.assertTrue(json.loads((root/'results.json').read_text())['complete'])

    def test_child_timeout_is_not_success(self):
        rc, output, timeout=runner.group_process([sys.executable,'-c','import time; time.sleep(3)'],cwd=HERE,timeout=.2)
        self.assertEqual(rc,124)
        self.assertTrue(timeout)

    def test_clone_git_archive_contains_no_git_metadata(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            repo=root/'repo';repo.mkdir()
            subprocess.run(['git','init','-q',str(repo)],check=True)
            (repo/'AGENTS.md').write_text('known\n')
            subprocess.run(['git','-C',str(repo),'add','AGENTS.md'],check=True)
            subprocess.run(['git','-C',str(repo),'-c','user.email=a@example.invalid','-c','user.name=Audit','commit','-qm','init'],check=True)
            pin=subprocess.run(['git','-C',str(repo),'rev-parse','HEAD'],check=True,capture_output=True,text=True).stdout.strip()
            dest=root/'export'
            runner.archive_checkout(repo,pin,dest)
            self.assertEqual((dest/'AGENTS.md').read_text(),'known\n')
            self.assertFalse((dest/'.git').exists())

    def test_context_metadata_and_fail_closed_preflight_present(self):
        src=(HERE/'runner.py').read_text()
        for marker in ('MIN_CONTEXT = 16384', 'AIDER_OUTPUT_BUDGET = 4096',
                       "'/props'", "'max_input_tokens'", "'max_output_tokens'",
                       "'--model-metadata-file'", "'--no-browser'", "'--reasoning-effort'",
                       'LLAMA_CONTEXT_TOO_SMALL'):
            self.assertIn(marker, src)

    def test_server_context_parses_slot_not_model_guess(self):
        class FakeResp:
            status=200
            def __enter__(self): return self
            def __exit__(self, *a): pass
            def read(self): return b'{"default_generation_settings":{"n_ctx":16384}}'
        class FakeOpener:
            def open(self, url, timeout):
                self.url=url
                return FakeResp()
        fake=FakeOpener()
        with mock.patch.object(runner.urllib.request, 'build_opener', return_value=fake):
            self.assertEqual(runner.server_context(), 16384)
        self.assertTrue(fake.url.endswith('/props'))

    def test_source_has_rootless_podman_and_stdin_and_no_network(self):
        src=(HERE/'runner.py').read_text()
        for s in ("'-i'", "'--network=none'", "'--read-only'", "'--cap-drop=ALL'",
                  "'--no-git'", "'--no-auto-test'", 'VERIFIER_STARTED_', 'VERIFIER_FINISHED_PASS_',
                  "'--no-auto-commits'", "'--map-tokens'", "'--input-history-file'", "'--chat-history-file'"):
            self.assertIn(s,src)



class BoundedOutput(unittest.TestCase):
    def test_limit_catches_flood_without_unbounded_buffer(self):
        rc, out, limited = runner.group_process(
            [sys.executable,'-u','-c',
             'while True: print("X" * 1000, flush=True)'],
            cwd=HERE, timeout=5, max_output=8192, idle_timeout=2)
        self.assertEqual(rc, 124)
        self.assertTrue(limited)
        self.assertIn('OUTPUT_LIMIT',out)
        self.assertLess(len(out), 8400)

    def test_idle_limit_catches_hung_child(self):
        rc, out, limited = runner.group_process(
            [sys.executable,'-u','-c','import time; print("start",flush=True); time.sleep(20)'],
            cwd=HERE, timeout=10, max_output=8192, idle_timeout=.25)
        self.assertEqual(rc,124)
        self.assertTrue(limited)
        self.assertIn('IDLE_TIMEOUT',out)

if __name__=='__main__':
    unittest.main(verbosity=2)
