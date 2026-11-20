from pathlib import Path
import subprocess,os,json,datetime,hashlib,sys
R=Path('/home/g14-user1/vis033-camera-decor');O=Path('/home/g14-user1/vis033-private/20261120/final-checks');O.mkdir();rows=[]
ENV={**os.environ,'PATH':'/home/g14-user1/pr81-pr82-test-tools/venv/bin:'+os.environ['PATH'],'GIT_OPTIONAL_LOCKS':'0','PYTHONDONTWRITEBYTECODE':'1','SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','EXTRA_CFLAGS':'-Werror','FONT':str(R/'assets/fonts/ro_font.ttf'),'ASAN_OPTIONS':'detect_leaks=0'}
head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R,text=True).strip();tree=subprocess.check_output(['git','rev-parse','HEAD^{tree}'],cwd=R,text=True).strip();(O/'candidate.json').write_text(json.dumps({'commit':head,'tree':tree,'root':str(R)},indent=2))
files=[p for d in ['engine','tools','toolchain'] for p in (R/d).rglob('*') if p.is_file() and '__pycache__' not in str(p)]+[R/'build.sh'];hashes={str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files};(O/'source-sha256.json').write_text(json.dumps(hashes,indent=2))
def run(name,args,extra=None,cwd=R,allowed=(0,)):
 start=datetime.datetime.now(datetime.timezone.utc).isoformat();env={**ENV,**(extra or {})};p=subprocess.run(args,cwd=cwd,env=env,capture_output=True,timeout=600);(O/(name+'.stdout')).write_bytes(p.stdout);(O/(name+'.stderr')).write_bytes(p.stderr);row={'name':name,'argv':args,'cwd':str(cwd),'environment':{k:env[k] for k in ['PATH','EXTRA_CFLAGS','ASAN_OPTIONS','FONT','SDL_VIDEODRIVER','SDL_AUDIODRIVER']},'overrides':extra or {},'start':start,'end':datetime.datetime.now(datetime.timezone.utc).isoformat(),'exit':p.returncode,'status':('PASS' if p.returncode == 0 else 'EXPECTED_NONZERO') if p.returncode in allowed else 'FAIL'};rows.append(row);(O/'executions.json').write_text(json.dumps(rows,indent=2));print(name,row['status'],p.returncode,flush=True)
 if p.returncode not in allowed: print(p.stderr.decode()[-2000:],flush=True);raise SystemExit(p.returncode or 1)
for cc in ['gcc','clang']:
 run('standard-'+cc,['bash','build.sh','test'],{'CC':cc})
 run('hostcheck-'+cc,['bash','tools/hostcheck.sh'],{'CC':cc})
 for cmd in ['content','shops','ui']:
  run(cmd+'-'+cc,['bash','build.sh',cmd],{'CC':cc})
 gold=O/('golden-'+cc);(gold/'assets/maps').mkdir(parents=True);(gold/'assets/fonts').mkdir();__import__('shutil').copyfile(R/'assets/fonts/ro_font.ttf',gold/'assets/fonts/ro_font.ttf')
 run('golden-fixture-'+cc,['python3',str(R/'tools/gen_playtest_map.py'),str(gold/'assets/maps/playtest.txt')],cwd=gold)
 run('isolated-goldens-raw-'+cc,[str(R/'build/ro_ui'),str(gold/'save.dat'),str(gold)],cwd=gold,allowed=(2,77))
 stdout=(O/('isolated-goldens-raw-'+cc+'.stdout')).read_text();lines=stdout.splitlines();g=[x for x in lines if x.startswith(('PASS golden frame','FAIL golden frame'))];fails=[x for x in lines if x.startswith('FAIL ')];assert len(g)==8 and all(x.startswith('PASS ') for x in g) and all(x.startswith(('FAIL shop NPC on the start map','FAIL 20 travel cycles (real maps)')) for x in fails),(g,fails)
for script in ['tools/test_decor.py','tools/test_decor_view_matrix.py']:
 run(Path(script).stem+'-O',['python3','-O',script],{'VIS033_CACHE_HELPER':str(R/'build/decor_cache')})
SDK='/home/g14-user1/toolchains/ro-miyoo/20261120'
run('sdk-verify',['python3','toolchain/setup_wsl.py','verify','--root',SDK,'--sdlc',SDK+'/sdlc-final'])
for cmd in ['armtest','arm','package']:
 run(cmd,['bash','-c','source "$1/env.sh"; bash build.sh "$2"','vis033',SDK,cmd],{'ARM_CORE_ONLY':'1','RO_VERSION':head})
assert {str(p.relative_to(R)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files}==hashes,'test changed source'
print('FINAL CHECKS COMPLETE',len(rows),head,flush=True)
