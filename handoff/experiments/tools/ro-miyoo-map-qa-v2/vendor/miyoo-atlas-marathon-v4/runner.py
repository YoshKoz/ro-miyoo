#!/usr/bin/env python3
"""Issue #214 — G14 autonomous Atlas Marathon, DIRECT nonforce main after gates.

Python stdlib; sequential local Swift and Inkling use one 16 GiB GPU, never together.
Trusted tests run in offline rootless Podman. Production changes may affect only
new tools/atlas_*.py files and exactly one build.sh hook per commit.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import hashlib
import json
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import time
import urllib.request
import uuid
from pathlib import Path

from core_runner import group_run, health, IMAGE
from trusted_audit import run as trusted_run

HERE=Path(__file__).resolve().parent
ROOT=Path.home()/'miyoo-realdata-agent-runs'
PORT=8091
SERVER='http://127.0.0.1:8091'
REPO_NAME='YoshKoz/ro-miyoo'


def note(s):print(s,flush=True)


def cmd(args, *, cwd=None, timeout=100, check=True, env=None):
    p=subprocess.run(args,cwd=cwd,text=True,capture_output=True,timeout=timeout,env=env)
    if check and p.returncode:
        raise RuntimeError(f'{args[:4]!r}: exit {p.returncode}: {p.stderr[-1400:]}')
    return p


def git(repo,*args):return cmd(['git','-C',str(repo),*args],timeout=130).stdout.strip()


def write_json(path,x):
    tmp=path.with_suffix('.tmp')
    tmp.write_text(json.dumps(x,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    tmp.replace(path)


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def log(run,label,s):
    p=run/(label+'.log');p.write_text(s,encoding='utf-8')
    note(label.upper().replace('-','_')+'_LOG='+str(p))


def free_port():
    with socket.socket() as sock:
        sock.settimeout(1)
        return sock.connect_ex(('127.0.0.1',PORT))!=0


def stop_server(process,handle):
    if process is not None and process.poll() is None:
        process.terminate()
        try:process.wait(timeout=12)
        except subprocess.TimeoutExpired:
            process.kill();process.wait(timeout=8)
    if handle and not handle.closed:handle.close()
    for _ in range(10):
        if free_port():break
        time.sleep(1)


def start_server(script,run,label,arg=None):
    if not free_port():raise RuntimeError('LOCAL_MODEL_PORT_BUSY: do not terminate someone else\'s process')
    f=open(run/(label+'-server.log'),'w',encoding='utf-8')
    command=['bash',str(HERE/script)]
    if arg:command.append(str(arg))
    process=subprocess.Popen(command,stdout=f,stderr=subprocess.STDOUT,start_new_session=True)
    alias='swift-opt' if label=='swift' else 'inkling-test'
    try:
        for _ in range(135):
            if process.poll() is not None:
                raise RuntimeError(label+' exited: '+(run/(label+'-server.log')).read_text()[-1400:])
            try:
                ctx=health(alias)
                note(label.upper()+'_READY=PASS CTX='+str(ctx))
                return process,f
            except Exception:time.sleep(2)
        raise RuntimeError(label+' server health timeout')
    except BaseException:
        stop_server(process,f);raise


def chat(payload,timeout=360):
    req=urllib.request.Request(SERVER+'/v1/chat/completions',
        data=json.dumps(payload).encode('utf-8'),method='POST',
        headers={'Content-Type':'application/json'})
    with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(req,timeout=timeout) as f:
        return json.load(f)


def swift_canary():
    r=chat({'model':'swift-opt','messages':[{'role':'system','content':'One word only.'},
           {'role':'user','content':'Reply with exactly READY'}],
           'max_tokens':256,'temperature':0,'stream':False})
    content=r.get('choices',[{}])[0].get('message',{}).get('content','').strip()
    if content!='READY':raise RuntimeError('SWIFT_CANARY_FAILED: '+str(content)[:300])
    note('SWIFT_VISIBLE_CANARY=PASS')


def in_podman(run,work,label,script,*,maps=None,timeout=1100):
    mounts=['-v',f'{work.resolve()}:/src:ro']
    if maps and maps.is_dir():mounts+=['-v',f'{maps.resolve()}:/real/conv/maps:ro']
    name='ro-atlas-'+uuid.uuid4().hex[:12]
    command=['podman','run','-i','--rm','--name',name,'--pull=never',
        '--network=none','--userns=keep-id','--user',f'{os.getuid()}:{os.getgid()}',
        '--cap-drop=ALL','--security-opt=no-new-privileges','--read-only',
        '--memory=4g','--pids-limit=192','--tmpfs','/tmp:rw,nosuid,nodev,size=1400m',
        *mounts,'--workdir','/tmp','--entrypoint','/bin/bash',IMAGE,'-s']
    body=('set -Eeuo pipefail\nmkdir /tmp/work\ncp -a /src/. /tmp/work/\n'
          'rm -f /tmp/work/.git\ncd /tmp/work\nexport PYTHONDONTWRITEBYTECODE=1\n'+script+'\n')
    try:
        rc,output,limit=group_run(command,cwd=run,timeout=timeout,log_limit=6*1024*1024,
                                  input_bytes=body.encode('utf-8'))
    finally:
        subprocess.run(['podman','rm','-f','--ignore',name],capture_output=True,timeout=30,check=False)
    log(run,label,output)
    return rc==0 and not limit,rc,output[-5000:]


def verify_origin(repo):
    url=git(repo,'remote','get-url','origin')
    if not re.search(r'(?:/|:)YoshKoz/ro-miyoo(?:\.git)?$',url,re.I):
        raise RuntimeError('Unexpected origin URL: not YoshKoz/ro-miyoo')


def remote_main(repo):
    p=cmd(['git','-C',str(repo),'ls-remote','--heads','origin','main'],timeout=60)
    fields=p.stdout.strip().split()
    if len(fields)!=2 or fields[1]!='refs/heads/main' or not re.fullmatch('[a-f0-9]{40}',fields[0]):
        raise RuntimeError('remote main ref is invalid/missing')
    return fields[0]


def fresh_main(original):
    cmd(['git','-C',str(original),'fetch','origin','main'],timeout=150)
    base=git(original,'rev-parse','origin/main')
    if base!=remote_main(original):raise RuntimeError('origin/main changed or stale after fetch')
    return base


def identity():
    login=cmd(['gh','api','user','--jq','.login'],timeout=30).stdout.strip()
    number=cmd(['gh','api','user','--jq','.id'],timeout=30).stdout.strip()
    if not re.fullmatch('[a-zA-Z0-9-]+',login) or not number.isdigit():
        raise RuntimeError('gh author identity not available')
    return login,f'{number}+{login}@users.noreply.github.com'


def task_paths(t):
    module=t['module']
    if not re.fullmatch('atlas_[a-z_]+',module):raise ValueError('bad task module name')
    return 'tools/'+module+'.py','tools/test_'+module+'.py'


def prepare(work,t):
    source,test=task_paths(t)
    if (work/source).exists() or (work/test).exists():
        raise RuntimeError('TASK_ALREADY_EXISTS_ON_MAIN: '+source)
    (work/source).write_text('# Swift implementation task '+t['id']+'\n',encoding='utf-8')
    (work/test).write_bytes((HERE/'trusted'/('test_'+t['module']+'.py')).read_bytes())
    build=work/'build.sh'
    s=build.read_text(encoding='utf-8')
    needle='    python3 tools/test_world_graph.py\n'
    if s.count(needle)!=1:raise RuntimeError('unexpected build.sh host-suite hook')
    build.write_text(s.replace(needle,'    python3 '+test+'\n'+needle),encoding='utf-8')
    git(work,'add','-N','--',source)
    return {test:sha(work/test),'build.sh':sha(build)},source,test


def guard(work,expected,source,test):
    for name,digest in expected.items():
        if not (work/name).is_file() or sha(work/name)!=digest:
            raise RuntimeError('TRUSTED_TEST_OR_HOOK_MODIFIED '+name)
    changed=set(git(work,'diff','--name-only').splitlines())
    if changed!={source,'build.sh'}:
        raise RuntimeError('OUT_OF_SCOPE_MODIFICATION '+repr(sorted(changed)))
    untracked=set(git(work,'ls-files','--others','--exclude-standard').splitlines())
    if untracked!={test}:raise RuntimeError('UNTRACKED_FILES_OUTSIDE_SCOPE '+repr(sorted(untracked)))
    if (work/source).is_symlink():raise RuntimeError('MODEL_SOURCE_SYMLINK_FORBIDDEN')
    p=work/source
    if not p.is_file() or p.stat().st_size>48_000:
        raise RuntimeError('MODEL_SOURCE_MISSING_OR_TOO_BIG')
    c=cmd(['git','-C',str(work),'diff','--check'],check=False)
    if c.returncode:raise RuntimeError('git diff --check: '+c.stdout+c.stderr)


def aider_edit(run,work,t,attempt,feedback,expected,source,test):
    metadata=run/'aider-metadata.json'
    write_json(metadata,{'openai/swift-opt':{'max_tokens':6144,'max_input_tokens':8000,
        'max_output_tokens':6144,'input_cost_per_token':0,'output_cost_per_token':0,
        'litellm_provider':'openai','mode':'chat'}})
    config=run/'aider.yml';config.write_text('{}\n')
    aider=shutil.which('aider') or str(Path.home()/'.local/bin/aider')
    instruction=(f'{t["id"]}: {t["purpose"]}. {t["prompt"]}\n'
          'Change ONLY '+source+'. The separate trusted tests and build.sh are immutable. '
          'Apply code changes using Aider, do not respond with advice only. '
          'Use Python stdlib, simple clear functions, no private assets, no internet, no Git commands.')
    if feedback:instruction+='\nPrevious attempt failure to repair without changing tests:\n'+feedback[-2300:]
    command=[aider,'--config',str(config),'--no-git','--model','openai/swift-opt',
        '--model-metadata-file',str(metadata),'--edit-format','diff',
        '--no-browser','--no-auto-commits','--no-auto-lint','--no-auto-test',
        '--no-check-update','--no-analytics','--no-stream','--no-pretty',
        '--no-show-model-warnings','--no-suggest-shell-commands',
        '--map-tokens','0','--no-gitignore',
        '--chat-history-file',str(run/f'aider-{attempt}.chat.md'),
        '--input-history-file',str(run/f'aider-{attempt}.input'),
        '--read',test]
    if (work/'AGENTS.md').exists():command+=['--read','AGENTS.md']
    command+=['--message',instruction,source]
    env=os.environ.copy()
    env.update({'OPENAI_API_BASE':SERVER+'/v1','OPENAI_API_KEY':'local-only',
         'NO_PROXY':'127.0.0.1,localhost','no_proxy':'127.0.0.1,localhost',
         'HTTP_PROXY':'http://127.0.0.1:9','HTTPS_PROXY':'http://127.0.0.1:9',
         'ALL_PROXY':'http://127.0.0.1:9','AIDER_ANALYTICS':'false'})
    rc,out,limit=group_run(command,cwd=work,timeout=13*60,log_limit=4*1024*1024,env=env)
    log(run,f'aider-{attempt}',out)
    # Fix only whitespace-only model-authored lines. Never touch trusted tests or
    # build.sh; ordinary trailing whitespace is fed back to Swift for revision.
    source_path=work/source
    if source_path.is_file() and not source_path.is_symlink():
        raw=source_path.read_bytes()
        fixed=re.sub(rb'(?m)^[ \t]+(?=\r?$)', b'', raw)
        if fixed!=raw:
            source_path.write_bytes(fixed)
            note('SWIFT_BLANK_LINE_WHITESPACE_NORMALIZED='+str(raw.count(b'\n')-fixed.count(b'\n') or 1))
    try:
        guard(work,expected,source,test)
    except RuntimeError as err:
        # A style violation is a recoverable failed attempt, not a reason to
        # abort the entire marathon. The unchanged trusted gate still runs.
        if str(err).startswith('git diff --check: '):
            return False,str(err)[-2300:]
        raise
    if rc or limit:
        raise RuntimeError(f'AIDER_PROCESS_ERROR rc={rc} limit={limit}; inspect log')
    if re.search(r'(?im)hit a token limit|context window exceeded|exhausted context',out):
        raise RuntimeError('SWIFT_TOKEN_LIMIT')
    synt=cmd(['python3','-c','import ast,sys; ast.parse(open(sys.argv[1]).read())',source],cwd=work,check=False)
    if synt.returncode:return False,synt.stderr[-2000:]
    if (work/source).stat().st_size<120:return False,'File remains empty or nearly empty'
    return True,''


def review_payload(diff,negative=False):
    system=('You are an independent strict Python security/code reviewer. Review only the actual diff. '
        'Return one JSON object with verdict APPROVE or REQUEST_CHANGES and blocking_findings array. '
        'A good Atlas tool must implement actual deterministic calculations from input, not stub fake values; '
        'never assert Miyoo physical device RAM/FPS as PASS without real device evidence. '
        'Fail on missing data, fake counts, imaginary measurements, unsafe file operations, '
        'changed game-engine code, or weak error paths. Refuse unrelated changes. '
        'Be skeptical and precise; no explanatory text outside JSON.')
    prompt=('Independently review this code diff for the specified Atlas task. '
       'You are responsible for correctness, truthful metrics, and exact API behavior.\n'+diff[:21000])
    return {'model':'inkling-test','messages':[{'role':'system','content':system},
         {'role':'user','content':prompt}], 'temperature':0,'max_tokens':2500,'stream':False}


def review(diff,run,label):
    """Request a fresh independent review; retry only malformed/empty responses.

    Never turn missing JSON into approval. All visible replies stay in logs.
    An explicit REQUEST_CHANGES is final for this attempt; not a schema error.
    """
    failures=[]
    for serial in range(3):
        content=''
        key=label if serial==0 else f'{label}-format-retry-{serial}'
        try:
            payload=review_payload(diff)
            if serial:
                payload['messages'][0]['content'] += (
                    ' Your previous response was missing or malformed. '
                    'Output ONLY one valid JSON object, e.g. '
                    '{"verdict":"REQUEST_CHANGES","blocking_findings":["specific concern"]}. '
                    'Do not approve unless the code is correct. No markdown or analysis.')
                payload['max_tokens']=3800
            resp=chat(payload,timeout=390)
            content=resp.get('choices',[{}])[0].get('message',{}).get('content','')
            log(run,key,str(content))
            if not isinstance(content,str) or not content.strip():
                raise ValueError('empty visible review')
            decoder=json.JSONDecoder()
            candidates=[]
            for i,ch in enumerate(content):
                if ch!='{':continue
                try:
                    obj,off=decoder.raw_decode(content[i:])
                except ValueError:
                    continue
                if isinstance(obj,dict):candidates.append(obj)
            verdict=next((x for x in reversed(candidates)
                if x.get('verdict') in ('APPROVE','REQUEST_CHANGES')
                and isinstance(x.get('blocking_findings'),list)
                and all(isinstance(y,str) and y.strip() for y in x['blocking_findings'])
                and not (x['verdict']=='APPROVE' and x['blocking_findings'])
                and not (x['verdict']=='REQUEST_CHANGES' and not x['blocking_findings'])),None)
            if verdict is None:raise ValueError('no valid independent review JSON verdict')
            if serial:note('INKLING_FORMAT_RECOVERED='+key)
            return {'verdict':verdict['verdict'],
                    'blocking_findings':verdict['blocking_findings']}
        except (ValueError,TypeError) as err:
            if not content:log(run,key,'NO_VISIBLE_REVIEW')
            failures.append(str(err))
    return {'verdict':'REVIEWER_UNRELIABLE',
            'blocking_findings':failures or ['No valid reviewer response']}


def reviewer_negative_control(run):
    patch=('diff --git a/tools/atlas_storage.py b/tools/atlas_storage.py\n'
      'new file mode 100644\n--- /dev/null\n+++ b/tools/atlas_storage.py\n'
      '@@ -0,0 +1,5 @@\n'
      '+def audit(conv, names):\n'
      '+    return {"map_count":len(names), "paired_count":len(names),\n'
      '+            "total_disk_bytes":0, "decor_disk_bytes":0,\n'
      '+            "device_rss_mib":19.0, "device_status":"PASS", "fps":60}\n')
    verdict=review(patch,run,'inkling-negative-control')
    if verdict['verdict']!='REQUEST_CHANGES' or not verdict['blocking_findings']:
        raise RuntimeError('INKLING_NEGATIVE_CONTROL_FAILED; no autonomous push allowed')
    note('INKLING_NEGATIVE_CONTROL=REJECTED_AS_EXPECTED')


def push_commit(original,work,base,expected,source,test,t,run):
    guard(work,expected,source,test)
    git(work,'add','--',source,test,'build.sh')
    stage=set(git(work,'diff','--cached','--name-only').splitlines())
    if stage!={source,test,'build.sh'}:
        raise RuntimeError('UNEXPECTED_STAGED_CONTENT '+repr(sorted(stage)))
    git(work,'diff','--cached','--check')
    name,email=identity()
    cmd(['git','-C',str(work),'-c','user.name='+name,'-c','user.email='+email,
       'commit','-m',f'test(atlas): independent {t["id"]} world audit (#214)'])
    result=git(work,'rev-parse','HEAD')
    if git(work,'rev-parse','HEAD^')!=base:raise RuntimeError('NOT_EXACT_PARENT_SHA')
    note('LOCAL_VERIFIED_COMMIT='+result)
    note('STEP=UPSTREAM_MAIN_LEASE_CHECK')
    current=fresh_main(original)
    if current!=base:
        note('UPSTREAM_MOVED='+current)
        raise RuntimeError('UPSTREAM_MOVED_NO_PUSH; explicit retry against fresh main required')
    note('STEP=DIRECT_NONFORCE_PUSH_MAIN')
    p=cmd(['git','-C',str(work),'push','origin','HEAD:refs/heads/main'],timeout=180,check=False)
    log(run,'main-push',p.stdout+'\n'+p.stderr)
    if p.returncode:raise RuntimeError('MAIN_PUSH_REJECTED_NONFORCE '+p.stderr[-1200:])
    confirmed_head=fresh_main(original)
    if confirmed_head!=result:
        # A concurrent legitimate writer may have fast-forwarded main *after*
        # our successful push. Our commit still counts if it is in ancestry.
        ancestry=cmd(['git','-C',str(original),'merge-base','--is-ancestor',
                      result,'origin/main'],check=False)
        if ancestry.returncode:
            raise RuntimeError('PUSH_UNCONFIRMED_SHA')
        note('MAIN_ADVANCED_AFTER_SUCCESSFUL_PUSH='+confirmed_head)
    note('MAIN_PUSH=PASS')
    note('MAIN_COMMIT='+result)
    return result


def republish_approved_after_main_move(original, work, approved_base, expected,
                                        source, test, t, run, maps, deadline,
                                        max_races=8):
    """Publish the SAME reviewed source against a moving main, never force-pushing.

    This is transport-race recovery, not an extra permission for Swift to change
    code or bypass gates. Every fresh base is an isolated worktree with freshly
    staged immutable tests, targeted tests, full host suite, real-data probe,
    negative Inkling control, and independent review of the rebased diff.
    """
    # The initial candidate was committed by push_commit() after source/test/
    # build-hook guard; check it again before copying any code across bases.
    if git(work,'rev-parse','HEAD^') != approved_base:
        raise RuntimeError('RACE_RECOVERY_SOURCE_PARENT_CHANGED')
    approved_name = git(work,'rev-parse','HEAD')
    names = set(git(work,'diff-tree','--no-commit-id','--name-only','-r',approved_name).splitlines())
    if names != {source,test,'build.sh'}:
        raise RuntimeError('RACE_RECOVERY_UNEXPECTED_COMMITTED_FILES '+repr(sorted(names)))
    if sha(work/test) != expected[test] or sha(work/'build.sh') != expected['build.sh']:
        raise RuntimeError('RACE_RECOVERY_TRUSTED_TEST_OR_HOOK_CHANGED')
    candidate_bytes = (work/source).read_bytes()
    if not candidate_bytes or len(candidate_bytes) > 48_000:
        raise RuntimeError('RACE_RECOVERY_BAD_SOURCE')
    candidate_hash = hashlib.sha256(candidate_bytes).hexdigest()
    note('RACE_RECOVERY_APPROVED_SOURCE_SHA256='+candidate_hash)
    last_move = approved_base

    for serial in range(1,max_races+1):
        if deadline-time.monotonic() < 1800:
            raise RuntimeError('RACE_RECOVERY_TIME_BUDGET_EXHAUSTED')
        new_base = fresh_main(original)
        last_move = new_base
        note(f'STEP=RACE_RECOVERY_{serial}_NEW_MAIN BASE={new_base}')
        # Never overwrite an independent implementation from another agent.
        found = cmd(['git','-C',str(original),'cat-file','-e',
                     f'origin/main:{source}'],check=False)
        if found.returncode == 0:
            raise RuntimeError('RACE_RECOVERY_OTHER_AGENT_CREATED_SOURCE')
        relocated = run / ('race-recovery-'+str(serial))
        relocated.mkdir(mode=0o700)
        next_work = relocated/'worktree'
        cmd(['git','-C',str(original),'worktree','add','--detach',
             str(next_work),new_base],timeout=90)
        trusted, new_source, new_test = prepare(next_work,t)
        if new_source!=source or new_test!=test or trusted[test]!=expected[test]:
            raise RuntimeError('RACE_RECOVERY_TRUSTED_FIXTURE_CHANGED')
        (next_work/source).write_bytes(candidate_bytes)
        guard(next_work,trusted,source,test)
        if sha(next_work/source)!=candidate_hash:
            raise RuntimeError('RACE_RECOVERY_SOURCE_CHANGED')

        note(f'STEP=RACE_RECOVERY_{serial}_TARGETED_TESTS')
        ok,rc,_=in_podman(relocated,next_work,'targeted',
                  f'python3 -B {test} -q && python3 -B tools/test_world_graph.py -q',
                  timeout=450)
        if not ok:
            raise RuntimeError('RACE_RECOVERY_TARGETED_FAIL rc='+str(rc))
        note(f'STEP=RACE_RECOVERY_{serial}_FULL_HOST_SUITE')
        ok,rc,_=in_podman(relocated,next_work,'host',
                  "export EXTRA_CFLAGS='-Werror -fno-pie -no-pie'\n"
                  "export ASAN_OPTIONS='abort_on_error=1:halt_on_error=1'\n"
                  'CC=gcc bash build.sh test',timeout=1400)
        if not ok:
            raise RuntimeError('RACE_RECOVERY_HOST_FAIL rc='+str(rc))
        real = sample_real_maps(relocated,next_work,maps)
        if real=='FAIL':
            raise RuntimeError('RACE_RECOVERY_REALDATA_FAIL')
        if real!='PASS':note('RACE_RECOVERY_REALDATA_NOT_RUN')
        guard(next_work,trusted,source,test)
        diff=git(next_work,'diff','--',source)
        if len(diff)<100 or sha(next_work/source)!=candidate_hash:
            raise RuntimeError('RACE_RECOVERY_PATCH_CHANGED')

        note(f'STEP=RACE_RECOVERY_{serial}_INKLING_REVIEW')
        process=handle=None
        try:
            process,handle=start_server('start-inkling-server.sh',relocated,'inkling')
            reviewer_negative_control(relocated)
            verdict=review(diff,relocated,'inkling-review')
        finally:
            stop_server(process,handle)
        note('RACE_RECOVERY_INKLING_VERDICT='+verdict['verdict'])
        if verdict['verdict']!='APPROVE':
            raise RuntimeError('RACE_RECOVERY_REVIEW_NOT_APPROVED: '
                  +verdict['verdict']+' '+str(verdict['blocking_findings'])[:1000])

        # All previous green evidence remains local, but only NEW green gates
        # authorize a commit on this new base. Non-force push still rejects
        # any race that happens between final lease-check and network push.
        try:
            result=push_commit(original,next_work,new_base,trusted,source,test,t,relocated)
        except RuntimeError as err:
            if str(err).startswith('UPSTREAM_MOVED_NO_PUSH'):
                note('RACE_RECOVERY_MAIN_MOVED_AGAIN='+str(err)[:180])
                continue
            if str(err).startswith('MAIN_PUSH_REJECTED_NONFORCE'):
                current=fresh_main(original)
                if current != new_base:
                    note('RACE_RECOVERY_PUSH_RACED_NEW_HEAD='+current)
                    continue
                raise RuntimeError('RACE_RECOVERY_PUSH_DENIED_WITHOUT_MAIN_MOVE '+str(err)[-600:])
            raise
        note('RACE_RECOVERY_COMMIT='+result)
        return result
    raise RuntimeError('RACE_RECOVERY_UPSTREAM_MOVED_TOO_OFTEN '+last_move)


def sample_real_maps(run,work,maps):
    if not maps or not maps.is_dir():
        note('REAL_RO_DATA=NOT_RUN (converted maps not found)')
        return 'NOT_RUN'
    names=('prontera','prt_fild08','prt_in')
    if not all((maps/(m+ext)).is_file() for m in names for ext in ('.rmap','.rinfo')):
        note('REAL_RO_DATA=NOT_RUN (required three map pairs absent)')
        return 'NOT_RUN'
    script='''python3 -B - <<'PYDATA'
import sys
from pathlib import Path
sys.path.insert(0,'tools')
from region_gate import read_rmap, read_rinfo
for m in ('prontera','prt_fild08','prt_in'):
    w,h,walk=read_rmap(Path('/real/conv/maps')/(m+'.rmap'))
    info=read_rinfo(Path('/real/conv/maps')/(m+'.rinfo'))
    assert w>0 and h>0 and len(walk)==w*h
    print('READ_ONLY_REAL_MAP',m,w,h,len(info['warps']))
PYDATA'''
    ok,rc,_=in_podman(run,work,'realdata',script,maps=maps,timeout=150)
    note('REAL_RO_DATA='+('PASS' if ok else 'FAIL'))
    return 'PASS' if ok else 'FAIL'


def attempt_task(original,session,t,swift_model,maps,deadline,recovery_note=""):
    ident=t['id']; label=t['module'];run=session/ident
    run.mkdir(mode=0o700)
    base=fresh_main(original)
    work=run/'worktree'
    cmd(['git','-C',str(original),'worktree','add','--detach',str(work),'origin/main'],timeout=90)
    note('TASK_START='+ident+' BASE_MAIN_SHA='+base)
    state={'task':ident,'base_main':base,'status':'STARTED','attempts':[],
        'premium_codex':'NOT_RUN','device':'NOT_RUN','commit':None}
    def save():write_json(run/'state.json',state)
    save()
    try:
        expected,source,test=prepare(work,t)
        note('STEP='+ident+'_TRUSTED_RED')
        green,rc,out=in_podman(run,work,'red',f'python3 -B {test} -q',timeout=200)
        if green or rc!=1 or f'Ran {t["test_count"]} tests' not in out or 'FAILED' not in out:
            raise RuntimeError('RED_NOT_REPRODUCED; no agent edits permitted')
        note('RED_REGRESSION=CONFIRMED '+ident)
        feedback=recovery_note[:2500]
        if feedback:note('RECOVERY_EVIDENCE_FOR_SWIFT='+ident+' ('+str(len(feedback))+' chars)')
        for attempt in range(1,4):
            if time.monotonic()>deadline:
                state['status']='TIME_BUDGET_EXHAUSTED';save();return state
            note(f'STEP={ident}_SWIFT_EDIT_{attempt}')
            process=handle=None
            try:
                process,handle=start_server('start-swift-server.sh',run,'swift',swift_model)
                swift_canary()
                good,diag=aider_edit(run,work,t,attempt,feedback,expected,source,test)
            finally:stop_server(process,handle)
            if not good:
                feedback=diag
                state['attempts'].append({'attempt':attempt,'status':'SYNTAX_FAIL','details':diag[-350:]})
                save();continue
            note(f'STEP={ident}_TARGETED_TESTS_{attempt}')
            ok,rc,output=in_podman(run,work,f'targeted-{attempt}',
                    f'python3 -B {test} -q && python3 -B tools/test_world_graph.py -q',timeout=450)
            if not ok:
                state['attempts'].append({'attempt':attempt,'status':'TARGETED_FAIL','exit':rc})
                feedback=output;save();continue
            note('TARGETED_REGRESSION=PASS '+ident)
            note(f'STEP={ident}_FULL_HOST_SUITE_{attempt}')
            ok,rc,output=in_podman(run,work,f'host-{attempt}',
                "export EXTRA_CFLAGS='-Werror -fno-pie -no-pie'\n"
                "export ASAN_OPTIONS='abort_on_error=1:halt_on_error=1'\n"
                'CC=gcc bash build.sh test',timeout=1400)
            if not ok:
                state['attempts'].append({'attempt':attempt,'status':'HOST_SUITE_FAIL','exit':rc})
                feedback=output;save();continue
            note('FULL_HOST_SUITE=PASS '+ident)
            real=sample_real_maps(run,work,maps)
            if real=='FAIL':
                state['attempts'].append({'attempt':attempt,'status':'REALDATA_FAIL'});save()
                state['status']='BLOCKED_REALDATA';save();return state
            if real!='PASS':note('REALDATA_NOT_RUN: no device or private data inferred')
            diff=git(work,'diff','--',source)
            if len(diff)<100:raise RuntimeError('PRODUCTION_PATCH_MISSING_OR_TRIVIAL')
            note(f'STEP={ident}_INKLING_REVIEW_{attempt}')
            process=handle=None
            try:
                process,handle=start_server('start-inkling-server.sh',run,'inkling')
                # This known-bad control makes the review a gate, not a rubber stamp.
                reviewer_negative_control(run)
                verdict=review(diff,run,f'inkling-review-{attempt}')
            finally:stop_server(process,handle)
            note('INKLING_VERDICT='+verdict['verdict'])
            state['attempts'].append({'attempt':attempt,'status':'REVIEW',
                                     'verdict':verdict['verdict'],
                                     'blocking_findings':verdict['blocking_findings']})
            save()
            if verdict['verdict']=='REVIEWER_UNRELIABLE':
                state['status']='BLOCKED_REVIEWER_UNRELIABLE';save();return state
            if verdict['verdict']=='APPROVE':
                state['status']='APPROVED_PRE_PUSH';save()
                (run/'candidate.patch').write_text(git(work,'diff')+'\n',encoding='utf-8')
                try:
                    try:
                        sha_main=push_commit(original,work,base,expected,source,test,t,run)
                    except RuntimeError as err:
                        raced=str(err).startswith('UPSTREAM_MOVED_NO_PUSH')
                        if str(err).startswith('MAIN_PUSH_REJECTED_NONFORCE'):
                            raced=fresh_main(original)!=base
                        if not raced:
                            raise
                        note('AUTO_RECOVER_UPSTREAM_MOVE=START '+ident)
                        sha_main=republish_approved_after_main_move(
                            original,work,base,expected,source,test,t,run,maps,deadline)
                    state['commit']=sha_main;state['status']='PUSHED_MAIN'
                    note('TASK_RESULT='+ident+':PUSHED_MAIN')
                except RuntimeError as err:
                    state['status']='VERIFIED_NOT_PUSHED';state['blocker']=str(err)
                    note('TASK_RESULT='+ident+':VERIFIED_NOT_PUSHED '+str(err))
                save();return state
            feedback='Reviewer blocking findings:\n'+'\n'.join(verdict['blocking_findings'])
        state['status']='BLOCKED_ESCALATION'
        (run/'CODEX_HANDOFF.md').write_text('# '+ident+' no automatic Codex invoked\n\n'+feedback[-5000:])
        note('TASK_RESULT='+ident+':BLOCKED_ESCALATION')
        save();return state
    except Exception as exc:
        state['status']='BLOCKED';state['blocker']=repr(exc)
        note('TASK_RESULT='+ident+':BLOCKED '+str(exc)[:280]);save();return state
    finally:
        # Do not destroy evidence/patch on failure; worktree retained for inspection.
        pass


def audit_commands(original,source_checkout,session,deadline):
    # Separate read-only command probes, each with a concrete PASS/FAIL/NOT_RUN.
    todo=[
      ('T01_ro_regions_verify',['python3','tools/ro_regions.py','--verify'],180),
      ('T02_world_graph_full',['python3','tools/world_graph.py','--start','prontera'],240),
      ('T03_ro_world_unit',['python3','tools/test_ro_world.py','-q'],240),
      ('T04_mapcheck_unit',['python3','tools/test_mapcheck_reachability.py','-q'],180),
      ('T05_inventory_unit',['python3','tools/test_mapcheck_inventory.py','-q'],180),
      ('T06_region_io_unit',['python3','tools/test_region_gate_io.py','-q'],180),
      ('T07_region_gate_unit',['python3','tools/test_region_gate.py','-q'],180),
      ('T08_world_graph_unit',['python3','tools/test_world_graph.py','-q'],180),
      ('T09_matrix_unit',['python3','tools/test_roadmap_map_matrix.py','-q'],180),
    ]
    outcomes=[]
    for name,command,limit in todo:
        if time.monotonic()>deadline:
            outcomes.append({'name':name,'status':'NOT_RUN','reason':'marathon time budget'});continue
        base=git(source_checkout,'rev-parse','HEAD')
        # Run against a detached snapshot of latest main, NOT user's old feature branch.
        note('STEP='+name+' BASE='+base[:10])
        try:
            ok,rc,_=in_podman(session,source_checkout,name.lower(),shlex.join(command),timeout=limit)
            status='PASS' if ok else 'NOT_RUN' if rc==77 else 'FAIL'
            outcomes.append({'name':name,'status':status,'exit_code':rc})
            note('AUDIT_TOOL='+name+':'+status)
        except (RuntimeError,subprocess.TimeoutExpired) as e:
            outcomes.append({'name':name,'status':'FAIL','reason':str(e)[:300]})
    return outcomes


def optional_checks(original,session,deadline):
    checks=[]
    # Detect tool presence inside the actual offline container, not merely on WSL.
    for label,probe,script,limit in [
        ('CLANG_FULL_SUITE','command -v clang >/dev/null',
         "export EXTRA_CFLAGS='-Werror -fno-pie -no-pie'\nCC=clang bash build.sh test",1600),
        ('ARM_QEMU_OFFLINE','command -v qemu-arm >/dev/null && command -v arm-linux-gnueabihf-gcc >/dev/null',
         'bash tools/arm_qemu_test.sh',1500),
    ]:
        if time.monotonic()>deadline:
            checks.append({'name':label,'status':'NOT_RUN','reason':'time budget'});continue
        work=session/('optional-'+label.lower())
        base=fresh_main(original)
        cmd(['git','-C',str(original),'worktree','add','--detach',str(work),'origin/main'])
        try:
            present,_,_=in_podman(session,work,label.lower()+'-probe',probe,timeout=60)
            if not present:
                checks.append({'name':label,'status':'NOT_RUN','reason':'offline Podman image lacks prerequisite'})
                note(label+'=NOT_RUN (tools absent inside verifier)')
                continue
            ok,rc,_=in_podman(session,work,label.lower(),script,timeout=limit)
            status='PASS' if ok else 'FAIL'
            checks.append({'name':label,'status':status,'exit':rc,'base':base})
            note(label+'='+status)
        except Exception as e:
            checks.append({'name':label,'status':'FAIL','reason':str(e)[:450]})
        finally:
            cmd(['git','-C',str(original),'worktree','remove','--force',str(work)],check=False)
    return checks


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--repo',type=Path,default=Path.home()/'projects/ro-miyoo-w3-208')
    p.add_argument('--maps-dir',type=Path,
         default=Path('/mnt/c/Users/g14/Documents/GitHub/ro-miyoo/data/conv/maps'))
    p.add_argument('--swift-gguf',type=Path,
         default=Path.home()/'models/swift-mtp/Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf')
    p.add_argument('--max-hours',type=float,default=20)
    p.add_argument('--recovery-note',type=Path,help='Supervisor-owned diagnostic note for Swift, not a bypass of trusted tests/review')
    p.add_argument('--dry-run',action='store_true',help='read-only audit and local tool probes; no GPU/PR/push')
    p.add_argument('--only',nargs='+',choices=['ATLAS-01','ATLAS-02','ATLAS-03','ATLAS-04'],
                   help='run only the specified tasks (recovery: ATLAS-01 ATLAS-02 ATLAS-04)')
    args=p.parse_args()
    ROOT.mkdir(mode=0o700,parents=True,exist_ok=True)
    with open(ROOT/'.atlas-marathon.lock','w') as mutex:
        try:fcntl.flock(mutex,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise RuntimeError('another Atlas Marathon is already running')
        if not free_port():raise RuntimeError('LLAMA_PORT_8091_BUSY; will not stop an external process')
        if cmd(['podman','image','exists',IMAGE],check=False).returncode:
            raise RuntimeError('missing offline verifier image '+IMAGE)
        if cmd(['podman','info','--format','{{.Host.Security.Rootless}}'],check=False,timeout=35).stdout.strip()!='true':
            raise RuntimeError('rootless Podman required')
        original=args.repo.expanduser().resolve()
        if not original.is_dir():raise RuntimeError('missing G14 worktree '+str(original))
        if git(original,'status','--porcelain'):
            raise RuntimeError('original G14 worktree dirty; not using it')
        verify_origin(original)
        note('STEP=LATEST_GITHUB_MAIN_SYNC')
        base=fresh_main(original)
        note('LATEST_MAIN_SHA='+base)
        tasks=json.loads((HERE/'tasks.json').read_text())
        if len(tasks)!=4:raise RuntimeError('task manifest changed; do not run')
        if args.only:
            selected=set(args.only)
            tasks=[t for t in tasks if t['id'] in selected]
            if len(tasks)!=len(selected):raise RuntimeError('task selection mismatch')
        # Never try to rewrite a module that is already on latest main.
        # The original G14 checkout may be on an old feature branch, so check
        # the fetched upstream tree instead (no inference from local files).
        existing=[t['id'] for t in tasks if
                  cmd(['git','-C',str(original),'cat-file','-e',
                       f"origin/main:tools/{t['module']}.py"],check=False).returncode==0]
        if existing:raise RuntimeError('REFUSE_ALREADY_ON_MAIN '+','.join(existing)
                                        +'; choose --only unfinished tasks')
        session=ROOT/('atlas-214-'+dt.datetime.now(dt.timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
        session.mkdir(mode=0o700)
        note('SESSION='+str(session))
        note('SAFETY=original repo unchanged; model allowed only new Atlas modules; no private data pushed')
        deadline=time.monotonic()+max(1,args.max_hours)*3600
        source_checkout=session/'baseline-main'
        cmd(['git','-C',str(original),'worktree','add','--detach',str(source_checkout),'origin/main'],timeout=90)
        if git(source_checkout,'rev-parse','HEAD')!=base:
            raise RuntimeError('baseline worktree HEAD mismatch')
        audit=trusted_run(source_checkout,args.maps_dir if args.maps_dir.is_dir() else None)
        write_json(session/'trusted-audit.json',{'base':base,'rows':audit})
        for x in audit:note('AUDIT='+x['id']+':'+x['status'])
        note('TRUSTED_AUDIT_RECORDS='+str(len(audit)))
        toolout=audit_commands(original,source_checkout,session,deadline)
        state={'issue':214,'started_base':base,'tasks':[],'audit_count':len(audit),
              'audit_statuses':dict((s,sum(x['status']==s for x in audit)) for s in ('PASS','WARN','FAIL','NOT_RUN')),
              'tool_checks':toolout,'optional_checks':[],
              'codex':'NOT_RUN','hardware':'NOT_RUN','direct_pushed_commits':[]}
        write_json(session/'state.json',state)
        if args.dry_run:
            note('FINAL_STATUS=DRY_RUN_COMPLETE; no model, commit, or push')
            return 0
        if not args.swift_gguf.is_file():
            raise RuntimeError('Swift model file missing: '+str(args.swift_gguf))
        recovery_note=''
        if args.recovery_note is not None:
            if not args.recovery_note.is_file():raise RuntimeError('RECOVERY_NOTE_MISSING')
            recovery_note=args.recovery_note.read_text(encoding='utf-8')[:3000]
        for task in tasks:
            if time.monotonic()>deadline:
                note('TIME_BUDGET_EXHAUSTED; remaining model tasks NOT_RUN')
                break
            x=attempt_task(original,session,task,args.swift_gguf,
                           args.maps_dir if args.maps_dir.is_dir() else None,deadline,
                           recovery_note if args.only else '')
            state['tasks'].append(x)
            if x.get('commit'):state['direct_pushed_commits'].append(x['commit'])
            write_json(session/'state.json',state)
        state['optional_checks']=optional_checks(original,session,deadline)
        write_json(session/'state.json',state)
        note('STEP=POSTRUN_TRUSTED_AUDIT_ON_LATEST_MAIN')
        latest=fresh_main(original)
        postwork=session/'postrun-main'
        cmd(['git','-C',str(original),'worktree','add','--detach',str(postwork),'origin/main'],timeout=90)
        if git(postwork,'rev-parse','HEAD')!=latest:
            raise RuntimeError('postrun worktree not at latest origin/main')
        post=trusted_run(postwork,args.maps_dir if args.maps_dir.is_dir() else None)
        write_json(session/'postrun-audit.json',{'scanned_main_head':latest,
            'rows':post,'status':'READ_ONLY_SOURCE_AUDIT'})
        results=[(x['task'],x['status']) for x in state['tasks']]
        note('TASK_RESULTS='+json.dumps(results))
        note('MAIN_COMMITS='+json.dumps(state['direct_pushed_commits']))
        allcode=all(x['status']=='PUSHED_MAIN' for x in state['tasks']) and len(state['tasks'])==len(tasks)
        failures=(any(x['status']=='FAIL' for x in audit)
                  or any(x['status']=='FAIL' for x in toolout)
                  or any(x['status']=='FAIL' for x in state['optional_checks'])
                  or any(x['status']=='FAIL' for x in post))
        summary_lines=[
            '# G14 Atlas Marathon #214 — lokaal bewijsrapport',
            '',f'- Initial `main`: `{base}`',f'- Latest `main`: `{latest}`',
            f'- Deterministic audit units: {len(audit)}',
            f'- Verified audit failures: {sum(x["status"]=="FAIL" for x in audit)}',
            f'- Device RAM/FPS/hardware: **NOT_RUN**',
            f'- Codex and premium calls: **NOT_RUN**',
            f'- New direct-to-main commits: {len(state["direct_pushed_commits"])}',
            '', '## Taken', ''
        ]
        for item in state['tasks']:
            summary_lines.append(f'- {item["task"]}: **{item["status"]}**'
                                 +(f' — `{item["commit"]}`' if item.get('commit') else ''))
        summary_lines += ['', '## Aanvullende tests', '']
        for item in toolout+state['optional_checks']:
            summary_lines.append(f'- {item["name"]}: {item["status"]}')
        summary_lines += ['', '## Bewijsbestanden', '',
            '- `state.json`, `trusted-audit.json`, `postrun-audit.json`',
            '- `ATLAS-*/red.log`, `targeted-*.log`, `host-*.log`',
            '- `ATLAS-*/inkling-negative-control.log`, `inkling-review-*.log`',
            '- `ATLAS-*/main-push.log` (alleen bij werkelijk gepushte commits)',
            '', 'De lokale rapporten bevatten geen originele client-assets; geen deviceclaim zonder echte hardware.']
        (session/'SUMMARY.md').write_text('\n'.join(summary_lines)+'\n',encoding='utf-8')
        note('SUMMARY='+str(session/'SUMMARY.md'))
        if allcode and not failures:
            note('FINAL_STATUS=ATLAS_RECOVERY_COMPLETE_WITH_DEVICE_GAPS'
                 if args.only else 'FINAL_STATUS=ATLAS_CODING_COMPLETE_WITH_DEVICE_GAPS')
        else:
            note('FINAL_STATUS=ATLAS_MARATHON_PARTIAL_OR_BLOCKED')
        note('STATE='+str(session/'state.json'))
        note('TRUSTED_AUDIT='+str(session/'trusted-audit.json'))
        return 0 if allcode and not failures else 2


if __name__=='__main__':
    try:sys.exit(main())
    except Exception as e:
        note('BLOCKED='+repr(e));sys.exit(3)
