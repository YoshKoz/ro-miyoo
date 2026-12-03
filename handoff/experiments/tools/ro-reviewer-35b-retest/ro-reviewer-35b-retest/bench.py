#!/usr/bin/env python3
"""Read-only blind review calibration. Runs against local Ollama; never writes Git/GitHub."""
from __future__ import annotations
import argparse, datetime, difflib, hashlib, json, os, re, subprocess, sys, time, urllib.request
from pathlib import Path
from tasks import TASKS

COMMIT = '5ef21efac7679952c05834e5ed1ca60d00135220'
STATE_NAME = '20261128-202817-114278'
T = {x['id']: x for x in TASKS}


def run(cmd, timeout=15):
    p=subprocess.run(cmd,capture_output=True,text=True,timeout=timeout)
    if p.returncode: raise RuntimeError(f'{cmd[0]} failed: {p.stderr.strip()[:400]}')
    return p.stdout


def source(repo):
    if run(['git','-C',str(repo),'rev-parse','HEAD']).strip()!=COMMIT:
        raise RuntimeError('Source HEAD mismatch; stop, do not switch branches or change repo')
    return run(['git','-C',str(repo),'show',COMMIT+':tools/startup_gate.py'],20)


def diff(a,b):
    return ''.join(difflib.unified_diff(a.splitlines(keepends=True),b.splitlines(keepends=True), fromfile='a/tools/startup_gate.py',tofile='b/tools/startup_gate.py'))


def load_examples(state, before):
    calibration=json.loads((state/'calibration-results.json').read_text())
    assert calibration['status']=='COMPLETE'
    truth={(e['case']):e['truth'] for e in calibration['entries']}
    specs=[
       ('GOOD','D01',state/'attempts/r01-D01-swift/work/tools/startup_gate.py','r01-D01-swift'),
       ('BAD','D01',state/'calibration/D01-B/work/tools/startup_gate.py',None),
       ('GOOD','D02',state/'attempts/r01-D02-swift/work/tools/startup_gate.py','r01-D02-swift'),
       ('BAD','D02',state/'calibration/D02-B/work/tools/startup_gate.py',None),
    ]
    for case,expected in [('D01-A','GOOD'),('D01-B','BAD'),('D02-A','GOOD'),('D02-B','BAD')]:
        if truth.get(case)!=expected: raise RuntimeError('Calibration truth is missing or changed: '+case)
    # One representative D05 failure preserves diagnosis coverage within 25 minutes.
    ident='r02-D05-swift'
    specs.append(('BAD','D05',state/'attempts'/ident/'work/tools/startup_gate.py',ident))
    samples=[]
    for idx,(label,task,p,trial) in enumerate(specs,1):
        if not p.is_file(): raise RuntimeError('Missing source file '+str(p))
        new=p.read_text()
        d=diff(before,new)
        if not d: raise RuntimeError('Empty diff for '+str(p))
        if trial:
            record=json.loads((state/'attempts'/trial/'result.json').read_text())
            required='PASS_REVIEWED' if label=='GOOD' else 'VERIFY_FAIL'
            if record.get('status')!=required:
                raise RuntimeError(f'{trial}: expected {required} status, got {record.get("status")}')
            if label=='GOOD' and record.get('verifier_exit')!=0:
                raise RuntimeError(f'{trial}: no verified green gate')
        samples.append({'id':f'S{idx:02d}','truth':label,'task':task,'diff':d,
                        'source':str(p),'sha256':hashlib.sha256(new.encode()).hexdigest()})
    return samples


def models():
    out=run(['ollama','list'],20)
    names=[line.split()[0] for line in out.splitlines()[1:] if line.strip()]
    def one(pattern):
        matches=[name for name in names if pattern in name.lower()]
        if len(matches)!=1: raise RuntimeError(f'Expected exactly one installed {pattern}; got {matches}. Use --show-models and inspect.')
        return matches[0]
    if 'gemma4:e4b' not in names: raise RuntimeError('Gemma 4 e4b not installed')
    return [('Gemma 4 e4b','gemma4:e4b'),
            ('Ornith 35B i-mini',one('ornith-1.5-35b')),
            ('Ornith 9B Q8_0',one('ornith-1.5-9b'))]


def make_prompt(sample,before):
    task=T[sample['task']]
    return ("You are an independent reviewer. You cannot see test results or previous reviewer opinions. "
      "Review the concrete change against the requirements AND look for regressions in unrelated safety checks. "
      "A patch may look convincing but still introduce a subtle defect. Do not rubber-stamp. "
      "Do not invent line numbers. Source file names are legitimate code paths. "
      "Use exactly these headings and nothing else:\n"
      "VERDICT: PASS or FAIL (or UNCERTAIN if insufficient evidence)\n"
      "DEFECTS: up to three concrete findings with file and relevant function or line\n"
      "DIAGNOSIS_FOR_SWIFT: one actionable correction if FAIL, otherwise NONE\n\n"
      "REQUESTED BEHAVIOR:\n"+task['spec']+"\n\n"
      "CURRENT ORIGINAL SOURCE FILE tools/startup_gate.py:\n```python\n"+before+"\n```\n\n"
      "PROPOSED PATCH:\n```diff\n"+sample['diff']+"\n```\n")


