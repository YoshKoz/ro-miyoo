from pathlib import Path
import struct
import sys
a=Path(sys.argv[1]); sys.path.insert(0,str(a.parent/'tools'))
import ro_npc
from region_gate import WARP, SPAWN_SIZE
maps=("prontera","prt_fild02","prt_in","izlude","prt_church","prt_castle")
ra=Path.home()/'ro-data/rathena'
_, placed=ro_npc.collect(ro_npc.Env(ra),set(maps))
for m in maps:
    b=(a/'maps'/f'{m}.rmap').read_bytes(); w,h=struct.unpack_from('<HH',b,4)
    data=(a/'maps'/f'{m}.rnpc').read_bytes(); num=struct.unpack_from('<H',data,6)[0]; i=8; names=[]
    for _ in range(num):
        n=struct.unpack_from('<H',data,i)[0]; i+=2; names.append(data[i:i+n].decode()); i+=n
    i+=4+struct.unpack_from('<I',data,i)[0]; n=struct.unpack_from('<H',data,i)[0]; i+=2
    print(m,w,h)
    for k in range(n):
        xy=struct.unpack_from('<HHBHHHHIII',data,i+25*k)
        x,y,d,ni,si,xs,ys,click,ini,ont=xy
        if si!=65535 and b[8+y*w+x]&3 not in (0,2):
            name=names[ni]; ry=h-1-y
            candidates=[p for p in placed if p[0]==m and p[4]==name]
            nearest=sorted(((max(abs(px-x),abs(py-y)),abs(px-x)+abs(py-y),px,h-1-py) for py in range(h) for px in range(w) if b[8+py*w+px]&3 in (0,2)))[:10]
            print(k,name,names[si],'RA',x,ry,'touch',xs,ys,hex(ont),'tile',b[8+y*w+x]&3,'ref',[(p[1],p[2],p[8],p[9]) for p in candidates],'near',nearest)
    data=(a/'maps'/f'{m}.rinfo').read_bytes()
    i=22+SPAWN_SIZE*struct.unpack_from('<H',data,20)[0]
    i+=2+WARP.size*struct.unpack_from('<H',data,i)[0]
    n=struct.unpack_from('<H',data,i)[0];i+=2
    for k in range(n):
        x,y,d,name,spr,items=struct.unpack_from('<HHB24s24sB',data,i);i+=54+2*items
        if b[8+y*w+x]&3 not in (0,2): print("shop",x,h-1-y,name,spr,items)
