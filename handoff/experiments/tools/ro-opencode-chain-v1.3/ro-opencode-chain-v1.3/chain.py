#!/usr/bin/env python3
"""Isolated, resumable OpenCode micro-test pilot. No host execution of repository code."""
from __future__ import annotations
import argparse, ast, datetime as dt, hashlib, json, os, re, shutil, signal, stat, subprocess, sys, tempfile, time, fcntl
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent
HOME = Path.home()
SOURCE = HOME / 'ro-ai-work'
ROOT = HOME / 'ro-opencode-chain-state-v13'  # preserve v1/v1.1 state and archives
DOWNLOADS = Path('/mnt/c/Users/g14/Downloads')
MODEL = 'qwen3.5:9b'
AGENT_IMAGE = 'localhost/ro-g14-opencode:chain1'
VER_IMAGE = 'localhost/ro-g14-verifier:step1'
MAX_SECONDS = 4 * 3600
PER_TASK_SECONDS = 180
MAX_OUTPUT = 512 * 1024
IGNORE_PARTS={'.git','.opencode','.github','.venv','venv','node_modules','__pycache__','.pytest_cache',
              '.mypy_cache','.tox','.ssh','.aws','.config','assets','build','dist','artifacts','.aider.tags.cache.v4'}
EXCLUDED_NAMES={'opencode.json','opencode.jsonc','.env','credentials.json','.npmrc','.pypirc','id_rsa','id_ed25519'}
ALLOW_SUFFIX={'.c','.h','.py','.sh','.md','.json','.jsonc','.yml','.yaml','.txt','.toml','.cfg','.ini','.xml','.rinfo'}
ALLOW_BARE={'Makefile','CMakeLists.txt','LICENSE','.gitignore'}

def now(): return dt.datetime.now(dt.timezone.utc).isoformat()
def atomic_json(path, obj):
    path.parent.mkdir(parents=True,exist_ok=True)
    temp=path.with_name(path.name+'.tmp')
    temp.write_text(json.dumps(obj,indent=2,ensure_ascii=False)+'\n')
    os.replace(temp,path)
