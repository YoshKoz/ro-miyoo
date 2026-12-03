#!/usr/bin/env python3
"""Local goal-driven coding agent. Standard library only, runs exclusively in a Git worktree."""
import argparse
import datetime as dt
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request

DEFAULT_HOST = 'http://127.0.0.1:11434'
EXCLUDED = {'.git', '.env', '.ssh', '.aws', '.config', 'node_modules', '__pycache__'}
BLOCKED_SUFFIX = {'.grf', '.rdb', '.png', '.jpg', '.jpeg', '.gif', '.zip', '.tar', '.gz', '.exe', '.dll', '.so', '.mp3', '.ogg'}


def shell(args, cwd, timeout=30):
    p = subprocess.run(args, cwd=cwd, text=True, capture_output=True, timeout=timeout, shell=False)
    return {'code': p.returncode, 'stdout': p.stdout[-12000:], 'stderr': p.stderr[-5000:]}


def chat(host, model, messages, temperature=0.1, timeout=240):
    data = json.dumps({'model': model, 'messages': messages, 'stream': False,
                       'options': {'temperature': temperature, 'num_ctx': 16384}}).encode()
    req = urllib.request.Request(host.rstrip('/') + '/api/chat', data=data,
                                 headers={'Content-Type': 'application/json'})
    with urllib.request.urlopen(req, timeout=timeout) as response:
        obj = json.load(response)
    return obj['message']['content']


def parse_json(raw):
    raw = raw.strip()
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        pass
    match = re.search(r'```(?:json)?\s*(\{.*?\})\s*```', raw, re.S)
    if match:
        return json.loads(match.group(1))
    start = raw.find('{')
    if start >= 0:
        obj, _ = json.JSONDecoder().raw_decode(raw[start:])
        return obj
    raise ValueError('Model returned no JSON object')


def safe_path(root, relative, must_exist=True):
    if not isinstance(relative, str) or not relative or relative.startswith(('/', '~')) or '\\' in relative:
        raise ValueError('Invalid relative path')
    parts = Path(relative).parts
    if any(part in ('..', '.') or part in EXCLUDED or part.startswith('.git') for part in parts):
        raise ValueError('Blocked path')
    path = root.joinpath(*parts)
    if any(p.is_symlink() for p in (path, *path.parents) if p != root.parent):
        raise ValueError('Symlink path denied')
    if not path.resolve().is_relative_to(root.resolve()):
        raise ValueError('Path outside worktree')
    if path.suffix.lower() in BLOCKED_SUFFIX or path.name in ('AGENTS.md', '.gitignore'):
        raise ValueError('Protected asset or policy file')
    if must_exist and not path.is_file():
        raise ValueError('Not a regular file')
    return path


def list_files(root, scope='.'):
    if scope != '.':
        safe_path(root, scope, must_exist=False)
    base = root if scope == '.' else root / scope
    if not base.is_dir():
        raise ValueError('Not a directory')
    out = []
    for path in base.rglob('*'):
        if len(out) >= 300:
            break
        rel = path.relative_to(root)
        if any(x in EXCLUDED or x.startswith('.git') for x in rel.parts):
            continue
        if path.is_file() and not path.is_symlink() and path.suffix.lower() not in BLOCKED_SUFFIX:
            out.append(str(rel))
    return '\n'.join(out)[:16000]


