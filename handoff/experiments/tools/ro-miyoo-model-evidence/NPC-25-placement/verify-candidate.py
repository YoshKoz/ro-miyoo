from collections import defaultdict
from pathlib import Path
import struct
import sys
from region_gate import read_rinfo
from test_ro_npc import read_rnpc

source,fixed=map(Path,sys.argv[1:])
rules=defaultdict(list)
for line in Path("catalog/npc-placements.tsv").read_text().splitlines():
    if not line or line.startswith("#"):
        continue
    name,layer,npc,x,y,nx,ny,_=line.split("\t")
    rules[name,layer].append((npc,int(x),int(y),None if nx=="-" else (int(nx),int(ny))))
checked=0
for (m,layer),targets in rules.items():
    ext="rnpc" if layer=="script" else "rinfo"
    old=source/f"{m}.{ext}"
    new=fixed/old.name
    _,height=struct.unpack_from("<HH",(source/f"{m}.rmap").read_bytes(),4)
    a=old.read_bytes()
    b=new.read_bytes()
    expected=bytearray(a)
    if layer=="script":
        code,npcs=read_rnpc(old)
        new_code,new_npcs=read_rnpc(new)
        assert code==new_code and len(npcs)==len(new_npcs)
        start=len(a)-len(npcs)*25
        for name,x,y,target in targets:
            matches=[i for i,n in enumerate(npcs) if (n["name"],n["x"],n["y"])==(name,x,height-1-y)]
            assert len(matches)==1, (m,name,matches)
            i,=matches
            off=start+25*i
            if target:
                nx,ny=target
                struct.pack_into("<HH",expected,off,nx,height-1-ny)
            else:
                assert npcs[i]["sprite"]
                assert new_npcs[i]["name"]==name and not new_npcs[i]["sprite"]
                struct.pack_into("<H",expected,off+7,0xFFFF)
            checked+=1
    else:
        info=read_rinfo(old)
        assert read_rinfo(new)==info
        start=24+20*info["spawns"]+28*len(info["warps"])+2
        for name,x,y,target in targets:
            matches=[]
            off=start
            for _ in range(info["npcs"]):
                cell=struct.unpack_from("<HH",a,off)
                label=a[off+5:off+29].split(b"\0",1)[0].decode("ascii")
                if label==name and cell==(x,height-1-y):
                    assert a[off+53]>0
                    matches.append(off)
                off+=54+2*a[off+53]
            assert len(matches)==1 and off==len(a)
            nx,ny=target
            struct.pack_into("<HH",expected,matches[0],nx,height-1-ny)
            checked+=1
    assert b==expected,m
    print(f"PASS {m}.{ext}: {len(targets)} intended edits only")
assert checked==25
print("PASS all 25 exact edits; script records, bytecode, shops, and other metadata preserved")
