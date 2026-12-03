import ast
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

class RunnerContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = (ROOT / 'runner.py').read_text(encoding='utf-8')
        cls.ast = ast.parse(cls.source)

    def test_supervisor_evidence_is_passed_to_swift(self):
        self.assertIn('feedback=recovery_note[:2500]', self.source)
        self.assertIn("p.add_argument('--recovery-note'", self.source)
        self.assertIn('if feedback:instruction+=', self.source)

    def test_negative_review_and_full_tests_required(self):
        self.assertIn('reviewer_negative_control(run)', self.source)
        self.assertIn("'CC=gcc bash build.sh test'", self.source)
        self.assertIn('INKLING_NEGATIVE_CONTROL_FAILED', self.source)
        self.assertIn("if verdict['verdict']=='APPROVE':", self.source)

    def test_direct_push_is_nonforce_and_with_lease(self):
        self.assertIn("if current!=base:", self.source)
        self.assertIn("'HEAD:refs/heads/main'", self.source)
        push = self.source.split('def push_commit(')[1].split('def sample_real_maps(')[0]
        self.assertNotIn("'--force'", push)
        self.assertNotIn("'--force-with-lease'", push)

    def test_trusted_hashes_still_checked(self):
        self.assertIn('TRUSTED_TEST_OR_HOOK_MODIFIED', self.source)
        self.assertIn('OUT_OF_SCOPE_MODIFICATION', self.source)
        self.assertIn('MODEL_SOURCE_SYMLINK_FORBIDDEN', self.source)

if __name__ == '__main__':
    unittest.main()
