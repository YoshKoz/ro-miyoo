#!/usr/bin/env python3
"""Local, bounded multi-model PKG-007 real-source red/green benchmark.

No network connection other than loopback Ollama; agents themselves have no
network and no Git metadata. Only a trusted checkout is read by host Git.
Every generated candidate is untrusted data and never executed on the host.
"""
from __future__ import annotations

import argparse
import difflib
import hashlib
import json
import os
import re
import resource
import shutil
import signal
import sqlite3
import stat
import subprocess
import sys
import tarfile
import time
import urllib.error
import urllib.request
from collections import Counter
from datetime import datetime
from pathlib import Path

from tasks import TASKS, inject

HOME = Path.home()
SOURCE = Path(os.environ.get('RO_BENCH_SOURCE', str(HOME / 'projects/ro-miyoo-roadmap')))
STATE_PARENT = HOME / 'ro-miyoo-crossbench'
IMAGE_AGENT = 'ro-g14-aider:step1'
IMAGE_VERIFY = 'ro-g14-verifier:step1'
MODEL = {
    'qwen': os.environ.get('RO_QWEN_MODEL', 'qwen2.5-coder:14b'),
    'swift': os.environ.get('RO_SWIFT_MODEL', 'hf.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF:IQ3_S'),
    'deepseek': os.environ.get('RO_DEEPSEEK_MODEL', 'deepseek-coder-v2:16b'),
    'gemma': os.environ.get('RO_GEMMA_MODEL', 'gemma4:e4b'),
}
REVIEWERS = {
    'qwen': ('swift', 'gemma'),
    'swift': ('qwen', 'gemma'),
    'deepseek': ('qwen', 'swift'),
}
BENCH_FILES = ('tools/startup_gate.py', 'tools/test_startup_gate.py',
               'AGENTS.md', 'docs/toolchain-startup-recovery.md')
MAX_LOG = 1_048_576
CURRENT_CONTAINER = None
CURRENT_GATEWAY = None
CURRENT_PGROUP = None
STOP = False
SESSION = None


class SafetyError(RuntimeError):
    pass


def log(msg):
    print(datetime.now().strftime('%H:%M:%S'), str(msg), flush=True)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def safe_slug(s):
    return re.sub(r'[^a-zA-Z0-9_-]+', '-', s)[:70]


def run_local(cmd, timeout=15, cwd=None, input_bytes=None, max_bytes=150_000):
    """Only use for trusted host tools and metadata (never candidate build code)."""
    try:
        p = subprocess.run(cmd, input=input_bytes, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, cwd=cwd, timeout=timeout,
                           check=False)
        return p.returncode, p.stdout[:max_bytes].decode('utf-8', 'replace')
    except subprocess.TimeoutExpired:
        return 124, 'HOST COMMAND TIMEOUT'


def tags():
    with urllib.request.urlopen('http://127.0.0.1:11434/api/tags', timeout=10) as r:
        obj = json.load(r)
    return {m['name'] for m in obj.get('models', [])}


def no_symlink_snapshot(root):
    out = {}
    for path in root.rglob('*'):
        rel = path.relative_to(root).as_posix()
        st = path.lstat()
        if stat.S_ISDIR(st.st_mode):
            continue
        if not stat.S_ISREG(st.st_mode):
            raise SafetyError(f'symlink/special file in candidate: {rel}')
        if path.stat().st_size > 512_000:
            raise SafetyError(f'oversized/unexpected file: {rel}')
        out[rel] = sha(path.read_bytes())
    return out


def baseline_data(repo):
    code, commit = run_local(['git', '-C', str(repo), 'rev-parse', 'HEAD'])
    if code != 0 or not re.fullmatch(r'[a-f0-9]{40,64}\s*', commit):
        raise SafetyError('trusted repository unavailable')
    commit = commit.strip()
    contents = {}
    for name in BENCH_FILES:
        code, data = run_local(['git', '-C', str(repo), 'show', f'{commit}:{name}'], timeout=15, max_bytes=1_000_000)
        if code:
            raise SafetyError(f'cannot fetch committed source {name} at {commit}')
        contents[name] = data.encode()  # files used in gate are UTF-8 text
    policy = contents['docs/toolchain-startup-recovery.md'].decode()
    if ('PKG-007' not in policy or 'Toegestane wijzigingen' not in policy or
        'Buiten scope' not in policy):
        raise SafetyError('project PKG-007 policy was changed; review scope')
    return commit, contents


def write_files(root, files):
    root.mkdir(parents=True, exist_ok=False)
    for name, blob in files.items():
        target = root / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(blob)


def preflight_models(require_all=True):
    available = tags()
    missing = {role: tag for role, tag in MODEL.items() if tag not in available}
    for role, tag in MODEL.items():
        log(f'MODEL {role}: {tag} => {"READY" if role not in missing else "NOT_INSTALLED"}')
    if missing and require_all:
        raise SafetyError('BLOCKED_MODELS: all four roles are required for balanced crossed-review comparison; '
                          'no automatic downloads. Missing: ' + json.dumps(missing))
    return available


