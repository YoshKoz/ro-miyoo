#!/usr/bin/env python3
"""Validate private runtime inputs without downloading or copying them. 77=missing, 1=invalid, 0=verified."""
import argparse,hashlib,json,re
from pathlib import Path,PurePosixPath

def sha256_file(path):
 digest=hashlib.sha256()
 with Path(path).open('rb') as stream:
  for block in iter(lambda:stream.read(65536),b''):digest.update(block)
 return digest.hexdigest()

def validate_path(name):
 p=PurePosixPath(name)
 if not name or '\\' in name or '\0' in name or p.is_absolute() or '..' in p.parts or '.git' in p.parts or str(p)!=name or not name.startswith(('data/raw/','data/conv/')) or len(p.parts)<3:
  raise ValueError('unsafe input path')
 return p

def safe_target(root,name):
 validate_path(name)
 root=Path(root).resolve();target=root/name
 for component in [target,*target.parents]:
  if component==root:break
  if component.is_symlink():raise ValueError('symlink input path')
 if not target.resolve().is_relative_to(root):raise ValueError('input escapes root')
 return target

def validate_manifest(manifest):
 if not isinstance(manifest,dict) or not isinstance(manifest.get('files'),list) or not manifest['files']:
  raise ValueError('manifest must contain a nonempty files list')
 seen=set()
 for item in manifest['files']:
  if not isinstance(item,dict) or set(item)-{'path','sha256','size'}:
   raise ValueError('invalid manifest entry')
  if not isinstance(item.get('path'),str) or not isinstance(item.get('sha256'),str) or not re.fullmatch('[0-9a-f]{64}',item['sha256']):
   raise ValueError('entry requires a path and lowercase SHA-256')
  validate_path(item['path'])
  if item['path'] in seen:raise ValueError('duplicate input path')
  seen.add(item['path'])
  if 'size' in item and (type(item['size']) is not int or item['size']<0):
   raise ValueError('size must be a nonnegative integer')

def check(root,manifest,all_inputs=False):
 validate_manifest(manifest)
 root=Path(root).resolve();missing=[];invalid=[];checked=0;seen=set()
 for item in manifest['files']:
  name=item['path'];p=PurePosixPath(name)
  if p.is_absolute() or '..' in p.parts or '.git' in p.parts or str(p)!=name or name in seen or '\\' in name:raise ValueError('unsafe/duplicate path')
  seen.add(name)
  if not all_inputs and not (name.startswith('data/conv/') and p.suffix in ('.mp3','.wav')):continue
  checked+=1
  try:target=safe_target(root,name)
  except (ValueError,OSError,RuntimeError):invalid.append(name);continue
  if not target.is_file():missing.append(name);continue
  if ('size' in item and target.stat().st_size!=item['size']) or sha256_file(target)!=item['sha256']:invalid.append(name)
 if checked==0:raise ValueError('empty input set')
 return {'status':'FAIL' if invalid else ('BLOCKED' if missing else 'PASS'),'checked':checked,'missing':missing,'invalid':invalid}
def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--root',type=Path,default=Path(__file__).resolve().parent.parent);parser.add_argument('--all',action='store_true',help='also check raw reconversion inputs');args=parser.parse_args()
 try:
  result=check(args.root,json.loads((args.root/'docs/local-client-inputs.json').read_text()),args.all);print(json.dumps(result,indent=2));return 1 if result['invalid'] else (77 if result['missing'] else 0)
 except (ValueError,KeyError,OSError,TypeError) as e:print(json.dumps({'status':'FAIL','error':str(e)}));return 1
if __name__=='__main__':raise SystemExit(main())
