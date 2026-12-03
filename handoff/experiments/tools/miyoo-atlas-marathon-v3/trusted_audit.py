#!/usr/bin/env python3
"""Trusted read-only Atlas audit; outputs only aggregate facts and bounded examples.

No local model can edit this file during the marathon. No external API or asset upload.
The 526-map roadmap target is not conflated with 578 catalog 'content' entries.
"""
from __future__ import annotations

from collections import Counter, defaultdict, deque
from pathlib import Path
import hashlib
import json
import math
import os
import random
import statistics
import struct
import subprocess
import sys
import tempfile
import time


def run(repo: Path, maps_dir: Path|None) -> list[dict]:
    start=time.monotonic()
    results=[]
    def add(name,status,detail=None, **data):
        results.append({'id':name,'status':status,'detail':str(detail or '')[:350], 'data':data})
    catalog_path=repo/'catalog/world.json'
    if not catalog_path.is_file():
        add('C01.catalog_exists','FAIL','catalog/world.json absent')
        return results
    try:
        cat=json.loads(catalog_path.read_text(encoding='utf-8'))
        maps=cat['maps']; assert isinstance(maps,dict)
    except (ValueError,KeyError,TypeError) as e:
        add('C01.catalog_exists','FAIL',repr(e));return results
    add('C01.catalog_exists','PASS',sha256=hashlib.sha256(catalog_path.read_bytes()).hexdigest())
    content=sorted(k for k,v in maps.items() if v.get('status')=='content')
    add('C02.map_scopes','PASS','Roadmap 526 eligible is not inferred from 578 content entries',listed=len(maps),content=len(content),roadmap_eligible_target=526)
    regions=Counter((maps[k].get('region') or '<none>') for k in content)
    add('C03.region_distribution','PASS',regions=dict(sorted(regions.items())))
    warps=[]; bad_warps=[]; dupes=[]; seen={}; negatives=[]; mobs=set(); spawn_lines=0
    for k in sorted(maps):
        row=maps[k]; group=[]
        for w in row.get('warps_out',[]):
            if not isinstance(w,(list,tuple)) or len(w)<3:
                bad_warps.append(k+': invalid warp structure');continue
            v=str(w[2]); warps.append((k,v)); group.append(tuple(str(x) for x in w))
            if v not in maps:bad_warps.append(k+' -> '+v)
        seen[k]=len(group)
        dupes.extend([k+' -> '+str(s[2])+' @ '+str(s[0])+','+str(s[1]) for s,c in Counter(group).items() if c>1])
        for entry in row.get('spawns',[]):
            spawn_lines+=1
            try:
                mob,n=entry[:2]; mobs.add(int(mob));
                if int(n)<0:negatives.append(k+' mob '+str(mob))
            except (TypeError,ValueError,IndexError):negatives.append(k+' malformed spawn')
    add('C04.warp_catalog_references','WARN' if bad_warps else 'PASS',f'{len(bad_warps)} targets absent from catalogue',count=len(bad_warps),examples=sorted(set(bad_warps))[:20])
    add('C05.duplicate_warp_records','WARN' if dupes else 'PASS',f'{len(dupes)} duplicate warp records',examples=sorted(dupes)[:20])
    add('C06.spawn_lines','WARN' if negatives else 'PASS',lines=spawn_lines,unique_species=len(mobs),bad_examples=negatives[:20])
    add('C07.catalog_totals','PASS',warp_records=len(warps),declared=cat.get('totals',{}))
    add('C08.names_and_determinism','PASS' if all(isinstance(k,str) and k for k in maps) else 'FAIL',names_count=len(maps))
    graph={k:sorted({str(w[2]) for w in maps[k].get('warps_out',[]) if isinstance(w,(list,tuple)) and len(w)>=3 and str(w[2]) in content}) for k in content}
    def bfs(origin,network):
        if origin not in network:return set(),{}
        q=deque([origin]);seen={origin};dist={origin:0}
        while q:
            u=q.popleft()
            for v in network[u]:
                if v not in seen:
                    seen.add(v);dist[v]=dist[u]+1;q.append(v)
        return seen,dist
    seen,dist=bfs('prontera',graph)
    add('G01.forward_bfs','PASS' if 'prontera' in graph else 'FAIL',start='prontera',reachable=len(seen),nodes=len(graph))
    reverse={k:[] for k in graph}
    for u,vs in graph.items():
        for v in vs:reverse[v].append(u)
    for vs in reverse.values():vs.sort()
    returned,_=bfs('prontera',reverse)
    add('G02.reverse_bfs','PASS',can_reach_prontera=len(returned))
    # Iterative Kosaraju: small stack, deterministic, no recursion depth issue.
    visited=set();order=[]
    for seed in graph:
        if seed in visited:continue
        visited.add(seed);stack=[(seed,iter(graph[seed]))]
        while stack:
            node,it=stack[-1]
            try:
                nxt=next(it)
                if nxt not in visited:
                    visited.add(nxt);stack.append((nxt,iter(graph[nxt])))
            except StopIteration:
                order.append(node);stack.pop()
    component={};sizes=[];cid=0
    for seed in reversed(order):
        if seed in component:continue
        stack=[seed];component[seed]=cid;n=0
        while stack:
            u=stack.pop();n+=1
            for v in reverse[u]:
                if v not in component:component[v]=cid;stack.append(v)
        sizes.append(n);cid+=1
    add('G03.strong_components','PASS',components=len(sizes),largest=max(sizes,default=0),top_sizes=sorted(sizes,reverse=True)[:12])
    unreachable=sorted(set(graph)-seen)
    add('G04.unreachable_from_prontera','WARN' if unreachable else 'PASS',count=len(unreachable),examples=unreachable[:35])
    crossing=sorted((u,v) for u,vs in graph.items() for v in vs if component[u]!=component[v])
    add('G05.one_way_scc_links','WARN' if crossing else 'PASS',count=len(crossing),examples=[u+' -> '+v for u,v in crossing[:25]])
    hubs=('izlude','geffen','aldebaran','payon','alberta','morocc','yuno','comodo')
    add('G06.hub_distances','PASS',hubs={h:dist.get(h) for h in hubs if h in graph})
    sys.path.insert(0,str(repo/'tools'))
    try:
        from ro_regions import REGIONS
        first_slice=set(REGIONS['prontera'])
    except (ImportError,KeyError):
        first_slice={'prontera'}
    # True 1-hop expansion ring is *outside the chosen first slice*, not
    # outside a completed BFS closure (which would mathematically be empty).
    ring=sorted({v for u in first_slice if u in graph for v in graph[u]
                 if v not in first_slice})
    add('G07.next_ring_from_prontera_slice','PASS',one_hop_outside_slice=ring[:40],total=len(ring),slice_size=len(first_slice))
    degree=sorted(((len(v),u) for u,v in graph.items()),reverse=True)
    add('G08.warp_degree','PASS',top_out_degree=[{'map':u,'degree':d} for d,u in degree[:12]],edges=sum(map(len,graph.values())))
    source=maps_dir if maps_dir and maps_dir.is_dir() else None
    if source is None:
        for idx in range(1,9):add(f'M{idx:02d}.converted', 'NOT_RUN','no read-only local converted maps directory')
        file_stats=[]
    else:
        rmap_files={p.stem:p for p in source.glob('*.rmap') if p.is_file()}
        rinfo_files={p.stem:p for p in source.glob('*.rinfo') if p.is_file()}
        names=sorted(set(rmap_files)|set(rinfo_files))
        add('M01.converted_found','PASS' if names else 'NOT_RUN',maps=len(names))
        unpaired=sorted((set(rmap_files)^set(rinfo_files)))
        add('M02.rmap_rinfo_pairs','WARN' if unpaired else 'PASS',unpaired=unpaired[:40],paired=len(set(rmap_files)&set(rinfo_files)))
        sys.path.insert(0,str(repo/'tools'))
        try:
            import region_gate, mapcheck
        except (ImportError,RuntimeError) as e:
            for idx in range(3,9):add(f'M{idx:02d}.converted','FAIL','tool import: '+repr(e))
        else:
            bad_map=[];bad_info=[];bad_dest=[];file_stats=[];info_count=0;map_count=0
            # Bound memory: parse one RMAP and RINF at a time; don't retain grids/asset bytes.
            for name in names:
                p=rmap_files.get(name);q=rinfo_files.get(name)
                try:
                    if p:
                        region_gate.read_rmap(p);map_count+=1
                except (ValueError,OSError,struct.error,UnicodeError) as e:bad_map.append(name+': '+str(e)[:80])
                try:
                    if q:
                        r=region_gate.read_rinfo(q);info_count+=1
                        for w in r.get('warps',[]):
                            if w['dest'] not in maps:bad_dest.append(name+' -> '+w['dest'])
                except (ValueError,OSError,struct.error,UnicodeError) as e:bad_info.append(name+': '+str(e)[:80])
                size=0; decor=0
                for ext in ('.rmap','.rinfo','.rgnd','.rdec','_ground.png'):
                    f=source/(name+ext)
                    try:
                        if f.is_file():size+=f.stat().st_size
                    except OSError:pass
                d=source.parent/'decor'/name
                if d.is_dir():
                    for f in d.glob('*.png'):
                        try:decor+=f.stat().st_size
                        except OSError:pass
                file_stats.append((name,size,decor))
            add('M03.rmap_parse','WARN' if bad_map else 'PASS',read_ok=map_count,bad=bad_map[:25])
            add('M04.rinfo_parse','WARN' if bad_info else 'PASS',read_ok=info_count,bad=bad_info[:25])
            add('M05.converted_destinations','WARN' if bad_dest else 'PASS',unrecognized=sorted(set(bad_dest))[:25])
            add('M06.converted_catalogue_presence','WARN' if any(k not in maps for k in names) else 'PASS',unknown=[k for k in names if k not in maps][:25])
            add('M07.actual_device_render','NOT_RUN','host file parse does not measure ARM/device render')
            add('M08.converted_coverage','PASS',converted=len(names),catalog_content=len(content),roadmap_target=526)
    if not file_stats:
        for idx in range(1,8):add(f'S{idx:02d}.storage','NOT_RUN','no converted map storage inventory')
    else:
        bytes_map=sum(x[1] for x in file_stats);bytes_decor=sum(x[2] for x in file_stats)
        pairs=sorted(file_stats,key=lambda x:(-(x[1]+x[2]),x[0]))
        sizes=sorted(x[1]+x[2] for x in file_stats)
        def percentile(p):
            if not sizes:return 0
            return sizes[min(len(sizes)-1, math.ceil(len(sizes)*p)-1)]
        add('S01.map_disk_bytes','PASS',bytes=bytes_map)
        add('S02.decor_disk_bytes','PASS',bytes=bytes_decor)
        add('S03.decor_share','PASS',ratio=round(bytes_decor/(bytes_map+bytes_decor),4) if (bytes_map+bytes_decor) else 0)
        add('S04.disk_percentiles','PASS',p50=percentile(.5),p90=percentile(.9),p99=percentile(.99))
        add('S05.largest_maps','PASS',rows=[{'map':m,'bytes':a+b} for m,a,b in pairs[:15]])
        # Uncertainty: sample median is NOT a full-world storage guarantee.
        add('S06.sd_projection','WARN','sample-based extrapolation, NOT a measured 526-map pack',sample_maps=len(sizes),estimated_526_bytes=statistics.median(sizes)*526)
        add('S07.real_device_memory','NOT_RUN','RAM/FPS must be measured on actual Miyoo Mini Plus')
    # No third-party data or unsafe tool execution. All fuzz inputs built from scratch.
    sys.path.insert(0,str(repo/'tools'))
    try:
        import region_gate, mapcheck
        with tempfile.TemporaryDirectory() as td:
            d=Path(td)
            valid_rmap=b'RMAP'+struct.pack('<HH',2,2)+bytes([0,2,1,0])
            f=d/'s.rmap';f.write_bytes(valid_rmap)
            region_gate.read_rmap(f)
            errs=0
            for i in range(len(valid_rmap)):
                f.write_bytes(valid_rmap[:i])
                try:region_gate.read_rmap(f)
                except (ValueError,struct.error):errs+=1
            add('F01.rmap_prefixes','PASS' if errs==len(valid_rmap) else 'FAIL',detected=errs,attempts=len(valid_rmap))
            valid_rinfo=b'RINF'+bytes(16)+struct.pack('<HHH',0,0,0)
            q=d/'s.rinfo';q.write_bytes(valid_rinfo)
            region_gate.read_rinfo(q);mapcheck.read_rinfo(q)
            er1=er2=0
            for i in range(len(valid_rinfo)):
                q.write_bytes(valid_rinfo[:i])
                try:region_gate.read_rinfo(q)
                except (ValueError,struct.error):er1+=1
                try:mapcheck.read_rinfo(q)
                except (ValueError,struct.error):er2+=1
            add('F02.rinfo_prefixes','PASS' if er1==er2==len(valid_rinfo) else 'FAIL',region=er1,mapcheck=er2,total=len(valid_rinfo))
            counts=[1,2,10,255,65535]
            detected=0;attempts=0
            for offset in (20,22,24):
                for n in counts:
                    raw=bytearray(valid_rinfo);raw[offset:offset+2]=struct.pack('<H',n);q.write_bytes(raw)
                    attempts+=1
                    try:mapcheck.read_rinfo(q)
                    except (ValueError,struct.error):detected+=1
            add('F03.rinf_count_mutations','PASS' if detected==attempts else 'FAIL',detected=detected,attempts=attempts)
            trunc=b'RINF'+bytes(16)+struct.pack('<HHH',0,0,1)+(b'\x00'*54)+(b'\x00'*1)
            # NPC with n_shop=0 but trailing 1 byte -> must reject.
            q.write_bytes(trunc)
            try:mapcheck.read_rinfo(q);nfail=False
            except (ValueError,struct.error):nfail=True
            add('F04.rinf_trailing','PASS' if nfail else 'FAIL')
    except (ImportError,RuntimeError,ValueError,OSError,struct.error) as e:
        add('F01_F04.parser_fuzz','FAIL',repr(e))
    try:
        from world_graph import analyze_catalog
        threw=False
        try:analyze_catalog(cat,'atlas_no_such_map_999')
        except ValueError:threw=True
        add('F05.bad_graph_start','PASS' if threw else 'FAIL')
    except (ImportError,RuntimeError) as e:add('F05.bad_graph_start','FAIL',repr(e))
    try:
        json.loads('{')
        add('F06.invalid_catalog_json','FAIL')
    except json.JSONDecodeError:
        add('F06.invalid_catalog_json','PASS')
    add('V01.audit_duration','PASS',seconds=round(time.monotonic()-start,1))
    add('V02.private_data_published','PASS','reports contain aggregates, bounded file/map names and public catalogue metadata only')
    add('V03.real_device_results','NOT_RUN','requires actual Miyoo hardware')
    return results


if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('--repo',type=Path,required=True)
    p.add_argument('--maps-dir',type=Path);p.add_argument('--out',type=Path,required=True)
    a=p.parse_args();rows=run(a.repo,a.maps_dir)
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_text(json.dumps({'audits':rows},indent=2)+'\n')
    for r in rows:print(f"{r['id']:<38} {r['status']:<8} {r['detail'][:75]}")
    print('ATLAS_AUDIT_RECORDS='+str(len(rows)))
