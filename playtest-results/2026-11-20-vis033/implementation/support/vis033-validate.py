import subprocess,json,struct,hashlib
from pathlib import Path
from PIL import Image
repo=Path('/home/g14-user1/vis033-camera-decor');out=Path('/home/g14-user1/vis033-private/20261120');assets=out/'candidate-assets';rows=[]
for p in sorted((assets/'maps').glob('*.rdec')):
 r=subprocess.run([str(repo/'build/decor_cache'),'--validate',str(assets),p.stem],capture_output=True,text=True,env={**__import__('os').environ,'ASAN_OPTIONS':'detect_leaks=0'})
 (out/'conversion'/(p.stem+'.validate.stdout')).write_text(r.stdout);(out/'conversion'/(p.stem+'.validate.stderr')).write_text(r.stderr)
 if r.returncode: print(p.stem,r.stderr);raise SystemExit(r.returncode)
 row=json.loads(r.stdout);blob=p.read_bytes();off=8;nt,ni=struct.unpack_from('<HH',blob,4);files=[]
 for t in range(nt):
  n=struct.unpack_from('<H',blob,off)[0];off+=2
  for v in range(n):
   w,h,ax,ay,flags,fw,fd=struct.unpack_from('<7H',blob,off);off+=14
   if max(w,h)>1024:raise ValueError((p.stem,t,v,'must reconvert earlier one-view cap'))
   f=assets/'decor'/p.stem/(f'{t}-{v}.png' if n==8 else f'{t}.png');im=Image.open(f);im.verify();files.append(f)
 row['png_disk_bytes']=sum(f.stat().st_size for f in files);row['rdec_sha256']=hashlib.sha256(blob).hexdigest();rows.append(row);print(p.stem,row['view_files'],flush=True)
(out/'conversion/validation.json').write_text(json.dumps(rows,indent=2));print('ALL14',len(rows),sum(r['view_files'] for r in rows),flush=True)