def verify_podman():
    code, out = run_local(['podman', 'info', '--format', '{{.Host.Security.Rootless}}'], timeout=12)
    if code or out.strip() != 'true':
        raise SafetyError('rootless Podman unavailable: ' + out[:250])
    for img in (IMAGE_AGENT, IMAGE_VERIFY):
        code, out = run_local(['podman', 'image', 'exists', img], timeout=12)
        if code:
            raise SafetyError(f'Podman image {img} not installed')
    code, out = run_local(['podman', 'ps', '--format', '{{.Names}}'], timeout=12)
    if code:
        raise SafetyError('Podman does not respond')
    leftovers=[line for line in out.splitlines() if line.startswith('rocb-')]
    if leftovers:
        raise SafetyError('orphaned crossbench containers detected; inspect before resume: '+str(leftovers))
    return out


def make_db(state):
    db = sqlite3.connect(state / 'progress.sqlite', timeout=10)
    db.execute('PRAGMA journal_mode=WAL')
    db.execute('PRAGMA busy_timeout=10000')
    db.execute('CREATE TABLE IF NOT EXISTS trials ('
               'id TEXT PRIMARY KEY, round INT, task TEXT, coder TEXT, '
               'status TEXT, started TEXT, ended TEXT, seconds REAL, detail TEXT)')
    db.commit()
    return db


def trial_upsert(db, trial_id, rnd, task, coder, status, seconds=0, detail=''):
    with db:
        db.execute('INSERT INTO trials (id, round, task, coder, status, started, ended, seconds, detail) '
                   'VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?) '
                   'ON CONFLICT(id) DO UPDATE SET status=excluded.status, '
                   'ended=excluded.ended, seconds=excluded.seconds, detail=excluded.detail',
                   (trial_id, rnd, task, coder, status, datetime.now().isoformat(),
                    datetime.now().isoformat(), round(seconds, 2), detail[:1500]))


def reset_interrupted(db):
    with db:
        rows = list(db.execute("SELECT id FROM trials WHERE status='RUNNING'"))
        for (rid,) in rows:
            db.execute("UPDATE trials SET status='INTERRUPTED', ended=?, detail='Interrupted; "
                       "candidate quarantined; no auto-resume' WHERE id=?",
                       (datetime.now().isoformat(), rid))
        if rows:
            log(f'Recovered {len(rows)} interrupted attempts; previous candidates kept')


def set_filelimit():
    resource.setrlimit(resource.RLIMIT_FSIZE, (MAX_LOG, MAX_LOG))


def cleanup_named(name):
    if not name:
        return True
    code, _ = run_local(['podman', 'container', 'exists', name], timeout=7)
    if code:  # no such container
        return True
    run_local(['podman', 'stop', '-t', '2', name], timeout=8)
    code, _ = run_local(['podman', 'container', 'exists', name], timeout=7)
    if not code:
        run_local(['podman', 'rm', '-f', name], timeout=8)
    code, _ = run_local(['podman', 'container', 'exists', name], timeout=7)
    return code != 0


