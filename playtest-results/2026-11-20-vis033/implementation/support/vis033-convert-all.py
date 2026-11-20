from pathlib import Path
import shutil,subprocess,json,datetime,hashlib
r=Path('/home/g14-user1/vis033-camera-decor');out=Path('/home/g14-user1/vis033-private/20261120/candidate-assets');shutil.copytree('/home/g14-user1/pkg034-miyoo-ready/assets',out)
logs=out.parent/'conversion';logs.mkdir();rows=[]
for p in sorted((r/'data/rawmaps').glob('*/manifest.json')):
 args=['/home/g14-user1/pr81-pr82-test-tools/venv/bin/python',str(r/'tools/ro_decor.py'),str(p),'--out',str(out),'--views','8'];start=datetime.datetime.now(datetime.timezone.utc).isoformat();v=subprocess.run(args,capture_output=True);(logs/(p.parent.name+'.stdout')).write_bytes(v.stdout);(logs/(p.parent.name+'.stderr')).write_bytes(v.stderr);rows.append({'map':p.parent.name,'argv':args,'cwd':str(r),'start':start,'end':datetime.datetime.now(datetime.timezone.utc).isoformat(),'exit':v.returncode});(logs/'executions.json').write_text(json.dumps(rows,indent=2));print(p.parent.name,v.returncode,flush=True)
 if v.returncode:raise RuntimeError('conversion failed')
