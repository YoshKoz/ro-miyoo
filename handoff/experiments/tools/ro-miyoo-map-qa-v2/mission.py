#!/usr/bin/env python3
"""One autonomous local G14 workflow: finish Atlas-02 first, then map QA.

The orchestrator never pushes QA data or changes gameplay. Atlas-02's
existing independent tests/reviewer/nonforce main gate remain unmodified.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import json
import os
import signal
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

HERE=Path(__file__).resolve().parent
ROOT=Path.home()/'miyoo-realdata-agent-runs'
REPO_DEFAULT=Path.home()/'projects/ro-miyoo-w3-208'


def note(s):
    print(s,flush=True)


def git(repo,*args,timeout=180):
    q=subprocess.run(['git','-C',str(repo),*args],capture_output=True,text=True,timeout=timeout)
    if q.returncode:
        raise RuntimeError(f'git {args[0]} failed: {q.stderr[-500:]}')
    return q.stdout.strip()


def newest_main(repo):
    remote=git(repo,'remote','get-url','origin')
    if not re.search(r'(?:/|:)YoshKoz/ro-miyoo(?:\.git)?$',remote,re.I):
        raise RuntimeError('unrecognized GitHub repo origin; abort')
    git(repo,'fetch','origin','main',timeout=200)
    sha=git(repo,'rev-parse','origin/main')
    ref=git(repo,'ls-remote','--heads','origin','main').split()
    if ref != [sha, 'refs/heads/main']:
        raise RuntimeError('main moved during fetch: stop rather than auditing stale mixed source')
    return sha


def discover_conv(repo: Path, explicit:Path|None):
    if explicit:
        p=explicit.expanduser().resolve()
        if not (p/'maps').is_dir():
            raise RuntimeError(f'Explicit --conv missing maps directory: {p}')
        return p, [{'path':str(p),'rmap_files':len(list((p/'maps').glob('*.rmap')))}]
    candidates=[]
    seen=set()
    for raw in [os.getenv('RO_CONV'),repo/'data/conv',repo.parent/'ro-miyoo-roadmap/data/conv',
                Path.home()/'projects/ro-miyoo-roadmap/data/conv',
                Path('/mnt/c/Users/g14/Documents/GitHub/ro-miyoo/data/conv'),
                Path('/mnt/c/Users/g14/Documents/GitHub/ro-miyoo-roadmap/data/conv')]:
        if not raw:
            continue
        p=Path(raw).expanduser().resolve()
        if str(p) in seen or not (p/'maps').is_dir():
            continue
        seen.add(str(p))
        n=sum(1 for _ in (p/'maps').glob('*.rmap'))
        candidates.append({'path':str(p),'rmap_files':n})
    # Prefer broadest actual conversion rather than first/stalest checkout.
    candidates.sort(key=lambda x:x['rmap_files'],reverse=True)
    return (Path(candidates[0]['path']) if candidates else None),candidates


def command(title,cmd,cwd,timeout,out,env=None):
    path=out/(re.sub(r'[^a-zA-Z0-9_-]+','_',title)+'.log')
    note('STEP='+title)
    begin=time.monotonic()
    with path.open('w') as stream:
        try:
            p=subprocess.Popen(cmd,cwd=cwd,env=env,stdout=stream,stderr=subprocess.STDOUT,
                               stdin=subprocess.DEVNULL,start_new_session=True)
            try:
                code=p.wait(timeout=timeout)
                status='PASS' if code==0 else 'NOT_RUN' if code==77 else 'FAIL'
            except subprocess.TimeoutExpired:
                os.killpg(p.pid,signal.SIGTERM)
                try:p.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    os.killpg(p.pid,signal.SIGKILL)
                    p.wait(timeout=10)
                status='TIMEOUT';code=None
        except OSError as err:
            stream.write('\nEXEC_ERROR='+str(err)+'\n');status='NOT_RUN';code=None
    record={'step':title,'status':status,'exit_code':code,'seconds':round(time.monotonic()-begin,1),'log':str(path)}
    note('RESULT='+title+':'+status)
    return record


def render(work: Path, conv: Path|None, repo:Path, out:Path, deadline:float, maxmaps:int):
    """Existing host perf tool across all converted maps, 8 yaws; no visual PASS claims."""
    if not conv:
        return {'step':'host_render','status':'NOT_RUN','reason':'No converted files found'}
    available=sorted({p.stem for p in (conv/'maps').glob('*.rmap')} & {p.stem for p in (conv/'maps').glob('*.rinfo')})
    if not available:
        return {'step':'host_render','status':'NOT_RUN','reason':'No complete converted map pairs'}
    # Ask project to stage assets in an isolated worktree only. Never mutate the user's original checkout.
    size=sum(p.stat().st_size for p in (conv/'maps').glob('*') if p.is_file())
    decor=conv/'decor'
    if decor.is_dir():
        for p in decor.rglob('*.png'):
            if p.is_file():
                size+=p.stat().st_size
    free=shutil.disk_usage(work).free
    if free < max(3*1024**3, 2*size):
        return {'step':'host_render','status':'NOT_RUN','reason':f'Not enough free temp storage: {free} bytes free vs source estimate {size}'}
    data=work/'data';data.mkdir(exist_ok=True)
    if (data/'conv').exists() or (data/'conv').is_symlink():
        return {'step':'host_render','status':'NOT_RUN','reason':'existing data/conv in worktree; refuse override'}
    (data/'conv').symlink_to(conv, target_is_directory=True)
    seconds=max(1,int(deadline-time.monotonic()))
    stage_env=os.environ.copy()
    stage_env['UV_OFFLINE']='1'
    stage_env['PIP_NO_INDEX']='1'
    stage=command('build_staged_assets',['bash','build.sh','assets'],work,min(3600,seconds),out,env=stage_env)
    if stage['status']!='PASS':
        return {'step':'host_render','status':'NOT_RUN','reason':'Asset staging not ready','prerequisite':stage}
    seconds=max(1,int(deadline-time.monotonic()))
    host=command('build_current_main_host',['bash','build.sh','host'],work,min(1200,seconds),out)
    if host['status']!='PASS':
        return {'step':'host_render','status':'NOT_RUN','reason':'Host SDL toolchain not ready','prerequisite':host}
    avail=set(p.stem for p in (work/'assets/maps').glob('*.rmap'))
    chosen=[m for m in available if m in avail][:maxmaps]
    if not chosen:
        return {'step':'host_render','status':'NOT_RUN','reason':'No staged maps match converted pair inventory'}
    # Need >10 s per yaw for project profiler, so plan ~11.2 seconds per pair.
    budget=max(0,int(deadline-time.monotonic())-20)
    max_cells=max(0,budget//13)
    if max_cells < 8:
        return {'step':'host_render','status':'NOT_RUN','reason':'Insufficient remaining time for 8 yaw samples'}
    chosen=chosen[:min(len(chosen),max_cells//8)]
    env=os.environ.copy()
    env.update({'MAPS':' '.join(chosen),'YAWS':'0 1 2 3 4 5 6 7',
                'PERF_RUN_MS':'11000','PERF_ASSETS':'assets',
                'PERF_BIN':'build/ro_host','PERF_SAVE':str(out/'ephemeral-perf-save.dat')})
    result=command('host_eight_yaw_perf',['bash','tools/perf_snapshot.sh'],work,
                   min(max(120,len(chosen)*8*15),max(120,budget)),out,env=env)
    result.update({'sampled_maps':len(chosen),'sampled_camera_yaws':8,'maps':chosen,
                   'interpretation':'Headless host performance smoke test ONLY; visual quality and physical Miyoo still NOT_RUN'})
    return result


def annotate_render_reports(out: Path, perf:dict):
    """Only actual 8-yaw profiler rows can change host status from NOT_RUN."""
    if perf.get('status') not in ('PASS','FAIL'):
        return
    log=out/'host_eight_yaw_perf.log'
    if not log.is_file():
        return
    available=set(perf.get('maps',[]))
    proven={m:set() for m in available}
    metrics={m:{'peak_host_rss_kb':0,'max_host_draw_ms':0.0} for m in available}
    for line in log.read_text(encoding='utf-8',errors='replace').splitlines():
        if not line.startswith('|'):
            continue
        cells=[c.strip() for c in line.strip().strip('|').split('|')]
        if len(cells)<10 or cells[0] not in available:
            continue
        m=cells[0]
        try:
            yaw=int(cells[1]);draw=float(cells[3]);rss=int(cells[7])
            if not (0<=yaw<=7 and 0<=draw<=100000 and rss>=0):continue
        except (ValueError,TypeError):
            continue
        proven[m].add(yaw)
        metrics[m]['peak_host_rss_kb']=max(metrics[m]['peak_host_rss_kb'],rss)
        metrics[m]['max_host_draw_ms']=max(metrics[m]['max_host_draw_ms'],draw)
    import map_quality
    for scope in ('world','content'):
        path=out/scope/'maps.json'
        if not path.is_file():
            continue
        rep=json.loads(path.read_text(encoding='utf-8'))
        for row in rep['maps']:
            name=row['map']
            if name not in available:
                continue
            n=len(proven[name])
            row['host_yaws_with_profiler_evidence']=n
            row['host_render']='PASS' if n==8 and perf['status']=='PASS' else 'FAIL' if n<8 or perf['status']=='FAIL' else 'NOT_RUN'
            row['host_perf_metrics']=metrics[name]
            row['host_profiler_note']='At yaw=0 ground uses cached chunks; cells/frame may be 0 without indicating a missing render. See engine/render.c ground_submits.'
        rep['host_perf_project_status']=perf['status']
        path.write_text(json.dumps(rep,indent=2,ensure_ascii=False)+'\n')
        (out/scope/'MAPS.md').write_text(map_quality.markdown(rep))


def coverage_findings(out: Path) -> dict:
    """Separate successful tool invocation from incomplete content and bad assets."""
    result = {}
    for scope in ('world', 'content'):
        path = out/scope/'maps.json'
        if not path.is_file():
            result[scope] = {'status': 'NOT_RUN', 'reason': 'map quality report absent'}
            continue
        rep = json.loads(path.read_text(encoding='utf-8'))
        rows = rep.get('maps', [])
        counts = rep['inventory_counts']
        problem_maps = [r['map'] for r in rows if r.get('inventory') == 'INSTALLED' and
                        r.get('static_overall') == 'FAIL']
        incompatible = [r['map'] for r in rows if r.get('rdec_format') == 'RDE2']
        rendered = [r['map'] for r in rows if r.get('host_render') == 'PASS']
        remaining = counts.get('MISSING', 0) + counts.get('PARTIAL', 0)
        findings = {
            'status': 'FINDINGS' if problem_maps or remaining else 'CLEAR_WITH_VISUAL_DEVICE_GAPS',
            'denominator': rep['scope_count'],
            'paired_converted': counts.get('INSTALLED', 0),
            'missing': counts.get('MISSING', 0),
            'partial': counts.get('PARTIAL', 0),
            'static_failure_count': len(problem_maps),
            'static_failure_maps': problem_maps[:30],
            'legacy_rde2_count': len(incompatible),
            'legacy_rde2_maps': incompatible[:30],
            'host_8yaw_pass_count': len(rendered),
            'device_runtime': 'NOT_RUN',
            'visual_quality': 'NOT_RUN'
        }
        result[scope] = findings
    return result


def write_state(out,record):
    tmp=out/'state.tmp'
    tmp.write_text(json.dumps(record,indent=2,ensure_ascii=False)+'\n')
    tmp.replace(out/'state.json')


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--repo',type=Path,default=REPO_DEFAULT)
    p.add_argument('--conv',type=Path,help='local converted data/conv root; read-only')
    p.add_argument('--max-hours',type=float,default=18)
    p.add_argument('--atlas-hours',type=float,default=9)
    p.add_argument('--skip-atlas02',action='store_true')
    p.add_argument('--no-render',action='store_true',help='skip expensive host render build and 8-yaw tests')
    p.add_argument('--max-render-maps',type=int,default=213)
    args=p.parse_args(argv)
    if not (0.25<=args.max_hours<=20 and 0.1<=args.atlas_hours<=18):
        p.error('invalid time budget')
    if not (1<=args.max_render_maps<=526):
        p.error('--max-render-maps outside 1..526')
    repo=args.repo.expanduser().resolve()
    if not (repo/'.git').exists() and not (repo/'.git').is_file():
        raise RuntimeError('repo not a git checkout: '+str(repo))
    ROOT.mkdir(mode=0o700,parents=True,exist_ok=True)
    with (ROOT/'.map-qa-215.lock').open('w') as mutex:
        try:fcntl.flock(mutex,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise RuntimeError('Map QA mission already running')
        out=ROOT/('map-qa-215-'+dt.datetime.now(dt.timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
        out.mkdir(mode=0o700)
        note('MAP_QA_SESSION='+str(out))
        note('SAFETY=local read-only QA; no client assets pushed; Atlas-02 only has original strict approval gate')
        started=time.monotonic();deadline=started+args.max_hours*3600
        state={'status':'RUNNING','repo':str(repo),'steps':[],'Atlas-02':'NOT_RUN','device':'NOT_RUN','visual':'NOT_RUN'}
        write_state(out,state)
        try:
            if not args.skip_atlas02:
                hours=max(0,min(args.atlas_hours,(deadline-time.monotonic())/3600-0.25))
                if hours<0.1:
                    state['Atlas-02']='NOT_RUN_TIME_BUDGET'
                else:
                    task=command('atlas02_v4_supervisor',[
                        sys.executable,'-u',str(HERE/'vendor/miyoo-atlas-marathon-v4/supervisor.py'),
                        '--repo',str(repo),'--only','ATLAS-02','--max-hours',str(hours),'--max-rounds','3'],
                        HERE, min(max(240,int(hours*3600+120)),int(args.max_hours*3600)),out)
                    state['steps'].append(task)
                    state['Atlas-02']=task['status']
                    # Even if Atlas-02 is blocked, static read-only QA is independent and can proceed.
                    write_state(out,state)
            source=newest_main(repo)
            state['main_sha']=source
            graph_present=subprocess.run(['git','-C',str(repo),'cat-file','-e',
                                          'origin/main:tools/atlas_graph.py'],capture_output=True).returncode==0
            state['atlas02_on_main_verified']=graph_present
            note('ATLAS02_ON_MAIN_VERIFIED='+('YES' if graph_present else 'NO'))
            note('LATEST_MAIN='+source)
            work=out/'checkout'
            git(repo,'worktree','add','--detach',str(work),source,timeout=180)
            try:
                conv,candidates=discover_conv(repo,args.conv)
                state['conv_candidates']=candidates
                state['selected_conv']=str(conv) if conv else None
                note('SELECTED_CONV='+str(conv) if conv else 'SELECTED_CONV=NOT_FOUND')
                env=os.environ.copy();env['QA_MAIN_SHA']=source
                for scope in ('world','content'):
                    s=command('quality_'+scope,[sys.executable,str(HERE/'map_quality.py'),
                             '--repo',str(work),'--out',str(out/scope),'--scope',scope]+
                             (['--conv',str(conv)] if conv else []),HERE,
                             max(120,min(3600,int(deadline-time.monotonic()))),out,env=env)
                    state['steps'].append(s)
                    write_state(out,state)
                # Repo checks are deliberately separate: their failure doesn't erase static audit evidence.
                state['steps'].append(command('region_profile_verify',[sys.executable,'tools/ro_regions.py','--verify'],work,600,out))
                state['steps'].append(command('catalog_world_graph',[sys.executable,'tools/world_graph.py','--start','prontera','--json',str(out/'world-graph.json')],work,900,out))
                if conv:
                    state['steps'].append(command('converted_mapcheck',[sys.executable,'tools/mapcheck.py','--conv',str(conv),'--json',str(out/'mapcheck.json')],work,1200,out))
                    state['steps'].append(command('converted_world_graph',[sys.executable,'tools/world_graph.py','--maps-dir',str(conv/'maps'),'--start','prontera','--json',str(out/'converted-graph.json')],work,1800,out))
                else:
                    state['steps'].append({'step':'converted_mapcheck','status':'NOT_RUN','reason':'No converted map directory'})
                    state['steps'].append({'step':'converted_world_graph','status':'NOT_RUN','reason':'No converted map directory'})
                state['steps'].append(command('map_matrix',[sys.executable,'tools/roadmap_map_matrix.py',
                    '--conv',str(conv) if conv else str(out/'not-converted'),'--all-catalog',
                    '--out',str(out/'map-matrix.json')],work,240,out))
                if args.no_render:
                    perf={'step':'host_render','status':'NOT_RUN','reason':'--no-render explicitly set'}
                else:
                    perf=render(work,conv,repo,out,deadline,args.max_render_maps)
                state['steps'].append(perf)
                annotate_render_reports(out,perf)
            finally:
                # Keep reports but remove isolated worktree + staged proprietary assets.
                try:git(repo,'worktree','remove','--force',str(work),timeout=300)
                except Exception as e:note('WORKTREE_CLEANUP_WARNING='+str(e)[:200])
            # A PASS from the *tools* is not a PASS of world map quality.
            state['coverage_findings'] = coverage_findings(out)
            tool_pass = all(s['status']=='PASS' for s in state['steps'])
            maps_clear = all(v['status']=='CLEAR_WITH_VISUAL_DEVICE_GAPS'
                             for v in state['coverage_findings'].values())
            state['runner_execution_status'] = 'PASS' if tool_pass else 'COMPLETE_WITH_GAPS'
            state['status'] = 'COMPLETE_WITH_FINDINGS' if not maps_clear else (
                'TOOLS_INCOMPLETE' if not tool_pass else 'COMPLETE_WITH_VISUAL_DEVICE_GAPS')
            summary=['# Map QA mission summary','',f"Main: `{source}`",'',
                     f"Atlas-02 supervisor command status: **{state['Atlas-02']}**; source present on verified main: **{state['atlas02_on_main_verified']}**.",'',
                     f"Tool execution: **{state['runner_execution_status']}**. Map quality: **{state['status']}**.",'',
                     '## Coverage (not implied by tool PASS)','']
            for name, cov in state['coverage_findings'].items():
                if 'denominator' not in cov:
                    summary.append(f"- {name}: NOT_RUN ({cov.get('reason')})")
                else:
                    summary.append(f"- {name}: **{cov['paired_converted']}/{cov['denominator']}** converted pairs, "
                        f"**{cov['missing']}** missing, **{cov['partial']}** partial, "
                        f"**{cov['static_failure_count']}** installed static FAIL "
                        f"({', '.join(cov['static_failure_maps']) or 'none'}), "
                        f"**{cov['legacy_rde2_count']}** obsolete RDE2, "
                        f"**{cov['host_8yaw_pass_count']}** host 8-yaw PASS")
            summary += ['', '## Checks','']
            for s in state['steps']:
                summary.append(f"- {s['step']}: **{s['status']}**"+(f" — {s.get('reason','')}" if s.get('reason') else ''))
            summary+=['','Device FPS/RAM and visual screenshot quality: **NOT_RUN**.','No private RO client asset bytes are included in these reports.',
                      'Yaw 0 uses cached ground chunks; cells/frame=0 alone is NOT a failed render.',
                      'Execution PASS never means all catalogue maps are installed or visually validated.','']
            (out/'SUMMARY.md').write_text('\n'.join(summary))
            write_state(out,state)
            note('MAP_QA_REPORT='+str(out/'SUMMARY.md'))
            note('FINAL_STATUS=MAP_QA_'+state['status'])
            return 0
        except Exception as err:
            state['status']='BLOCKED';state['blocker']=str(err)[:900]
            write_state(out,state)
            note('FINAL_STATUS=MAP_QA_BLOCKED '+str(err)[:500])
            return 1

if __name__=='__main__':
    raise SystemExit(main())
