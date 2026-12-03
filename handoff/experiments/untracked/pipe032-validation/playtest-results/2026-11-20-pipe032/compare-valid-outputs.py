"""Compare complete valid synthetic 14-map outputs with the preserved converter."""
import hashlib,json,struct,subprocess,sys,tempfile
from pathlib import Path
if len(sys.argv)!=3:raise SystemExit('usage: compare.py BASELINE_RO_DB.py CANDIDATE_RO_DB.py')
baseline=Path(sys.argv[1]).resolve();candidate=Path(sys.argv[2]).resolve()
sys.path.insert(0,str(candidate.parent))
from ro_mob_scan import DEFAULT_MAPS
with tempfile.TemporaryDirectory() as tmp:
 root=Path(tmp);ra=root/'ra';(ra/'db/pre-re').mkdir(parents=True);(ra/'npc/pre-re/mobs').mkdir(parents=True)
 body=[{'Id':2000+i,'Name':'Original fixture '+str(i),'AegisName':'FIXTURE_'+str(i)} for i in range(14)]
 (ra/'db/pre-re/mob_db.yml').write_text(json.dumps({'Body':body}))
 for name in ['item_db_usable.yml','item_db_etc.yml','item_db_equip.yml']:(ra/'db/pre-re'/name).write_text(json.dumps({'Body':[]}))
 (ra/'npc/pre-re/mobs/fixture.txt').write_text(''.join(f'{m},1,1\tmonster\tFixture\t{2000+i},{i+1}\n' for i,m in enumerate(DEFAULT_MAPS)))
 mp3=root/'mp3.txt';mp3.write_text(''.join(f'{m}.rsw#bgm\\01.mp3#\n' for m in DEFAULT_MAPS));runs=[];outputs={}
 for label,converter in [('before',str(baseline)),('after',str(candidate))]:
  conv=root/label;(conv/'maps').mkdir(parents=True)
  for m in DEFAULT_MAPS:(conv/'maps'/f'{m}.rmap').write_bytes(b'RMAP'+struct.pack('<HH',4,4)+bytes(16))
  argv=[sys.executable,converter,'--rathena',str(ra),'--mp3table',str(mp3),'--conv',str(conv),*DEFAULT_MAPS]
  r=subprocess.run(argv,capture_output=True,text=True);runs.append({'label':label,'argv':argv,'exitcode':r.returncode,'stdout':r.stdout,'stderr':r.stderr});print(json.dumps(runs[-1]),flush=True)
  if r.returncode:raise SystemExit(1)
  outputs[label]={str(p.relative_to(conv)):hashlib.sha256(p.read_bytes()).hexdigest() for p in conv.rglob('*') if p.is_file() and p.suffix in ('.rdb','.rinfo','.txt')}
 result={'status':'PASS' if outputs['before']==outputs['after'] and len(outputs['after'])==20 else 'FAIL','generated_files':len(outputs['after']),'sha256':outputs}
 print(json.dumps(result,indent=2));raise SystemExit(0 if result['status']=='PASS' else 1)
