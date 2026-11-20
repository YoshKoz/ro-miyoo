from pathlib import Path
import subprocess,json,os,datetime,sys,hashlib,shutil
repo=Path('/home/g14-user1/vis033-camera-decor');out=Path('/home/g14-user1/vis033-private/20261120/baseline-4d9a5a1d');out.mkdir(parents=True,mode=0o700)
assets=Path('/home/g14-user1/pkg034-miyoo-ready/assets');font=assets/'fonts/ro_font.ttf';rows=[]
env={**os.environ,'CC':'gcc','EXTRA_CFLAGS':'-Werror -DRO_VERSION="4d9a5a1da3f732d01ca74cbbbff5c4befd469603"','GIT_OPTIONAL_LOCKS':'0','PYTHONDONTWRITEBYTECODE':'1','SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'}
# No source/asset writes: build/ is ignored in own worktree; all frames/logs and disposable save paths are private.
argv=['bash','build.sh','host'];start=datetime.datetime.now(datetime.timezone.utc).isoformat()
r=subprocess.run(argv,cwd=repo,env=env,capture_output=True,text=True);(out/'build.stdout').write_text(r.stdout);(out/'build.stderr').write_text(r.stderr)
if r.returncode:raise RuntimeError('baseline host build failed: '+r.stderr)
for mapname in ['prontera','prt_fild08','prt_in']:
 for yaw in range(8):
  name=f'{mapname}-yaw{yaw}';case=out/name;case.mkdir()
  args=[str(repo/'build/ro_host'),'--map',str(assets/'maps'/(mapname+'.rmap')),'--assets',str(assets),'--font',str(font),'--new','--slot','0','--shot',str(case/'frame.ppm'),'--shot-ticks','0','--yaw',str(yaw),'--save-path',str(case/'disposable.dat'),'--no-perf']
  begin=datetime.datetime.now(datetime.timezone.utc).isoformat();r=subprocess.run(args,cwd=case,env=env,capture_output=True,text=True,timeout=30)
  (case/'stdout.log').write_text(r.stdout);(case/'stderr.log').write_text(r.stderr)
  row={'id':name,'map':mapname,'yaw':yaw,'argv':args,'cwd':str(case),'environment':{k:env[k] for k in ['SDL_VIDEODRIVER','SDL_AUDIODRIVER']},'start':begin,'end':datetime.datetime.now(datetime.timezone.utc).isoformat(),'exit':r.returncode,'status':'PASS' if r.returncode==0 and (case/'frame.ppm').is_file() else 'FAIL'}
  if (case/'frame.ppm').is_file():row['frame_sha256']=hashlib.file_digest((case/'frame.ppm').open('rb'),'sha256').hexdigest()
  rows.append(row);(out/'executions.json').write_text(json.dumps(rows,indent=2));print(name,row['status'],flush=True)
  if row['status']!='PASS':raise RuntimeError('baseline case failed; preserve logs')
# Standalone private contact sheets from measured host frames; original outputs remain unchanged.
from PIL import Image,ImageDraw
for mapname in ['prontera','prt_fild08','prt_in']:
 sheet=Image.new('RGB',(1280,1008),'#161616');draw=ImageDraw.Draw(sheet)
 for yaw in range(8):
  file=out/f'{mapname}-yaw{yaw}/frame.ppm';im=Image.open(file).convert('RGB');x=(yaw%2)*640;y=(yaw//2)*252
  sheet.paste(im.resize((320,240)),(x+160,y+12));draw.text((x+8,y+5),f'{mapname} yaw={yaw} ({yaw*45} deg)',fill='white')
 sheet.save(out/(mapname+'-contact.png'))
public={'source':'4d9a5a1da3f732d01ca74cbbbff5c4befd469603','kind':'host dummy-SDL baseline, not device measurements or physical play','private_root':str(out),'maps':3,'angles_per_map':8,'cases':len(rows),'all_succeeded':all(r['status']=='PASS' for r in rows),'frame_sha256':{r['id']:r['frame_sha256'] for r in rows},'assets_source':str(assets),'limits':'default spawn per map, shot-ticks0, no assertion that content is visually correct or that every building is on screen'}
Path('outputs/vis033/baseline-summary.json').write_text(json.dumps(public,indent=2));Path('outputs/vis033/baseline-executions.json').write_text(json.dumps(rows,indent=2))
print('BASELINE COMPLETE',out,flush=True)
