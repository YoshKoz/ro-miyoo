import os,sys,struct,hashlib
from collections import Counter, deque
from pathlib import Path
sys.path.insert(0,str(Path.cwd()/'tools'))
import ro_npc,region_gate as rg
ra=Path.home()/'ro-data/rathena'
maps=('prontera','prt_in','prt_fild02','izlude','prt_church','prt_castle')
env=ro_npc.Env(ra)
fixed=ro_npc.renewal_layout_coords(ra)
_,source=ro_npc.collect(env,set(maps))
def load(m):
    p=Path('assets/maps')/f'{m}.rmap'; w,h,walk=rg.read_rmap(p)
    area=rg.label_areas(w,h,walk); big=Counter(x for x in area if x>=0).most_common()
    return w,h,walk,area,big,hashlib.sha256(p.read_bytes()).hexdigest()
for m in maps:
    w,h,walk,area,big,sig=load(m)
    print(m,w,h,sig,big[:6])
    print("warps", [(v['x'], h-1-v['y'], v['dest']) for v in rg.read_rinfo(Path(f'assets/maps/{m}.rinfo'))['warps']])
    if m=='izlude':
        for name,(mp,x,y,d) in sorted(fixed.items(),key=lambda z:z[1]):
            if mp!='izlude': continue
            if name in {'mailbox#iz','airship staff#izlude','sailor#izlude','bonne#izlude','charfri#izlude','dega#izlude','red#izlude','cebalis#izlude','honeymoon helper#izlude','magazine dealer kenny#iz','bullet dealer tony#iz','mercenary manager#sword','promotional staff#iz','edgar#izlude','scamp#iz'}:
                print(name,(x,y),area[(h-1-y)*w+x],d)
        for t in source:
            if t[0]=='izlude':
                x,y=t[1:3]
                print("source",t[4],(x,y),area[(h-1-y)*w+x],t[8])
