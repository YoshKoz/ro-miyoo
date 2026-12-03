#!/usr/bin/env python3
"""Conservative 25-map conversion into NEW local private output, then QA.

Never writes to the original conversion directory or commits data. Requires the
user's own GRF/extractor/rAthena checkout. Missing inputs block cleanly.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

import mission

ROOT = Path.home() / 'miyoo-realdata-agent-runs'
MIN_FREE = 16 * 1024**3


def verify_inputs(root: Path | None, check_tools: bool = True) -> list[str]:
    errs = []
    if root is None:
        return ['RO_DATA missing. Supply --ro-data /absolute/source-root or set RO_DATA; requires data.grf, extract-grf.mjs, rathena/']
    if not root.is_dir():
        return [f'RO_DATA is not a directory: {root}']
    required = ('data.grf', 'extract-grf.mjs', 'rathena/db/pre-re/mob_db.yml',
                'rathena/npc/pre-re/scripts_main.conf')
    for sub in required:
        path = root / sub
        if not path.is_file():
            errs.append('Missing local source: ' + sub)
        elif path.stat().st_size == 0:
            errs.append('Empty local source: ' + sub)
    if check_tools:
        for tool in ('git','node','uv','bash'):
            if not shutil.which(tool):
                errs.append('Missing executable: ' + tool)
    return errs


def default_maps(repo: Path) -> list[str]:
    res = subprocess.run(['bash','tools/ro_assets.sh','--list-maps'],cwd=repo,
                         capture_output=True,text=True,timeout=30,check=True)
    maps = [x.strip() for x in res.stdout.splitlines() if x.strip()]
    if len(maps) != 25 or len(set(maps)) != 25 or not all(re.fullmatch(r'[a-z0-9_]+', m) for m in maps):
        raise ValueError(f'Unexpected default Prontera ring list: {len(maps)} entries; abort before conversion')
    return maps


def free_disk_check(output_root: Path) -> None:
    # WSL's virtual-disk report may overstate host availability; check C: too.
    candidates = [output_root]
    c_mount = Path('/mnt/c')
    if c_mount.is_dir():
        candidates.append(c_mount)
    for p in candidates:
        free = shutil.disk_usage(p).free
        if free < MIN_FREE:
            raise RuntimeError(f'Insufficient free space at {p}: {free//(1024**3)} GiB, need >=16 GiB; no conversion started')


def run_logged(command: list[str], cwd: Path, log: Path, timeout: int, env=None) -> int:
    with log.open('w') as stream:
        proc = subprocess.Popen(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT,
                                env=env, stdin=subprocess.DEVNULL, start_new_session=True)
        try:
            return proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGTERM)
            try:proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait(timeout=10)
            return 124


def main(argv=None):
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--repo',type=Path,default=mission.REPO_DEFAULT)
    ap.add_argument('--ro-data',type=Path,default=Path(os.environ['RO_DATA']) if os.environ.get('RO_DATA') else None)
    ap.add_argument('--max-hours',type=float,default=16.0)
    ap.add_argument('--preflight',action='store_true',help='check inputs/disk without generating assets')
    ap.add_argument('--no-render',action='store_true',help='skip host perf after conversion')
    ap.add_argument('--max-render-maps',type=int,default=25)
    a=ap.parse_args(argv)
    if not (0.25 <= a.max_hours <= 20.0):
        ap.error('max-hours must be 0.25..20')
    repo=a.repo.expanduser().resolve()
    root=a.ro_data.expanduser().resolve() if a.ro_data else None
    if not (repo/'.git').exists() and not (repo/'.git').is_file():
        ap.error('not a Git repository: '+str(repo))
    errs=verify_inputs(root)
    try:
        maps=default_maps(repo)
    except (ValueError,subprocess.CalledProcessError,subprocess.TimeoutExpired) as exc:
        errs.append('Cannot retrieve 25-map canonical list: '+str(exc)[:200])
        maps=[]
    ROOT.mkdir(mode=0o700,parents=True,exist_ok=True)
    try:free_disk_check(ROOT)
    except RuntimeError as err:errs.append(str(err))
    print('CONVERSION_PLAN=FIRST_PRONTERA_RING_25',flush=True)
    print('CONVERSION_MAPS='+','.join(maps),flush=True)
    print('RO_DATA_STATUS='+('PASS' if not errs else 'BLOCKED'),flush=True)
    if errs:
        for err in errs:print('PREFLIGHT_BLOCKER='+err,flush=True)
        print('NO_FILES_CHANGED=YES',flush=True)
        return 2
    if a.preflight:
        print('PREFLIGHT_PASS=YES; no files changed',flush=True)
        return 0
    with (ROOT/'.map-first-ring-conversion.lock').open('w') as lock:
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:
            print('CONVERSION_BLOCKED=another first-ring conversion is running',flush=True)
            return 2
        out=ROOT/('first-ring-'+dt.datetime.now(dt.timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
        out.mkdir(mode=0o700)
        private=out/'private-data'
        private.mkdir(mode=0o700)
        work=out/'detached-worktree'
        state={'status':'RUNNING','scope':'FIRST_RING_25','maps':maps,
               'private_assets_destination':str(private), 'no_git_push':True,
               'source': 'user-provided RO_DATA; never uploaded'}
        (out/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        print('CONVERSION_SESSION='+str(out),flush=True)
        deadline=time.monotonic()+a.max_hours*3600
        work_added=False
        try:
            sha=mission.newest_main(repo)
            state['main_sha']=sha
            mission.git(repo,'worktree','add','--detach',str(work),sha,timeout=180)
            work_added=True
            # Source checkout must be free of preexisting data. The symlink keeps all
            # created proprietary bytes in a private, persistent location.
            if (work/'data').exists() or (work/'data').is_symlink():
                raise RuntimeError('worktree unexpectedly has data/; abort, do not overwrite')
            (work/'data').symlink_to(private, target_is_directory=True)
            env=os.environ.copy()
            env['UV_OFFLINE']='1'
            env['PIP_NO_INDEX']='1'
            if (root/'BGM').is_dir() and not env.get('BGM_DIR'):
                env['BGM_DIR']=str(root/'BGM')
            cmd=['bash','tools/ro_assets.sh',str(root/'data.grf'),str(root/'extract-grf.mjs'),
                 str(root/'rathena'),*maps]
            print('CONVERSION_STEP=ro_assets_first_ring_25',flush=True)
            rc=run_logged(cmd,work,out/'convert-25.log',max(1,int(deadline-time.monotonic())),env)
            state['conversion_exit_code']=rc
            if rc:
                raise RuntimeError(f'conversion failed rc={rc}. Read convert-25.log; existing assets unchanged')
            conv=private/'conv'
            paired=sorted({p.stem for p in (conv/'maps').glob('*.rmap')}&
                          {p.stem for p in (conv/'maps').glob('*.rinfo')})
            missing=sorted(set(maps)-set(paired))
            if missing:
                raise RuntimeError('Conversion missing map pairs: '+','.join(missing))
            from map_quality import inspect_rdec
            bad=[]
            for m in maps:
                rdec=conv/'maps'/f'{m}.rdec'
                # Dimensions checked more thoroughly by the subsequent QA run.
                res=inspect_rdec(rdec,65535,65535)
                if res['status']!='PASS' or res['format']!='RDE4':
                    bad.append(f"{m} {res['format']} {res['reason']}")
            if bad:
                raise RuntimeError('new RDEC format is not current/valid: '+', '.join(bad[:5]))
            print('CONVERSION_RDEC_CURRENT=25/25 PASS',flush=True)
            state['status']='CONVERTED_VALIDATED'
            (out/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        except Exception as exc:
            state['status']='BLOCKED';state['blocker']=str(exc)[:1000]
            print('FINAL_STATUS=CONVERSION_BLOCKED '+str(exc)[:600],flush=True)
            return 1
        finally:
            if work_added:
                try:mission.git(repo,'worktree','remove','--force',str(work),timeout=300)
                except Exception as exc:print('CLEANUP_WARNING='+str(exc)[:150],flush=True)
            (out/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        # Do not adopt/copy to the original converted tree. The following mission
        # uses a fresh detached latest-main checkout and staged assets separately.
        print('CONVERSION_PRIVATE_OUTPUT='+str(private/'conv'),flush=True)
        remain=max(900,int(deadline-time.monotonic()))
        if remain <= 900:
            print('MAP_QA_NOT_RUN=remaining time too short; converted assets kept locally',flush=True)
            return 0
        cmd=[sys.executable,'-u',str(Path(__file__).parent/'mission.py'),
             '--repo',str(repo),'--conv',str(private/'conv'),'--skip-atlas02',
             '--max-hours',str(max(0.25,min(20.0,remain/3600))),
             '--max-render-maps',str(a.max_render_maps)]
        if a.no_render:cmd.append('--no-render')
        print('CONVERSION_STEP=quality_gate_on_new_25',flush=True)
        rc=run_logged(cmd,Path(__file__).parent,out/'quality-after-conversion.log',remain)
        state['quality_gate_exit_code']=rc
        state['status']='COMPLETE_WITH_CONTENT_FINDINGS' if rc==0 else 'QA_BLOCKED'
        (out/'state.json').write_text(json.dumps(state,indent=2)+'\n')
        print('QUALITY_AFTER_CONVERSION_LOG='+str(out/'quality-after-conversion.log'),flush=True)
        print('FINAL_STATUS=FIRST_RING_'+state['status'],flush=True)
        return 0 if rc==0 else 1

if __name__=='__main__':
    raise SystemExit(main())
