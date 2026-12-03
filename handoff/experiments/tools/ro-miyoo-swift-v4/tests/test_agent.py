import json
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import agent


def cmd(*args, cwd):
    p = subprocess.run(args, cwd=cwd, text=True, capture_output=True)
    if p.returncode:
        raise AssertionError((args,p.stdout,p.stderr))
    return p.stdout


class Workspace(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = Path(self.tmp.name)
        self.main = base / 'main'
        self.work = base / 'work'
        self.main.mkdir()
        cmd('git','init','-q',cwd=self.main)
        cmd('git','config','user.email','test@example.invalid',cwd=self.main)
        cmd('git','config','user.name','Local Test',cwd=self.main)
        (self.main/'hello.txt').write_text('old\n')
        (self.main/'assets').mkdir()
        (self.main/'assets'/'data.grf').write_text('asset')
        cmd('git','add','.',cwd=self.main)
        cmd('git','commit','-qm','initial',cwd=self.main)
        cmd('git','worktree','add','-qb','ai-test',str(self.work),'HEAD',cwd=self.main)

    def tearDown(self):
        self.tmp.cleanup()

    def test_validate_and_protected_paths(self):
        self.assertTrue(agent.validate_repo(self.work))
        for path in ('../outside', 'assets/data.grf', 'AGENTS.md', '.git/config', '.env', 'x/../../a'):
            with self.assertRaises(ValueError):
                agent.guard_path(self.work,path,allow_missing=True,for_write=True)

    def test_patch_and_digest(self):
        before = agent.content_digest(self.work)
        diff = 'diff --git a/hello.txt b/hello.txt\n--- a/hello.txt\n+++ b/hello.txt\n@@ -1 +1 @@\n-old\n+new\n'
        result = agent.git_patch(self.work, diff)
        self.assertTrue(result['applied'],result)
        self.assertEqual((self.work/'hello.txt').read_text(),'new\n')
        self.assertNotEqual(before,agent.content_digest(self.work))

    def test_asset_patch_denied(self):
        patch = 'diff --git a/assets/data.grf b/assets/data.grf\n--- a/assets/data.grf\n+++ b/assets/data.grf\n@@ -1 +1 @@\n-asset\n+oops\n'
        with self.assertRaises(ValueError):
            agent.git_patch(self.work,patch)

    def test_model_driven_multi_step_and_resume(self):
        actions = [
            {'tool':'plan','tasks':[{'id':'T1','description':'update text','status':'active'}]},
            {'tool':'read','path':'hello.txt'},
            {'tool':'focus','target':'hello.txt content is outdated','hypothesis':'The text contains old instead of new','evidence':'read tool returned hello.txt as old','verification':'The verify named test should pass after patch'},
            {'tool':'test','name':'baseline'},
            {'tool':'patch','diff':'diff --git a/hello.txt b/hello.txt\n--- a/hello.txt\n+++ b/hello.txt\n@@ -1 +1 @@\n-old\n+new\n'},
            {'tool':'test','name':'verify'},
            {'tool':'finish','summary':'changed old to new; verify passed'}
        ]
        class Handler(BaseHTTPRequestHandler):
            def do_POST(self):
                self.rfile.read(int(self.headers['content-length']))
                value = actions.pop(0) if actions else {'tool':'finish','summary':'done'}
                output = json.dumps({'message':{'content':json.dumps(value)}}).encode()
                self.send_response(200)
                self.send_header('Content-Type','application/json')
                self.send_header('Content-Length',str(len(output)))
                self.end_headers(); self.wfile.write(output)
            def log_message(self,*a): pass
        server = ThreadingHTTPServer(('127.0.0.1',0),Handler)
        thread = threading.Thread(target=server.serve_forever, daemon=True); thread.start()
        try:
            conf = Path(self.tmp.name)/'config.json'
            goal = Path(self.tmp.name)/'goal.md'
            state = Path(self.tmp.name)/'state'
            conf.write_text(json.dumps({'ollama_host':f'http://127.0.0.1:{server.server_port}',
                'coder_model':'mock-installed-model','reviewer_model':'',
                'tests':{'baseline':{'argv':['python3','-c',"assert open('hello.txt').read() == 'old\\n'"]},'verify':{'argv':['python3','-c',"assert open('hello.txt').read() == 'new\\n'"]}}}))
            goal.write_text('Update hello.txt.')
            args = ['--repo',str(self.work),'--config',str(conf),'--goal-file',str(goal),'--state-dir',str(state)]
            self.assertEqual(agent.main(args+['--steps','2']),1)
            self.assertEqual(agent.main(args+['--steps','7','--resume']),0)
            report = list(state.glob('*/REPORT.md'))[0].read_text()
            self.assertIn('FINISHED_UNREVIEWED',report)
            self.assertIn('verify: exit 0', report)
            self.assertEqual((self.work/'hello.txt').read_text(),'new\n')
        finally:
            server.shutdown(); server.server_close()


if __name__ == '__main__':
    unittest.main()