def sha(path):
    h=hashlib.sha256()
    with open(path,'rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''): h.update(chunk)
    return h.hexdigest()
def snapshot(src,dst):
    if dst.exists(): raise RuntimeError(f'refusing to overwrite {dst}')
    dst.mkdir(parents=True)
    count=0; total=0
    for folder, dirs, files in os.walk(src,followlinks=False):
        base=Path(folder)
        dirs[:]=sorted(d for d in dirs if d not in IGNORE_PARTS and not (base/d).is_symlink())
        for name in sorted(files):
            fp=base/name; rel=fp.relative_to(src)
            if any(p in IGNORE_PARTS for p in rel.parts) or name in EXCLUDED_NAMES or name.startswith('.env'):continue
            if name not in ALLOW_BARE and fp.suffix not in ALLOW_SUFFIX:continue
            mode=fp.lstat().st_mode
            if not stat.S_ISREG(mode):
                raise RuntimeError(f'non-regular source file (refused): {rel}')
            size=fp.stat().st_size
            if size > 2_000_000: continue
            total+=size;count+=1
            if total>90_000_000 or count>6000: raise RuntimeError('source snapshot size/file cap reached')
            out=dst/rel;out.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(fp,out)
    if not (dst/'tools/test_mapcheck.py').is_file() or not (dst/'tools/test_region_gate.py').is_file():
        raise RuntimeError('expected test files missing in snapshot; source layout differs')
    return count,total

def tree_hashes(root):
    result={}
    for folder,dirs,files in os.walk(root,followlinks=False):
        base=Path(folder)
        for d in dirs:
            if (base/d).is_symlink(): raise RuntimeError(f'symlink dir forbidden: {base/d}')
        for name in files:
            fp=base/name
            if not stat.S_ISREG(fp.lstat().st_mode): raise RuntimeError(f'non-regular file forbidden: {fp}')
            rel=fp.relative_to(root).as_posix()
            if rel.startswith('.git/') or rel=='.git': raise RuntimeError('Git metadata forbidden')
            result[rel]=sha(fp)
    return result

def methods(src):
    tree=ast.parse(src)
    found={}
    for node in ast.walk(tree):
        if isinstance(node,(ast.FunctionDef,ast.AsyncFunctionDef)) and node.name.startswith('test_'):
            found[node.name]=ast.dump(node,include_attributes=False)
    return found,tree

def validate_change(prev,cand,task):
    old=tree_hashes(prev); new=tree_hashes(cand)
    changed={k for k in old.keys()|new.keys() if old.get(k)!=new.get(k)}
    if changed!={task['path']}: raise RuntimeError('changed files not exact allowed target: '+repr(sorted(changed)))
    pre=prev/task['path']; post=cand/task['path']
    oldmethods,_=methods(pre.read_text()); newmethods,tree=methods(post.read_text())
    if task['test'] in oldmethods: raise RuntimeError('test already existed; no need to run task')
    added=set(newmethods)-set(oldmethods)
    if added!={task['test']}:raise RuntimeError('expected exactly one new test: '+repr(sorted(added)))
    for key,value in oldmethods.items():
        if newmethods.get(key)!=value: raise RuntimeError('an existing test was modified: '+key)
    node=next(n for n in ast.walk(tree) if isinstance(n,(ast.FunctionDef,ast.AsyncFunctionDef)) and n.name==task['test'])
    asserts=[n for n in ast.walk(node) if isinstance(n,ast.Assert) or
             (isinstance(n,ast.Call) and isinstance(n.func,ast.Attribute) and n.func.attr.startswith('assert'))]
    if not asserts: raise RuntimeError('new test contains no assertions')
    if any(isinstance(n,ast.Name) and n.id in {'exec','eval'} for n in ast.walk(node)):
        raise RuntimeError('unsafe dynamic evaluation in new test')
    if task.get('id')=='T03':
        # Behavioral gate: rejection if missing-spawns does not actually assert the KeyError.
        valid_with=False
        for w in ast.walk(node):
            if not isinstance(w, (ast.With, ast.AsyncWith)): continue
            for it in w.items:
                ex=it.context_expr
                if not (isinstance(ex,ast.Call) and isinstance(ex.func,ast.Attribute) and
                        ex.func.attr=='assertRaises' and ex.args and
                        isinstance(ex.args[0],ast.Name) and ex.args[0].id=='KeyError'):
                    continue
                if any(isinstance(c,ast.Call) and isinstance(c.func,ast.Attribute) and
                       c.func.attr=='check_conv' for stmt in w.body for c in ast.walk(stmt)):
                    valid_with=True
        if not valid_with:
            raise RuntimeError('T03 contract: mapcheck.check_conv must be inside assertRaises(KeyError)')
        if not any(isinstance(c,ast.Call) and isinstance(c.func,ast.Attribute) and
                   c.func.attr=='assertEqual' and any(isinstance(a,ast.Constant) and
                   a.value=='spawns' for a in c.args) for c in ast.walk(node)):
            raise RuntimeError('T03 contract: assertEqual must check missing key spawns')
    return sha(post)

def run_bounded(cmd, out, *, seconds, maxbytes=MAX_OUTPUT, cwd=None, env=None, stop_container=None):
    start=time.monotonic()
    proc=None
    reason=None
    def stop_child():
        if proc is None or proc.poll() is not None: return
        if stop_container:
            try: subprocess.run(['podman','stop','--time','2',stop_container],capture_output=True,timeout=12)
            except subprocess.TimeoutExpired: pass
        try: os.killpg(proc.pid,signal.SIGTERM)
        except ProcessLookupError: pass
        try:proc.wait(timeout=4)
        except subprocess.TimeoutExpired:
            try: os.killpg(proc.pid,signal.SIGKILL)
            except ProcessLookupError: pass
            try:proc.wait(timeout=3)
            except subprocess.TimeoutExpired:pass
    with open(out,'wb') as stream:
        proc=subprocess.Popen(cmd,cwd=cwd,env=env,stdout=stream,stderr=subprocess.STDOUT,start_new_session=True)
        try:
            while proc.poll() is None:
                elapsed=time.monotonic()-start
                if elapsed>seconds: reason='TIMEOUT'
                elif out.stat().st_size>maxbytes:reason='OUTPUT_LIMIT'
                if reason:
                    stop_child()
                    break
                time.sleep(.25)
        finally:
            # Also clean up on user Ctrl+C or external SIGTERM.
            stop_child()
    return (proc.poll() if reason is None else 124),reason,round(time.monotonic()-start,2)

def cleanup_container(name):
    try: subprocess.run(['podman','rm','-f','--time','2',name],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=15)
    except subprocess.TimeoutExpired: raise InfrastructureError('podman cleanup timed out: '+name)

def base_podman(name, image, ram, work, extra=()):
    return ['podman','run','--name',name,'--network=none','--userns=keep-id',
            '--user',f'{os.getuid()}:{os.getgid()}','--cap-drop=ALL','--security-opt=no-new-privileges',
            '--read-only',f'--memory={ram}','--pids-limit=128',
            '--tmpfs','/tmp:rw,nosuid,nodev,size=512m','--env','HOME=/tmp',
            '--env','XDG_CACHE_HOME=/tmp/.cache','--env','XDG_CONFIG_HOME=/tmp/.config',
            '--env','XDG_DATA_HOME=/tmp/.local/share','--env','XDG_STATE_HOME=/tmp/.local/state',
            '--volume',f'{work}:/work:rw','--workdir','/work',*extra,image]

def verify(work,task, attempt, log):
    candidate=attempt/'verify';snapshot(work,candidate)
    paths=[task['path']]
    # baseline check: both Python and -O, and verify test discovery count in output
    cmds=[['python3',task['path']],['python3','-O',task['path']]]
    for i,cmd in enumerate(cmds,1):
        name=f'chain-verify-{os.getpid()}-{i}'
        c=base_podman(name,VER_IMAGE,'4g',candidate,[
            '--env','PYTHONDONTWRITEBYTECODE=1','--entrypoint','/bin/bash'])
        # Controller-generated shell, never AI-generated; fail closed if cgroup absent.
        check=(
            'm=$(cat /sys/fs/cgroup/memory.max 2>/dev/null || echo max); '
            'case "$m" in *[!0-9]*|"") echo CGROUP_MEMORY_UNENFORCED; exit 91;; esac; '
            '[ "$m" -le 4294967296 ] || { echo CGROUP_MEMORY_UNENFORCED; exit 91; }; '
            'exec python3 '+ ('-O ' if i==2 else '') + task['path']
        )
        output=attempt/f'verify-{i}.log'
        try:
            rc,why,elapsed=run_bounded(c+['-c',check],output,seconds=60, maxbytes=256*1024,stop_container=name)
        finally:cleanup_container(name)
        content=output.read_text(errors='replace') if output.exists() else ''
        log(f'  VERIFIER {i} exit={rc} time={elapsed}s reason={why or "normal"}')
        if rc==91 or 'CGROUP_MEMORY_UNENFORCED' in content:
            raise InfrastructureError('verifier memory cgroup not enforced')
        if rc!=0:
            if 'AddressSanitizer:DEADLYSIGNAL' in content: raise InfrastructureError('ASAN_RUNTIME_CRASH')
            raise TaskError('VERIFIER_FAILED: '+content[-1600:])
        if not re.search(r'Ran\s+\d+\s+tests?',content) or not re.search(r'\bOK\b',content):
            raise TaskError('VERIFIER_NO_DISCOVERED_TESTS: '+content[-700:])
    return True

class TaskError(Exception):pass
class InfrastructureError(Exception):pass

def config_for(task,where):
    config={
      '$schema':'https://opencode.ai/config.json',
      'model':'ollama/'+MODEL,
      'provider':{'ollama':{'npm':'@ai-sdk/openai-compatible','name':'Local Ollama',
        'options':{'baseURL':'http://127.0.0.1:11434/v1'},
        'models':{MODEL:{'name':'Qwen3.5 9B','limit':{'context':32768,'output':4096}}}}},
      'permissions':[{'action':'*','resource':'*','effect':'deny'},
         {'action':'read','resource':'*','effect':'allow'},
         {'action':'glob','resource':'*','effect':'allow'},
         {'action':'grep','resource':'*','effect':'allow'},
         {'action':'edit','resource':'*','effect':'allow'},
         {'action':'external_directory','resource':'*','effect':'deny'},
         {'action':'shell','resource':'*','effect':'deny'},
         {'action':'webfetch','resource':'*','effect':'deny'},
         {'action':'websearch','resource':'*','effect':'deny'},
         {'action':'subagent','resource':'*','effect':'deny'}],
      'mcp':{},'plugin':[]
    }
    where.write_text(json.dumps(config,indent=2))

def preflight(log):
    for cmd in ['podman','python3','curl']:
        if not shutil.which(cmd): raise InfrastructureError(f'missing host command: {cmd}')
    images=subprocess.run(['podman','images','--format','{{.Repository}}:{{.Tag}}'],capture_output=True,text=True,timeout=20)
    if images.returncode!=0: raise InfrastructureError('Podman unavailable')
    for image in (AGENT_IMAGE,VER_IMAGE):
        r=subprocess.run(['podman','image','exists',image],timeout=20)
        if r.returncode!=0:raise InfrastructureError('missing image: '+image+'; run setup.sh')
    # Local-only Ollama API with fail-closed model check.
    import urllib.request
    try:
        with urllib.request.urlopen('http://127.0.0.1:11434/api/tags',timeout=5) as res:
            models=json.load(res)['models']
    except Exception as exc:raise InfrastructureError('local Ollama unavailable: '+str(exc))
    if not any(x.get('name')==MODEL for x in models):
        raise InfrastructureError('model not installed locally; install deliberately with: ollama pull '+MODEL)
    log('Preflight: Podman images and local model present; no external model provider')

def main():
    parser=argparse.ArgumentParser(description='OpenCode micro-task chain; pilot default')
    parser.add_argument('--full',action='store_true',help='up to 20 tasks; default 3-task pilot')
    parser.add_argument('--resume',action='store_true',help='resume same queue without overwriting checkpoints')
    parser.add_argument('--status',action='store_true')
    parser.add_argument('--selftest',action='store_true')
    parser.add_argument('--one',default='T01',help='single task id; default T01; --full overrides')
    args=parser.parse_args()
    if not (args.status or args.selftest):
        def handle_term(_signum, _frame): raise InfrastructureError('controller received SIGTERM')
        signal.signal(signal.SIGTERM, handle_term)
    if args.selftest:return selftest()
    if args.status:
        statefile=ROOT/'state.json'
        if statefile.exists():print(statefile.read_text())
        else:print('Not initialized')
        return 0
    tasks=json.loads((PACKAGE/'tasks.json').read_text())
    if len(tasks)!=20:raise SystemExit('invalid task manifest')
    count=20 if args.full else 1
    if args.full:
        sf=ROOT/'state.json'
        if not (args.resume and sf.is_file() and json.loads(sf.read_text()).get('tasks',{}).get('T01',{}).get('status')=='PASS'):
            raise SystemExit('BLOCKED: --full requires --resume and an independently verified T01 PASS')
    if not args.full and args.one not in {t['id'] for t in tasks}: raise SystemExit('unknown task id')
    ROOT.mkdir(mode=0o700,parents=True,exist_ok=True)
    # OS-managed exclusive flock: released on SIGKILL/crash; no stale PID locks.
    lock=ROOT/'controller.lock'
    lock_fd=os.open(lock, os.O_CREAT|os.O_RDWR, 0o600)
    try:
        fcntl.flock(lock_fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        os.close(lock_fd)
        raise SystemExit('BLOCKED: another controller holds the flock')
    os.ftruncate(lock_fd,0)
    os.write(lock_fd, str(os.getpid()).encode())
    logdir=DOWNLOADS if DOWNLOADS.is_dir() else ROOT
    logpath=ROOT/'chain.log'
    def log(msg):
        line=dt.datetime.now().strftime('%H:%M:%S')+' '+msg
        print(line,flush=True)
        with logpath.open('a') as fp:fp.write(line+'\n')
    started=time.monotonic()
    gateway=None
    socketdir=None
    try:
        statefile=ROOT/'state.json'
        if args.resume:
            if not statefile.is_file():raise InfrastructureError('nothing to resume')
            state=json.loads(statefile.read_text())
            if state['source']!=str(SOURCE):raise InfrastructureError('source changed')
            if state.get('halted'):raise InfrastructureError('state halted on infrastructure failure; no automatic retry')
            for k,v in state['tasks'].items():
                if v['status']=='RUNNING':
                    v['status']='INTERRUPTED';v['reason']='interrupted session; candidate quarantined'
                    state['tasks'][k]=v
            atomic_json(statefile,state)
        else:
            if statefile.exists():raise InfrastructureError('state already exists; use --resume or preserve/remove state manually')
            if not SOURCE.is_dir():raise InfrastructureError(f'source not found: {SOURCE}')
            countfiles,total=snapshot(SOURCE,ROOT/'checkpoints'/'base')
            state={'source':str(SOURCE),'created':now(),'spent_seconds':0.0,
                   'current':'base','halted':False,'files':countfiles,'bytes':total,
                   'tasks':{t['id']:{'status':'PENDING'} for t in tasks}}
            atomic_json(statefile,state)
        log('PRECHECK start: verifying images, Ollama model and permissions')
        preflight(log)
        log('PRECHECK done; starting isolated gateway')
        socketdir=Path(tempfile.mkdtemp(prefix='ro-chain-uds-',dir=str(ROOT)))
        sock=socketdir/'ollama.sock'
        gateway=subprocess.Popen([sys.executable,str(PACKAGE/'gateway.py'),'--socket',str(sock),'--model',MODEL],
              stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(30):
            if sock.is_socket():break
            if gateway.poll() is not None:break
            time.sleep(.1)
        if not sock.is_socket():raise InfrastructureError('gateway failed to start')
        import urllib.request
        # Query via local UNIX socket without exposing Ollama TCP to containers.
        log('Gateway UDS started (model/path allowlist)')
        attemptdir=ROOT/'attempts';attemptdir.mkdir(exist_ok=True)
        for task in tasks:
            tid=task['id'];status=state['tasks'][tid]['status']
            if not args.full and tid != args.one: continue
            if status in ('PASS','SKIP','FAIL','INTERRUPTED'):
                log(f'{tid}: earlier status {status}, skipping on resume');continue
            if state['spent_seconds']+time.monotonic()-started>MAX_SECONDS:
                log('4-hour total budget reached');break
            parent=ROOT/'checkpoints'/state['current']
            if not parent.is_dir():raise InfrastructureError('missing checkpoint: '+state['current'])
            before=tree_hashes(parent)
            if task['test'] in methods((parent/task['path']).read_text())[0]:
                state['tasks'][tid]={'status':'SKIP','reason':'test name already exists','finished':now()}
                atomic_json(statefile,state)
                log(f'{tid} SKIP already exists');continue
            attempt=attemptdir/tid
            if attempt.exists():raise InfrastructureError('old candidate exists (quarantine): '+str(attempt))
            attempt.mkdir()
            working=attempt/'work'
            snapshot(parent,working)
            config=attempt/'opencode.json';config_for(task,config)
            state['tasks'][tid]={'status':'RUNNING','started':now()};atomic_json(statefile,state)
            log(f'{tid} START | {task["path"]} | {task["test"]}')
            log(f'{tid} CANDIDATE={working} AGENT_LOG={attempt / "agent.log"}')
            prompt=(
                'You are adding ONE tiny unittest to an existing Python test file. '\
                'Edit exactly '+task['path']+'; add ONLY the method '+task['test']+'. '\
                'Do not touch or delete existing tests, imports may be added if necessary. '\
                'Never write binary literals, raw byte dumps, long escaped byte sequences, or external files. '\
                'Do not run commands, do not access internet or Git. '\
                'Use the actual existing fixtures/API; if impossible, explain and leave files unchanged. '\
                'Your task: '+task['goal']+'\n'
                'Finish without editing any additional file.'
            )
            cmd=base_podman(f'chain-agent-{os.getpid()}',AGENT_IMAGE,'8g',working,[
                '--volume',f'{config}:/config/opencode.json:ro',
                '--volume',f'{socketdir}:/run/llm:ro',
                '--env','OPENCODE_CONFIG=/config/opencode.json',
                '--env','OPENCODE_DISABLE_PROJECT_CONFIG=1',
                '--env','NO_COLOR=1',
                '--env','CI=1'])
            cmd+=['-c',
               'set -eu; m=$(cat /sys/fs/cgroup/memory.max 2>/dev/null || echo max); '
               'case "$m" in *[!0-9]*|"") echo CGROUP_MEMORY_UNENFORCED; exit 91;; esac; '
               '[ "$m" -le 8589934592 ] || { echo CGROUP_MEMORY_UNENFORCED; exit 91; }; '
               'socat TCP-LISTEN:11434,bind=127.0.0.1,reuseaddr,fork UNIX-CONNECT:/run/llm/ollama.sock & '
               'relay=$!; trap "kill $relay 2>/dev/null || true" EXIT; '
               'exec opencode run --standalone --archived --format json --agent build --model ollama/'+MODEL+' "$1"',
               'opencode-chain',prompt]
            out=attempt/'agent.log'
            t0=time.monotonic()
            try:
                rc,why,elapsed=run_bounded(cmd,out,seconds=PER_TASK_SECONDS,maxbytes=MAX_OUTPUT,
                                           stop_container=f'chain-agent-{os.getpid()}')
            finally:cleanup_container(f'chain-agent-{os.getpid()}')
            log(f'{tid} MODEL exit={rc} time={elapsed}s reason={why or "normal"}')
            try:
                if out.is_file() and 'CGROUP_MEMORY_UNENFORCED' in out.read_text(errors='replace'):
                    raise InfrastructureError('agent memory cgroup not enforced')
                if rc!=0:raise TaskError('OpenCode exit nonzero: '+str(rc)+' '+str(why))
                # An exit 0 does not imply a tool edit happened. Keep source unmodified,
                # and report an informative snippet from the structured event log.
                parent_hashes=tree_hashes(parent); working_hashes=tree_hashes(working)
                changed=sorted(k for k in parent_hashes.keys() | working_hashes.keys()
                               if parent_hashes.get(k) != working_hashes.get(k))
                if not changed:
                    excerpt = out.read_text(errors='replace')[-2000:] if out.exists() else '(no output)'
                    event_types={}; tool_names={}; errors=[]
                    for line in (out.read_text(errors='replace').splitlines() if out.exists() else []):
                        try: event=json.loads(line)
                        except (json.JSONDecodeError,ValueError):continue
                        et=str(event.get('type','unknown'));event_types[et]=event_types.get(et,0)+1
                        part=event.get('part') or {}
                        tool=part.get('tool') or part.get('name')
                        if tool: tool_names[str(tool)]=tool_names.get(str(tool),0)+1
                        if et=='error' or part.get('state',{}).get('status')=='error':
                            errors.append(str(event)[:250])
                    (attempt/'diagnosis.json').write_text(json.dumps({'event_types':event_types,'tool_names':tool_names,
                          'errors':errors[-4:],'agent_log_tail':excerpt},indent=2))
                    log(f'{tid} NO_EDIT events={event_types} tools={tool_names}; diagnosis={attempt / "diagnosis.json"}')
                    raise TaskError('NO_EDIT: no changed files; inspect diagnosis.json and agent.log')
                validate_change(parent,working,task)
                log(f'{tid} EDIT validated; starting independent verifier')
                verify(working,task,attempt,log)
                # Verify candidate hasn't been changed by verification (verifier is a copied snapshot).
                validate_change(parent,working,task)
                cpname=tid+'-'+sha(working/task['path'])[:12]
                dest=ROOT/'checkpoints'/cpname
                if dest.exists():raise InfrastructureError('checkpoint collision')
                os.replace(working,dest)
                state['current']=cpname
                state['tasks'][tid]={'status':'PASS','seconds':round(time.monotonic()-t0,2),'checkpoint':cpname,'finished':now()}
                atomic_json(statefile,state)
                log(f'{tid} PASS checkpoint={cpname}')
            except TaskError as ex:
                state['tasks'][tid]={'status':'FAIL','reason':str(ex)[:800],'finished':now()}
                atomic_json(statefile,state)
                log(f'{tid} FAIL (isolated; continuing): {str(ex)[:300]}')
            except RuntimeError as ex:
                state['tasks'][tid]={'status':'FAIL','reason':str(ex)[:800],'finished':now()}
                atomic_json(statefile,state)
                log(f'{tid} FAIL validation (isolated; continuing): {str(ex)[:300]}')
            state['spent_seconds']+=round(time.monotonic()-t0,2)
            atomic_json(statefile,state)
            if state['spent_seconds']>=MAX_SECONDS:break
        log('DONE: '+json.dumps({k:v['status'] for k,v in state['tasks'].items()},sort_keys=True))
        log('No GitHub actions, no commits, original source unchanged. Review checkpoints before any transfer.')
    except (InfrastructureError,subprocess.TimeoutExpired,OSError) as exc:
        print('BLOCKED: '+str(exc),file=sys.stderr)
        if (ROOT/'state.json').exists():
            state=json.loads((ROOT/'state.json').read_text());state['halted']=True
            state['halt_reason']=str(exc);atomic_json(ROOT/'state.json',state)
        log('BLOCKED infrastructure: '+str(exc))
        return 10
    finally:
        if gateway is not None:
            gateway.terminate()
            try:gateway.wait(timeout=3)
            except subprocess.TimeoutExpired:gateway.kill()
        if socketdir is not None:shutil.rmtree(socketdir,ignore_errors=True)
        fcntl.flock(lock_fd, fcntl.LOCK_UN)
        os.close(lock_fd)  # lock file may remain, but it does not block future runs
        if (ROOT/'state.json').is_file():
            with open(logdir/('ro-opencode-chain-'+dt.datetime.now().strftime('%Y%m%d-%H%M%S')+'.log'),'w') as f:
                f.write(logpath.read_text(errors='replace')[-100000:])
                f.write('\n=== STATE ===\n'+(ROOT/'state.json').read_text())
            print('Windows logfile written to:',str(logdir),flush=True)
    return 0

def selftest():
    with tempfile.TemporaryDirectory() as t:
        root=Path(t); old=root/'a';new=root/'b';old.mkdir();new.mkdir()
        source='import unittest\nclass Test(unittest.TestCase):\n def test_old(self):\n  self.assertEqual(1,1)\n'
        (old/'tools').mkdir();(new/'tools').mkdir()
        (old/'tools/test_mapcheck.py').write_text(source)
        (new/'tools/test_mapcheck.py').write_text(source+' def test_new(self):\n  self.assertTrue(True)\n')
        validate_change(old,new,{'path':'tools/test_mapcheck.py','test':'test_new'})
        (new/'tools/evil.py').write_text('pass')
        try:validate_change(old,new,{'path':'tools/test_mapcheck.py','test':'test_new'})
        except RuntimeError:pass
        else:raise AssertionError('unauthorized file not rejected')
    print('SELFTEST PASS: scoped diff and AST protections')
    return 0

if __name__=='__main__':sys.exit(main())
