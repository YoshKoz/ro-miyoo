#!/usr/bin/env python3
"""#208: G14 Swift -> offline Podman -> Inkling, bounded to 3 meaningful attempts.

Tests were committed to a remote branch BEFORE the model sees the production
source file. This runner never commits, pushes, merges to main, or accesses a
physical Miyoo. Original worktree is not used as the model edit location.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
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
BRANCH = 'fix/w3-mapcheck-rinf-reachability-g14'
PORT = 8091
SOURCE = 'tools/mapcheck.py'
TEST = 'tools/test_mapcheck_reachability.py'
EXPECTED_TESTS = 10
SERVER = 'http://127.0.0.1:8091'
HERE = Path(__file__).resolve().parent


def note(message):
    print(message, flush=True)


def call(cmd, *, cwd=None, timeout=60, check=True):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    if check and p.returncode:
        raise RuntimeError(f"command failed {cmd[:4]}: {p.stderr[-1200:]}")
    return p


def git(repo, *args):
    return call(['git', '-C', str(repo), *args]).stdout.strip()


def record(run, label, content):
    (run / (label + '.log')).write_text(content, encoding='utf-8')
    note(f'{label.upper()}_LOG={run / (label + ".log")}')


def free_port():
    with socket.socket() as sock:
        sock.settimeout(1)
        return sock.connect_ex(('127.0.0.1', PORT)) != 0


def server_start(script, run, label, arg=None):
    if not free_port():
        raise RuntimeError('port 8091 already in use; do not kill another process')
    logfile = open(run / (label + '-server.log'), 'w', encoding='utf-8')
    command = ['bash', str(HERE / script)]
    if arg:
        command.append(str(arg))
    process = subprocess.Popen(command, stdout=logfile, stderr=subprocess.STDOUT,
                               start_new_session=True)
    alias = 'swift-opt' if label == 'swift' else 'inkling-test'
    try:
        for _ in range(120):
            if process.poll() is not None:
                raise RuntimeError(label + ' model server exited: ' +
                    (run / (label + '-server.log')).read_text(encoding='utf-8')[-1400:])
            try:
                ctx = health(alias)
                note(f'{label.upper()}_READY=PASS CTX={ctx}')
                return process, logfile
            except Exception:
                time.sleep(2)
        raise RuntimeError(label + ' model server did not become ready')
    except BaseException:
        stop_server(process, logfile)
        raise


def stop_server(process, logfile):
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=12)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=8)
    if logfile is not None and not logfile.closed:
        logfile.close()
    for _ in range(12):
        if free_port():
            break
        time.sleep(1)


def in_podman(run, work, label, script, *, maps=None, timeout=720):
    """All independent tests execute offline with read-only inputs."""
    mounts = ['-v', f'{work.resolve()}:/src:ro']
    if maps:
        mounts += ['-v', f'{maps.resolve()}:/real/conv/maps:ro']
    container_name = 'ro-w3-208-' + uuid.uuid4().hex[:12]
    command = [
        'podman', 'run', '-i', '--rm', '--name', container_name, '--pull=never', '--network=none',
        '--userns=keep-id', '--user', f'{os.getuid()}:{os.getgid()}',
        '--cap-drop=ALL', '--security-opt=no-new-privileges',
        '--read-only', '--memory=4g', '--pids-limit=192',
        '--tmpfs', '/tmp:rw,nosuid,nodev,size=1400m',
        *mounts, '--workdir', '/tmp', '--entrypoint', '/bin/bash', IMAGE, '-s'
    ]
    source = ("set -Eeuo pipefail\nmkdir /tmp/work\ncp -a /src/. /tmp/work/\n"
              "rm -f /tmp/work/.git\ncd /tmp/work\nexport PYTHONDONTWRITEBYTECODE=1\n" + script + '\n')
    try:
        rc, output, limit = group_run(command, cwd=run, timeout=timeout,
                                       log_limit=2 * 1024 * 1024,
                                       input_bytes=source.encode('utf-8'))
    finally:
        subprocess.run(['podman', 'rm', '-f', '--ignore', container_name],
                       capture_output=True, timeout=30, check=False)
    record(run, label, output)
    return rc == 0 and not limit, rc, output[-6000:]


def canary():
    payload = {'model': 'swift-opt',
               'messages': [{'role': 'system', 'content': 'One word only.'},
                            {'role': 'user', 'content': 'Reply with exactly READY'}],
               'max_tokens': 256, 'temperature': 0, 'stream': False}
    reply = chat(payload)
    message = reply.get('choices', [{}])[0].get('message', {})
    if message.get('content', '').strip() != 'READY':
        raise RuntimeError('Swift visible-output canary failed: ' + str(message)[:400])
    note('SWIFT_VISIBLE_CANARY=PASS')


def chat(payload, *, timeout=210):
    req = urllib.request.Request(SERVER + '/v1/chat/completions',
         data=json.dumps(payload).encode('utf-8'), method='POST',
         headers={'Content-Type': 'application/json'})
    with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(req, timeout=timeout) as response:
        return json.load(response)


def prompt_for(attempt, feedback):
    prompt = ("Work on W3 issue #208, one *small* production file edit ONLY in tools/mapcheck.py. "
      "The independent test file tools/test_mapcheck_reachability.py is immutable. "
      "Exact RINF format in tools/ro_db.py: 20-byte spawn, 28-byte warp, "
      "54-byte NPC header + 2 bytes per shop item. Current read_rinfo() indexes "
      "b[o+53] without validating length, causing IndexError. "
      "Add explicit bounds checks for each fixed/variable-length record; "
      "raise helpful ValueError including filename and record type for truncated "
      "spawn/warp/NPC/shop items. In check_conv catch OSError from reading "
      "an individual .rinfo and add it to errors so CLI returns 1 and writes JSON. "
      "Preserve all existing valid behavior and JSON schema. Do not add a "
      "--reachable-from option: that functionality is in tools/world_graph.py. "
      "Do not edit other files, tests, imports outside necessity, or invoke shell commands. "
      "Apply an Aider diff to the actual listed file, not just advice.")
    if feedback:
        prompt += ("\nPrevious attempt #" + str(attempt-1) + " failed. Repair specifically these "
          "diagnostics, without weakening the tests:\n" + feedback[-2200:])
    return prompt


def aider_edit(run, work, attempt, feedback):
    metadata = run / 'aider-metadata.json'
    metadata.write_text(json.dumps({'openai/swift-opt': {
      'max_tokens': 6144, 'max_input_tokens': 8000, 'max_output_tokens': 6144,
      'input_cost_per_token': 0, 'output_cost_per_token': 0,
      'litellm_provider': 'openai', 'mode': 'chat'}}, indent=2) + '\n')
    cfg = run / 'aider.yml'
    cfg.write_text('{}\n')
    aider = shutil.which('aider') or str(Path.home() / '.local/bin/aider')
    command = [aider, '--config', str(cfg), '--no-git',
      '--model', 'openai/swift-opt', '--model-metadata-file', str(metadata),
      '--edit-format', 'diff', '--no-browser', '--no-auto-commits',
      '--no-auto-lint', '--no-auto-test', '--no-check-update',
      '--no-analytics', '--no-stream', '--no-pretty',
      '--no-show-model-warnings', '--no-suggest-shell-commands',
      '--map-tokens', '0', '--no-gitignore',
      '--chat-history-file', str(run / f'aider-{attempt}.chat.md'),
      '--input-history-file', str(run / f'aider-{attempt}.input'),
      '--read', 'AGENTS.md', '--message', prompt_for(attempt, feedback), SOURCE]
    env = os.environ.copy()
    env.update({'OPENAI_API_BASE': SERVER + '/v1',
                'OPENAI_API_KEY': 'local-only',
                'NO_PROXY': '127.0.0.1,localhost',
                'no_proxy': '127.0.0.1,localhost',
                'HTTP_PROXY': 'http://127.0.0.1:9',
                'HTTPS_PROXY': 'http://127.0.0.1:9',
                'ALL_PROXY': 'http://127.0.0.1:9',
                'AIDER_ANALYTICS': 'false'})
    rc, output, limit = group_run(command, cwd=work, timeout=12*60,
                                  log_limit=2*1024*1024, env=env)
    record(run, f'aider-{attempt}', output)
    if re.search(r'(?im)has hit a token limit|context window exceeded|exhausted context', output):
        raise RuntimeError(f'SWIFT_TOKEN_LIMIT attempt={attempt}; do not repeat blindly')
    if rc or limit:
        raise RuntimeError(f'AIDER_PROCESS_ERROR attempt={attempt} rc={rc} limit={limit}; inspect log')
    paths = git(work, 'diff', '--name-only').splitlines()
    if sorted(paths) != [SOURCE]:
        raise RuntimeError(f'SCOPE_OR_NO_EDIT attempt={attempt} changed={paths}')
    extras = git(work, 'ls-files', '--others', '--exclude-standard').splitlines()
    if extras:
        raise RuntimeError(f'UNTRACKED_FILES_OUTSIDE_SCOPE={extras[:10]}')
    p = call(['python3', '-m', 'py_compile', SOURCE], cwd=work, check=False)
    if p.returncode:
        return False, p.stderr[-2500:]
    return True, ''


def review_with_inkling(diff, run):
    """Independent reviewer receives no private assets or test editor rights."""
    system = ("You are an independent C99/Python project code reviewer. "
      "Return ONLY one JSON object with fields verdict (APPROVE or REQUEST_CHANGES) "
      "and blocking_findings (array of concise strings). Be conservative: code "
      "must handle malformed RINF without crashes and preserve valid format. "
      "Do not approve silently swallowed errors or changes outside scope.")
    question = ("Issue #208, production diff only; trusted 10/10 regression suite, "
      "full gcc host suite and private real-map oracle reported PASS separately. "
      "Review code correctness and any remaining parser holes:\n" + diff[:24000])
    payload = {'model':'inkling-test', 'messages':[
        {'role':'system','content':system},
        {'role':'user','content':question}], 'temperature':0,
        'max_tokens':2500, 'stream':False}
    reply = chat(payload, timeout=360)
    content = reply.get('choices', [{}])[0].get('message', {}).get('content', '')
    record(run, 'inkling-response', content)
    if not content or '{' not in content:
        return {'verdict':'REVIEWER_UNRELIABLE', 'blocking_findings':['No parseable review response']}
    try:
        start = content.find('{')
        end = content.rfind('}') + 1
        data = json.loads(content[start:end])
        if data.get('verdict') not in ('APPROVE', 'REQUEST_CHANGES') or not isinstance(data.get('blocking_findings'),list):
            raise ValueError('wrong review schema')
        if data['verdict']=='APPROVE' and data['blocking_findings']:
            raise ValueError('inconsistent approval with blockers')
        return data
    except (ValueError,TypeError) as e:
        return {'verdict':'REVIEWER_UNRELIABLE', 'blocking_findings':[str(e)]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--worktree', type=Path, default=Path.home() / 'projects/ro-miyoo-w3-208')
    parser.add_argument('--maps-dir', type=Path, default=Path('/mnt/c/Users/g14/Documents/GitHub/ro-miyoo/data/conv/maps'))
    parser.add_argument('--swift-gguf', type=Path, default=Path.home() / 'models/swift-mtp/Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf')
    parser.add_argument('--dry-run', action='store_true', help='preflight + RED only, no GPU/model')
    args = parser.parse_args()
    ROOT.mkdir(exist_ok=True, parents=True, mode=0o700)
    lockfile = ROOT / '.w3-208.lock'
    with open(lockfile,'w') as lock:
        try:fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:raise RuntimeError('another #208 run is active')
        if not free_port():raise RuntimeError('port 8091 occupied; do not interfere with other models')
        if call(['podman','image','exists', IMAGE], check=False).returncode:
            raise RuntimeError('missing offline verifier Podman image: '+IMAGE)
        if not call(['podman','info','--format','{{.Host.Security.Rootless}}'],check=False,timeout=30).stdout.strip()=='true':
            raise RuntimeError('Podman must be rootless')
        original=args.worktree.expanduser().resolve()
        if not original.is_dir():raise RuntimeError('G14 worktree does not exist: '+str(original))
        if git(original,'branch','--show-current')!=BRANCH:
            raise RuntimeError('wrong local branch: expected '+BRANCH)
        if git(original,'status','--porcelain'):
            raise RuntimeError('local worktree has modifications; protect user files first')
        note('STEP=GIT_FETCH_AND_SAFE_FAST_FORWARD')
        call(['git','-C',str(original),'fetch','origin'],timeout=90)
        remote = git(original,'rev-parse','origin/'+BRANCH)
        ancestry = call(['git','-C',str(original),'merge-base','--is-ancestor','HEAD','origin/'+BRANCH],check=False)
        if ancestry.returncode:
            raise RuntimeError('worktree diverged; refusing reset or force update')
        call(['git','-C',str(original),'merge','--ff-only','origin/'+BRANCH],timeout=45)
        if git(original,'rev-parse','HEAD') != remote:
            raise RuntimeError('worktree did not reach expected remote branch')
        note('GIT_HEAD='+remote)
        run = ROOT / ('w3-208-'+dt.datetime.now(dt.timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
        run.mkdir(mode=0o700)
        work=run/'repo'
        call(['git','-C',str(original),'worktree','add','--detach',str(work),'HEAD'],timeout=90)
        note('SESSION='+str(run))
        note('SAFETY=original worktree unchanged by AI; no commits/push; private data only read-only in Podman')
        note('STEP=TRUSTED_RED_BASELINE')
        red_ok,red_rc,red_tail=in_podman(run,work,'red',f'python3 -B {TEST} -q',timeout=160)
        if red_ok or red_rc!=1 or 'Ran 10 tests' not in red_tail or 'FAILED' not in red_tail:
            raise RuntimeError(f'RED_NOT_CONFIRMED rc={red_rc}; inspect red.log')
        note('RED_REGRESSION=CONFIRMED')
        if args.dry_run:
            note('DRY_RUN=PASS; no model started');return 0
        if not args.swift_gguf.is_file():
            raise RuntimeError('Swift MTP model not found at '+str(args.swift_gguf))
        if not args.maps_dir.is_dir():
            raise RuntimeError('Authentic local .rmap/.rinfo data not available: '+str(args.maps_dir))
        for name in ('prontera','prt_fild08','prt_in'):
            for ext in ('.rinfo', '.rmap'):
                if not (args.maps_dir / (name+ext)).is_file():
                    raise RuntimeError(f'missing real RO map file: {name+ext}')
        state={'source_sha':remote, 'issue':208,'stage':'RED_CONFIRMED','attempts':[],'device':'NOT RUN','codex':'NOT RUN'}
        def save():
            (run/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        save()
        feedback=''
        for attempt in range(1,4):
            note(f'STEP=SWIFT_EDIT_{attempt}')
            process=logfile=None
            try:
                process,logfile=server_start('start-swift-server.sh',run,'swift',args.swift_gguf)
                canary()
                good,diagnostic=aider_edit(run,work,attempt,feedback)
            finally:
                stop_server(process,logfile)
            if not good:
                state['attempts'].append({'attempt':attempt,'stage':'SYNTAX_FAILED','error':diagnostic})
                save();feedback=diagnostic;continue
            note(f'STEP=PODMAN_TARGETED_{attempt}')
            targeted_ok,rc,output=in_podman(run,work,f'targeted-{attempt}',f'python3 -B {TEST} -q',timeout=180)
            if not targeted_ok:
                state['attempts'].append({'attempt':attempt,'stage':'REGRESSION_FAILED','exit':rc})
                save();feedback=output;continue
            note('TARGETED_REGRESSION=PASS (10/10)')
            note(f'STEP=PODMAN_FULL_HOST_SUITE_{attempt}')
            suite_ok,rc,output=in_podman(run,work,f'suite-{attempt}',
                "export EXTRA_CFLAGS='-Werror -fno-pie -no-pie'\nexport ASAN_OPTIONS='abort_on_error=1:halt_on_error=1'\nCC=gcc bash build.sh test",timeout=840)
            if not suite_ok:
                state['attempts'].append({'attempt':attempt,'stage':'HOST_SUITE_FAILED','exit':rc})
                save();feedback=output;continue
            note('FULL_HOST_SUITE=PASS')
            note(f'STEP=PODMAN_REAL_RO_DATA_{attempt}')
            real_ok,rc,output=in_podman(run,work,f'realdata-{attempt}',
                'python3 tools/mapcheck.py --conv /real/conv --json /tmp/real-mapcheck.json',
                maps=args.maps_dir,timeout=180)
            if not real_ok:
                state['attempts'].append({'attempt':attempt,'stage':'REAL_DATA_BLOCKED','exit':rc})
                state['stage']='REAL_DATA_BLOCKED'
                save()
                raise RuntimeError('real RO data comparison failed; do not make Swift patch unrelated converter/content defects')
            note('REAL_RO_DATA=PASS')
            diff=git(work,'diff','--',SOURCE)
            if not diff.strip():raise RuntimeError('no production diff to review')
            (run/'candidate.patch').write_text(git(work,'diff')+'\n')
            note(f'STEP=INKLING_REVIEW_{attempt}')
            process=logfile=None
            try:
                process,logfile=server_start('start-inkling-server.sh',run,'inkling')
                review=review_with_inkling(diff,run)
            finally:
                stop_server(process,logfile)
            state['attempts'].append({'attempt':attempt,'stage':'INKLING_REVIEW','verdict':review['verdict'],
              'blockers':review['blocking_findings']})
            save()
            note('INKLING_VERDICT='+review['verdict'])
            if review['verdict']=='APPROVE':
                state['stage']='APPROVED';save()
                (run/'PR_DRAFT.md').write_text('# W3 issue #208: RINF fail-closed parser fix\n\n'
                   'Base: '+remote+'\n\nIndependent checks: targeted regression PASS 10/10, '
                   'full GCC host suite PASS, local real converted data PASS, Inkling APPROVE.\n\n'
                   'Physical Miyoo: NOT RUN. No commit/push performed by this runner.\n'
                   'Review candidate.patch and open a draft PR for human review.\n')
                note('FINAL_STATUS=APPROVED')
                note('PATCH='+str(run/'candidate.patch'))
                return 0
            if review['verdict']=='REVIEWER_UNRELIABLE':
                state['stage']='REVIEWER_UNRELIABLE';save()
                raise RuntimeError('inkling did not produce reliable structured review')
            feedback='Inkling blocking findings:\n'+'\n'.join(review['blocking_findings'])
        state['stage']='BLOCKED_ESCALATION';save()
        (run/'CODEX_HANDOFF.md').write_text(
           '# W3 #208 — Codex escalation candidate (no premium call yet)\n\n'
           f'Base commit: {remote}\nSource changed: {SOURCE}\n'
           f'Attempts: {json.dumps(state["attempts"],indent=2)}\n\n'
           'Inspect full bounded logs in this private session, patch, and immutable tests.\n'
           'Do not bypass failing sanitizer, real-data or reviewer gates.\n')
        note('FINAL_STATUS=BLOCKED_ESCALATION')
        note('CODEX_HANDOFF='+str(run/'CODEX_HANDOFF.md'))
        return 2


if __name__=='__main__':
    try:sys.exit(main())
    except Exception as exc:
        note('BLOCKED='+repr(exc))
        sys.exit(3)
