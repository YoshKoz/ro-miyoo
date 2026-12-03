#!/usr/bin/env python3
"""Trusted independent offline oracle for real RO data route audit; never provided to Aider."""
from __future__ import annotations
import argparse,collections,json,os,struct,subprocess,sys,tempfile
from pathlib import Path

WARP = struct.Struct('<4H16s2H')

def read_rinfo(path):
    b = Path(path).read_bytes()
    if len(b)<22 or b[:4]!=b'RINF': raise ValueError(f'bad RINF: {path.name}')
    p=20
    def u16():
        nonlocal p
        if p+2>len(b): raise ValueError('truncated u16')
        v,=struct.unpack_from('<H',b,p);p+=2;return v
    n=u16();p+=20*n
    if p>len(b):raise ValueError('truncated spawns')
    n=u16();warps=[]
    for _ in range(n):
        if p+WARP.size>len(b):raise ValueError('truncated warp')
        x,y,xs,ys,raw,dx,dy=WARP.unpack_from(b,p);p+=WARP.size
        dest=raw.split(b'\0')[0].decode('ascii','replace')
        warps.append({'x':x,'y':y,'xs':xs,'ys':ys,'dest':dest,'dx':dx,'dy':dy})
    n=u16()
    for _ in range(n):
        if p+54>len(b):raise ValueError('truncated NPC')
        shops=b[p+53];p+=54+2*shops
        if p>len(b):raise ValueError('truncated shop')
    if p!=len(b):raise ValueError('trailing data')
    return warps

def data_graph(directory):
    all_files=sorted(Path(directory).glob('*.rinfo'))
    names={f.stem for f in all_files if f.is_file() and not f.is_symlink() and (f.parent/(f.stem+'.rmap')).is_file()}
    if len(names)<3:raise ValueError('at least three real converted .rinfo + .rmap map pairs required')
    edges={}
    for name in sorted(names):edges[name]=[w['dest'] for w in read_rinfo(Path(directory)/(name+'.rinfo')) if w['dest'] in names]
    return edges

def reach(edges,start):
    if start not in edges:raise ValueError('unknown start map: '+start)
    seen={start};q=collections.deque([start])
    while q:
        for dest in edges[q.popleft()]:
            if dest not in seen:seen.add(dest);q.append(dest)
    return sorted(seen),sorted(set(edges)-seen)

def real_origin(edges):
    for candidate in ('prontera','prt_fild08','prt_in',*sorted(edges)):
        if candidate in edges and len(reach(edges,candidate)[0])>=2:return candidate
    raise ValueError('no source map with at least one converted outgoing warp')

def real_physical_route(directory):
    """Independent walkable area graph from raw files, not from candidate modules."""
    graph=data_graph(directory)
    all_names=sorted(graph)
    if len(all_names)>32:
        start='prontera' if 'prontera' in graph else real_origin(graph)
        seen={start};queue=collections.deque([start]);near=[]
        while queue and len(near)<32:
            now=queue.popleft();near.append(now)
            for nxt in graph[now]:
                if nxt not in seen:seen.add(nxt);queue.append(nxt)
        maps=near+ [name for name in all_names if name not in near][:32-len(near)]
        maps=sorted(maps)
    else:maps=all_names
    origin='prontera' if 'prontera' in maps else maps[0]
    areas={};warp={}
    for name in maps:
        b=(Path(directory)/(name+'.rmap')).read_bytes()
        if len(b)<8 or b[:4]!=b'RMAP':raise ValueError('invalid RMAP')
        w,h=struct.unpack_from('<HH',b,4)
        if w==0 or h==0 or len(b)!=8+w*h:raise ValueError('RMAP geometry mismatch')
        cells=b[8:];labels=[-1]*(w*h);cur=0
        for i in range(w*h):
            if (cells[i]&3) not in (0,2) or labels[i]>=0:continue
            labels[i]=cur;q=collections.deque([i])
            while q:
                j=q.popleft();x,y=j%w,j//w
                for xx in (x-1,x,x+1):
                    for yy in (y-1,y,y+1):
                        k=yy*w+xx
                        if 0<=xx<w and 0<=yy<h and (cells[k]&3) in (0,2) and labels[k]<0:
                            labels[k]=cur;q.append(k)
            cur+=1
        areas[name]=(w,h,labels)
        warp[name]=read_rinfo(Path(directory)/(name+'.rinfo'))
    if not any(n>=0 for n in areas[origin][2]):raise ValueError('start has no walkable cells')
    def cell_area(name,x,y):
        w,h,labels=areas[name];return labels[y*w+x] if 0<=x<w and 0<=y<h else -1
    links={}
    for m in maps:
        w,h,labels=areas[m]
        for z in warp[m]:
            dest=z['dest']
            if dest not in areas:continue
            da=cell_area(dest,z['dx'],z['dy'])
            if da<0:continue
            srcs={cell_area(m,x,y) for y in range(max(0,z['y']-z['ys']),min(h,z['y']+z['ys']+1))
                  for x in range(max(0,z['x']-z['xs']),min(w,z['x']+z['xs']+1))}-{ -1 }
            label=f"{m} {z['x']},{z['y']} -> {dest} {z['dx']},{z['dy']}"
            for src in srcs:links.setdefault((m,src),[]).append((label,(dest,da)))
    def bfs(start):
        prev={start:None};q=collections.deque([start])
        while q:
            now=q.popleft()
            for label,nxt in links.get(now,[]):
                if nxt not in prev:prev[nxt]=(now,label);q.append(nxt)
        return prev
    bases=[(origin,i) for i in set(areas[origin][2]) if i>=0]
    bases.sort(key=lambda t:-areas[origin][2].count(t[1]))
    for base in bases[:1]:
        prev=bfs(base)
        targets=sorted(set(m for m,a in prev if m!=origin))
        if targets:
            dest=targets[0];end=next(k for k in prev if k[0]==dest)
            path=[end];warps=[]
            while prev[path[-1]] is not None:
                parent,label=prev[path[-1]];warps.append(label);path.append(parent)
            return {'origin':origin,'target':dest,'maps':[m for m,a in reversed(path)],
                    'warps':list(reversed(warps)), 'selected_maps':maps,
                    'min_hops':len(warps)}
    # If prontera is separated but other maps are traversable, use their origin instead
    if origin=='prontera':
        for m in maps:
            if m==origin:continue
            labels=areas[m][2]
            for a in sorted(set(labels)-{-1},key=lambda i:-labels.count(i))[:1]:
                prev=bfs((m,a));dest=next((k for k in prev if k[0]!=m),None)
                if dest:
                    p=[dest];wrs=[]
                    while prev[p[-1]] is not None:
                        parent,label=prev[p[-1]];wrs.append(label);p.append(parent)
                    return {'origin':m,'target':dest[0], 'maps':[x[0] for x in reversed(p)],
                            'warps':list(reversed(wrs)),'selected_maps':maps}
    raise ValueError('no physically traversable real warp among converted map files')

