#!/usr/bin/env python3
"""Plan/stage private inputs locally. No downloads, overwrite, Git add, or model execution."""
import argparse,hashlib,json,os,tempfile
from pathlib import Path
from check_local_client_inputs import check, validate_manifest, safe_target, sha256_file

def stage(source,root,manifest,apply=False,all_inputs=False):
 source=Path(source).resolve();root=Path(root).resolve();validate_manifest(manifest)
 prerequisite=check(source,manifest,all_inputs)
 if prerequisite['status']!='PASS':return {**prerequisite,'copied':[]}
 pending=[]
 for item in manifest['files']:
  name=item['path']
  if not all_inputs and not(name.startswith('data/conv/') and Path(name).suffix in ('.mp3','.wav')):continue
  try:target=safe_target(root,name)
  except (ValueError,OSError,RuntimeError):return {'status':'FAIL','reason':'unsafe destination '+name,'copied':[]}
  if target.exists():
   if not target.is_file() or sha256_file(target)!=item['sha256']:return {'status':'FAIL','reason':'refuse overwrite '+name,'copied':[]}
  else:pending.append(item)
 if not apply:return {'status':'READY','planned':[p['path'] for p in pending],'copied':[]}
 copied=[]
 for item in pending:
  name=item['path'];target=safe_target(root,name);target.parent.mkdir(parents=True,exist_ok=True);temporary=None
  try:
   # Recheck after creating parents. A hard-link publish cannot overwrite any existing target.
   target=safe_target(root,name)
   fd,temporary=tempfile.mkstemp(prefix='.local-input-',dir=target.parent)
   digest=hashlib.sha256()
   with os.fdopen(fd,'wb') as out, safe_target(source,name).open('rb') as inp:
    for block in iter(lambda:inp.read(65536),b''):digest.update(block);out.write(block)
    out.flush();os.fsync(out.fileno())
   if digest.hexdigest()!=item['sha256']:raise ValueError('source changed during copy')
   os.link(temporary,target);copied.append(name)
  except (OSError,ValueError,RuntimeError) as e:return {'status':'FAIL','reason':str(e),'copied':copied}
  finally:
   if temporary is not None:Path(temporary).unlink(missing_ok=True)
 return {'status':'PASS','copied':copied,'planned':[p['path'] for p in pending]}

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',required=True,type=Path);p.add_argument('--root',type=Path,default=Path(__file__).resolve().parent.parent);p.add_argument('--all',action='store_true');p.add_argument('--apply',action='store_true');a=p.parse_args()
 try:r=stage(a.source,a.root,json.loads((a.root/'docs/local-client-inputs.json').read_text()),a.apply,a.all)
 except (OSError,ValueError,TypeError,KeyError,RuntimeError) as e:r={'status':'FAIL','reason':str(e),'copied':[]}
 print(json.dumps(r,indent=2));return 77 if r['status']=='BLOCKED' else (1 if r['status']=='FAIL' else 0)
if __name__=='__main__':raise SystemExit(main())
