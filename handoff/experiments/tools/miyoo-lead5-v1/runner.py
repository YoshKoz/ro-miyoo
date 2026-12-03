#!/usr/bin/env python3
"""Five seeded two-source RO-Miyoo repairs: trusted reference -> seeded failure -> Aider -> isolated oracle -> ASan regression.
Only disposable git archive snapshots. No source checkout edits, pushes, commits or merges.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import difflib
import ast
import hashlib
import json
import os
import selectors
import shlex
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
MODEL = 'swift-opt'  # chosen from --model before every run
REASONING_EFFORT = 'medium'
OUTPUT_ROOT = Path.home() / 'miyoo-lead5-runs'
MIN_CONTEXT = 16384
AIDER_OUTPUT_BUDGET = 4096
PINNED_HEAD = '5ef21efac7679952c05834e5ed1ca60d00135220'  # same immutable repo snapshot for both models


def now():
    return dt.datetime.now(dt.timezone.utc).isoformat(timespec='seconds')


def note(*args):
    print(*args, flush=True)


def call(cmd, *, cwd=None, timeout=30):
    return subprocess.run(cmd, cwd=cwd, text=True, capture_output=True, timeout=timeout, check=False)



def group_process(cmd, *, cwd, env=None, timeout=240, input_text=None,
                  max_output=512*1024, idle_timeout=120):
    """Hard deadline, idle deadline and bounded output; never communicate() unbounded logs.

    Return (exit, captured_text, infrastructure_limit_hit). Use a process group so
    a stuck top-level subprocess can be terminated; Podman containers are additionally
    removed by isolated_verify in its finally path.
    """
    proc = subprocess.Popen(cmd, cwd=cwd, env=env,
                            stdin=subprocess.PIPE if input_text is not None else subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            start_new_session=True, bufsize=0)
    started = last_output = time.monotonic()
    captured = bytearray()
    abnormal = None
    sel = selectors.DefaultSelector()
    try:
        if input_text is not None:
            # This runner supplies short, fixed bash scripts; no unbounded input.
            payload = input_text.encode('utf-8')
            if len(payload) > 16000:
                raise ValueError('input script unexpectedly large')
            proc.stdin.write(payload)
            proc.stdin.close()
        sel.register(proc.stdout, selectors.EVENT_READ)
        while sel.get_map():
            t = time.monotonic()
            if t - started >= timeout:
                abnormal = f'HARD_TIMEOUT after {timeout}s'
                break
            if t - last_output >= idle_timeout:
                abnormal = f'IDLE_TIMEOUT after {idle_timeout}s without output'
                break
            ready = sel.select(timeout=0.25)
            if not ready:
                continue
            for key, _ in ready:
                chunk = os.read(key.fd, 65536)
                if not chunk:
                    sel.unregister(key.fileobj)
                    continue
                last_output = time.monotonic()
                if len(captured) + len(chunk) > max_output:
                    available = max(0, max_output-len(captured))
                    captured.extend(chunk[:available])
                    abnormal = f'OUTPUT_LIMIT {max_output} bytes exceeded'
                    break
                captured.extend(chunk)
            if abnormal:
                break
        if abnormal:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                pass
            # Kill remaining descendants even if the group leader exited.
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        try:
            rc = proc.wait(timeout=4)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            proc.wait(timeout=4)
            rc = 124
            abnormal = abnormal or 'WAIT_TIMEOUT'
        if abnormal:
            captured.extend(('\nRUNNER_INFRA_LIMIT: ' + abnormal + '\n').encode())
            return 124, captured.decode('utf-8', 'replace'), True
        return rc, captured.decode('utf-8', 'replace'), False
    finally:
        sel.close()
        if proc.stdin and not proc.stdin.closed:
            proc.stdin.close()
        proc.stdout.close()
        if proc.poll() is None:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            proc.wait(timeout=5)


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



def server_context():
    """llama.cpp /props reports the actual slot context, not a guessed model max."""
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(SERVER + '/props', timeout=10) as r:
            if r.status != 200: raise RuntimeError(f'/props HTTP {r.status}')
            props = json.load(r)
        n_ctx = props.get('default_generation_settings', {}).get('n_ctx')
        if not isinstance(n_ctx, int) or isinstance(n_ctx, bool) or n_ctx <= 0:
            raise RuntimeError(f'llama.cpp /props missing valid slot n_ctx: {n_ctx!r}')
        return n_ctx
    except (ValueError, KeyError, OSError) as exc:
        raise RuntimeError(f'Cannot verify actual llama.cpp context from /props: {exc}') from exc



def require_optimized_swift_process():
    """Check selected model launch flags (strict Swift optimized profile or Inkling CUDA).

    This checks *launch configuration*, not a measured MTP acceptance rate. Read
    llama-server console logs for true GPU/MTP operational confirmation.
    """
    r = call(['ps', '-ewwo', 'args'], timeout=8)
    if r.returncode:
        raise RuntimeError('LEAD_PROFILE_UNVERIFIED: ps process listing unavailable')
    process = None
    for line in r.stdout.splitlines():
        try:
            args = shlex.split(line)
        except ValueError:
            continue
        if not args or Path(args[0]).name != 'llama-server':
            continue
        if '--alias' in args and args[args.index('--alias')+1:args.index('--alias')+2] == [MODEL]:
            process = args
            break
    if not process:
        raise RuntimeError(f'LEAD_PROFILE_UNVERIFIED: no llama-server with --alias {MODEL}')
    required = {
        '--ctx-size': '16384',
        '--parallel': '1',
        '-ngl': '99',
        '--flash-attn': 'on',
    }
    if MODEL == 'swift-opt':
        required.update({
            '--cache-type-k': 'q8_0',
            '--cache-type-v': 'q8_0',
            '--spec-type': 'draft-mtp',
            '--spec-draft-n-max': '3',
            '--reasoning-effort': 'medium',
        })
    for flag, expected in required.items():
        try:
            i = process.index(flag)
            actual = process[i + 1]
        except (ValueError, IndexError):
            actual = 'MISSING'
        if actual != expected:
            raise RuntimeError(
                f'LEAD_PROFILE_UNVERIFIED: {flag} expected {expected}, got {actual}')
    return 'PASS'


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



def isolated_verify(work: Path, task: dict, result_dir: Path, phase: str, *, broad=False,
                    sanitizer_mode='asan-nopie'):
    # Independent verifier with explicit and reportable sanitizer mode.
    token = uuid.uuid4().hex[:16]
    container = f'miyoo-real3-{os.getpid()}-{token}'
    log_path = result_dir / f'{phase}.log'
    if broad:
        if sanitizer_mode == 'asan-nopie':
            suite_setup = '''export EXTRA_CFLAGS='-fno-pie -no-pie'
export ASAN_OPTIONS='abort_on_error=1:halt_on_error=1'
echo 'SANITIZER_MODE=ASAN_UBSAN_NONPIE' '''
        elif sanitizer_mode == 'ubsan-only':
            # Explicit, temporary CC wrapper outside the tracked repository.
            # Do NOT claim an ASan-verified PASS in this mode.
            suite_setup = '''cat > /tmp/gcc-ubsan-only <<'CC_WRAPPER'
#!/bin/bash
set -euo pipefail
args=()
for arg in "$@"; do
  case "$arg" in
    -fsanitize=address,undefined,float-cast-overflow)
      args+=('-fsanitize=undefined,float-cast-overflow') ;;
    *) args+=("$arg") ;;
  esac
done
exec gcc "${args[@]}"
CC_WRAPPER
chmod 700 /tmp/gcc-ubsan-only
export CC='/tmp/gcc-ubsan-only'
echo 'SANITIZER_MODE=UBSAN_ONLY_ASAN_NOT_RUN' '''
        else:
            raise ValueError(f'unknown sanitizer mode: {sanitizer_mode}')
        bash_code = f'''set -Eeuo pipefail
printf '%s\n' 'VERIFIER_STARTED_{token}'
mkdir -p /tmp/work
cp -a /src/. /tmp/work/
cd /tmp/work
{suite_setup}
if timeout --signal=TERM --kill-after=3s 540 bash ./build.sh test; then
  echo BROAD_SUITE_OK_{token}
  echo VERIFIER_FINISHED_PASS_{token}
else
  r=$?
  if [[ "$r" == 124 || "$r" == 137 || "$r" == 143 ]]; then
    echo BROAD_SUITE_INFRA_TIMEOUT_{token}_$r
    exit 124
  fi
  echo BROAD_SUITE_FAIL_{token}_$r
  echo VERIFIER_FINISHED_FAIL_{token}
  exit 42
fi
'''
        timeout = 590
    else:
        oracle = task['oracle']
        if '/' in oracle or oracle.startswith('.') or not oracle.endswith('.py'):
            raise ValueError(f'unsafe oracle path: {oracle}')
        bash_cmd = f'PYTHONDONTWRITEBYTECODE=1 python3 -B /trusted/{oracle} /tmp/work'
        bash_code = f'''set -Eeuo pipefail
printf '%s\n' 'VERIFIER_STARTED_{token}'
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
        timeout = 180
    cmd = ['podman', 'run', '-i', '--rm', '--name', container, '--network=none',
           '--userns=keep-id', '--user', f'{os.getuid()}:{os.getgid()}',
           '--cap-drop=ALL', '--security-opt=no-new-privileges', '--read-only',
           '--memory=4g', '--pids-limit=192', '--tmpfs', '/tmp:rw,nosuid,nodev,size=1024m',
           '-v', f'{work.resolve()}:/src:ro']
    if not broad:
        cmd += ['-v', f'{(HERE / "oracles" / task["oracle"]).resolve()}:/trusted/{task["oracle"]}:ro']
    cmd += ['-w', '/tmp', '--entrypoint', '/bin/bash', IMAGE, '-s']
    try:
        rc, output, limit_hit = group_process(cmd, cwd=result_dir, timeout=timeout,
                                              input_text=bash_code,
                                              max_output=512*1024,
                                              idle_timeout=180 if broad else 60)
    except Exception as exc:
        rc, output, limit_hit = 125, f'RUNNER_EXCEPTION: {exc}', True
    log_path.write_text(output, encoding='utf-8')
    # A timeout may leave a detached Podman container even after the host process died.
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
    if not (start and cleaned) or limit_hit or 'AddressSanitizer:DEADLYSIGNAL' in output:
        verdict = 'INFRA_FAILURE'
    elif rc == 0 and passed and oracle_pass and not failed:
        verdict = 'PASS'
    elif rc == 42 and failed and oracle_fail and not passed:
        verdict = 'FAIL'
    else:
        verdict = 'INFRA_FAILURE'
    return {'verdict': verdict, 'exit':rc, 'started':start, 'finished':passed or failed,
            'cleaned':cleaned, 'timeout_or_limit':limit_hit, 'log':str(log_path),
            'sanitizer_mode':sanitizer_mode if broad else 'ISOLATED_PY_ORACLE'}


def asan_runtime_probe(result_dir: Path):
    # Bounded sanitizer smoke, no repo, repeated to expose intermittent hangs.
    token = uuid.uuid4().hex[:12]
    name = f'miyoo-asan-probe-{os.getpid()}-{token}'
    bash_code = f'''set -Eeuo pipefail
printf '%s\n' 'ASAN_PROBE_STARTED_{token}'
printf 'int main(void){{return 0;}}\n' > /tmp/probe.c
gcc -fsanitize=address,undefined -fno-pie -no-pie /tmp/probe.c -o /tmp/probe
for i in $(seq 1 12); do
  if timeout --signal=KILL 4s /tmp/probe; then
    printf 'ASAN_PROBE_%s=PASS\n' "$i"
  else
    printf 'ASAN_PROBE_%s=FAIL\n' "$i"
    exit 86
  fi
done
printf '%s\n' 'ASAN_PROBE_FINISHED_{token}'
'''
    cmd = ['podman','run','-i','--rm','--name',name,'--network=none',
           '--userns=keep-id','--user',f'{os.getuid()}:{os.getgid()}',
           '--cap-drop=ALL','--security-opt=no-new-privileges','--read-only',
           '--memory=1g','--pids-limit=64','--tmpfs','/tmp:rw,nosuid,nodev,size=128m',
           '--entrypoint','/bin/bash',IMAGE,'-s']
    try:
        rc,out,limited=group_process(cmd,cwd=result_dir,timeout=80,input_text=bash_code,
                                     max_output=64*1024,idle_timeout=10)
    except Exception as exc:
        rc,out,limited=125,f'PROBE_RUNNER_ERROR: {exc}',True
    (result_dir/'asan_probe.log').write_text(out,encoding='utf-8')
    try:
        rm=call(['podman','rm','-f','--ignore',name],timeout=30)
        exists=call(['podman','container','exists',name],timeout=15)
        cleaned=rm.returncode == 0 and exists.returncode == 1
    except Exception:
        cleaned=False
    valid=(rc==0 and not limited and cleaned and
           f'ASAN_PROBE_STARTED_{token}' in out.splitlines() and
           f'ASAN_PROBE_FINISHED_{token}' in out.splitlines() and
           out.count('=PASS') == 12)
    return 'PASS' if valid else 'INFRA_FAILURE'


def aider(work: Path, task: dict, task_dir: Path, max_seconds: int):
    cfg = task_dir / 'aider-config.yml'
    cfg.write_text('{}\n', encoding='utf-8')
    metadata = task_dir / 'aider-model-metadata.json'
    metadata.write_text(json.dumps({
        f'openai/{MODEL}': {
            'max_tokens': AIDER_OUTPUT_BUDGET,
            'max_input_tokens': MIN_CONTEXT - AIDER_OUTPUT_BUDGET,
            'max_output_tokens': AIDER_OUTPUT_BUDGET,
            'input_cost_per_token': 0.0,
            'output_cost_per_token': 0.0,
            'litellm_provider': 'openai',
            'mode': 'chat',
        }
    }, indent=2) + '\n', encoding='utf-8')
    paths = task['paths']
    prompt = (task['prompt'] + '\nFollow the repository AGENTS.md. Do not edit tests, '
              'configuration, or any other source files, or invoke shell commands. '
              'Make genuine code edits in BOTH target files.')
    env = os.environ.copy()
    env.update({'OPENAI_API_BASE':SERVER+'/v1', 'OPENAI_API_KEY':'local-only',
                'NO_PROXY':'127.0.0.1,localhost','no_proxy':'127.0.0.1,localhost',
                'HTTP_PROXY':'http://127.0.0.1:9','HTTPS_PROXY':'http://127.0.0.1:9',
                'ALL_PROXY':'http://127.0.0.1:9','AIDER_ANALYTICS':'false'})
    # Aider uses relative paths inside repo export; it is not allowed to run tests or make commits.
    cmd = ['aider', '--config', str(cfg), '--no-git', '--model', f'openai/{MODEL}',
           '--edit-format', task.get('edit_format','diff'), '--model-metadata-file', str(metadata), '--reasoning-effort', REASONING_EFFORT, '--no-browser', '--no-auto-commits', '--no-auto-lint', '--no-auto-test',
           '--no-check-update', '--no-analytics', '--no-stream', '--no-pretty',
           '--no-show-model-warnings', '--no-suggest-shell-commands',
           '--map-tokens','0', '--no-gitignore',
           '--input-history-file', str(task_dir/'aider.input.history'),
           '--chat-history-file', str(task_dir/'aider.chat.history.md'),
           '--read', 'AGENTS.md', '--message', prompt, *paths]
    rc, output, timed_out = group_process(cmd, cwd=work, env=env, timeout=max_seconds,
                                               max_output=2*1024*1024, idle_timeout=max_seconds)
    output_log = task_dir / 'aider.log'
    output_log.write_text(output, encoding='utf-8')
    return {'exit':rc,'timeout':timed_out,'log':str(output_log)}


def apply_seeded_mutations(work: Path, task: dict):
    """Inject exactly two deterministic regressions, fail closed on drift."""
    edits = []
    allowed = set(task['paths'])
    if len(allowed) != 2 or len(task['mutations']) != 2:
        raise RuntimeError('task must require exactly two distinct production source files')
    for mutation in task['mutations']:
        path = mutation['path']
        if path not in allowed:
            raise RuntimeError('mutation outside task allowed path set: ' + path)
        target = work/path
        if not target.is_file() or target.is_symlink():
            raise RuntimeError('missing or symlinked target at pinned repo snapshot: '+path)
        original = target.read_text(encoding='utf-8')
        a, b = mutation['before'],mutation['after']
        if a == b or original.count(a) != 1:
            raise RuntimeError(f'SEED_DRIFT: expected one unique source anchor in {path}, got {original.count(a)}')
        if original.count(b) != 0:
            raise RuntimeError('SEED_DRIFT: defective code already present in '+path)
        target.write_text(original.replace(a,b,1),encoding='utf-8')
        edits.append(path)
    if set(edits) != allowed:
        raise RuntimeError('mutations did not cover both target files')
    return edits


def record_code_review_artifacts(original: Path, candidate: Path, td: Path, task: dict):
    """Write diff against real reference; output is for subsequent blind reviewer/human review."""
    output = []
    for path in task['paths']:
        before = (original/path).read_text(encoding='utf-8').splitlines(keepends=True)
        after = (candidate/path).read_text(encoding='utf-8').splitlines(keepends=True)
        output.extend(difflib.unified_diff(before,after,fromfile='a/'+path,tofile='b/'+path))
        if path.endswith('.py'):
            ast.parse(''.join(after),filename=path)
    (td/'candidate-vs-original.patch').write_text(''.join(output),encoding='utf-8')
    return {'diff_file':str(td/'candidate-vs-original.patch'),
            'python_ast':'PASS','independent_llm_review':'NOT_RUN'}


def write_report(root, tasks, pin, start, dirty, sanitizer_mode='unknown', probe='NOT_RUN', model='unknown'):
    payload = {'created_utc':start,'updated_utc':now(), 'repo_snapshot':pin,
               'repo_worktree_dirty_ignored':dirty,'lead':model,
               'mode':'five independent seeded two-file regressions; original good code must pass oracle',
               'reviewer':'NOT_RUN (trusted hidden oracle and scope gates; source diff saved for review)',
               'sanitizer_mode':sanitizer_mode,'asan_probe':probe,
               'tasks':tasks,'complete':len(tasks)==len(TASKS)}
    p=root/'results.json';tmp=p.with_suffix('.tmp')
    tmp.write_text(json.dumps(payload,indent=2,ensure_ascii=False)+'\n')
    tmp.replace(p)
    good=sum(x['result']=='PASS' for x in tasks)
    limited_pass=sum(x['result']=='PASS_UBSAN_ONLY' for x in tasks)
    rows=['# RO-Miyoo Lead AI — five two-file seeded regressions','',
          f'- Started UTC: {start}',f'- Updated UTC: {payload["updated_utc"]}',
          f'- Pinned source commit: `{pin}`',
          f'- Lead: **{model}**',
          '- Original repository tracked snapshot only; no source checkout edits',
          f'- Status: **{"COMPLETE" if payload["complete"] else "PARTIAL"}**',
          f'- ASan probe: **{probe}**; broad mode: **{sanitizer_mode}**',
          f'- Official ASan full-suite PASS: **{good}/{len(tasks)}**',
          f'- UBSan-only (ASan NOT RUN): **{limited_pass}/{len(tasks)}**','',
          '| Task | Good source | Seeded baseline | Aider exit | Independent oracle | Repo suite | Result | Seconds |',
          '|---|---|---|---:|---|---|---|---:|']
    for t in tasks:
        rows.append(f'| {t["id"]} | {t.get("reference",{}).get("verdict","NOT_RUN")} | '
                    f'{t.get("baseline",{}).get("verdict","NOT_RUN")} | '
                    f'{t.get("aider",{}).get("exit","NOT_RUN")} | '
                    f'{t.get("oracle",{}).get("verdict","NOT_RUN")} | '
                    f'{t.get("broader",{}).get("verdict","NOT_RUN")} | '
                    f'**{t["result"]}** | {t["elapsed"]:.1f} |')
    rows += ['',
      '**PASS requires:** original reference oracle PASS, seeded oracle FAIL, both production files edited, '
      'trusted oracle PASS, repository ASan/UBSan tests PASS, no other files edited.',
      'Five cases contain deliberately seeded regressions in real RO-Miyoo files; these are '
      '**not undiscovered bugs in main** and are **not source PR candidates**.',
      'Every case resets to the identical pinned reference snapshot; mutations and hidden oracles '
      'are not shown to the model through Aider.',
      'No reviewer LLM, Codex, commits, pushes, device tests or automatic PRs. '
      'Source diffs are retained locally for a later independent review.',
      'Aider itself is not sandboxed; verification uses network-disabled rootless Podman.',
      'Do not upload raw logs, working copies, oracle files or models without reviewing them.','']
    (root/'RESULTS.md').write_text('\n'.join(rows),encoding='utf-8')


def run_task(root, repo, pin, task, max_seconds, broad_baseline, sanitizer_mode='asan-nopie'):
    name=task['id'];td=root/name;td.mkdir(exist_ok=True)
    work=td/'work';started=time.monotonic()
    entry={'id':name,'paths':task['paths'],'result':'BLOCKED','reference':{},'baseline':{},
           'aider':{},'oracle':{},'broader':{},'review':{}}
    note(f'\n===== {name} =====')
    try:
        archive_checkout(repo,pin,work)
        original=tree_state(work)
        note('Trusted reference: good unmodified source MUST pass independent oracle')
        ref=isolated_verify(work,task,td,'reference_good')
        entry['reference']=ref
        if ref['verdict']!='PASS':
            entry['result']='INVALID_REFERENCE_ORACLE'
            note('BLOCKED: reference oracle is invalid against pinned repo; no model graded')
            return entry
        mutations=apply_seeded_mutations(work,task)
        seeded=tree_state(work)
        seed_changes={p for p in (original.keys()|seeded.keys()) if original.get(p)!=seeded.get(p)}
        if seed_changes!=set(task['paths']):
            raise RuntimeError(f'SEED_SCOPE_ERROR: {sorted(seed_changes)}')
        note('Seeded baseline: both faults must be caught (oracle FAIL)')
        base=isolated_verify(work,task,td,'baseline_seeded')
        entry['baseline']=base
        if base['verdict']!='FAIL':
            entry['result']='INVALID_SEEDED_BASELINE'
            note('BLOCKED: seeded oracle did not FAIL reliably, no model graded')
            return entry
        health(wait=45)
        note(f'{MODEL} solo -> Aider repairing both source modules')
        edit=aider(work,task,td,max_seconds)
        entry['aider']=edit
        if edit['exit']!=0 or edit['timeout']:
            entry['result']='AIDER_TIMEOUT' if edit['timeout'] else 'AIDER_ERROR'
            note('FAIL:',entry['result']);return entry
        modified=tree_state(work)
        diff={p for p in (seeded.keys()|modified.keys()) if seeded.get(p)!=modified.get(p)}
        entry['changed_files']=sorted(diff)
        if diff!=set(task['paths']) or any(not (work/p).is_file() or (work/p).is_symlink() for p in task['paths']):
            entry['result']='SCOPE_VIOLATION_OR_MISSING_EDIT'
            note('FAIL: exactly both listed source files must change:',sorted(diff)[:12]);return entry
        note('PASS: both specified production source modules changed, no others')
        entry['review']=record_code_review_artifacts(root/'baseline_source',work,td,task)
        entry['oracle']=isolated_verify(work,task,td,'post_oracle')
        if entry['oracle']['verdict']!='PASS':
            entry['result']='ORACLE_FAIL' if entry['oracle']['verdict']=='FAIL' else 'ORACLE_INFRA'
            note('FAIL:',entry['result']);return entry
        note('PASS: independent unseen oracle, network-disabled Podman')
        if broad_baseline!='PASS':
            entry['result']='NO_VALID_BROAD_BASELINE';return entry
        entry['broader']=isolated_verify(work,task,td,'repo_regression',broad=True,sanitizer_mode=sanitizer_mode)
        if entry['broader']['verdict']!='PASS':
            entry['result']='REGRESSION_FAIL' if entry['broader']['verdict']=='FAIL' else 'REGRESSION_INFRA'
            note('FAIL:',entry['result']);return entry
        entry['result']='PASS' if sanitizer_mode=='asan-nopie' else 'PASS_UBSAN_ONLY'
        note('RESULT='+entry['result']+': two-file repair + hidden oracle + repository tests')
        return entry
    except SyntaxError as exc:
        entry['result']='PYTHON_SYNTAX_ERROR';entry['error']=repr(exc)
        note('FAIL: candidate Python syntax invalid:',repr(exc))
        return entry
    except Exception as exc:
        entry['result']='RUNNER_ERROR';entry['error']=repr(exc)
        note('BLOCKED:',repr(exc));return entry
    finally:
        entry['elapsed']=round(time.monotonic()-started,1)


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--repo',type=Path, default=Path.home()/'projects/ro-miyoo-roadmap')
    ap.add_argument('--model',choices=['swift','inkling'],required=True)
    ap.add_argument('--preflight-only',action='store_true',help='validate original and mutated oracles; do NOT call AI')
    ap.add_argument('--max-task-minutes',type=int,default=25)
    ap.add_argument('--sanitizer-mode',choices=['auto','asan-nopie','ubsan-only'],default='auto')
    a=ap.parse_args()
    global MODEL,REASONING_EFFORT
    MODEL = 'swift-opt' if a.model=='swift' else 'inkling-test'
    REASONING_EFFORT = 'medium' if a.model=='swift' else 'low'
    if not 5<=a.max_task_minutes<=120:
        ap.error('max-task-minutes must be between 5 and 120')
    OUTPUT_ROOT.mkdir(parents=True,exist_ok=True)
    os.chmod(OUTPUT_ROOT,0o700)
    with (OUTPUT_ROOT/'.lead5.lock').open('w') as lock:
        try: fcntl.flock(lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:
            note('BLOCKED: another five-task run is active');return 2
        root=OUTPUT_ROOT/(a.model+'-'+dt.datetime.now().strftime('%Y%m%d-%H%M%S')+'-'+uuid.uuid4().hex[:6])
        root.mkdir(mode=0o700)
        note('RUN_DIR='+str(root))
        start=now(); entries=[]; pin='UNKNOWN'; dirty=False; sanitizer_mode='unknown'; probe='NOT_RUN'
        try:
            for b in ('git','tar','podman','aider','python3','gcc'):
                if not shutil.which(b): raise RuntimeError(f'prerequisite missing: {b}')
            r=call(['podman','info','--format','{{.Host.Security.Rootless}}'],timeout=30)
            if r.returncode!=0 or r.stdout.strip()!='true': raise RuntimeError('Podman must be rootless')
            if call(['podman','image','exists',IMAGE]).returncode:
                raise RuntimeError(f'Podman verifier image missing: {IMAGE}')
            repo,pin,dirty=get_repo(a.repo)
            note('LOCAL_REPO_HEAD='+pin)
            if call(['git','-C',str(repo),'cat-file','-e',PINNED_HEAD+'^{commit}']).returncode:
                raise RuntimeError(f'PINNED_COMMIT_MISSING: {PINNED_HEAD}; fetch the repository snapshot')
            if pin != PINNED_HEAD:
                note(f'INFO: local HEAD={pin}; benchmark uses pinned historical snapshot {PINNED_HEAD} for both models')
            pin=PINNED_HEAD
            if dirty: note('INFO: uncommitted changes in source checkout are excluded from benchmark')
            if not a.preflight_only:
                health()
                note('LEAD_PROCESS_PROFILE=' + require_optimized_swift_process())
                context = server_context()
            else:
                context = MIN_CONTEXT
            note(f'LEAD={a.model}; LLAMA_CONTEXT_SLOT={context}; REQUIRED_MIN_CONTEXT={MIN_CONTEXT}; AIDER_OUTPUT_BUDGET={AIDER_OUTPUT_BUDGET}; REASONING={REASONING_EFFORT}')
            if context < MIN_CONTEXT:
                raise RuntimeError(f'LLAMA_CONTEXT_TOO_SMALL: server n_ctx={context}, need >= {MIN_CONTEXT}; restart llama-server with --ctx-size {MIN_CONTEXT} --parallel 1 before this run')
            if a.sanitizer_mode == 'auto':
                note('ASAN SANITY: bounded 12-run probe with -no-pie')
                probe = asan_runtime_probe(root)
                sanitizer_mode = 'asan-nopie' if probe == 'PASS' else 'ubsan-only'
                note(f'ASAN_PROBE={probe}; SELECTED_SANITIZER_MODE={sanitizer_mode}')
                if probe != 'PASS':
                    note('CAUTION: UBSan-only fallback; ASan NOT RUN; no official full-suite PASS possible')
            else:
                sanitizer_mode=a.sanitizer_mode
                note('SELECTED_SANITIZER_MODE='+sanitizer_mode)
            # Original unmodified project tests must run successfully for regression comparison.
            note('BASELINE PROJECT SUITE: pinned repository snapshot, no AI')
            clean=root/'baseline_source'
            archive_checkout(repo,pin,clean)
            original_broad=isolated_verify(clean,TASKS[0],root,'original_repo_tests',broad=True,
                                          sanitizer_mode=sanitizer_mode)
            note('ORIGINAL_PROJECT_TESTS='+original_broad['verdict'])
            if original_broad['verdict']!='PASS':
                raise RuntimeError('ORIGINAL_PROJECT_TESTS_NOT_PASS: cannot score AI before a clean reference suite')
            # Do a full trusted oracle preflight for all tasks before exposing any task to the coder.
            # This prevents a broken oracle from masquerading as a model failure.
            note('ORACLE PREFLIGHT: five reference-good and five seeded-bad cases')
            for task in TASKS:
                pre=root/('preflight-'+task['id']);pre.mkdir()
                pristine=pre/'reference';archive_checkout(repo,pin,pristine)
                reference=isolated_verify(pristine,task,pre,'trusted_reference')
                if reference['verdict']!='PASS':
                    raise RuntimeError(f'ORACLE_REFERENCE_INVALID: {task["id"]}: {reference["verdict"]}; see {pre}')
                apply_seeded_mutations(pristine,task)
                mutant=isolated_verify(pristine,task,pre,'trusted_mutant')
                if mutant['verdict']!='FAIL':
                    raise RuntimeError(f'ORACLE_MUTANT_NOT_REJECTED: {task["id"]}: {mutant["verdict"]}; see {pre}')
                note('TRUSTED_ORACLE_OK '+task['id'])
            note('TRUSTED_ORACLE_PREFLIGHT=PASS (10/10)')
            if a.preflight_only:
                note('PREFLIGHT_ONLY=PASS; no model called, no changes published')
                return 0
            # Model cannot see oracle code via Aider, only two source paths per task.
            for task in TASKS:
                e=run_task(root,repo,pin,task,a.max_task_minutes*60,original_broad['verdict'],sanitizer_mode)
                entries.append(e)
                write_report(root,entries,pin,start,dirty,sanitizer_mode,probe,a.model)
                note(f'PROGRESS={len(entries)}/{len(TASKS)} PASS={sum(z["result"] in ("PASS","PASS_UBSAN_ONLY") for z in entries)}')
            note('FINAL_RESULTS='+str(root/'RESULTS.md'))
            return 0
        except Exception as exc:
            note('FATAL_PRECHECK='+repr(exc))
            (root/'preflight_error.txt').write_text(repr(exc)+'\n')
            write_report(root,entries,pin,start,dirty,sanitizer_mode,probe,a.model)
            return 3

if __name__=='__main__':
    sys.exit(main())
