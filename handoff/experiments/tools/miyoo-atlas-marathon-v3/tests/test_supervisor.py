import json
import tempfile
import unittest
from pathlib import Path
from unittest import mock
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import supervisor


class RetryPolicy(unittest.TestCase):
    def test_normal_code_failure_can_retry(self):
        self.assertTrue(supervisor.retry_allowed('BLOCKED_ESCALATION', 'visible host failure', 1, 3)[0])

    def test_previous_review_bad_format_can_retry_once(self):
        self.assertTrue(supervisor.retry_allowed('BLOCKED_REVIEWER_UNRELIABLE', '', 1, 3)[0])
        self.assertFalse(supervisor.retry_allowed('BLOCKED_REVIEWER_UNRELIABLE', '', 2, 3)[0])

    def test_bad_negative_control_hard_blocks(self):
        allowed, _ = supervisor.retry_allowed('BLOCKED', 'INKLING_NEGATIVE_CONTROL_FAILED', 1, 3)
        self.assertFalse(allowed)

    def test_scope_and_trusted_tests_never_retried(self):
        for name in ('TRUSTED_TEST_OR_HOOK_MODIFIED', 'OUT_OF_SCOPE_MODIFICATION',
                     'UNTRACKED_FILES_OUTSIDE_SCOPE', 'MODEL_SOURCE_SYMLINK_FORBIDDEN'):
            self.assertFalse(supervisor.retry_allowed('BLOCKED', name, 1, 3)[0], name)

    def test_main_moved_and_checked_can_retry(self):
        allowed, _ = supervisor.retry_allowed('VERIFIED_NOT_PUSHED', 'UPSTREAM_MOVED_NO_PUSH', 1, 3)
        self.assertTrue(allowed)

    def test_realdata_fail_and_budget_do_not_retry(self):
        self.assertFalse(supervisor.retry_allowed('BLOCKED_REALDATA', '', 1, 3)[0])
        self.assertFalse(supervisor.retry_allowed('TIME_BUDGET_EXHAUSTED', '', 1, 3)[0])

    def test_cannot_retry_beyond_cap(self):
        self.assertFalse(supervisor.retry_allowed('BLOCKED_ESCALATION', '', 3, 3)[0])

    def test_unrecognized_fails_closed(self):
        self.assertFalse(supervisor.retry_allowed('QUANTUM_SUCCESS', '', 1, 3)[0])


class Evidence(unittest.TestCase):
    def test_message_keeps_feedback_but_no_exec(self):
        s = supervisor.concise_evidence('ATLAS-02', {'status':'BLOCKED_ESCALATION', 'attempts':[
            {'attempt':1, 'status':'REVIEW', 'verdict':'REQUEST_CHANGES', 'blocking_findings':['off by one']}]}, 2)
        self.assertIn('off by one', s)
        self.assertIn('improve the task source', s)

    def test_history_reads_last_task_not_fake_status(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            path = root/'atlas-214-foo'/'ATLAS-01'/'state.json'
            path.parent.mkdir(parents=True)
            path.write_text(json.dumps({'task':'ATLAS-01','status':'BLOCKED', 'attempts':[]}))
            with mock.patch.object(supervisor, 'ROOT', root):
                self.assertEqual(supervisor.latest_history('ATLAS-01')['status'], 'BLOCKED')
                self.assertEqual(supervisor.latest_history('ATLAS-04'), {})


class SupervisorLoop(unittest.TestCase):
    def test_single_failed_task_retries_and_publishes(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)/'logs'; repo=Path(d)/'repo'; repo.mkdir()
            calls=[]
            def run_once(t, path, hours, evidence, rep):
                calls.append((t, evidence.read_text() if evidence else None))
                if len(calls)==1:
                    return {'task':t,'status':'BLOCKED_ESCALATION','attempts':[{'status':'TARGETED_FAIL'}]}
                return {'task':t,'status':'PUSHED_MAIN','commit':'a'*40}
            fake_git=lambda _repo,*args,**kw: mock.Mock(stdout='' if args[0]=='status' else 'https://github.com/YoshKoz/ro-miyoo.git',returncode=0)
            with mock.patch.object(supervisor,'ROOT',root), \
                 mock.patch.object(supervisor,'git_run',side_effect=fake_git), \
                 mock.patch.object(supervisor,'fetch_main',return_value='a'*40), \
                 mock.patch.object(supervisor,'is_on_main',return_value=False), \
                 mock.patch.object(supervisor,'latest_history',return_value={}), \
                 mock.patch.object(supervisor,'run_once',side_effect=run_once):
                self.assertEqual(supervisor.main(['--repo',str(repo),'--only','ATLAS-01','--max-hours','0.2']),0)
            self.assertEqual(len(calls),2)
            self.assertIsNone(calls[0][1])
            self.assertIn('TARGETED_FAIL', calls[1][1])
            state_files=list(root.glob('atlas-supervisor-*/state.json'))
            self.assertEqual(json.loads(state_files[0].read_text())['status'],'SUPERVISOR_COMPLETE')

    def test_reviewer_unreliable_twice_stops_without_push(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)/'logs'; repo=Path(d)/'repo'; repo.mkdir()
            calls=[]
            def run_once(t,path,hours,evidence,rep):
                calls.append(1)
                return {'task':t,'status':'BLOCKED_REVIEWER_UNRELIABLE','attempts':[{'status':'REVIEW'}]}
            fake_git=lambda _repo,*args,**kw: mock.Mock(stdout='' if args[0]=='status' else 'https://github.com/YoshKoz/ro-miyoo.git',returncode=0)
            with mock.patch.object(supervisor,'ROOT',root), \
                 mock.patch.object(supervisor,'git_run',side_effect=fake_git), \
                 mock.patch.object(supervisor,'fetch_main',return_value='a'*40), \
                 mock.patch.object(supervisor,'is_on_main',return_value=False), \
                 mock.patch.object(supervisor,'latest_history',return_value={}), \
                 mock.patch.object(supervisor,'run_once',side_effect=run_once):
                self.assertEqual(supervisor.main(['--repo',str(repo),'--only','ATLAS-02','--max-hours','0.2']),2)
            self.assertEqual(len(calls),2)


if __name__ == '__main__':
    unittest.main()
