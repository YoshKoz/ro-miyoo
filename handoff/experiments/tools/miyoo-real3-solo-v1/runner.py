#!/usr/bin/env python3
"""Three real RO-Miyoo corrections: independent check -> Aider -> isolated test.
Only disposable git archive copies. Nothing is pushed, committed or edited in source checkout.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import stat
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.request
import uuid

HERE = Path(__file__).resolve().parent
TASKS = json.loads((HERE / 'tasks.json').read_text(encoding='utf-8'))
IMAGE = 'ro-g14-verifier:step1'
SERVER = 'http://127.0.0.1:8091'
MODEL = 'inkling-test'
OUTPUT_ROOT = Path.home() / 'miyoo-real3-runs'


def now():
    return dt.datetime.now(dt.timezone.utc).isoformat(timespec='seconds')


def note(*args):
    print(*args, flush=True)


def call(cmd, *, cwd=None, timeout=30):
    return subprocess.run(cmd, cwd=cwd, text=True, capture_output=True, timeout=timeout, check=False)


def group_process(cmd, *, cwd, env=None, timeout=240, input_text=None):
    proc = subprocess.Popen(cmd, cwd=cwd, env=env, text=True,
                            stdin=subprocess.PIPE if input_text is not None else subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True)
    try:
        out, _ = proc.communicate(input=input_text, timeout=timeout)
        return proc.returncode, out, False
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            out, _ = proc.communicate(timeout=10)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            out, _ = proc.communicate(timeout=10)
        return 124, out, True


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tree_state(root):
    """Detect add/remove/content/symlink/permission changes, not just git diff."""
    found = {}
    for folder, dirs, files in os.walk(root, followlinks=False):
        dirs[:] = sorted(dirs)
        for name in sorted(dirs + files):
            p = Path(folder) / name
            rel = p.relative_to(root).as_posix()
            st = os.lstat(p)
            if stat.S_ISLNK(st.st_mode):
                val = ('link', os.readlink(p))
            elif stat.S_ISREG(st.st_mode):
                val = ('file', stat.S_IMODE(st.st_mode), digest(p))
            elif stat.S_ISDIR(st.st_mode):
                val = ('dir',)
            else:
                val = ('other', st.st_mode)
            found[rel] = val
    return found


def health(wait=100):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    end = time.monotonic() + wait
    last = ''
    while True:
        try:
            with opener.open(SERVER + '/health', timeout=8) as r:
                if r.status != 200: raise ValueError(f'health HTTP {r.status}')
                body = json.load(r)
                if body.get('status') != 'ok': raise ValueError('health not ok')
            with opener.open(SERVER + '/v1/models', timeout=8) as r:
                m = json.load(r)
                names = [e.get('id') for e in m.get('data', [])]
                if MODEL not in names: raise ValueError(f'model alias absent: {names}')
            return
        except Exception as exc:
            last = repr(exc)
            if time.monotonic() >= end:
                raise RuntimeError('llama.cpp server unavailable: ' + last) from exc
            time.sleep(3)


def get_repo(repo):
    repo = repo.expanduser().resolve(strict=True)
    r = call(['git', '-C', str(repo), 'rev-parse', '--show-toplevel'])
    if r.returncode or Path(r.stdout.strip()).resolve() != repo:
        raise RuntimeError(f'not a git repository root: {repo}')
    if not (repo / 'AGENTS.md').is_file() or not (repo / 'engine/ro_jobs.c').is_file():
        raise RuntimeError('not an expected RO-Miyoo checkout')
    head = call(['git', '-C', str(repo), 'rev-parse', 'HEAD'])
    if head.returncode: raise RuntimeError('could not pin HEAD')
    modified = call(['git', '-C', str(repo), 'status', '--porcelain', '--untracked-files=no'])
    return repo, head.stdout.strip(), bool(modified.stdout.strip())


def archive_checkout(repo, sha, dest):
    """Export only tracked bytes from the pinned local commit, no .git or secrets."""
    dest.mkdir(parents=True, exist_ok=False)
    proc = subprocess.Popen(['git', '-C', str(repo), 'archive', '--format=tar', sha],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        # Git archive gives clean paths; Python 3.14 data filter blocks unsafe links.
        with tarfile.open(fileobj=proc.stdout, mode='r|') as tf:
            tf.extractall(dest, filter='data')
    except Exception:
        proc.kill()
        proc.wait()
        raise
    finally:
        proc.stdout.close()
    err = proc.stderr.read().decode('utf-8', 'replace')
    rc = proc.wait(timeout=60)
    proc.stderr.close()
    if rc: raise RuntimeError(f'git archive failed: {err[:500]}')


def isolated_verify(work: Path, task: dict, result_dir: Path, phase: str, *, broad=False):
    """Run independent oracle / unchanged repository regression under rootless Podman."""
    token = uuid.uuid4().hex[:16]
    container = f'miyoo-real3-{os.getpid()}-{token}'
    log_path = result_dir / f'{phase}.log'
    if broad:
        bash_code = f'''set -Eeuo pipefail
printf '%s\\n' 'VERIFIER_STARTED_{token}'
mkdir -p /tmp/work
cp -a /src/. /tmp/work/
cd /tmp/work
if bash ./build.sh test; then
  echo BROAD_SUITE_OK_{token}
  echo VERIFIER_FINISHED_PASS_{token}
else
  r=$?
  echo BROAD_SUITE_FAIL_{token}_$r
  echo VERIFIER_FINISHED_FAIL_{token}
  exit 42
fi
'''
        timeout = 720
    else:
        oracle = task['oracle']
        if task['kind'] == 'c':
            bash_cmd = f'''gcc -std=c99 -O1 -g -Wall -Wextra -Werror -pedantic \\
 -fsanitize=undefined -fno-sanitize-recover=all -I /tmp/work/engine \\
 /tmp/work/engine/ro_jobs.c /trusted/{oracle} -o /tmp/test_jobs && \\
 UBSAN_OPTIONS=halt_on_error=1 /tmp/test_jobs'''
        else:
            bash_cmd = f'PYTHONDONTWRITEBYTECODE=1 python3 -B /trusted/{oracle} /tmp/work'
        bash_code = f'''set -Eeuo pipefail
printf '%s\\n' 'VERIFIER_STARTED_{token}'
mkdir -p /tmp/work
cp -a /src/. /tmp/work/
if {bash_cmd}; then
  echo ORACLE_PASS_{token}
  echo VERIFIER_FINISHED_PASS_{token}
else
  r=$?
  echo ORACLE_FAIL_{token}_$r
  echo VERIFIER_FINISHED_FAIL_{token}
  exit 42
fi
'''
        timeout = 240
    cmd = ['podman', 'run', '-i', '--rm', '--name', container, '--network=none',
           '--userns=keep-id', '--user', f'{os.getuid()}:{os.getgid()}',
           '--cap-drop=ALL', '--security-opt=no-new-privileges', '--read-only',
           '--memory=4g', '--pids-limit=192', '--tmpfs', '/tmp:rw,nosuid,nodev,size=1024m',
           '-v', f'{work.resolve()}:/src:ro']
    if not broad:
        cmd += ['-v', f'{(HERE / "oracles" / task["oracle"]).resolve()}:/trusted/{task["oracle"]}:ro']
    cmd += ['-w', '/tmp', '--entrypoint', '/bin/bash', IMAGE, '-s']
    try:
        rc, output, timeout_hit = group_process(cmd, cwd=result_dir, timeout=timeout, input_text=bash_code)
    except Exception as exc:
        rc, output, timeout_hit = 125, f'RUNNER_EXCEPTION: {exc}', False
    log_path.write_text(output, encoding='utf-8')
    # Detect a lost/stranded container. Cleanup errors are infrastructure failures.
    try:
        rm = call(['podman', 'rm', '-f', '--ignore', container], timeout=30)
        exists = call(['podman', 'container', 'exists', container], timeout=15)
        cleaned = rm.returncode == 0 and exists.returncode == 1
    except Exception:
        cleaned = False
    lines = set(output.splitlines())
    start = f'VERIFIER_STARTED_{token}' in lines
    passed = f'VERIFIER_FINISHED_PASS_{token}' in lines
    failed = f'VERIFIER_FINISHED_FAIL_{token}' in lines
    oracle_pass = f'ORACLE_PASS_{token}' in lines if not broad else f'BROAD_SUITE_OK_{token}' in lines
    oracle_fail = any(line.startswith(f'ORACLE_FAIL_{token}_' if not broad else f'BROAD_SUITE_FAIL_{token}_') for line in lines)
    if not (start and cleaned) or timeout_hit:
        verdict = 'INFRA_FAILURE'
    elif rc == 0 and passed and oracle_pass and not failed:
        verdict = 'PASS'
    elif rc == 42 and failed and oracle_fail and not passed:
        verdict = 'FAIL'
    else:
        verdict = 'INFRA_FAILURE'
    return {'verdict': verdict, 'exit':rc, 'started':start, 'finished':passed or failed,
            'cleaned':cleaned, 'timeout':timeout_hit, 'log':str(log_path)}


def aider(work: Path, task: dict, task_dir: Path, max_seconds: int):
    cfg = task_dir / 'aider-config.yml'
    cfg.write_text('{}\n', encoding='utf-8')
    path = task['path']
    prompt = (task['prompt'] + '\nFollow the repository AGENTS.md. Do not edit tests, '
              'configuration, other source files, or invoke shell commands. '
              'Focus on the listed target file only.')
    env = os.environ.copy()
    env.update({'OPENAI_API_BASE':SERVER+'/v1', 'OPENAI_API_KEY':'local-only',
                'NO_PROXY':'127.0.0.1,localhost','no_proxy':'127.0.0.1,localhost',
                'HTTP_PROXY':'http://127.0.0.1:9','HTTPS_PROXY':'http://127.0.0.1:9',
                'ALL_PROXY':'http://127.0.0.1:9','AIDER_ANALYTICS':'false'})
    # Aider uses relative paths inside repo export; it is not allowed to run tests or make commits.
    cmd = ['aider', '--config', str(cfg), '--no-git', '--model', f'openai/{MODEL}',
           '--edit-format', task.get('edit_format','diff'), '--no-auto-commits', '--no-auto-lint', '--no-auto-test',
           '--no-check-update', '--no-analytics', '--no-stream', '--no-pretty',
           '--no-show-model-warnings', '--no-suggest-shell-commands',
           '--map-tokens','0', '--no-gitignore',
           '--input-history-file', str(task_dir/'aider.input.history'),
           '--chat-history-file', str(task_dir/'aider.chat.history.md'),
           '--read', 'AGENTS.md', '--message', prompt, path]
    rc, output, timed_out = group_process(cmd, cwd=work, env=env, timeout=max_seconds)
    output_log = task_dir / 'aider.log'
    output_log.write_text(output, encoding='utf-8')
    return {'exit':rc,'timeout':timed_out,'log':str(output_log)}


def write_report(root, tasks, pin, start, dirty):
    payload = {'created_utc':start,'updated_utc':now(), 'repo_head':pin,
               'repo_worktree_dirty_ignored':dirty,'lead':'Inkling-2-Mini IQ3_S llama.cpp b12845 Aider scoped edit formats',
               'reviewer':'NONE','tasks':tasks,'complete':len(tasks)==3}
    p = root / 'results.json'
    tmp = p.with_suffix('.tmp')
    tmp.write_text(json.dumps(payload, indent=2, ensure_ascii=False)+'\n')
    tmp.replace(p)
    good = sum(x['result']=='PASS' for x in tasks)
    rows = ['# Project Miyoo lokaal — 3 echte RO-Miyoo-taken', '',
            f'- Start UTC: {start}',f'- Updated UTC: {payload["updated_utc"]}',
            f'- Repository commit (local HEAD): `{pin}`',
            '- Repository uncommitted changes: ignored; only tracked HEAD was used' if dirty else '- Repository working tree: tracked HEAD snapshot',
            f'- Status: {"COMPLETE" if payload["complete"] else "PARTIAL"}',
            f'- Lead: Inkling-2-Mini IQ3_S via llama.cpp + Aider, solo (diff for larger files, whole for save inspector)',
            f'- **SCORE: {good} / {len(tasks)} successful real-source corrections**','',
            '| Task | Baseline | Aider | Oracle | Repository tests | Result | Seconds |',
            '|---|---|---:|---|---|---|---:|']
    for t in tasks:
        rows.append(f'| {t["id"]} | {t.get("baseline",{}).get("verdict","NOT_RUN")} | '
                    f'{t.get("aider",{}).get("exit","NOT_RUN")} | {t.get("oracle",{}).get("verdict","NOT_RUN")} | '
                    f'{t.get("broader",{}).get("verdict","NOT_RUN")} | **{t["result"]}** | {t["elapsed"]:.1f} |')
    rows += ['', 'PASS = real tracked source changed, no other files changed, baseline fails, independent oracle passes, and full repository tests pass.',
             'Every task starts from the same pinned local commit. No reviewer, no Codex, no push, no commits, and no device tests.',
             'Repo-wide tests run inside rootless Podman with no network. AI/Aider itself still runs under normal WSL user permissions (not yet a fully sandboxed agent).',
             'Results are local; inspect each task directory for patched sources and full private logs. Do not upload entire logs/source without checking for private content.','']
    (root / 'RESULTS.md').write_text('\n'.join(rows), encoding='utf-8')


def run_task(root, repo, pin, task, max_seconds, broad_baseline):
    name = task['id']; td = root / name
    td.mkdir(exist_ok=True)
    work = td / 'work'
    started = time.monotonic()
    entry={'id':name,'path':task['path'],'result':'BLOCKED','baseline':{}, 'aider':{},'oracle':{},'broader':{}}
    note(f'\n===== {name} =====')
    try:
        archive_checkout(repo,pin,work)
        target = work/task['path']
        if not target.is_file() or target.is_symlink():
            raise RuntimeError('missing or symlinked target at pinned commit')
        original = tree_state(work)
        note('Baseline: independent check must FAIL on existing project source')
        base = isolated_verify(work,task,td,'baseline')
        entry['baseline']=base
        if base['verdict']=='PASS':
            entry['result']='ALREADY_FIXED_OR_INVALID_BASELINE'
            note('SKIP: baseline already passes; cannot credit Lead with existing fix')
            return entry
        if base['verdict']!='FAIL':
            entry['result']='INVALID_BASELINE_INFRA'
            note('BLOCKED: baseline verifier did not reliably fail; inspect log')
            return entry
        health(wait=45)
        note('Inkling solo -> Aider editing real tracked source')
        edit=aider(work,task,td,max_seconds)
        entry['aider']=edit
        if edit['exit']!=0 or edit['timeout']:
            entry['result']='AIDER_TIMEOUT' if edit['timeout'] else 'AIDER_ERROR'
            note('FAIL:',entry['result'])
            return entry
        modified=tree_state(work)
        diff={p for p in (original.keys() | modified.keys()) if original.get(p)!=modified.get(p)}
        entry['changed_files']=sorted(diff)
        if diff != {task['path']} or not target.is_file() or target.is_symlink():
            entry['result']='SCOPE_VIOLATION_OR_NO_EDIT'
            note('FAIL: only target file may change; got:',sorted(diff)[:12])
            return entry
        note('PASS: exactly one allowed source file changed')
        entry['oracle']=isolated_verify(work,task,td,'post_oracle')
        if entry['oracle']['verdict']!='PASS':
            entry['result']='ORACLE_FAIL' if entry['oracle']['verdict']=='FAIL' else 'ORACLE_INFRA'
            note('FAIL:',entry['result'])
            return entry
        note('PASS: independent oracle in offline Podman')
        if broad_baseline != 'PASS':
            entry['result']='NARROW_PASS_REGRESSION_BASELINE_NOT_PASS'
            note('UNSCORED: original repo-wide test suite not passing; cannot attribute regressions')
            return entry
        entry['broader']=isolated_verify(work,task,td,'repo_regression',broad=True)
        if entry['broader']['verdict']!='PASS':
            entry['result']='REGRESSION_FAIL' if entry['broader']['verdict']=='FAIL' else 'REGRESSION_INFRA'
            note('FAIL:',entry['result'])
            return entry
        entry['result']='PASS'
        note('RESULT=PASS: real source edit + independent oracle + existing project tests')
        return entry
    except Exception as exc:
        entry['result']='RUNNER_ERROR'
        entry['error']=repr(exc)
        note('BLOCKED:',repr(exc))
        return entry
    finally:
        entry['elapsed']=round(time.monotonic()-started,1)


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--repo',type=Path, default=Path.home()/'projects/ro-miyoo-roadmap')
    ap.add_argument('--max-task-minutes',type=int,default=45)
    a=ap.parse_args()
    if not 5<=a.max_task_minutes<=120:
        ap.error('max-task-minutes must be between 5 and 120')
    OUTPUT_ROOT.mkdir(parents=True,exist_ok=True)
    os.chmod(OUTPUT_ROOT,0o700)
    with (OUTPUT_ROOT/'.solo3.lock').open('w') as lock:
        try: fcntl.flock(lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:
            note('BLOCKED: another three-task run is active');return 2
        root=OUTPUT_ROOT/(dt.datetime.now().strftime('%Y%m%d-%H%M%S')+'-'+uuid.uuid4().hex[:6])
        root.mkdir(mode=0o700)
        note('RUN_DIR='+str(root))
        start=now(); entries=[]; pin='UNKNOWN'; dirty=False
        try:
            for b in ('git','tar','podman','aider','python3','gcc'):
                if not shutil.which(b): raise RuntimeError(f'prerequisite missing: {b}')
            r=call(['podman','info','--format','{{.Host.Security.Rootless}}'],timeout=30)
            if r.returncode!=0 or r.stdout.strip()!='true': raise RuntimeError('Podman must be rootless')
            if call(['podman','image','exists',IMAGE]).returncode:
                raise RuntimeError(f'Podman verifier image missing: {IMAGE}')
            repo,pin,dirty=get_repo(a.repo)
            note('LOCAL_REPO_HEAD='+pin)
            if dirty: note('INFO: uncommitted changes in source checkout are excluded from benchmark')
            health()
            # Original unmodified project tests must run successfully for regression comparison.
            note('BASELINE PROJECT SUITE: pinned repository snapshot, no AI')
            clean=root/'baseline_source'
            archive_checkout(repo,pin,clean)
            original_broad=isolated_verify(clean,TASKS[0],root,'original_repo_tests',broad=True)
            note('ORIGINAL_PROJECT_TESTS='+original_broad['verdict'])
            if original_broad['verdict']!='PASS':
                note('CAUTION: model narrow fixes can still be checked but no official PASS without original project suite')
            # Prevent model seeing independent test sources: outside exported repo worktree.
            for task in TASKS:
                e=run_task(root,repo,pin,task,a.max_task_minutes*60,original_broad['verdict'])
                entries.append(e)
                write_report(root,entries,pin,start,dirty)
                note(f'PROGRESS={len(entries)}/3 PASS={sum(z["result"]=="PASS" for z in entries)}')
            note('FINAL_RESULTS='+str(root/'RESULTS.md'))
            return 0
        except Exception as exc:
            note('FATAL_PRECHECK='+repr(exc))
            (root/'preflight_error.txt').write_text(repr(exc)+'\n')
            write_report(root,entries,pin,start,dirty)
            return 3

if __name__=='__main__':
    sys.exit(main())
