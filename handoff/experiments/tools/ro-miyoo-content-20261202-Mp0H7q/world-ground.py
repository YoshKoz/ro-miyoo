from pathlib import Path
import csv
import json
import struct
import sys
from PIL import Image
from ro_convert import Reader, cmd_gnd

state=Path(sys.argv[1])
batch=int(sys.argv[2])
roots=[state/"world-dependencies"]+sorted((state/"world-dependency-batches").glob("[0-9][0-9]"))+sorted((state/"world-recovery").iterdir())
with (state/"world-source.tsv").open() as f:
    rows=list(csv.DictReader(f,delimiter="\t"))
out=state/"world-runtime"/"maps"
for row in rows[batch*20:batch*20+20]:
    name=row["map"]
    src=row["source"]
    manifest=next((root/src/"manifest.json" for root in roots if (root/src/"manifest.json").is_file()),None)
    try:
        if manifest is None:
            raise ValueError(f"{src} has no dependency manifest")
        data=json.loads(manifest.read_text())
        gnd=manifest.parent/data["files"]["gnd"]
        r=Reader(gnd.read_bytes())
        if r.take("4s") != b"GRGN":
            raise ValueError("invalid GND signature")
        r.skip(14)
        count,n=r.take("II")
        names=[r.take(f"{n}s").split(b"\0")[0].decode("euc-kr").replace("\\","/").lower() for _ in range(count)]
        textures={k.lower():v for k,v in data["textures"].items()}
        missing=sorted({n for n in names if n not in textures or not (manifest.parent/textures[n]).is_file()})
        if missing:
            raise ValueError("missing ground texture: "+", ".join(missing))
        cmd_gnd(str(gnd),str(manifest),str(out/name))
        g=(out/f"{name}.rgnd").read_bytes()
        w,h,aw,ah=struct.unpack_from("<4H",g,4)
        rw,rh=struct.unpack_from("<HH",(out/f"{name}.rmap").read_bytes(),4)
        if g[:4]!=b"RGND" or len(g)!=12+20*w*h or (w*2,h*2)!=(rw,rh):
            raise ValueError(f"RGND/GAT dimension mismatch: {w}x{h} vs {rw}x{rh}")
        with Image.open(out/f"{name}_ground.png") as atlas:
            if atlas.size!=(aw,ah):
                raise ValueError("atlas dimension mismatch")
            atlas.verify()
        print("GROUND",name,"PASS",f"{w}x{h}",sep="\t",flush=True)
    except (OSError,ValueError,UnicodeError,struct.error) as error:
        print("GROUND",name,"FAIL",str(error),sep="\t",flush=True)
