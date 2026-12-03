#!/usr/bin/env python3
"""Issue #213: autonomous Swift -> offline Podman -> Inkling -> DIRECT main push.

The GitHub repository remains untouched until all gates pass. Changes are
staged and committed in a detached G14 worktree. Only an ordinary (non-force)
fast-forward push to main is allowed, and only if upstream main hasn't moved.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import hashlib
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import urllib.request
import uuid
from pathlib import Path

from core_runner import group_run, health, IMAGE

ROOT = Path.home() / 'miyoo-realdata-agent-runs'
HERE = Path(__file__).resolve().parent
SOURCE = 'tools/region_gate.py'
TEST = 'tools/test_region_gate_io.py'
PORT = 8091
SERVER = f'http://127.0.0.1:{PORT}'
EXPECTED_TESTS = 11
ISSUE = 213


def note(message):
    print(message, flush=True)


def call(cmd, *, cwd=None, timeout=60, check=True, env=None):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True,
                       timeout=timeout, env=env)
    if check and p.returncode:
        raise RuntimeError(f'command failed {cmd[:4]} (rc={p.returncode}): {p.stderr[-1400:]}')
    return p


def git(repo, *args):
    return call(['git', '-C', str(repo), *args]).stdout.strip()


def record(run, label, content):
    path = run / (label + '.log')
    path.write_text(content, encoding='utf-8')
    note(f'{label.upper()}_LOG={path}')


def filehash(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def free_port():
    with socket.socket() as sock:
        sock.settimeout(1)
        return sock.connect_ex(('127.0.0.1', PORT)) != 0


def stop_server(process, handle):
    if process is not None and process.poll() is None:
        process.terminate()
        try: process.wait(timeout=12)
        except subprocess.TimeoutExpired:
            process.kill(); process.wait(timeout=8)
    if handle is not None and not handle.closed:
        handle.close()
    for _ in range(12):
        if free_port(): break
        time.sleep(1)


def start_server(script, run, label, arg=None):
    if not free_port():
        raise RuntimeError('port 8091 already in use; never terminate another user process')
    logfile = open(run / (label + '-server.log'), 'w', encoding='utf-8')
    cmd = ['bash', str(HERE / script)]
    if arg: cmd.append(str(arg))
    process = subprocess.Popen(cmd, stdout=logfile, stderr=subprocess.STDOUT,
                               start_new_session=True)
    alias = 'swift-opt' if label == 'swift' else 'inkling-test'
    try:
        for _ in range(120):
            if process.poll() is not None:
                raise RuntimeError(label+' server exited: '+
                    (run / (label+'-server.log')).read_text(encoding='utf-8')[-1400:])
            try:
                ctx = health(alias)
                note(f'{label.upper()}_READY=PASS CTX={ctx}')
                return process, logfile
            except Exception:
                time.sleep(2)
        raise RuntimeError(label+' server did not become ready')
    except BaseException:
        stop_server(process, logfile)
        raise


def chat(payload, *, timeout=210):
    req = urllib.request.Request(SERVER+'/v1/chat/completions',
        data=json.dumps(payload).encode('utf-8'), method='POST',
        headers={'Content-Type':'application/json'})
    with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(
            req, timeout=timeout) as response:
        return json.load(response)


def canary():
    reply=chat({'model':'swift-opt', 'messages':[
        {'role':'system','content':'One word only.'},
        {'role':'user','content':'Reply with exactly READY'}],
        'max_tokens':256,'temperature':0,'stream':False})
    msg=reply.get('choices',[{}])[0].get('message',{})
    if msg.get('content','').strip()!='READY':
        raise RuntimeError('SWIFT_VISIBLE_CANARY_FAILED '+str(msg)[:500])
    note('SWIFT_VISIBLE_CANARY=PASS')


def in_podman(run, work, label, script, *, maps=None, timeout=720):
    """Independent tests run without network, as unprivileged user, read-only host inputs."""
    mounts=['-v',f'{work.resolve()}:/src:ro']
    if maps:
        mounts+=['-v',f'{maps.resolve()}:/real/conv/maps:ro']
    name='ro-w3-213-'+uuid.uuid4().hex[:12]
    cmd=['podman','run','-i','--rm','--name',name,'--pull=never',
      '--network=none','--userns=keep-id','--user',f'{os.getuid()}:{os.getgid()}',
      '--cap-drop=ALL','--security-opt=no-new-privileges','--read-only',
      '--memory=4g','--pids-limit=192','--tmpfs','/tmp:rw,nosuid,nodev,size=1400m',
      *mounts,'--workdir','/tmp','--entrypoint','/bin/bash',IMAGE,'-s']
    source=("set -Eeuo pipefail\nmkdir /tmp/work\ncp -a /src/. /tmp/work/\n"
      "rm -f /tmp/work/.git\ncd /tmp/work\nexport PYTHONDONTWRITEBYTECODE=1\n"+
      script+'\n')
    try:
        rc,output,limit=group_run(cmd,cwd=run,timeout=timeout,
                      log_limit=2*1024*1024,input_bytes=source.encode('utf-8'))
    finally:
        subprocess.run(['podman','rm','-f','--ignore',name],
                       capture_output=True,timeout=30,check=False)
    record(run,label,output)
    return rc == 0 and not limit,rc,output[-6000:]


def prompt_for(attempt, feedback):
    text=("Implement W3 issue #213 with a SMALL production-only fix to tools/region_gate.py. "
      "The independent trusted tests in tools/test_region_gate_io.py are immutable. "
      "Two existing failures: (1) Region.__init__ catches only ValueError when it "
      "calls read_rmap/read_rinfo, so PermissionError or FileNotFoundError from a "
      "real file read aborts instead of producing checks.files FAIL. Catch OSError "
      "and record a descriptive error in existing failures['files']. "
      "(2) gate() calls catalog_counts() without protection; a malformed existing "
      "catalog JSON or a read OSError crashes the CLI and prevents its --out JSON "
      "report. Catch ValueError and OSError around catalog_counts, put the catalog "
      "filename and exception text in checks.catalog with verdict FAIL, and keep "
      "the report schema stable. Do not treat missing catalog as FAIL: preserve the "
      "existing NOT RUN exit 77, and valid catalog/gate return 0 as before. "
      "Do not edit source parsing logic, test fixtures, build.sh, other files, "
      "world_graph.py, mapcheck.py, or engine files. Keep fix minimal, <=25 lines. "
      "Apply edits to tools/region_gate.py with Aider, not merely advice. "
      "Do not invoke shell commands or perform any Git operations.")
    if feedback:
        text+='\nPrevious attempt #'+str(attempt-1)+' failed. Fix diagnostics without weakening tests:\n'+feedback[-2400:]
    return text


def assert_trusted_unchanged(work, expected):
    for path, digest in expected.items():
        if filehash(work/path)!=digest:
            raise RuntimeError('TRUSTED_TEST_OR_HOOK_MODIFIED: '+path)
    allowed={SOURCE,'build.sh'}
    changed=set(git(work,'diff','--name-only').splitlines())
    if not changed.issubset(allowed):
        raise RuntimeError('OUT_OF_SCOPE_EDIT: '+repr(sorted(changed)))
    untracked=set(git(work,'ls-files','--others','--exclude-standard').splitlines())
    if untracked!={TEST}:
        raise RuntimeError('UNTRACKED_FILES_OUTSIDE_SCOPE: '+repr(sorted(untracked)))


def aider_edit(run, work, attempt, feedback, trusted):
    metadata=run/'aider-metadata.json'
    metadata.write_text(json.dumps({'openai/swift-opt':{
       'max_tokens':6144,'max_input_tokens':8000,'max_output_tokens':6144,
       'input_cost_per_token':0,'output_cost_per_token':0,
       'litellm_provider':'openai','mode':'chat'}},indent=2)+'\n')
    config=run/'aider.yml'; config.write_text('{}\n')
    aider=shutil.which('aider') or str(Path.home()/'.local/bin/aider')
    cmd=[aider,'--config',str(config),'--no-git','--model','openai/swift-opt',
      '--model-metadata-file',str(metadata),'--edit-format','diff',
      '--no-browser','--no-auto-commits','--no-auto-lint','--no-auto-test',
      '--no-check-update','--no-analytics','--no-stream','--no-pretty',
      '--no-show-model-warnings','--no-suggest-shell-commands',
      '--map-tokens','0','--no-gitignore',
      '--chat-history-file',str(run/f'aider-{attempt}.chat.md'),
      '--input-history-file',str(run/f'aider-{attempt}.input'),
      '--read','AGENTS.md','--message',prompt_for(attempt,feedback),SOURCE]
    env=os.environ.copy()
    env.update({'OPENAI_API_BASE':SERVER+'/v1','OPENAI_API_KEY':'local-only',
      'NO_PROXY':'127.0.0.1,localhost','no_proxy':'127.0.0.1,localhost',
      'HTTP_PROXY':'http://127.0.0.1:9','HTTPS_PROXY':'http://127.0.0.1:9',
      'ALL_PROXY':'http://127.0.0.1:9','AIDER_ANALYTICS':'false'})
    rc,output,limit=group_run(cmd,cwd=work,timeout=12*60,
                              log_limit=2*1024*1024,env=env)
    record(run,f'aider-{attempt}',output)
    assert_trusted_unchanged(work,trusted)
    if re.search(r'(?im)has hit a token limit|context window exceeded|exhausted context',output):
        raise RuntimeError('SWIFT_TOKEN_LIMIT; stop rather than repeat blindly')
    if rc or limit:
        raise RuntimeError(f'AIDER_PROCESS_ERROR attempt={attempt} rc={rc} limit={limit}')
    changed=set(git(work,'diff','--name-only').splitlines())
    if changed!={SOURCE,'build.sh'}:
        raise RuntimeError(f'SOURCE_NOT_CHANGED attempt={attempt} changed={sorted(changed)}')
    parse=call(['python3','-c','import ast,sys; ast.parse(open(sys.argv[1]).read())',SOURCE],
               cwd=work,check=False)
    if parse.returncode:
        return False,parse.stderr[-2500:]
    return True,''


def review_with_inkling(diff,run):
    system=("You are an independent Python code reviewer. Return ONLY one JSON object "
      "with fields verdict (APPROVE or REQUEST_CHANGES) and blocking_findings "
      "(array of strings). Be conservative. For issue #213, file I/O exceptions "
      "from read_rmap/read_rinfo must be reported as files FAIL, and a malformed "
      "or unreadable existing catalog must become catalog FAIL in an ordinary JSON "
      "report with exit 1. A MISSING catalog stays NOT RUN (77). Valid map data, "
      "reachability, warp and return-path calculations must not change. Check "
      "actual diff and do not approve unrelated edits or weakened tests.")
    question=("W3 #213: independently review this minimal production patch. Trusted "
      "regression, full host suite and local converted RO data reported PASS separately.\n"+diff[:24000])
    payload={'model':'inkling-test','messages':[
      {'role':'system','content':system},
      {'role':'user','content':question}],
      'temperature':0,'max_tokens':2500,'stream':False}
    reply=chat(payload,timeout=360)
    content=reply.get('choices',[{}])[0].get('message',{}).get('content','')
    record(run,'inkling-response',content)
    try:
        if not content or '{' not in content:
            raise ValueError('Missing JSON review')
        x=json.loads(content[content.find('{'):content.rfind('}')+1])
        if x.get('verdict') not in ('APPROVE','REQUEST_CHANGES') or not isinstance(x.get('blocking_findings'),list):
            raise ValueError('Wrong review schema')
        if x['verdict']=='APPROVE' and x['blocking_findings']:
            raise ValueError('Inconsistent approval')
        return x
    except (ValueError,TypeError) as e:
        return {'verdict':'REVIEWER_UNRELIABLE','blocking_findings':[str(e)]}


def prepare(work):
    test=work/TEST
    if test.exists(): raise RuntimeError('trusted region IO test already exists on main; inspect manually')
    test.write_bytes((HERE/'test_region_gate_io.py').read_bytes())
    build=work/'build.sh'
    content=build.read_text(encoding='utf-8')
    needle='    python3 tools/test_world_graph.py\n'
    if content.count(needle)!=1 or 'test_region_gate_io.py' in content:
        raise RuntimeError('build.sh test hook unexpected; no unsafe edits')
    build.write_text(content.replace(needle,
           '    python3 tools/test_region_gate_io.py\n'+needle),encoding='utf-8')
    return {path:filehash(work/path) for path in (TEST,'build.sh')}


def remote_main_head(repo):
    p = call(['git', '-C', str(repo), 'ls-remote', '--heads', 'origin', 'main'],
             timeout=40)
    lines = p.stdout.strip().splitlines()
    if len(lines) != 1:
        raise RuntimeError('cannot establish a unique remote main ref')
    fields = lines[0].split()
    if len(fields) != 2 or fields[1] != 'refs/heads/main' or not re.fullmatch(r'[0-9a-f]{40}', fields[0]):
        raise RuntimeError('invalid remote main ref')
    return fields[0]


def verify_origin(repo):
    url = git(repo, 'remote', 'get-url', 'origin')
    if not re.search(r'(?:/|:)YoshKoz/ro-miyoo(?:\.git)?$', url, re.IGNORECASE):
        raise RuntimeError('origin does not identify YoshKoz/ro-miyoo; refusing push')


def gh_identity():
    login=call(['gh','api','user','--jq','.login'],timeout=20).stdout.strip()
    number=call(['gh','api','user','--jq','.id'],timeout=20).stdout.strip()
    if not re.fullmatch(r'[A-Za-z0-9-]+',login) or not re.fullmatch(r'[0-9]+',number):
        raise RuntimeError('gh did not return valid author identity')
    return login,f'{number}+{login}@users.noreply.github.com'


def direct_main_commit_and_push(original,work,source_sha,trusted,run):
    note('STEP=SAFE_DIRECT_MAIN_COMMIT')
    assert_trusted_unchanged(work,trusted)
    check=call(['git','-C',str(work),'diff','--check'],check=False)
    if check.returncode:raise RuntimeError('git diff --check failed: '+check.stdout+check.stderr)
    changed=set(git(work,'diff','--name-only').splitlines())
    if changed!={SOURCE,'build.sh'}:
        raise RuntimeError('unexpected changed paths: '+repr(sorted(changed)))
    git(work,'add','--',SOURCE,TEST,'build.sh')
    staged=set(git(work,'diff','--cached','--name-only').splitlines())
    if staged!={SOURCE,TEST,'build.sh'}:
        raise RuntimeError('staged changes outside immutable scope: '+repr(sorted(staged)))
    git(work,'diff','--cached','--check')
    login,email=gh_identity()
    cmd=['git','-C',str(work),'-c',f'user.name={login}',
         '-c',f'user.email={email}','commit','-m',
         'fix(w3): report unreadable region maps and catalog (#213)']
    call(cmd,timeout=60)
    sha=git(work,'rev-parse','HEAD')
    note('LOCAL_VERIFIED_COMMIT='+sha)
    note('STEP=UPSTREAM_MAIN_LEASE_CHECK')
    call(['git','-C',str(original),'fetch','origin','main'],timeout=100)
    current=remote_main_head(original)
    if current!=source_sha:
        note('UPSTREAM_MOVED='+current)
        raise RuntimeError('main moved during verification: safe push stopped, no rebase/force')
    if git(work,'rev-parse','HEAD^')!=source_sha:
        raise RuntimeError('candidate is not exactly one commit on verified main')
    note('STEP=DIRECT_NONFORCE_PUSH_MAIN')
    pushed=call(['git','-C',str(work),'push','origin','HEAD:refs/heads/main'],
                timeout=120,check=False)
    record(run,'main-push',pushed.stdout+'\n'+pushed.stderr)
    if pushed.returncode:
        raise RuntimeError('normal push to main rejected; never force: '+pushed.stderr[-1200:])
    call(['git','-C',str(original),'fetch','origin','main'],timeout=100)
    final=remote_main_head(original)
    if final!=sha:
        raise RuntimeError('push finished but origin/main does not match expected commit')
    note('MAIN_PUSH=PASS')
    note('MAIN_COMMIT='+sha)
    return sha


def main():
    arg=argparse.ArgumentParser()
    arg.add_argument('--worktree',type=Path,
      default=Path.home()/'projects/ro-miyoo-w3-208')
    arg.add_argument('--maps-dir',type=Path,
      default=Path('/mnt/c/Users/g14/Documents/GitHub/ro-miyoo/data/conv/maps'))
    arg.add_argument('--swift-gguf',type=Path,
      default=Path.home()/'models/swift-mtp/Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf')
    arg.add_argument('--dry-run',action='store_true',help='preflight/RED only; no models, no push')
    args=arg.parse_args()
    ROOT.mkdir(exist_ok=True,parents=True,mode=0o700)
    with open(ROOT/'.w3-213.lock','w') as lock:
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise RuntimeError('another #213 run is active')
        if not free_port():raise RuntimeError('port 8091 occupied; do not kill other agents')
        if call(['podman','image','exists',IMAGE],check=False).returncode:
            raise RuntimeError('missing offline verifier Podman image '+IMAGE)
        if call(['podman','info','--format','{{.Host.Security.Rootless}}'],
                check=False,timeout=30).stdout.strip()!='true':
            raise RuntimeError('Podman must be rootless')
        original=args.worktree.expanduser().resolve()
        if not original.is_dir():raise RuntimeError('missing G14 worktree '+str(original))
        if git(original,'status','--porcelain'):
            raise RuntimeError('original worktree dirty; protect user changes')
        verify_origin(original)
        note('STEP=FETCH_LATEST_MAIN')
        call(['git','-C',str(original),'fetch','origin','main'],timeout=100)
        main_sha=git(original,'rev-parse','origin/main')
        if main_sha != remote_main_head(original):
            raise RuntimeError('local origin/main is stale after fetch; do not build')
        note('BASE_MAIN_SHA='+main_sha)
        run=ROOT/('w3-213-'+dt.datetime.now(dt.timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
        run.mkdir(mode=0o700)
        work=run/'repo'
        call(['git','-C',str(original),'worktree','add','--detach',str(work),'origin/main'],timeout=90)
        note('SESSION='+str(run))
        if git(work,'rev-parse','HEAD')!=main_sha:
            raise RuntimeError('source HEAD changed during checkout')
        note('SAFETY=original worktree untouched; detached temporary repo; no private assets uploaded')
        trusted=prepare(work)
        note('STEP=TRUSTED_RED_BASELINE')
        ok,rc,output=in_podman(run,work,'red',f'python3 -B {TEST} -q',timeout=170)
        if ok or rc!=1 or f'Ran {EXPECTED_TESTS} tests' not in output or 'FAILED' not in output:
            raise RuntimeError('RED_NOT_CONFIRMED (rc='+str(rc)+'); inspect red.log')
        note('RED_REGRESSION=CONFIRMED')
        if args.dry_run:
            note('DRY_RUN=PASS (models not started; main not modified)');return 0
        if not args.swift_gguf.is_file():
            raise RuntimeError('Swift model missing: '+str(args.swift_gguf))
        if not args.maps_dir.is_dir():
            raise RuntimeError('real RO converted map directory missing: '+str(args.maps_dir))
        for name in ('prontera','prt_fild08','prt_in'):
            for ext in ('.rinfo','.rmap'):
                if not (args.maps_dir/(name+ext)).is_file():
                    raise RuntimeError('missing local RO map '+name+ext)
        state={'issue':ISSUE,'base_main':main_sha,'stage':'RED_CONFIRMED',
               'attempts':[],'codex':'NOT RUN','device':'NOT RUN'}
        def save():
            (run/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        save()
        feedback=''
        for attempt in range(1,4):
            note(f'STEP=SWIFT_EDIT_{attempt}')
            process=handle=None
            try:
                process,handle=start_server('start-swift-server.sh',run,'swift',args.swift_gguf)
                canary()
                good,diag=aider_edit(run,work,attempt,feedback,trusted)
            finally:stop_server(process,handle)
            if not good:
                state['attempts'].append({'attempt':attempt,'stage':'SYNTAX_FAILED','error':diag})
                save();feedback=diag;continue
            note(f'STEP=PODMAN_TARGETED_{attempt}')
            ok,rc,output=in_podman(run,work,f'targeted-{attempt}',
                f'python3 -B {TEST} -q && python3 -B tools/test_region_gate.py -q && python3 -B tools/test_world_graph.py -q',
                timeout=220)
            if not ok:
                state['attempts'].append({'attempt':attempt,'stage':'TARGETED_FAILED','rc':rc})
                save();feedback=output;continue
            note('TARGETED_REGRESSION=PASS (11 new + existing region/world graph tests)')
            note(f'STEP=PODMAN_FULL_HOST_SUITE_{attempt}')
            ok,rc,output=in_podman(run,work,f'suite-{attempt}',
              "export EXTRA_CFLAGS='-Werror -fno-pie -no-pie'\n"
              "export ASAN_OPTIONS='abort_on_error=1:halt_on_error=1'\n"
              "CC=gcc bash build.sh test",timeout=840)
            if not ok:
                state['attempts'].append({'attempt':attempt,'stage':'HOST_SUITE_FAILED','rc':rc})
                save();feedback=output;continue
            note('FULL_HOST_SUITE=PASS')
            note(f'STEP=PODMAN_REAL_RO_DATA_{attempt}')
            ok,rc,output=in_podman(run,work,f'realdata-{attempt}',
                '''python3 -B - <<'PYMAP'
from pathlib import Path
import sys
sys.path.insert(0,'tools')
from region_gate import read_rmap, read_rinfo
for m in ('prontera','prt_fild08','prt_in'):
    p=Path('/real/conv/maps') / m
    w,h,walk=read_rmap(p.with_suffix('.rmap'))
    data=read_rinfo(p.with_suffix('.rinfo'))
    assert w>0 and h>0 and len(walk)==w*h
    assert 'warps' in data and 'shops' in data
    print(m, w, h, 'warps', len(data['warps']), 'PASS')
PYMAP''',
                maps=args.maps_dir,timeout=180)
            if not ok:
                state['stage']='REAL_DATA_BLOCKED';state['attempts'].append(
                  {'attempt':attempt,'stage':'REAL_DATA_BLOCKED','rc':rc});save()
                raise RuntimeError('real RO inventory failed; inspect realdata.log (could reveal genuine missing metadata)')
            note('REAL_RO_DATA=PASS')
            production_diff=git(work,'diff','--',SOURCE)
            if not production_diff:raise RuntimeError('no production diff to review')
            note(f'STEP=INKLING_REVIEW_{attempt}')
            process=handle=None
            try:
                process,handle=start_server('start-inkling-server.sh',run,'inkling')
                review=review_with_inkling(production_diff,run)
            finally:stop_server(process,handle)
            state['attempts'].append({'attempt':attempt,'stage':'REVIEW','verdict':review['verdict'],
              'blockers':review['blocking_findings']})
            save();note('INKLING_VERDICT='+review['verdict'])
            if review['verdict']=='APPROVE':
                state['stage']='APPROVED_PRE_PUSH';save()
                (run/'candidate.patch').write_text(git(work,'diff')+'\n')
                note('FINAL_GATE=APPROVED; DIRECT MAIN PUSH AUTHORIZED BY USER')
                sha=direct_main_commit_and_push(original,work,main_sha,trusted,run)
                state['stage']='PUSHED_MAIN';state['main_commit']=sha;save()
                note('FINAL_STATUS=PUSHED_MAIN')
                return 0
            if review['verdict']=='REVIEWER_UNRELIABLE':
                state['stage']='REVIEWER_UNRELIABLE';save()
                raise RuntimeError('Inkling produced unreliable structured review')
            feedback='Inkling blocking findings:\n'+'\n'.join(review['blocking_findings'])
        state['stage']='BLOCKED_ESCALATION';save()
        (run/'CODEX_HANDOFF.md').write_text(
          '# #213 Codex escalation candidate (no premium API called)\n\n'
          'Base main: '+main_sha+'\n\nAttempts:\n'+json.dumps(state['attempts'],indent=2)+'\n'
          'Do not bypass tests or reviewer gates; user must approve escalated use.\n')
        note('FINAL_STATUS=BLOCKED_ESCALATION')
        note('CODEX_HANDOFF='+str(run/'CODEX_HANDOFF.md'))
        return 2


if __name__=='__main__':
    try:sys.exit(main())
    except Exception as exc:
        note('BLOCKED='+repr(exc))
        sys.exit(3)
