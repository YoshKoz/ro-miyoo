import os,sys,struct
from collections import Counter
from pathlib import Path
sys.path.insert(0,str(Path.cwd()/'tools'))
import region_gate as rg
from test_ro_npc import read_rnpc
maps=Path('assets/maps')
loaded={}
for line in Path(sys.argv[1]).read_text().splitlines():
    m,kind,name,x,y,nx,ny=line.split('\t')
    if nx=='-': continue
    x,y,nx,ny=map(int,(x,y,nx,ny))
    if m not in loaded:
        w,h,walk=rg.read_rmap(maps/f'{m}.rmap')
        nodes=rg.label_areas(w,h,walk)
        _,npcs=read_rnpc(maps/f'{m}.rnpc')
        info=rg.read_rinfo(maps/f'{m}.rinfo')
        graph=rg.Region(maps,[p.stem for p in maps.glob('*.rmap')])
        reached=rg.reach(graph.edges(),rg.start_node(graph,'prontera'))
        loaded[m]=(w,h,nodes,npcs,info,reached)
    w,h,nodes,npcs,info,reached=loaded[m]
    row=h-1-ny
    label=nodes[row*w+nx]
    node=(m,label)
    warp=[v['dest'] for v in info['warps'] if abs(v['x']-nx)<=v['xs'] and abs(v['y']-row)<=v['ys']]
    matches=[n['name'] for n in npcs if n['x']==nx and n['y']==row]
    print(m,name,nx,ny,label,'reachable',node in reached,'warp',warp,'occupied',matches)