def review_worker(args):
    payload={'model':args.model,'stream':False,'think':False,'keep_alive':'2m',
       'options':{'temperature':0,'num_ctx':8192,'num_predict':650},
       'messages':[{'role':'system','content':'You review source code for safety and correctness. Respond in exactly the requested format. No tool use.'},
                   {'role':'user','content':Path(args.prompt).read_text()}]}
    req=urllib.request.Request('http://127.0.0.1:11434/api/chat',data=json.dumps(payload).encode(),headers={'Content-Type':'application/json'})
    with urllib.request.urlopen(req,timeout=args.call_timeout) as resp:
        raw=resp.read(1_500_001)
    if len(raw)>1_500_000: raise RuntimeError('Too large response')
    obj=json.loads(raw); msg=obj.get('message',{})
    print(json.dumps({'text':msg.get('content',''), 'thinking':bool(msg.get('thinking')),
                      'eval_count':obj.get('eval_count'),'eval_duration':obj.get('eval_duration'),
                      'load_duration':obj.get('load_duration')}))


def parse(text):
    m=re.search(r'(?im)^\s*VERDICT\s*:\s*(PASS|FAIL|UNCERTAIN)\b',text)
    return m.group(1).upper() if m else 'UNPARSEABLE'


def review_once(model,prompt_file,timeout_sec):
    cmd=[sys.executable,str(Path(__file__).resolve()),'--worker','--model',model,
         '--prompt',str(prompt_file),'--call-timeout',str(max(10,timeout_sec-5))]
    t0=time.monotonic()
    p=subprocess.Popen(cmd,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    offloads=[]; snapshots=[]
    try:
        while p.poll() is None:
            if time.monotonic()-t0>=timeout_sec:
                p.kill();p.communicate(timeout=5)
                return {'verdict':'TIMEOUT','duration':round(time.monotonic()-t0,1),'gpu_snapshots':snapshots,'offloads':offloads}
            try:
                ps=subprocess.run(['ollama','ps'],capture_output=True,text=True,timeout=4).stdout
                for line in ps.splitlines()[1:]:
                    if model in line:
                        if len(snapshots)<3 and line not in snapshots: snapshots.append(line.strip())
                        mm=re.search(r'(\d+)%\s+GPU',line)
                        if mm:offloads.append(int(mm.group(1)))
            except Exception: pass
            time.sleep(2)
        out,err=p.communicate(timeout=5)
        if p.returncode: return {'verdict':'ERROR','error':err[-500:], 'duration':round(time.monotonic()-t0,1), 'gpu_snapshots':snapshots,'offloads':offloads}
        parsed=json.loads(out)
        return {'verdict':parse(parsed['text']), 'response':parsed['text'], 'duration':round(time.monotonic()-t0,1),
                'gpu_snapshots':snapshots,'offloads':offloads, 'eval_count':parsed['eval_count']}
    finally:
        if p.poll() is None:p.kill();p.communicate()


def write_report(root, examples, records, model_list, status):
    (root/'results.json').write_text(json.dumps({'status':status,'source_commit':COMMIT,'models':model_list,
        'cases':[{'id':e['id'],'truth':e['truth'],'task':e['task'],'sha256':e['sha256']} for e in examples],
        'reviews':records},indent=2,ensure_ascii=False))
    lines=['# RO-Miyoo — geblindeerde reviewerbenchmark','','Status: **'+status+'**. Geen code of GitHub gewijzigd.',
           '', 'Getest: 2 goede reparaties, 2 onafhankelijk bewezen slechte mutaties, 1 mislukte D05-patch.',
           'D05 is een enkele representatieve mislukte poging, geen bewijs voor alle varianten.',
           'Alle beoordelingen zijn blind; oorsprong/uitkomsten zitten niet in de modelprompt.','',
           '| Reviewer | Goede patches PASS | Foutieve patches FAIL | Foutieve patches PASS | Overig | Mediane responstijd |',
           '|---|---:|---:|---:|---:|---:|']
    for label,model in model_list:
        relevant=[r for r in records if r['model']==label]; known={e['id']:e['truth'] for e in examples}
        gp=sum(known[r['case']]=='GOOD' and r['verdict']=='PASS' for r in relevant)
        bf=sum(known[r['case']]=='BAD' and r['verdict']=='FAIL' for r in relevant)
        fp=sum(known[r['case']]=='BAD' and r['verdict']=='PASS' for r in relevant)
        oth=sum(r['verdict'] in ('UNCERTAIN','UNPARSEABLE','ERROR','TIMEOUT') or (known[r['case']]=='GOOD' and r['verdict']=='FAIL') for r in relevant)
        times=sorted(r['duration'] for r in relevant)
        med=times[len(times)//2] if times else 0
        lines.append(f'| {label} | {gp}/2 | {bf}/3 | {fp} | {oth} | {med:.1f}s |')
    lines+=['','## Alle beoordelingen','','| Model | Casus | Waarheid | Verdict | Tijd | GPU-offload |','|---|---|---|---|---:|---|']
    for r in records:
        e=next(x for x in examples if x['id']==r['case'])
        off=','.join(str(z)+'%' for z in sorted(set(r['offloads']))) if r['offloads'] else 'onbekend'
        lines.append(f'| {r["model"]} | {r["case"]} | {e["truth"]} | {r["verdict"]} | {r["duration"]:.1f}s | {off} |')
    lines+=['','## Interpretatie','','- Een model dat alles FAIL noemt, wordt bestraft door de twee goede controles.',
            '- Een foutief PASS is ernstiger dan een voorzichtige UNCERTAIN.',
            '- GPU-percentages zijn momentopnames, niet altijd beschikbaar. Geen bewijs voor 100% zonder meting.',
            '- Score B (Swift-herstelproef) wordt pas na inhoudelijke selectie van diagnoses uitgevoerd.',
            '- Deze benchmark wijzigt geen repository, maakt geen worktrees en heeft geen Codex-integratie.','']
    (root/'RESULTS.md').write_text('\n'.join(lines))


def main():
    a=argparse.ArgumentParser()
    a.add_argument('--worker',action='store_true'); a.add_argument('--model');a.add_argument('--prompt');a.add_argument('--call-timeout',type=int,default=125)
    a.add_argument('--state',type=Path,default=Path.home()/'ro-miyoo-crossbench'/STATE_NAME)
    a.add_argument('--repo',type=Path,default=Path.home()/'projects/ro-miyoo-roadmap')
    a.add_argument('--out',type=Path);a.add_argument('--show-models',action='store_true');a.add_argument('--only-35b',action='store_true')
    a.add_argument('--dry-run',action='store_true');a.add_argument('--per-case-seconds',type=int,default=75)
    a.add_argument('--max-minutes',type=int,default=23)
    args=a.parse_args()
    if args.worker: review_worker(args);return
    model_list=models()
    if args.only_35b: model_list=[x for x in model_list if x[0]=='Ornith 35B i-mini']
    if args.show_models:
        for label,model in model_list:print(label+' => '+model)
        return
    before=source(args.repo.expanduser().resolve());state=args.state.expanduser().resolve()
    examples=load_examples(state,before)
    if len(examples)!=5 or sum(e['truth']=='GOOD' for e in examples)!=2 or sum(e['truth']=='BAD' for e in examples)!=3: raise RuntimeError('Expected exactly 2 good + 3 bad samples')
    print('PRECHECK PASS: commit, verified-good patches, verifier-proven bad patches, 5 blind cases; source read-only',flush=True)
    if args.dry_run:
        for label,model in model_list:print(label,model)
        print('DRY_RUN: no models invoked or files changed');return
    root=args.out or (Path.home()/'ro-reviewer-calibration'/datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    root=root.expanduser();root.mkdir(parents=True,exist_ok=False)
    (root/'prompts').mkdir();(root/'responses').mkdir()
    rec=[]; start=time.monotonic(); deadline=start+args.max_minutes*60
    status='COMPLETE'
    try:
        for label,model in model_list:
            for e in examples:
                remaining=deadline-time.monotonic()
                if remaining<15: status='TIME_BUDGET';break
                prompt_file=root/'prompts'/e['id']
                if not prompt_file.exists():prompt_file.write_text(make_prompt(e,before))
                result=review_once(model,prompt_file,min(args.per_case_seconds,int(remaining)))
                r={'model':label,'case':e['id'],**result}
                rec.append(r)
                (root/'responses'/(label.replace(' ','_')+'_'+e['id']+'.json')).write_text(json.dumps(r,indent=2))
                print(f'{label} {e["id"]}: {r["verdict"]} ({r["duration"]}s), GPU={r["offloads"][-1:] or "unobserved"}',flush=True)
                write_report(root,examples,rec,model_list,'IN_PROGRESS')
            if status!='COMPLETE':break
            subprocess.run(['ollama','stop',model],capture_output=True,text=True,timeout=15)
    finally:
        if status=='COMPLETE' and len(rec)!=len(model_list)*len(examples): status='INCOMPLETE'
        if status=='COMPLETE' and any(r['verdict'] in ('TIMEOUT','ERROR','UNPARSEABLE') for r in rec): status='COMPLETE_WITH_ERRORS'
        write_report(root,examples,rec,model_list,status)
        print('REPORT='+str(root/'RESULTS.md'));print('DATA='+str(root/'results.json'));print('STATUS='+status)

if __name__=='__main__':
    try:main()
    except Exception as e:
        print('FATAL: '+str(e),file=sys.stderr);sys.exit(1)
