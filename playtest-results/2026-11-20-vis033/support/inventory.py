from pathlib import Path
import json,hashlib,sys,struct,datetime,collections
repo=Path('/home/g14-user1/vis033-camera-decor');sys.path.insert(0,str(repo/'tools'));import ro_decor
root=repo/'data/rawmaps';public=[];private={};model_cache={};input_hashes={}
for path in sorted(root.glob('*/manifest.json')):
 man=json.loads(path.read_text());base=path.parent;missing=[]
 files={k:base/v for k,v in man['files'].items()}
 for k,p in files.items():
  if not p.is_file():missing.append({'kind':k,'file':str(p)})
 models={k:base/v for k,v in man['models'].items()};textures={k:base/v for k,v in man['textures'].items()}
 for kind,paths in [('model',models),('texture',textures)]:
  for name,p in paths.items():
   if not p.is_file():missing.append({'kind':kind,'file':str(p),'name':name})
   elif str(p.resolve()) not in input_hashes:input_hashes[str(p.resolve())]=hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
 for p in [path,*files.values()]:
  if p.is_file():input_hashes[str(p.resolve())]=hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
 supported=unsupported=0;errors={}
 for name,p in models.items():
  if not p.is_file():continue
  key=str(p.resolve())
  if key not in model_cache:
   try:
    model=ro_decor.parse_rsm(p.read_bytes());model_cache[key]={'ok':True,'extent':ro_decor.model_extent(model),'nodes':len(model['nodes'])}
   except (ValueError,struct.error,IndexError) as error:model_cache[key]={'ok':False,'error':str(error)}
  if model_cache[key]['ok']:supported+=1
  else:unsupported+=1;errors[name]=model_cache[key]['error']
 instances=ro_decor.rsw_models(files['rsw'].read_bytes()) if files.get('rsw') and files['rsw'].is_file() else []
 filters=collections.Counter();kept=0
 for name,pos,rot,scale in instances:
  if not any(name.startswith(p) for p in ['나무잡초꽃/','외부소품/','프론테라/','내부소품/']):filters['outside_default_prefix']+=1
  elif '이즈루드' in name:filters['default_exclude']+=1
  elif name.lower() not in {n.lower() for n in models}:filters['missing_manifest_model']+=1
  else:kept+=1
 conv=repo/'data/conv/maps'/(man['map']+'.rdec');types=placements=0
 if conv.is_file():blob=conv.read_bytes();types,placements=struct.unpack_from('<HH',blob,4)
 row={'map':man['map'],'models':len(models),'textures':len(textures),'source_missing':len(missing),'supported_rsm':supported,'unsupported_rsm':unsupported,'source_instances':len(instances),'default_prefix_candidates':kept,'default_filtered':dict(filters),'current_decor_types':types,'current_decor_instances':placements,'manifest_sha256':hashlib.file_digest(path.open('rb'),'sha256').hexdigest()}
 public.append(row);private[man['map']]={'summary':row,'missing':missing,'unsupported':errors,'models':{n:{'path':str(p),'analysis':model_cache.get(str(p.resolve()))} for n,p in models.items()}}
source='4d9a5a1da3f732d01ca74cbbbff5c4befd469603';out=Path('outputs/vis033');out.mkdir(exist_ok=True)
summary={'source':source,'at_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'maps':public,'map_count':len(public),'distinct_model_files':len(model_cache),'missing_sources_total':sum(r['source_missing'] for r in public),'limits':'inventory/parse only; filtering is historical behavior, not proof every model should be restored or physically correct'}
(out/'source-summary.json').write_text(json.dumps(summary,indent=2));(out/'private-source-inventory.json').write_text(json.dumps(private,indent=2));(out/'private-input-sha256.json').write_text(json.dumps(input_hashes,indent=2))
print(json.dumps(summary,indent=2))
