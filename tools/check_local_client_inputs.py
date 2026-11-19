#!/usr/bin/env python3
"""Validate private runtime inputs without downloading or copying them. 77=missing, 1=invalid, 0=verified."""
import argparse,hashlib,json
from pathlib import Path,PurePosixPath

def check(root,manifest,all_inputs=False):
 root=Path(root).resolve();missing=[];invalid=[];checked=0;seen=set()
 for item in manifest['files']:
  name=item['path'];p=PurePosixPath(name)
  if p.is_absolute() or '..' in p.parts or '.git' in p.parts or str(p)!=name or name in seen or '\\' in name:raise ValueError('unsafe/duplicate path')
  seen.add(name)
  if not all_inputs and not (name.startswith('data/conv/') and p.suffix in ('.mp3','.wav')):continue
  checked+=1;target=root/name
  if not target.resolve().is_relative_to(root) or target.is_symlink():invalid.append(name);continue
  if not target.is_file():missing.append(name);continue
  if hashlib.sha256(target.read_bytes()).hexdigest()!=item['sha256']:invalid.append(name)
 if checked==0:raise ValueError('empty input set')
 return {'status':'FAIL' if invalid else ('BLOCKED' if missing else 'PASS'),'checked':checked,'missing':missing,'invalid':invalid}
def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--root',type=Path,default=Path(__file__).resolve().parent.parent);parser.add_argument('--all',action='store_true',help='also check raw reconversion inputs');args=parser.parse_args()
 try:
  result=check(args.root,json.loads((args.root/'docs/local-client-inputs.json').read_text()),args.all);print(json.dumps(result,indent=2));return 1 if result['invalid'] else (77 if result['missing'] else 0)
 except (ValueError,KeyError,OSError,TypeError) as e:print(json.dumps({'status':'FAIL','error':str(e)}));return 1
if __name__=='__main__':raise SystemExit(main())