def rinfo_payload(warps):
    b=bytearray(b'RINF'+bytes(16)+struct.pack('<H',0)+struct.pack('<H',len(warps)))
    for x,y,xs,ys,dest,dx,dy in warps:
        b.extend(WARP.pack(x,y,xs,ys,dest.encode('ascii')[:15].ljust(16,b'\0'),dx,dy))
    b.extend(struct.pack('<H',0))
    return b

def make_synthetic(where):
    maps=where/'maps';maps.mkdir()
    routes={'town':[(1,1,0,0,'field',1,1)],'field':[(1,1,0,0,'dungeon',1,1)],
            'dungeon':[(1,1,0,0,'town',1,1)],'island':[]}
    for name,wp in routes.items():
        (maps/(name+'.rmap')).write_bytes(b'RMAP'+struct.pack('<HH',4,4)+bytes(16))
        (maps/(name+'.rinfo')).write_bytes(rinfo_payload(wp))
    cat={'reference':{'rathena_commit':'test','grf_sha256':''},
         'totals':{'maps_content':4},'maps':{name:{'warps_out':[[w[0],w[1],w[4],w[5],w[6]] for w in wp],
         'spawns':[],'shops':[]} for name,wp in routes.items()}}
    (where/'catalog.json').write_text(json.dumps(cat))
    return maps,where/'catalog.json'

def run(cmd,cwd,timeout=140):
    try:return subprocess.run(cmd,cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,timeout=timeout)
    except subprocess.TimeoutExpired:raise AssertionError('CLI timed out')

def check_mapcheck(root,data):
    graph=data_graph(data);start=real_origin(graph);good,bad=reach(graph,start)
    scenarios=[]
    with tempfile.TemporaryDirectory() as temporary:
        d=Path(temporary);maps,cat=make_synthetic(d)
        for directory,catalog,s in ((maps,cat,'town'),(data,root/'catalog/world.json',start)):
            outfile=d/('out-'+s+'.json')
            cmd=['python3','-B',str(root/'tools/mapcheck.py'),'--catalog',str(catalog),'--conv',str(directory.parent),
                 '--reachable-from',s,'--json',str(outfile)]
            p=run(cmd,root)
            assert p.returncode in (0,1),('mapcheck rc',p.returncode,p.stderr[-1500:])
            assert outfile.is_file(),('missing mapcheck JSON',p.stderr[-800:])
            obj=json.loads(outfile.read_text())
            assert 'reachability' in obj,('missing reachability result',str(obj)[:1000])
            data2=data_graph(directory);expected=reach(data2,s)
            found=obj['reachability']
            assert found['start']==s,found
            assert found['reachable']==expected[0],(s,found,expected)
            assert found['unreachable']==expected[1],(s,found,expected)
            scenarios.append({'start':s,'maps':len(data2),'reachable':len(expected[0]),'unreachable':len(expected[1])})
        # Wrong start must fail closed; an absent map is never considered a reachable node.
        p=run(['python3','-B',str(root/'tools/mapcheck.py'),'--catalog',str(cat), '--conv',str(maps.parent),
               '--reachable-from','no_such_map'],root)
        assert p.returncode!=0,'unknown start accepted'
    return scenarios

