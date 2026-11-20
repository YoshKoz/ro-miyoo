from pathlib import Path
import os,sys,json,subprocess,re,tempfile,zipfile
sys.path.insert(0,'/home/g14-user1/vis033-camera-decor/tools');import playtest_kit as k
repo=Path('/home/g14-user1/vis033-camera-decor');kit=Path('/home/g14-user1/vis033-private/20261120/candidate-handoff-final/playtest-kit');assets=repo/'assets';helper=repo/'build/playtest_fixture'
k.init(type('Args',(),dict(repo=str(repo),assets=str(assets),helper=str(helper),out=str(kit)))())
meta=k.read(kit/'kit.json');app=repo/'build/ROMiyoo-playtest/App/ROMiyoo';readelf=os.environ['MIYOO_CROSS']+'readelf'
outputs={flag:subprocess.run([readelf,flag,str(app/'ro_miyoo')],capture_output=True,text=True,check=True).stdout for flag in ('-h','-A','-l','-d')}
k.require('ARM' in outputs['-h'] and 'hard-float' in outputs['-h'] and re.search(r'Tag_CPU_arch:\s+v7\b',outputs['-A']),'wrong target CPU/ABI')
k.require('/lib/ld-linux-armhf.so.3' in outputs['-l'],'wrong loader')
pattern=re.search(r"^DEVICE_LIBS='([^']+)'",(repo/'build.sh').read_text(),re.M)[1];closure=[]
for file in [app/'ro_miyoo',*sorted((app/'lib').iterdir())]:
 data=subprocess.run([readelf,'-d',str(file)],capture_output=True,text=True,check=True).stdout
 needed=re.findall(r'\(NEEDED\).*?\[(.*?)\]',data)
 k.require(all(re.search(pattern,n) or (app/'lib'/n).is_file() for n in needed),'missing packaged dependency for '+file.name)
 closure.append({'file':file.name,'NEEDED':needed})
record={'commit':meta['source']['commit'],'tree':meta['source']['tree'],'clean':True,'asset_inventory_sha256':meta['asset_inventory_sha256'],'ro_version':meta['source']['commit'],
 'compiler':subprocess.run([os.environ['MIYOO_CROSS']+'gcc','--version'],capture_output=True,text=True,check=True).stdout.splitlines()[0],
 'sdk_pins':'toolchain/miyoo-sdk-lock.json SHA256='+k.digest(repo/'toolchain/miyoo-sdk-lock.json')['sha256']+'; pinned source/compiler/lib identities verified by setup_wsl.py',
 'commands':'Exact source '+meta['source']['commit']+'; EXTRA_CFLAGS=-Werror bash build.sh arm; RO_VERSION=full source bash build.sh package; complete argv/times/exits/raw logs recorded by test runner',
 'readelf':json.dumps(outputs),'library_closure':json.dumps(closure)}
receipt=kit.parent/'build-record.json';k.write(receipt,record)
k.bind(type('Args',(),dict(kit=kit,binary=repo/'build/ro_miyoo',package=repo/'build/ROMiyoo-playtest.zip',build_record=receipt))())
k.require(k.app_identity(app)==k.expected_app(kit),'actual packaged runtime identity mismatch')
# A real candidate can be prepared for a physical session; no buttons/game are started here.
before=k.inventory(app)
k.begin(type('Args',(),dict(kit=kit,app=app,session='prepared-not-played',fixture='new-character'))())
k.require(k.inventory(app)==before,'begin changed actual package')
report=k.validate(kit);k.require(report['status']=='BLOCKED' and 'ARM candidate not bound' not in report['pending'],'real candidate binding failed or physical tests invented')
print(json.dumps({'source':meta['source'],'binary':k.digest(repo/'build/ro_miyoo'),'package':k.digest(repo/'build/ROMiyoo-playtest.zip'),'closure':closure,'actual_binding':'PASS','physical':'NOT RUN','validator':report},indent=2))
print('REAL_ARM_PACKAGE_AND_PLAYTEST_KIT PASS; no device execution')