def run_action(root, action, tests):
    kind = action.get('action')
    if kind == 'list':
        return {'files': list_files(root, action.get('path', '.'))}
    if kind == 'read':
        path = safe_path(root, action.get('path'))
        start = max(1, int(action.get('start', 1)))
        count = min(220, max(1, int(action.get('count', 130))))
        with path.open('r', encoding='utf-8', errors='replace') as f:
            lines = [line.rstrip('\n') for i, line in enumerate(f, 1) if start <= i < start + count]
        return {'path': action['path'], 'start': start, 'lines': '\n'.join(f'{start+i}: {line}' for i, line in enumerate(lines))}
    if kind == 'search':
        pattern = str(action.get('pattern', ''))
        if not pattern or len(pattern) > 160:
            raise ValueError('Search term missing/too long')
        # Literal grep: no shell and no search outside the worktree.
        result = shell(['git', 'grep', '-n', '-F', '-I', '-e', pattern, '--', ':!*.grf', ':!*.rdb'], root, 25)
        return {'matches': result['stdout'][:16000], 'code': result['code']}
    if kind == 'patch':
        patch = action.get('diff', '')
        if not isinstance(patch, str) or not patch.startswith('diff --git ') or len(patch) > 32000:
            raise ValueError('Supply a bounded unified git diff')
        paths = re.findall(r'^diff --git a/(.+?) b/(.+)$', patch, re.M)
        if not paths or len(paths) > 4:
            raise ValueError('Patch must touch 1 to 4 files')
        for before, after in paths:
            if before != after:
                raise ValueError('Renames are disallowed in v1')
            safe_path(root, before, must_exist=False)
        if ('GIT binary patch' in patch or 'Binary files' in patch or 'new file mode 120000' in patch or
                'deleted file mode' in patch or '\nrename ' in patch or '\ncopy ' in patch):
            raise ValueError('Binary/deletion/rename patch denied')
        check = subprocess.run(['git', 'apply', '--check', '--'], input=patch, text=True,
                               cwd=root, capture_output=True, timeout=15)
        if check.returncode:
            return {'applied': False, 'reason': check.stderr[-4000:]}
        p = subprocess.run(['git', 'apply', '--'], input=patch, text=True,
                           cwd=root, capture_output=True, timeout=15)
        if p.returncode:
            return {'applied': False, 'reason': p.stderr[-4000:]}
        return {'applied': True, 'status': shell(['git', 'status', '--short'], root)}
    if kind == 'test':
        name = action.get('name')
        if name not in tests:
            raise ValueError('Only configured test names may execute')
        args = tests[name]
        if not isinstance(args, list) or not args or any(not isinstance(s, str) for s in args):
            raise ValueError('Invalid test configuration')
        return {'test': name, **shell(args, root, timeout=180)}
    if kind == 'status':
        return {'git_status': shell(['git', 'status', '--short'], root),
                'diff_stat': shell(['git', 'diff', '--stat'], root),
                'diff': shell(['git', 'diff', '--'], root)['stdout']}
    if kind == 'finish':
        return {'finish_requested': True, 'summary': str(action.get('summary', ''))[:4000]}
    raise ValueError('Unknown action. Allowed: list, read, search, patch, test, status, finish')


SYSTEM = '''You are an autonomous local coding agent working on the RO Miyoo project.
Your objective is to achieve the user's GOAL, not to follow a predetermined edit script.
Choose your own investigation, implementation, testing and debugging steps.
You have tools and must decide which to call. First inspect relevant source and tests.
After each patch, run appropriate tests. If they fail, independently diagnose and repair.
Do not prematurely finish: request finish only after evidence supports your result, or explain a blocker.
Work in small changes; do not modify assets, AGENTS.md, secrets, or Git policies.
You may not ask the human to run arbitrary unsafe commands. Never push, fetch, commit or delete files.
Output exactly one JSON object per turn. NO prose, NO markdown fences:
{"action":"list","path":"."}
{"action":"search","pattern":"literal string"}
{"action":"read","path":"src/file.c","start":1,"count":130}
{"action":"patch","diff":"diff --git a/file b/file\\n..."}
{"action":"test","name":"build"}
{"action":"status"}
{"action":"finish","summary":"what was achieved and tested, or exactly what blocked progress"}
Use one action per turn. The tool response is returned next turn. Maintain your own short plan.
'''


def reviewer_check(host, model, goal, diff, test_history):
    prompt = (f'Goal: {goal}\nGit diff:\n{diff[-22000:]}\nTest evidence:\n'
              f'{json.dumps(test_history[-10:], ensure_ascii=False)[:9000]}\n'
              'Review this code strictly. Output ONLY JSON: '
              '{"decision":"PASS" or "FAIL", "reason":"specific evidence", "required_fix":"..."}. '
              'FAIL if unresolved defects or inadequate tests. No markdown.')
    raw = chat(host, model, [{'role': 'user', 'content': prompt}], temperature=0)
    obj = parse_json(raw)
    return obj if obj.get('decision') in ('PASS', 'FAIL') else {'decision': 'FAIL', 'reason': 'Invalid review', 'raw': raw[:1000]}