def check_region_gate(root,data):
    route=real_physical_route(data)
    with tempfile.TemporaryDirectory() as temporary:
        d=Path(temporary);maps,cat=make_synthetic(d)
        for directory,origin,target,names,expected_maps,expected_warps in (
            (maps,'town','dungeon', ['town','field','dungeon','island'],
              ['town','field','dungeon'], ['town 1,1 -> field 1,1','field 1,1 -> dungeon 1,1']),
            (data,route['origin'],route['target'],route['selected_maps'],route['maps'],route['warps'])):
            outfile=d/('route-'+origin+'.json')
            p=run(['python3','-B',str(root/'tools/region_gate.py'),'--maps-dir',str(directory),
                   '--catalog',str(cat if directory==maps else root/'catalog/world.json'),
                   '--start',origin,'--trace-to',target,'--out',str(outfile),*names],root)
            assert p.returncode in (0,1,77),('region_gate rc',p.returncode,p.stderr[-1200:])
            assert outfile.is_file(),('missing region report',p.stderr[-1000:])
            obj=json.loads(outfile.read_text())
            traced=obj.get('route')
            assert isinstance(traced,dict),('missing route',obj.keys())
            assert traced.get('start')==origin and traced.get('target')==target,traced
            assert traced.get('reachable') is True,traced
            got_maps=traced.get('maps');got_warps=traced.get('warps')
            assert isinstance(got_maps,list) and isinstance(got_warps,list),traced
            assert got_maps[0]==origin and got_maps[-1]==target,traced
            assert len(got_warps)==len(got_maps)-1,traced
            assert all(isinstance(w,str) for w in got_warps),traced
            if directory==maps:
                assert got_maps==expected_maps,(got_maps,expected_maps)
                assert got_warps==expected_warps,(got_warps,expected_warps)
            else:
                # Independently validate that every emitted map transition matches an actual warp record.
                for a,b,w in zip(got_maps,got_maps[1:],got_warps):
                    real=read_rinfo(directory/(a+'.rinfo'))
                    assert any(x['dest']==b and f"{a} {x['x']},{x['y']} -> {b} {x['dx']},{x['dy']}"==w for x in real),(a,b,w)
                # For this chosen reachable target, route must not be absent or artificially long.
                assert len(got_warps)<=len(expected_warps)+6,('unexpectedly long route',traced)
        # Unreachable island should be an explicit, nonmisleading negative result.
        outfile=d/'unreachable.json'
        p=run(['python3','-B',str(root/'tools/region_gate.py'),'--maps-dir',str(maps),
               '--catalog',str(cat),'--start','town','--trace-to','island','--out',str(outfile),
               'town','field','dungeon','island'],root)
        assert outfile.is_file(),'unreachable route JSON not written'
        unreachable=json.loads(outfile.read_text()).get('route')
        assert isinstance(unreachable,dict) and unreachable.get('reachable') is False,unreachable
        assert unreachable.get('maps')==[] and unreachable.get('warps')==[],unreachable
    return {'origin':route['origin'],'target':route['target'],'real_warp_hops':len(route['warps'])}

def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('real_maps',type=Path)
    p.add_argument('--preflight',action='store_true');a=p.parse_args()
    src=a.source.resolve();maps=a.real_maps.resolve()
    assert src.is_dir() and maps.is_dir()
    graph=data_graph(maps);start=real_origin(graph);good,bad=reach(graph,start)
    physical=real_physical_route(maps)
    if a.preflight:
        print(json.dumps({'preflight':'PASS','maps':len(graph),'origin':start,
                          'map_graph_reachable':len(good),'map_graph_unreachable':len(bad),
                          'physical_route_from':physical['origin'],'physical_route_to':physical['target'],
                          'data':'real converted local files; bytes not exported'},sort_keys=True));return 0
    a1=check_mapcheck(src,maps)
    a2=check_region_gate(src,maps)
    print(json.dumps({'oracle':'PASS','mapcheck_scenarios':a1,'region_route':a2},sort_keys=True));return 0

if __name__=='__main__':
    try:sys.exit(main())
    except Exception as e:
        print('TRUSTED_ORACLE_FAIL:',repr(e),file=sys.stderr)
        sys.exit(42)
