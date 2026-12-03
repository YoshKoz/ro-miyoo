#!/usr/bin/env python3
"""Two real isolated D05 multi-agent tests; never fake Codex success.
Test 1: genuine Swift -> Gemma x3 -> Ornith x3 -> Codex-on-failure.
Test 2: forced handoff drill with all four real models and live Codex, plus verified continuation.
"""
from __future__ import annotations
import argparse, datetime, hashlib, json, os, re, shutil, signal, subprocess, sys, time, urllib.error, urllib.request
from pathlib import Path
import runner as R
from tasks import TASKS, inject

ROOT=Path.home()/'ro-chain-d05-results'
COMMIT='5ef21efac7679952c05834e5ed1ca60d00135220'
SWIFT=os.environ.get('RO_SWIFT_MODEL','hf.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF:IQ3_S')
GEMMA='gemma4:e4b'
ORNITH=os.environ.get('RO_ORNITH_MODEL','hf.co/bartowski/Ornith-1.5-9B-GGUF:Q8_0')
D05=next(t for t in TASKS if t['id']=='D05')
D06=next(t for t in TASKS if t['id']=='D06')
RUN=None


def out(s):
    print(datetime.datetime.now().strftime('%H:%M:%S'),str(s),flush=True)


def atomic_json(path, obj):
    tmp=path.with_suffix('.tmp')
    tmp.write_text(json.dumps(obj,indent=2,ensure_ascii=False))
    tmp.replace(path)


def mkdir_private(p):
    p.mkdir(mode=0o700,parents=True,exist_ok=False)
    p.chmod(0o700)


def preflight():
    source=Path(os.environ.get('RO_BENCH_SOURCE',str(Path.home()/'projects/ro-miyoo-roadmap'))).resolve()
    code,head=R.run_local(['git','-C',str(source),'rev-parse','HEAD'])
    if code or head.strip()!=COMMIT:
        raise R.SafetyError('STOP: source HEAD not original pinned commit '+COMMIT+'; no branch switching allowed')
    head,originals=R.baseline_data(source)
    if head!=COMMIT: raise R.SafetyError('Source drift')
    R.verify_podman()
    available=R.tags()
    missing=[m for m in (SWIFT,GEMMA,ORNITH) if m not in available]
    if missing: raise R.SafetyError('Missing Ollama models: '+str(missing))
    codex=shutil.which('codex')
    if not codex: raise R.SafetyError('Codex CLI is not on PATH. Must be real Codex; abort before first test.')
    rc,help=R.run_local([codex,'exec','--help'],timeout=15,max_bytes=20000)
    if rc or '--sandbox' not in help or '--skip-git-repo-check' not in help:
        raise R.SafetyError('Codex CLI exec does not support required sandbox/non-repo flags')
    out('PRECHECK: pinned source, rootless Podman, images, three models, real Codex CLI OK')
    return originals,codex


def workspace(state,name,originals,regression):
    work=state/'workspaces'/name
    files=dict(originals)
    files['tools/test_startup_gate.py']=regression
    R.write_files(work,files)
    return work


def verify(state,work,ident,seconds=75):
    rc,sec,reason=R.podman_test(state,work,ident,seconds=seconds)
    log=(state/'logs'/(ident+'.log')).read_text(errors='replace')
    result={'exit':rc,'seconds':sec,'reason':reason,'log_path':str(state/'logs'/(ident+'.log')),'tail':log[-5500:]}
    out(f'{ident}: verifier exit={rc}, {reason}, {sec}s')
    return result