def main():
    p = argparse.ArgumentParser(description='Autonomous local coding agent: safe worktree + fixed test commands')
    p.add_argument('--repo', required=True, help='Dedicated, clean Git worktree (NOT the central repo)')
    p.add_argument('--goal-file', required=True)
    p.add_argument('--config', required=True, help='JSON map of named tests to argv arrays')
    p.add_argument('--model', default=os.environ.get('CODER_MODEL', 'qwen3.5:9b'))
    p.add_argument('--review-model', default=os.environ.get('REVIEW_MODEL', 'gemma4:e4b'))
    p.add_argument('--host', default=os.environ.get('OLLAMA_HOST', DEFAULT_HOST))
    p.add_argument('--steps', type=int, default=45)
    p.add_argument('--log-dir', default=None)
    args = p.parse_args()
    root = Path(args.repo).expanduser().resolve()
    if not root.is_dir():
        p.error('Worktree does not exist')
    check = shell(['git', 'rev-parse', '--show-toplevel'], root)
    if check['code'] or Path(check['stdout'].strip()).resolve() != root:
        p.error('Repo must be the exact root of a Git worktree')
    if not (root / '.git').is_file():
        p.error('For safety, provide a dedicated linked worktree (.git must be a file)')
    if shell(['git', 'status', '--porcelain'], root)['stdout'].strip():
        p.error('Worktree must be clean before starting (including untracked files)')
    goal = Path(args.goal_file).expanduser().read_text(encoding='utf-8').strip()
    tests = json.loads(Path(args.config).expanduser().read_text(encoding='utf-8'))['tests']
    if not goal or not isinstance(tests, dict) or not tests:
        p.error('Need goal and at least one configured test')
    log_dir = Path(args.log_dir).expanduser() if args.log_dir else Path.home() / '.local/state/ro-miyoo-auto'
    run = log_dir / dt.datetime.now(dt.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    run.mkdir(parents=True, exist_ok=False)
    (run / 'goal.txt').write_text(goal)
    print(f'RUN={run}', flush=True)
    messages = [{'role': 'system', 'content': SYSTEM}, {'role': 'user', 'content':
                f'GOAL:\n{goal}\n\nAvailable named tests: {json.dumps(list(tests))}. '
                f'Worktree: {root}. Start by inspecting the project and planning your own actions.'}]
    test_history = []
    result = 'STEP_LIMIT'
    for step in range(1, args.steps + 1):
        try:
            raw = chat(args.host, args.model, messages)
            action = parse_json(raw)
            if not isinstance(action, dict):
                raise ValueError('Expected JSON object')
            try:
                outcome = run_action(root, action, tests)
            except Exception as exc:
                outcome = {'error': f'{type(exc).__name__}: {exc}'}
            if action.get('action') == 'test':
                test_history.append(outcome)
            if outcome.get('finish_requested'):
                diff = shell(['git', 'diff', '--'], root)['stdout']
                if not diff.strip():
                    outcome['review'] = {'decision': 'FAIL', 'reason': 'No tracked source edits present'}
                    result = 'NO_EDITS'
                    break
                if not test_history or not any(x.get('code') == 0 for x in test_history):
                    outcome['review'] = {'decision': 'FAIL', 'reason': 'No successful test run yet'}
                    messages += [{'role': 'assistant', 'content': raw},
                                 {'role': 'user', 'content': json.dumps(outcome)}]
                    continue
                try:
                    review = reviewer_check(args.host, args.review_model, goal, diff, test_history)
                except Exception as exc:
                    review = {'decision': 'FAIL', 'reason': f'Reviewer unavailable: {exc}'}
                outcome['review'] = review
                if review.get('decision') == 'PASS':
                    result = 'REVIEW_PASS'
                    (run / 'final.patch').write_text(diff)
                    (run / 'summary.json').write_text(json.dumps({'result': result, 'summary': outcome['summary'],
                                                                  'review': review, 'tests': test_history}, indent=2))
                    print(f'{result}: {outcome["summary"]}', flush=True)
                    break
            record = {'step': step, 'action': action, 'outcome': outcome}
            (run / f'{step:03d}.json').write_text(json.dumps(record, indent=2, ensure_ascii=False))
            print(f'#{step} {action.get("action")} -> {str(outcome)[:260]}', flush=True)
            messages += [{'role': 'assistant', 'content': raw},
                         {'role': 'user', 'content': json.dumps(outcome, ensure_ascii=False)[:18000]}]
            # Keep full system instructions and first user goal, but limit historical context.
            if len(messages) > 22:
                messages = messages[:2] + [{'role': 'user', 'content':
                    'Previous steps have been truncated. Continue towards goal. Current summary of last actions:\n' +
                    '\n'.join(m['content'][:900] for m in messages[-8:])}]
        except (urllib.error.URLError, TimeoutError, ValueError, json.JSONDecodeError) as exc:
            print(f'#{step} MODEL_ERROR: {exc}', flush=True)
            (run / f'{step:03d}-error.txt').write_text(str(exc))
            messages.append({'role': 'user', 'content': f'Your previous response was invalid: {exc}. Output ONE valid action JSON.'})
    (run / 'result.txt').write_text(result + '\n')
    print(f'RESULT={result}\nLOG={run}\nWORKTREE={root}', flush=True)
    print('No commits, pushes or merges were performed.', flush=True)
    return 0 if result == 'REVIEW_PASS' else 2


if __name__ == '__main__':
    sys.exit(main())