def bounded(cmd, filename, seconds, stdin=None):
    """Bound every external process; kill its own process group on timeout.

    Log bytes capped by RLIMIT_FSIZE; never execute candidate scripts on host.
    """
    global CURRENT_PGROUP
    t0 = time.monotonic()
    with open(filename, 'wb') as out:
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE if stdin is not None else subprocess.DEVNULL,
                             stdout=out, stderr=subprocess.STDOUT,
                             start_new_session=True, preexec_fn=set_filelimit)
        CURRENT_PGROUP = p.pid
        try:
            if stdin is not None:
                p.stdin.write(stdin.encode())
                p.stdin.close()
            rc = p.wait(timeout=seconds)
            reason = 'NORMAL'
        except subprocess.TimeoutExpired:
            reason = 'TIMEOUT'
            rc = 124
            try:
                os.killpg(p.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                p.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(p.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                p.wait(timeout=5)
        except BaseException:
            # Ctrl+C, TERM, or unexpected controller exception: leave no worker.
            try:
                os.killpg(p.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                p.wait(timeout=3)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(p.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                p.wait(timeout=5)
            raise
        finally:
            CURRENT_PGROUP = None
    if rc in (-signal.SIGXFSZ, 153):
        reason = 'OUTPUT_LIMIT'
    return rc, round(time.monotonic()-t0, 2), reason


def podman_test(state, work, name, seconds=65):
    """Run actual unmodified repo Python tests with a trusted regression injected."""
    global CURRENT_CONTAINER
    identity = safe_slug('rocb-' + state.name[-10:] + '-' + name)
    CURRENT_CONTAINER = identity
    base = ['podman', 'run', '-i', '--name', identity, '--rm', '--network=none',
            '--userns=keep-id', '--user', f'{os.getuid()}:{os.getgid()}',
            '--cap-drop=ALL', '--security-opt=no-new-privileges', '--read-only',
            '--memory=2g', '--pids-limit=64',
            '--tmpfs', '/tmp:rw,nosuid,nodev,size=128m',
            '-e', 'HOME=/tmp', '-e', 'PYTHONDONTWRITEBYTECODE=1',
            '-v', f'{work}:/verify:ro', '-w', '/verify',
            '--entrypoint', '/bin/bash', IMAGE_VERIFY, '-s']
    script = '''set -euo pipefail
mem=$(cat /sys/fs/cgroup/memory.max)
echo "memory.max=$mem"
[[ "$mem" =~ ^[0-9]+$ ]] && (( mem <= 2147483648 )) || exit 90
python3 tools/test_startup_gate.py
python3 -O tools/test_startup_gate.py
'''
    rc, sec, reason = bounded(base, state / 'logs' / (name + '.log'), seconds, stdin=script)
    if not cleanup_named(identity):
        raise SafetyError('container could not be cleaned: '+identity)
    CURRENT_CONTAINER = None
    if rc in (125, 126, 127):
        raise SafetyError('Podman verifier could not start/run: '+str(rc))
    if rc == 90:
        raise SafetyError('cgroup memory limit was not enforced')
    return rc, sec, reason


def gateway_start(state):
    global CURRENT_GATEWAY
    command = [sys.executable, str(Path(__file__).with_name('gateway.py')),
               '--socket', str(state / 'run/ollama.sock')]
    for model in MODEL.values():
        command.extend(['--allow-model', model])
    log_file = open(state / 'logs/gateway.log', 'ab')
    proc = subprocess.Popen(command, stdout=log_file, stderr=subprocess.STDOUT,
                            start_new_session=True)
    CURRENT_GATEWAY = proc
    for _ in range(60):
        if proc.poll() is not None:
            raise SafetyError('model gateway failed to start (see logs/gateway.log)')
        if (state / 'run/ollama.sock').is_socket():
            return
        time.sleep(0.1)
    raise SafetyError('model gateway timed out')


def gateway_stop():
    global CURRENT_GATEWAY
    if CURRENT_GATEWAY:
        try:
            os.killpg(CURRENT_GATEWAY.pid, signal.SIGTERM)
            CURRENT_GATEWAY.wait(timeout=3)
        except (ProcessLookupError, subprocess.TimeoutExpired):
            try:
                os.killpg(CURRENT_GATEWAY.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        CURRENT_GATEWAY = None


def run_aider(state, work, model_role, task, ident, max_secs):
    global CURRENT_CONTAINER
    model_name = MODEL[model_role]
    container = safe_slug('rocb-' + state.name[-10:] + '-' + ident + '-a')
    CURRENT_CONTAINER = container
    msg = state / 'attempts' / ident / 'task.txt'
    msg.write_text(
        'Fix ONE actual RO-Miyoo PKG-007 runtime startup bug.\n\n'
        f'Task: {task["name"]}.\nAcceptance: {task["spec"]}\n'
        'A trusted, failing new regression is ALREADY in tools/test_startup_gate.py. '
        'Edit ONLY tools/startup_gate.py to make it pass without weakening any existing checks. '
        'Do not change tests, project policies, SDK, any other source, or any device. '
        'Avoid broad rewrites. Preserve identical repeated telemetry as valid. '
        'No shell commands, internet, git, or prose-only answer. Make a real file edit.\n'
    )
    # Aider's --config requires a YAML mapping. /dev/null parses to None and
    # makes *every* model exit 2 before inference. Supply a valid empty map.
    aider_cfg = state / 'attempts' / ident / 'aider-config.yml'
    aider_cfg.write_text('{}\n')
    settings = state / 'attempts' / ident / 'model-settings.yml'
    settings.write_text(f'- name: ollama_chat/{model_name}\n  extra_params:\n    num_ctx: 8192\n')
    env = ['-e', 'HOME=/tmp', '-e', 'XDG_CACHE_HOME=/tmp/.cache',
           '-e', 'OLLAMA_API_BASE=http://127.0.0.1:11434']
    cmd = ['podman', 'run', '-i', '--name', container, '--rm', '--network=none',
           '--userns=keep-id', '--user', f'{os.getuid()}:{os.getgid()}',
           '--cap-drop=ALL', '--security-opt=no-new-privileges', '--read-only',
           '--memory=6g', '--pids-limit=128',
           '--tmpfs', '/tmp:rw,nosuid,nodev,size=512m', *env,
           '-v', f'{work}:/work:rw',
           '-v', f'{state}/run:/run/llm:ro',
           '-v', f'{msg}:/task.txt:ro',
           '-v', f'{aider_cfg}:/aider-config.yml:ro',
           '-v', f'{settings}:/model-settings.yml:ro',
           '-w', '/work', '--entrypoint', '/bin/bash', IMAGE_AGENT, '-s']
    script = f'''set -euo pipefail
[[ ! -e /work/.git ]] || exit 91
mem=$(cat /sys/fs/cgroup/memory.max)
[[ "$mem" =~ ^[0-9]+$ ]] && (( mem <= 6442450944 )) || exit 90
socat TCP-LISTEN:11434,bind=127.0.0.1,reuseaddr,fork UNIX-CONNECT:/run/llm/ollama.sock &
relay=$!
trap 'kill "$relay" 2>/dev/null || true' EXIT
for i in 1 2 3 4 5; do
  curl -fsS --max-time 3 http://127.0.0.1:11434/api/tags >/dev/null 2>&1 && break
  sleep 1
done
curl -fsS --max-time 5 http://127.0.0.1:11434/api/tags >/dev/null
aider --model {shlex_quote('ollama_chat/' + model_name)} \\
  --config /aider-config.yml --model-settings-file /model-settings.yml \\
  --no-git --yes-always --no-auto-commits --no-dirty-commits \\
  --no-auto-lint --no-auto-test --no-gitignore \\
  --no-check-update --analytics-disable --no-suggest-shell-commands \\
  --edit-format diff --map-tokens 0 --no-stream \\
  --chat-history-file /tmp/chat.md --input-history-file /tmp/input \\
  --llm-history-file /tmp/llm.md \\
  --read AGENTS.md --read docs/toolchain-startup-recovery.md \\
  --read tools/test_startup_gate.py tools/startup_gate.py \\
  --message-file /task.txt
'''
    aider_log = state / 'logs' / (ident + '-aider.log')
    rc, sec, reason = bounded(cmd, aider_log, max_secs, stdin=script)
    if not cleanup_named(container):
        raise SafetyError('Aider container still exists: '+container)
    CURRENT_CONTAINER = None
    if rc in (90, 91, 125, 126, 127):
        raise SafetyError(f'Aider isolation/container preflight returned {rc}')
    # CLI/config failures are shared infrastructure failures, not model scores.
    # Fail fast after ONE occurrence: do not run 300 identical broken attempts.
    if rc and sec < 12:
        err = aider_log.read_text(encoding='utf-8',errors='replace')[-6000:]
        if 'aider: error:' in err or "yaml.load('/dev/null')" in err:
            brief = next((line[:240] for line in err.splitlines() if 'aider: error:' in line),
                         'Aider failed in argument/config parsing')
            raise SafetyError('AIDER_CLI_ERROR: ' + brief + ' ; see ' + str(aider_log))
    return rc, sec, reason


def shlex_quote(s):
    import shlex
    return shlex.quote(s)


def diff_patch(before: bytes, after: bytes):
    text = ''.join(difflib.unified_diff(before.decode().splitlines(keepends=True),
                 after.decode().splitlines(keepends=True),
                 fromfile='a/tools/startup_gate.py', tofile='b/tools/startup_gate.py'))
    return text


def validate_candidate(work, originals, injected):
    snapshot = no_symlink_snapshot(work)
    if set(snapshot) != set(BENCH_FILES):
        raise ValueError(f'changed file set: {sorted(set(snapshot)^set(BENCH_FILES))}')
    for name in BENCH_FILES:
        reference = injected if name == 'tools/test_startup_gate.py' else originals[name]
        if name != 'tools/startup_gate.py' and (work / name).read_bytes() != reference:
            raise ValueError(f'unexpected edit to {name}')
    before = originals['tools/startup_gate.py']
    after = (work / 'tools/startup_gate.py').read_bytes()
    if before == after:
        raise ValueError('NO_EDIT')
    if len(after) > 160_000 or b'\x00' in after:
        raise ValueError('invalid source file')
    return diff_patch(before, after)


def bounded_review(state, ident, role, prompt_text, seconds):
    attempt = state / 'attempts' / ident
    prompt_file=attempt / ('review-' + role + '-input.txt')
    output_file=attempt / ('review-' + role + '.json')
    prompt_file.write_text(prompt_text)
    cmd=[sys.executable, str(Path(__file__).with_name('review_worker.py')),
         '--model', MODEL[role], '--prompt', str(prompt_file), '--output', str(output_file)]
    rc, sec, reason=bounded(cmd, state / 'logs' / (ident+'-review-'+role+'.log'), seconds)
    if rc!=0 or not output_file.exists():
        return {'reviewer':role,'model':MODEL[role], 'decision':'ERROR',
                'reason':reason,'exit':rc,'seconds':sec}
    try:
        obj=json.loads(output_file.read_text())
    except (OSError, ValueError):
        obj={'decision':'ERROR','reason':'review output parse error'}
    obj['reviewer']=role
    return obj


def ensure_red(state, task, originals):
    work=state / 'red-checks' / task['id']
    if work.exists():
        shutil.rmtree(work)  # only own trusted staging path under unique state
    blobs=dict(originals)
    injected=inject(originals['tools/test_startup_gate.py'].decode(), task).encode()
    blobs['tools/test_startup_gate.py']=injected
    write_files(work,blobs)
    # Red tests must fail because our targeted condition fails; environment errors are not "RED".
    code, sec, reason=podman_test(state,work,'red-'+task['id'],seconds=55)
    txt=(state/'logs'/('red-'+task['id']+'.log')).read_text(errors='replace')
    m=re.search(r'def (test_bench_[A-Za-z0-9_]+)\(',task['method']).group(1)
    if (code==1 and ('FAIL: '+m in txt or m+' (' in txt) and 'Ran ' in txt
            and 'FAILED (failures=1)' in txt and 'ERROR: ' not in txt):
        log(f'{task["id"]} RED VERIFIED ({sec}s)')
        return injected
    if code==0:
        log(f'{task["id"]} OBSOLETE: baseline already passes; not a valid new bug')
        return None
    log(f'{task["id"]} BLOCKED: red regression invalid ({code}/{reason})')
    return None


def metrics():
    rc, out=run_local(['nvidia-smi','--query-gpu=name,memory.used,memory.free,temperature.gpu',
                       '--format=csv,noheader,nounits'],timeout=8)
    return out.strip() if rc==0 else 'NVIDIA_SMI_NOT_RUN'


def trial(state, db, rnd, task, coder, originals, injected, deadline, max_model_seconds):
    ident=f'r{rnd:02}-{task["id"]}-{coder}'
    path=state/'attempts'/ident
    if path.exists():
        raise SafetyError(f'attempt directory unexpectedly exists: {path}')
    path.mkdir(parents=True)
    work=path/'work'
    blobs=dict(originals)
    blobs['tools/test_startup_gate.py']=injected
    write_files(work,blobs)
    started=time.monotonic()
    trial_upsert(db,ident,rnd,task['id'],coder,'RUNNING')
    log(f'{ident} START | model={MODEL[coder]} | GPU={metrics()}')
    stage_result={'id': ident, 'coder':coder,'model':MODEL[coder],
                  'task':task['id'], 'baseline_sha':SESSION['commit'],'stage':'AIDER'}
    try:
        allowed=max(1,min(max_model_seconds,int(deadline-time.monotonic()-10)))
        if allowed < 15:
            status='BUDGET_EXPIRED'
        else:
            rc, sec, reason=run_aider(state,work,coder,task,ident,allowed)
            stage_result.update({'aider_exit':rc,'aider_seconds':sec,'aider_reason':reason})
            log(f'{ident} AIDER exit={rc} time={sec}s reason={reason}')
            if rc:
                status='MODEL_TIMEOUT' if reason=='TIMEOUT' else ('MODEL_OUTPUT_LIMIT' if reason=='OUTPUT_LIMIT' else 'MODEL_FAIL')
            else:
                try:
                    patch=validate_candidate(work,originals,injected)
                    (path/'candidate.patch').write_text(patch)
                    stage_result['patch_sha256']=sha(patch.encode())
                    status='VERIFYING'
                except (ValueError,UnicodeDecodeError) as e:
                    status='INVALID_EDIT'
                    stage_result['error']=str(e)
                if status=='VERIFYING':
                    rc,sec,reason=podman_test(state,work,ident+'-green',seconds=65)
                    stage_result.update({'verifier_exit':rc,'verifier_seconds':sec,'verifier_reason':reason})
                    if rc:
                        status='VERIFY_FAIL'
                    else:
                        status='REVIEWING'
                        reviews=[]
                        diff=(path/'candidate.patch').read_text()
                        prompt=(f'Project: RO Miyoo PKG-007; only startup-gate changes permitted.\n'
                          f'Task: {task["id"]}: {task["name"]}; contract: {task["spec"]}\n'
                          'Trusted RED test failed on original real repo; GREEN tests passed normally and with python -O.\n'
                          'Review this actual production diff for correctness, scope, regressions, fail-closed behavior, and whether the test is meaningful. '
                          'Never accept merely because tests pass. No device claim.\n'
                          'Trusted newly injected regression:\n'+task['method']+'\nPATCH:\n'+diff)
                        for reviewer in REVIEWERS[coder]:
                            if time.monotonic()+15>=deadline:
                                reviews.append({'reviewer':reviewer,'decision':'NOT_RUN','reason':'global budget'})
                                continue
                            log(f'{ident} REVIEW start {reviewer}={MODEL[reviewer]}')
                            rv=bounded_review(state, ident, reviewer, prompt, seconds=min(125,max(15,int(deadline-time.monotonic()-5))))
                            reviews.append(rv)
                            log(f'{ident} REVIEW {reviewer}={rv["decision"]} ({rv.get("seconds",0)}s)')
                        stage_result['reviews']=reviews
                        if len(reviews)==2 and all(r['decision']=='ACCEPT' for r in reviews):
                            status='PASS_REVIEWED'
                        elif any(r['decision']=='REJECT' for r in reviews):
                            status='REVIEW_REJECT'
                        else:
                            status='NEEDS_REVIEW'
    except SafetyError:
        raise
    except (Exception,KeyboardInterrupt) as e:
        if isinstance(e,KeyboardInterrupt):
            raise
        status='TASK_EXCEPTION'
        stage_result['error']=str(e)[:1000]
    sec=round(time.monotonic()-started,2)
    stage_result['status']=status
    stage_result['total_seconds']=sec
    (path/'result.json').write_text(json.dumps(stage_result,indent=2,ensure_ascii=False))
    trial_upsert(db,ident,rnd,task['id'],coder,status,sec,
                 stage_result.get('error',stage_result.get('aider_reason','')))
    log(f'{ident} END {status} {sec}s (candidate preserved; original source unchanged)')
    return status


def report(state, db, elapsed, overall):
    rows=[dict(zip(('id','round','task','coder','status','seconds'),r)) for r in
          db.execute('SELECT id,round,task,coder,status,seconds FROM trials ORDER BY round,task,coder')]
    by_model={}
    for name in ('qwen','swift','deepseek'):
        subset=[r for r in rows if r['coder']==name]
        by_model[name]={'model':MODEL[name], 'attempts':len(subset),
                        'passed_two_reviews':sum(r['status']=='PASS_REVIEWED' for r in subset),
                        'verified_candidates':sum(r['status'] in ('PASS_REVIEWED','REVIEW_REJECT','NEEDS_REVIEW') for r in subset),
                        'failures':dict(Counter(r['status'] for r in subset)),
                        'seconds':round(sum(r['seconds'] or 0 for r in subset),1)}
    payload={'session':SESSION,'elapsed_minutes':round(elapsed/60,1),'outcome':overall,
             'by_model':by_model,'trials':rows,
             'caveat':'These are genuine host Python startup-gate repairs, not proof of ARM SDK or device ready; repeated rounds measure repeatability, not unique features.'}
    (state/'summary.json').write_text(json.dumps(payload,indent=2,ensure_ascii=False))
    lines=['# RO Miyoo — cross-model real-source Aider benchmark','',
           f'- Source commit: `{SESSION["commit"]}`',
           f'- Duration: {elapsed/60:.1f} minutes; status: **{overall}**',
           '- Only PKG-007 host startup telemetry; NO device, gameplay or private assets.',
           '- Tests: existing `tools/test_startup_gate.py` + trusted failing regression, normal and Python `-O` in offline verifier.',
           '- Reviewers: Qwen and Swift cross-review; Gemma used where coder is Qwen or Swift.',
           '- No GitHub actions, no commits, no merges. Output patches require human inspection and full build gates.',
           '', '| Coder | Trials | Verified candidates | Both reviews accepted |',
           '|---|---:|---:|---:|']
    for k,item in by_model.items():
        lines.append(f'| {k} | {item["attempts"]} | {item["verified_candidates"]} | {item["passed_two_reviews"]} |')
    lines+=['','## Trial outcomes','','| ID | Status | Seconds |','|---|---|---:|']
    for r in rows:
        lines.append(f'| {r["id"]} | {r["status"]} | {r["seconds"]:.1f} |')
    (state/'RESULTS.md').write_text('\n'.join(lines)+'\n')
    log(f'REPORT={state}/RESULTS.md')


def signal_handler(signum,frame):
    global STOP
    STOP=True
    log(f'INTERRUPT signal={signum}; cleanup will run; session resumable')
    raise KeyboardInterrupt


def main():
    global SESSION
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--preflight',action='store_true')
    p.add_argument('--pilot',action='store_true',
                   help='One real RED test, each coder once, full verifier and 2 reviews on valid candidates; no 2h loop')
    p.add_argument('--selftest',action='store_true')
    p.add_argument('--resume',type=Path,help='Resume an existing state directory, not the old model session')
    p.add_argument('--minutes',type=int,default=120)
    p.add_argument('--max-minutes',type=int,default=240)
    p.add_argument('--coder-seconds',type=int,default=180)
    p.add_argument('--allow-partial',action='store_true',help='Only for diagnostic runs; scores not comparable')
    args=p.parse_args()
    if args.selftest:
        import unittest
        assert len(TASKS)==6 and len({t['id'] for t in TASKS})==6
        for t in TASKS:
            assert 'def test_bench_' in t['method']
            assert 'self.assertFalse' in t['method'] and 'self.assertTrue' in t['method']
            injected=inject('class IdentityTests(unittest.TestCase):\n    pass\n\nclass RuntimeTests(unittest.TestCase):\n    pass\n',t)
            compile(injected,'test_module','exec')
        log('SELFTEST PASS: 6 red-to-green tasks, no auto-GitHub')
        return 0
    if args.pilot:
        if args.resume or args.preflight:
            raise SafetyError('--pilot must start a NEW, separate diagnostic session')
        args.minutes = 0
        args.max_minutes = 45
    elif not 120<=args.minutes<=args.max_minutes<=360:
        raise SafetyError('require 120<=minutes<=max-minutes<=360')
    if not 60<=args.coder_seconds<=300:
        raise SafetyError('coder seconds outside safe 60..300')
    signal.signal(signal.SIGTERM,signal_handler)
    signal.signal(signal.SIGINT,signal_handler)
    for cmd in ('git','podman','nvidia-smi'):
        if not shutil.which(cmd):
            raise SafetyError(f'host tool missing: {cmd}')
    verify_podman()
    available=preflight_models(require_all=not args.allow_partial)
    if args.preflight:
        log('PREFLIGHT OK: images, rootless Podman, locally installed model tags')
        log(f'SOURCE={SOURCE} (trusted committed HEAD)')
        return 0
    commit, originals=baseline_data(SOURCE)
    root=STATE_PARENT
    root.mkdir(parents=True,exist_ok=True)
    if args.resume:
        state=args.resume.expanduser().resolve()
        if not (state/'progress.sqlite').exists() or state.parent != root.resolve():
            raise SafetyError('resume must target exact previously created state directory')
        SESSION=json.loads((state/'meta.json').read_text())
        if SESSION['commit']!=commit or SESSION['models']!=MODEL:
            raise SafetyError('source/models changed; cannot resume the same benchmark fairly')
        for name in (state/'run').glob('ollama.sock'):
            if name.is_socket():
                import socket
                probe=socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                probe.settimeout(1)
                try:
                    probe.connect(str(name))
                except OSError:
                    name.unlink()  # dead socket from interrupted WSL session
                else:
                    raise SafetyError('existing gateway is live; refusing concurrent resume')
                finally:
                    probe.close()
    else:
        stamp=datetime.now().strftime('%Y%m%d-%H%M%S')
        state=root/(stamp+'-'+str(os.getpid()))
        state.mkdir(mode=0o700)
        SESSION={'commit':commit,'source':str(SOURCE),'created':datetime.now().isoformat(),
                 'models':MODEL,'min_minutes':args.minutes,'max_minutes':args.max_minutes,
                 'reference':'docs/toolchain-startup-recovery.md PKG-007'}
        (state/'meta.json').write_text(json.dumps(SESSION,indent=2))
        (root/'latest.txt').write_text(str(state))
    for folder in ('logs','attempts','run','red-checks'):
        (state/folder).mkdir(exist_ok=True)
    # Reproducibility: record each selected model's exact locally installed
    # digest/size/quant from Ollama, never claim two tags mean same weights.
    with urllib.request.urlopen('http://127.0.0.1:11434/api/tags',timeout=10) as response:
        model_inventory=json.load(response).get('models',[])
    model_meta={role: next(({'name':m.get('name'), 'digest':m.get('digest'),
                              'size_bytes':m.get('size'), 'details':m.get('details',{})}
                             for m in model_inventory if m.get('name')==tag),None)
                for role,tag in MODEL.items()}
    metadata_path=state/'model-provenance.json'
    if metadata_path.exists():
        previous=json.loads(metadata_path.read_text())
        if previous!=model_meta:
            raise SafetyError('model digest/quant changed since initial run; cannot resume fair comparison')
    else:
        metadata_path.write_text(json.dumps(model_meta,indent=2,ensure_ascii=False))
    os.chmod(state/'run',0o700)
    db=make_db(state)
    reset_interrupted(db)
    log(f'STATE={state}')
    log(f'COMMIT={commit}; PKG-007 real committed source; no client assets')
    log(f'GPU={metrics()}')
    start=time.monotonic()
    max_end=start+args.max_minutes*60
    min_end=start+args.minutes*60
    # Respect previously elapsed time for crashes and resumptions using accumulated wall clocks.
    existing=(state/'elapsed.json')
    spent=float(json.loads(existing.read_text()).get('spent',0)) if existing.exists() else 0
    if spent:
        min_end-=spent
        max_end-=spent
        log(f'RESUMED after {spent/60:.1f} minutes of previous active wall time')
    status='STOPPED'
    try:
        gateway_start(state)
        red_tests={}
        for task in TASKS:
            if time.monotonic()+60>=max_end: break
            red_tests[task['id']]=ensure_red(state,task,originals)
        eligible=[t for t in TASKS if red_tests.get(t['id']) is not None]
        if not any(MODEL[c] in available and all(MODEL[r] in available for r in REVIEWERS[c])
                   for c in ('qwen','swift','deepseek')):
            status='BLOCKED_NO_COMPLETE_MODEL_PAIR'
            log('No coder with both independent reviewers present; stop rather than spin')
            return 15
        if not eligible:
            status='BLOCKED_NO_RED_TASKS'
            log('No valid targeted RED regression; do not generate fake green fixes')
            return 15
        if args.pilot:
            # Three independent real-source candidates. Failed model attempts do
            # not prevent the next coder from running, but no 2h loop follows.
            task = eligible[0]
            log(f'PILOT: real PKG-007 {task["id"]}, each coder ONCE, independent verifier/reviews')
            outcomes = {}
            for coder in ('qwen', 'swift', 'deepseek'):
                if time.monotonic() >= max_end-30:
                    outcomes[coder] = 'NOT_RUN_DEADLINE'
                    continue
                outcomes[coder] = trial(state,db,1,task,coder,originals,
                                        red_tests[task['id']],max_end,args.coder_seconds)
            log('PILOT_OUTCOMES=' + json.dumps(outcomes))
            # Require at least one independent full verification plus an actual
            # reviewer round before inviting the user to start a 2h benchmark.
            verified_reviewed = False
            all_coders_invoked = True
            for coder, trial_status in outcomes.items():
                result_path=state/'attempts'/f'r01-{task["id"]}-{coder}'/'result.json'
                if not result_path.exists():
                    all_coders_invoked = False
                    continue
                obj=json.loads(result_path.read_text())
                if obj.get('aider_exit') != 0:
                    all_coders_invoked = False
                reviewers=obj.get('reviews',[])
                if (obj.get('verifier_exit') == 0 and len(reviewers)==2 and
                    all(r.get('decision') in ('ACCEPT','REJECT','UNCERTAIN') for r in reviewers)):
                    verified_reviewed = True
            status=('PILOT_PIPELINE_OK' if verified_reviewed and all_coders_invoked
                    else 'PILOT_INCOMPLETE_MODEL_OR_REVIEW')
            log(f'PILOT_GATE={status}: no long benchmark started')
            return 0 if verified_reviewed else 18
        rnd=1
        failures_in_row=0
        attempts=0
        while time.monotonic()<max_end-30:
            if time.monotonic()>=min_end and rnd>1:
                status='COMPLETE_MIN_DURATION'
                break
            if attempts>=300:
                status='STOP_ATTEMPT_CAP'
                break
            for task in eligible:
                for coder in ('qwen','swift','deepseek'):
                    if time.monotonic()>=max_end-30: break
                    if coder not in ('qwen','swift','deepseek'): continue
                    if MODEL[coder] not in available or any(MODEL[r] not in available for r in REVIEWERS[coder]):
                        log(f'r{rnd}-{task["id"]}-{coder} NOT_RUN_MISSING_MODEL')
                        continue
                    trial_id=f'r{rnd:02}-{task["id"]}-{coder}'
                    row=db.execute('SELECT status FROM trials WHERE id=?',(trial_id,)).fetchone()
                    if row:
                        log(f'{trial_id}: already {row[0]}; preserving and continuing')
                        continue
                    if time.monotonic()>=min_end and rnd>1:
                        status='COMPLETE_MIN_DURATION'
                        break
                    s=trial(state,db,rnd,task,coder,originals,red_tests[task['id']],max_end,args.coder_seconds)
                    attempts+=1
                    if s=='PASS_REVIEWED': failures_in_row=0
                    else: failures_in_row+=1
                    if failures_in_row and failures_in_row%20==0:
                        log(f'WARNING: {failures_in_row} consecutive failed patches; controller continues, no candidate auto-approved')
                if status=='COMPLETE_MIN_DURATION': break
            if status=='COMPLETE_MIN_DURATION': break
            rnd+=1
        if status=='STOPPED':
            status='COMPLETE_MAX_DURATION' if time.monotonic()>=max_end-30 else 'STOP_ATTEMPT_CAP'
        return 0
    except KeyboardInterrupt:
        status='INTERRUPTED_RESUMABLE'
        return 130
    except SafetyError as e:
        status='SAFETY_STOP'
        log('SAFETY_STOP: '+str(e))
        return 40
    finally:
        if CURRENT_CONTAINER and not cleanup_named(CURRENT_CONTAINER):
            log('CRITICAL: container still exists; check Podman before resuming: '+CURRENT_CONTAINER)
        if CURRENT_PGROUP:
            try:os.killpg(CURRENT_PGROUP,signal.SIGKILL)
            except ProcessLookupError:pass
        gateway_stop()
        elapsed=max(0,time.monotonic()-start)
        (state/'elapsed.json').write_text(json.dumps({'spent':spent+elapsed}))
        report(state,db,spent+elapsed,status)
        log(f'END status={status} duration_minutes={(spent+elapsed)/60:.1f}')
        db.close()


if __name__=='__main__':
    try:
        raise SystemExit(main())
    except SafetyError as e:
        log('BLOCKED: '+str(e))
        raise SystemExit(11)
    except (urllib.error.URLError, OSError) as e:
        log('BLOCKED_LOCAL_INFRA: '+str(e))
        raise SystemExit(11)