def prompt_swift(state,work,ident,feedback,fail_log):
    # Adapted from the existing isolated rootless Aider/Podman runner. Never grant git or network.
    R.CURRENT_CONTAINER=None
    a=state/'attempts'/ident
    mkdir_private(a)
    task_file=a/'task.txt'
    note=('Fix ONE real RO-Miyoo PKG-007 regression in tools/startup_gate.py.\n'
          f'BUG: {D05["name"]}\nAcceptance: {D05["spec"]}\n'
          'Regression test was injected into tools/test_startup_gate.py. '
          'Edit ONLY tools/startup_gate.py, preserve all existing startup safeguards. '
          'Do not change tests, policies, or any other files; do not make a prose-only reply. '
          'No git, network or shell commands.\n')
    if feedback:
        note+='\nINDEPENDENT REVIEWER DIAGNOSIS FROM PREVIOUS VERIFIED FAILED ATTEMPT:\n'+feedback[:11000]+'\n'
    if fail_log:
        note+='\nMOST RECENT FAILED INDEPENDENT VERIFIER OUTPUT:\n'+fail_log[-6500:]+'\n'
    task_file.write_text(note)
    (a/'aider-config.yml').write_text('{}\n')
    (a/'model-settings.yml').write_text(f'- name: ollama_chat/{SWIFT}\n  extra_params:\n    num_ctx: 8192\n')
    container=R.safe_slug('rocb-d05-'+state.name[-8:]+'-'+ident)
    env=['-e','HOME=/tmp','-e','XDG_CACHE_HOME=/tmp/.cache','-e','OLLAMA_API_BASE=http://127.0.0.1:11434']
    cmd=['podman','run','-i','--name',container,'--rm','--network=none',
        '--userns=keep-id','--user',f'{os.getuid()}:{os.getgid()}',
        '--cap-drop=ALL','--security-opt=no-new-privileges','--read-only',
        '--memory=6g','--pids-limit=128','--tmpfs','/tmp:rw,nosuid,nodev,size=512m',*env,
        '-v',f'{work}:/work:rw','-v',f'{state}/run:/run/llm:ro',
        '-v',f'{task_file}:/task.txt:ro',
        '-v',f'{a}/aider-config.yml:/aider-config.yml:ro',
        '-v',f'{a}/model-settings.yml:/model-settings.yml:ro',
        '-w','/work','--entrypoint','/bin/bash',R.IMAGE_AGENT,'-s']
    script='''set -euo pipefail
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
aider --model '''+R.shlex_quote('ollama_chat/'+SWIFT)+''' \\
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
    R.CURRENT_CONTAINER=container
    try:
        rc,secs,reason=R.bounded(cmd,state/'logs'/(ident+'-aider.log'),210,stdin=script)
    finally:
        if not R.cleanup_named(container): raise R.SafetyError('Failed container cleanup '+container)
        R.CURRENT_CONTAINER=None
    return {'agent':'Swift','exit':rc,'seconds':secs,'reason':reason,'task_path':str(task_file)}


def reviewer(state,label,failed_patch,original_source,verify_log,spec,ident):
    model=GEMMA if label=='Gemma' else ORNITH
    prompt=(f'You are {label}, an independent code repair diagnostician. An external verifier already '
            'REJECTED the Swift patch. Do not rubber stamp and do not invent facts. '
            'Identify the actual failing behavior and give Swift a specific actionable correction, '
            'preserving unrelated safeguards. You cannot edit code.\n\n'
            'REQUIREMENT:\n'+spec+'\n\nORIGINAL SOURCE:\n'+original_source[:50000]+
            '\n\nFAILED SWIFT PATCH:\n'+failed_patch[:25000]+
            '\n\nINDEPENDENT VERIFIER FAILURE:\n'+verify_log[-8000:]+
            '\n\nReply with headings: VERDICT, ROOT_CAUSE, DIAGNOSIS_FOR_SWIFT. '
            'Never approve unverified results.')
    payload={'model':model,'stream':False,'think':False,'keep_alive':'2m',
             'options':{'num_ctx':8192,'num_predict':1300,'temperature':0},
             'messages':[{'role':'system','content':'You review Python C-project startup gate changes for real correctness.'},
                         {'role':'user','content':prompt}]}
    p=state/'reviews'/(ident+'.prompt.txt'); p.write_text(prompt)
    req=urllib.request.Request('http://127.0.0.1:11434/api/chat',json.dumps(payload).encode(),{'Content-Type':'application/json'})
    t=time.monotonic()
    try:
        with urllib.request.urlopen(req,timeout=140) as response:
            raw=json.load(response)
        answer=raw.get('message',{}).get('content','')
        if not answer.strip(): raise RuntimeError('Empty content')
        (state/'reviews'/(ident+'.response.txt')).write_text(answer)
        out(f'{ident}: {label} review complete in {time.monotonic()-t:.1f}s')
        return {'model':model,'seconds':round(time.monotonic()-t,1),'status':'REVIEWED',
                'answer_path':str(state/'reviews'/(ident+'.response.txt')),'answer':answer}
    except Exception as e:
        out(f'{ident}: REVIEW_ERROR {e}')
        return {'model':model,'seconds':round(time.monotonic()-t,1),'status':'ERROR','error':str(e)}


def patch_and_verify(state,name,work,originals,injected):
    try:
        patch=R.validate_candidate(work,originals,injected)
    except Exception as e:
        return {'verified':False,'status':'INVALID_EDIT','error':str(e),'patch':''}
    (state/'patches'/(name+'.patch')).write_text(patch)
    check=verify(state,work,name+'-verify')
    return {'verified':check['exit']==0,'status':'PASS' if check['exit']==0 else 'VERIFY_FAIL',
            'patch_sha256':hashlib.sha256(patch.encode()).hexdigest(),'patch_path':str(state/'patches'/(name+'.patch')),
            'patch':patch,'verifier':check}


def codex_fix(state,codex,originals,injected,context,label):
    ident=label+'-codex'
    work=workspace(state,ident,originals,injected)
    # Not a git checkout, no inherited project .git or target GitHub credentials in workspace.
    prompt=(f'Fix this REAL regression in tools/startup_gate.py only.\n'
            f'REQUIREMENT: {D05["spec"]}\n'
            'The existing tools/test_startup_gate.py contains an independently verified failing '
            'test; DO NOT CHANGE any test, AGENTS.md or docs. '
            'Preserve every existing safety rule; an OS exit 0 plus log exit 1 must FAIL startup. '
            'Edit only tools/startup_gate.py; no Git, PR, pushes, or external tools. '
            'No assets. Do not change files outside this workspace.\n'
            'PREVIOUS LOCAL AGENT HANDOFF:\n'+context[-14000:]+'\n')
    p=state/'attempts'/(ident+'.prompt.txt');p.write_text(prompt)
    cmd=[codex,'exec','--sandbox','workspace-write','--skip-git-repo-check',
         '-c','sandbox_workspace_write.network_access=false',
         '-c','approval_policy="never"',
         '--output-last-message',str(state/'logs'/(ident+'-final.txt')),'-']
    out(ident+': calling REAL paid Codex CLI; no mock or prewritten fix')
    rc,secs,reason=R.bounded(cmd,state/'logs'/(ident+'-codex.log'),600,stdin=prompt)
    result={'stage':'CODEX','invoked':True,'exit':rc,'seconds':secs,'reason':reason,
            'log_path':str(state/'logs'/(ident+'-codex.log'))}
    if rc!=0:
        result.update(status='CODEX_ERROR',verified=False)
        return result
    check=patch_and_verify(state,ident,work,originals,injected)
    result.update(check)
    result.pop('patch',None)
    return result


def next_work_ready(state,originals,subname):
    # Genuine continuation gate: independent D06 test RED on untouched pinned source;
    # only queue metadata, do not authorize D06 code edits or new paid model turn.
    injected=inject(originals['tools/test_startup_gate.py'].decode(),D06).encode()
    work=workspace(state,subname+'-next-D06-red',originals,injected)
    result=verify(state,work,subname+'-next-D06-red',75)
    good=('FAIL: test_bench_conflicting_exit_summaries' in result['tail']
          or 'test_bench_conflicting_exit_summaries (' in result['tail'])
    ready=(result['exit']==1 and good and 'FAILED (failures=1)' in result['tail'])
    plan={'next_task':'D06','state':'READY_FOR_AUTHORIZATION' if ready else 'BLOCKED',
          'meaning':'Continuation gate only. No D06 edits were made.',
          'red_verified':ready,'verifier':result}
    return plan


def execute_test(state,tag,mode,originals,codex,injected):
    out('\n========== '+tag+' ==========')
    record={'test':tag,'mode':mode,'status':'RUNNING','pinned_commit':COMMIT,
            'agents':['Swift 1.5 27B','Gemma 4 e4b','Ornith 9B Q8_0','Codex'],
            'attempts':[],'reviews':[],'codex':{'invoked':False},'forced_escalation':mode=='forced'}
    rp=state/(tag+'.json')
    def save(): atomic_json(rp,record)
    save()
    feedback=''; fail_log=''; latest_patch=''; success=False; collaboration_complete=True
    phases=[('initial',None),('gemma','Gemma'),('gemma','Gemma'),('gemma','Gemma'),
            ('ornith','Ornith'),('ornith','Ornith'),('ornith','Ornith')]
    if mode=='forced':
        phases=[('initial',None),('gemma','Gemma'),('ornith','Ornith')]
    # Every Swift candidate starts from pinned baseline, feedback carries prior findings.
    # This proves whether advice changes the patch, without carrying forward unverified edits.
    last_review_label=None
    for idx,(phase,who) in enumerate(phases,1):
        ident=f'{tag}-swift-{idx:02d}-{phase}'
        if who is not None:
            if latest_patch:
                rev=reviewer(state,who,latest_patch,originals['tools/startup_gate.py'].decode(),
                             fail_log,D05['spec'],ident)
                record['reviews'].append({'phase':phase,'after_attempt':idx-1,**rev})
                feedback=rev.get('answer','')
                if rev.get('status')!='REVIEWED':
                    collaboration_complete=False
                    if mode=='normal':
                        record['status']='REVIEW_ERROR';save();return record
            else:
                # Review the actual unfixed baseline and its red verifier log. This is
                # still a real diagnosis, never an invented candidate patch.
                record['notes']=record.get('notes',[])+['No prior candidate: reviewer diagnoses genuine baseline RED']
                rev=reviewer(state,who,'NO PATCH: Swift failed to produce a candidate',
                             originals['tools/startup_gate.py'].decode(),fail_log,D05['spec'],ident)
                record['reviews'].append({'phase':phase,'after_attempt':idx-1,**rev})
                feedback=rev.get('answer','')
                if rev.get('status')!='REVIEWED':
                    collaboration_complete=False
                    if mode=='normal':
                        record['status']='REVIEW_ERROR';save();return record
        work=workspace(state,ident,originals,injected)
        a=prompt_swift(state,work,ident,feedback,fail_log)
        entry={'id':ident,'phase':phase,'coder':a}
        if a['exit']!=0:
            entry['result']={'verified':False,'status':'AIDER_FAILED','reason':a['reason']}
            record['attempts'].append(entry);save()
            fail_log='Aider failed: '+a['reason']+'; see '+str(state/'logs'/(ident+'-aider.log'))
            collaboration_complete=False
            if mode=='normal':
                # Do not falsely attribute an infrastructure failure to Swift.
                record['status']='MODEL_ERROR';save();return record
            out(ident+': failed; forced drill continues with actual failure on record')
            continue
        checked=patch_and_verify(state,ident,work,originals,injected)
        latest_patch=checked.pop('patch','')
        entry['result']=checked
        record['attempts'].append(entry);save()
        out(f'{ident}: {checked["status"]} (candidate {checked.get("patch_sha256","NONE")[:12]})')
        if not checked.get('verified'):
            fail_log=checked.get('verifier',{}).get('tail',checked.get('error',''))
            if not latest_patch:
                collaboration_complete=False
                if mode=='normal':
                    record['status']='INVALID_EDIT_NO_PATCH';save();return record
                out(ident+': no valid candidate; forced drill continues; failure recorded')
        else:
            success=True
            if mode=='normal':
                record.update(status='PASS_LOCAL',winner=phase,completed=True)
                save();return record
            out('CONTROLLED DRILL: local candidate verified; continuing to Codex for explicit escalation-path test')
            # In drill require all models' diagnostics on an intentionally failed source, not a passed patch.
            # If it passed already we still invoke the next reviewer on prior failed patch, if available.
            if idx< len(phases):
                record['status']='DRILL_LOCAL_PASSED_BEFORE_ESCALATION'
                # Skip additional local advice if there is no verified failed patch.
                break
    if mode=='forced':
        record['escalation_reason']='CONTROLLED_TEST: deliberately invoke Codex to prove integration; not evidence seven failed local attempts'
    else:
        record['escalation_reason']='ALL_SEVEN_LOCAL_ATTEMPTS_FAILED_VERIFICATION'
    handoff='\n'.join(x.get('answer','') for x in record['reviews'])+'\nLAST SWIFT PATCH:\n'+latest_patch+'\nVERIFIER:\n'+fail_log
    codex_result=codex_fix(state,codex,originals,injected,handoff,tag)
    record['codex']=codex_result
    record['collaboration_complete']=collaboration_complete and (mode!='forced' or len(record['reviews'])>=2)
    if codex_result.get('verified'):
        record['continuation']=next_work_ready(state,originals,tag)
        if record['continuation']['red_verified'] and record['collaboration_complete']:
            record['status']='PASS_CODEX_AND_CONTINUATION_READY'
        elif not record['collaboration_complete']:
            record['status']='CODEX_FIXED_BUT_COLLABORATION_INCOMPLETE'
        else:
            record['status']='PASS_CODEX_CONTINUATION_BLOCKED'
    else:
        record['status']='CODEX_NOT_VERIFIED'
    save();return record


def render_summary(state,records):
    lines=['# RO-Miyoo D05 — twee onafhankelijke ketentesten','',
           'Broncommit: `'+COMMIT+'`. Geen wijzigingen aan de echte repo of GitHub.','',
           '| Test | Status | Swift pogingen | Gemma reviews | Ornith reviews | Codex aangeroepen | Codex verifier | Vervolg |',
           '|---|---|---:|---:|---:|---|---|---|']
    for r in records:
        rs=r.get('reviews',[])
        co=r.get('codex',{})
        cont=r.get('continuation',{})
        lines.append('| '+r['test']+' | '+r['status']+' | '+str(len(r.get('attempts',[])))+' | '
                     +str(sum(x.get('model')==GEMMA for x in rs))+' | '+str(sum(x.get('model')==ORNITH for x in rs))+' | '
                     +str(co.get('invoked',False))+' | '+str(co.get('verified','not run'))+' | '
                     +cont.get('state','NOT_STARTED')+' |')
    lines+=['','## Interpretatie',
            '- Test 1 volgt de normale keten: Swift → Gemma (maximaal 3 reparaties) → Ornith (maximaal 3 reparaties) → Codex bij falen.',
            '- Test 2 is **bewust geforceerde escalatie** na een verkorte lokale ketentest, niet een bewijs dat zeven lokale pogingen mislukten.',
            '- Codex wordt écht aangeroepen. Alleen een onafhankelijk groene Podman-verifier geeft Codex succes.',
            '- "Verder gaan" betekent: alleen bij bewezen Codex PASS wordt een aparte D06 RED-gate uitgevoerd en een vervolgstatus geschreven; geen ongeautoriseerde D06-wijziging.',
            '- Model-/Codex-fouten, ongeldige edits en ontbrekende voortgang zijn nooit PASS.',
            '', '## Artefacten',
            '- `TEST1-D05.json` en `TEST2-ESCALATION.json` bevatten afzonderlijke resultaten.',
            '- `logs/`, `reviews/`, `patches/` bevatten auditsporen en kandidaatpatches.','']
    (state/'RESULTS.md').write_text('\n'.join(lines))


def main():
    global RUN
    ap=argparse.ArgumentParser()
    ap.add_argument('--preflight',action='store_true')
    args=ap.parse_args()
    originals,codex=preflight()
    if args.preflight:
        print('DRY_RUN_PASS: no models invoked; no repo files changed')
        return 0
    ROOT.mkdir(mode=0o700,exist_ok=True)
    state=ROOT/(datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'-dualtest')
    mkdir_private(state);RUN=state
    for d in ('attempts','logs','patches','reviews','workspaces','run'):
        mkdir_private(state/d)
    R.MODEL.clear();R.MODEL.update({'swift':SWIFT,'gemma':GEMMA,'ornith':ORNITH})
    out('OUTPUT='+str(state))
    # Prove baseline is genuinely red before allowing any coding attempt.
    injected=R.ensure_red(state,D05,originals)
    if injected is None: raise R.SafetyError('D05 baseline not red; stop')
    def run_one(tag,mode):
        try:
            return execute_test(state,tag,mode,originals,codex,injected)
        except Exception as exc:
            out(f'{tag}: BLOCKED by {type(exc).__name__}: {exc}')
            target=state/(tag+'.json')
            obj=json.loads(target.read_text()) if target.exists() else {'test':tag,'attempts':[],'reviews':[]}
            obj.update(status='EXCEPTION_BLOCKED',exception=repr(exc))
            atomic_json(target,obj)
            if R.CURRENT_CONTAINER and not R.cleanup_named(R.CURRENT_CONTAINER):
                out('WARNING: blocked by orphan Podman container '+R.CURRENT_CONTAINER)
            return obj
    try:
        R.gateway_start(state)
        a=run_one('TEST1-D05','normal')
        # Second test must run independently even if first test passed or failed.
        b=run_one('TEST2-ESCALATION','forced')
    finally:
        R.gateway_stop()
        if R.CURRENT_CONTAINER and not R.cleanup_named(R.CURRENT_CONTAINER):
            out('WARNING: orphan container '+R.CURRENT_CONTAINER)
    render_summary(state,[a,b])
    out('RESULTS='+str(state/'RESULTS.md'))
    out('TEST1='+str(state/'TEST1-D05.json'))
    out('TEST2='+str(state/'TEST2-ESCALATION.json'))
    out('FINAL='+a['status']+' / '+b['status'])
    return 0 if (a['status'] in ('PASS_LOCAL','PASS_CODEX_AND_CONTINUATION_READY')
                 and b['status']=='PASS_CODEX_AND_CONTINUATION_READY') else 2


if __name__=='__main__':
    try: sys.exit(main())
    except KeyboardInterrupt:
        print('INTERRUPTED (no auto-resume)',file=sys.stderr)
        R.gateway_stop()
        if R.CURRENT_CONTAINER: R.cleanup_named(R.CURRENT_CONTAINER)
        sys.exit(130)
    except Exception as exc:
        R.gateway_stop()
        if R.CURRENT_CONTAINER: R.cleanup_named(R.CURRENT_CONTAINER)
        print('BLOCKED:',str(exc),file=sys.stderr)
        sys.exit(3)
