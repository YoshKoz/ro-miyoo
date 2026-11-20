from pathlib import Path
import sys,json,time
r=Path('/home/g14-user1/vis033-camera-decor');sys.path.insert(0,str(r/'tools'));import ro_decor as d
out=Path('/home/g14-user1/vis033-private/20261120/pilot');out.mkdir(exist_ok=False);rows=[]
for m,prefix in [('prontera','프론테라/무기점'),('prontera','프론테라/대성당'),('prt_fild08','프론테라/성_앞문'),('prt_in','내부소품/도구점펌프')]:
 p=r/'data/rawmaps'/m/'manifest.json';man=json.loads(p.read_text());modelpath=next((p.parent/v) for n,v in man['models'].items() if n.startswith(prefix));model=d.parse_rsm(modelpath.read_bytes());tex={k.replace('\\','/').lower():p.parent/v for k,v in man['textures'].items()};views=[]
 for yaw in range(8):
  start=time.monotonic();im,anchor,_=d.render_model(model,lambda n:tex.get(n.lower()),2.0,view_step=yaw);file=out/f'{m}-{modelpath.stem}-{yaw}.png';im.save(file);views.append({'yaw':yaw,'w':im.width,'h':im.height,'anchor':anchor,'rgb565_bytes':im.width*im.height*2,'png_bytes':file.stat().st_size,'seconds':time.monotonic()-start})
 rows.append({'map':m,'model':prefix,'views':views});print(prefix,flush=True)
(out/'budget.json').write_text(json.dumps(rows,indent=2))
