import argparse,json,subprocess,sys,tempfile
from pathlib import Path
sys.path.insert(0,'/work/tools');import playtest_kit as k
repo=Path('/work');exe=repo/'build/playtest_fixture';assets=repo/'assets'
base=Path(tempfile.mkdtemp(prefix='qa035-native-'));kit=base/'kit';public=base/'public'
def run(args,want=0):
 r=subprocess.run([sys.executable,'/work/tools/playtest_kit.py',*map(str,args)],capture_output=True,text=True)
 print('ARGV',args,'EXIT',r.returncode);print(r.stdout);print(r.stderr,file=sys.stderr)
 if r.returncode!=want:raise RuntimeError(f'expected {want}, got {r.returncode}')
run(['init','--repo',repo,'--assets',assets,'--helper',exe,'--out',kit])
k.require(k.read(kit/'build-record.template.json')['commit']==k.git(repo,'rev-parse','HEAD'),'receipt template source');fixtures=k.read(kit/'fixtures.json');k.require(set(fixtures)==set(k.FIXTURES)|{"truncated.dat"},'fixture identity list')
k.require(fixtures['shop-ready.dat']['snapshot']['volatile']['hp']<fixtures['shop-ready.dat']['snapshot']['volatile']['max_hp'],'not injured')
k.require(fixtures['knight.dat']['snapshot']['persistent']['job_id']==7 and fixtures['knight.dat']['snapshot']['persistent']['equipment'][0]==1116,'Knight/equipment')
k.require(fixtures['knight.dat']['snapshot']['expected']['bash_sp']==15,'level10 Bash cost')
k.require(fixtures['shop-ready.dat']['snapshot']['expected']['buy_price']==50,'actual current potion DB price changed; inspect before accepting')
route=k.read(kit/'routes.json');maps={m['name']:m for m in k.read(kit/'private-maps.json')['maps']}
for leg in route['legs']:
 m=maps[leg['map']];steps=leg['path'];k.require(steps[-1] in k.trigger_cells(leg['warp']),'route does not enter trigger')
 k.require(all(m['walk'][y][x]=='.' for x,y in steps),'blocked player-hitbox cell')
 k.require(all(abs(a[0]-b[0])+abs(a[1]-b[1])==1 for a,b in zip(steps,steps[1:])),'discontinuous route')
print('REAL_ROUTE',[(l['map'],l['path'][-1],l['warp']['dest']) for l in route['legs']])
for name in k.FIXTURES:
 doc=kit/(name+'.json')
 run(['snapshot','--kit',kit,'--helper',exe,'--assets',assets,'--save',kit/'fixtures'/name,'--out',doc])
 k.require(k.read(doc)['snapshot']==fixtures[name]['snapshot'],'independent native snapshot mismatch')
source=kit/'fixtures/truncated.dat';before=k.digest(source)
bad=subprocess.run([str(exe),'inspect',str(assets),str(source)],capture_output=True,text=True)
print('TRUNCATED_RAW_EXIT',bad.returncode,bad.stderr)
k.require(bad.returncode==1 and k.digest(source)==before,'corrupt-save refusal mutated input')
old=k.inventory(kit/'fixtures');again=subprocess.run([str(exe),'make',str(assets),str(kit/'fixtures')],capture_output=True,text=True)
print('OVERWRITE_RAW_EXIT',again.returncode,again.stderr)
k.require(again.returncode==1 and k.inventory(kit/'fixtures')==old,'existing fixtures overwritten')
run(['validate','--kit',kit],77);run(['export','--kit',kit,'--out',public]);run(['verify-public','--out',public],77)
k.require(not list(public.rglob('*.dat')) and not list(public.rglob('*.svg')) and not (public/'private-assets.json').exists(),'private data exported')
# A real host ELF is not a Miyoo binary, regardless of a plausible receipt.
meta=k.read(kit/'kit.json');record={**meta['source'],'clean':True,'asset_inventory_sha256':meta['asset_inventory_sha256'],'ro_version':meta['source']['commit'],
 'compiler':'negative host test only','sdk_pins':'negative host test only','commands':'negative host test only','readelf':'negative host test only','library_closure':'negative host test only'}
k.write(base/'negative-build-record.json',record)
run(['bind','--kit',kit,'--binary',exe,'--package',base/'not-created.zip','--build-record',base/'negative-build-record.json'],1)
k.require(not (kit/'binding.json').exists(),'host ELF accepted')
print('NATIVE_FIXTURES_AND_TRANSPORT PASS — no ARM or physical execution')
