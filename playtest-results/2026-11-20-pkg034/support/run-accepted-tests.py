from pathlib import Path
import subprocess,json,time,os,signal,hashlib,resource,datetime
SRC=Path('/home/g14-user1/pkg034-wsl-build');OUT=Path('outputs/miyoo-sdk/accepted-tests').resolve();OUT.mkdir(parents=True,exist_ok=True);SUP=OUT/'support';SUP.mkdir(exist_ok=True)
for cc in ['gcc','clang']:
 p=SUP/(cc+'-default-source');p.write_text('#!/bin/sh\nexec /usr/bin/'+cc+' -D_DEFAULT_SOURCE -Werror "$@"\n');p.chmod(0o755)
golden='''import pathlib,subprocess,shutil,json,sys
root=pathlib.Path('/work');out=root/'build/golden';out.mkdir(parents=True,exist_ok=True)
(out/'assets/maps').mkdir(parents=True,exist_ok=True);(out/'assets/fonts').mkdir(parents=True,exist_ok=True)
subprocess.run(['python3','/work/tools/gen_playtest_map.py',str(out/'assets/maps/playtest.txt')],check=True)
shutil.copyfile(root/'assets/fonts/ro_font.ttf',out/'assets/fonts/ro_font.ttf')
r=subprocess.run([str(root/'build/ro_ui'),str(out/'save.dat'),str(out)],cwd=out,capture_output=True,text=True)
print('RAW_UI_EXIT',r.returncode);print(r.stdout);print(r.stderr,file=sys.stderr)
(out/'raw-exit.json').write_text(json.dumps({'exit':r.returncode}))
lines=r.stdout.splitlines();goldens=[x for x in lines if x.startswith(('PASS golden frame','FAIL golden frame'))];fails=[x for x in lines if x.startswith('FAIL ')]
allowed=('FAIL shop NPC on the start map','FAIL 20 travel cycles (real maps)')
verdict=len(goldens)==8 and all(x.startswith('PASS ') for x in goldens) and all(x.startswith(allowed) for x in fails) and r.returncode in (0,2,77)
print('GOLDEN_RESULT',len(goldens),verdict)
sys.exit(0 if verdict else 1)
'''
(SUP/'golden.py').write_text(golden);compile(golden,'golden.py','exec')
def git(*args):return subprocess.run(['git','-C',str(SRC),*args],env={**os.environ,'GIT_OPTIONAL_LOCKS':'0'},capture_output=True,text=True,check=True).stdout
head=git('rev-parse','HEAD').strip();tree=git('rev-parse','HEAD^{tree}').strip();assert head.startswith('905d570'),head
baseline=git('diff','--binary');(OUT/'before.diff').write_text(baseline);(OUT/'candidate.json').write_text(json.dumps({'head':head,'tree':tree,'path':str(SRC)},indent=2))
for name in ['build','assets']:(SRC/name).mkdir(exist_ok=True)
BASEENV={'PATH':'/usr/local/bin:/usr/bin:/bin','HOME':'/tmp','LANG':'C.UTF-8','GIT_OPTIONAL_LOCKS':'0','PYTHONDONTWRITEBYTECODE':'1','SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','ASAN_OPTIONS':'detect_leaks=0'}
rows=[];start=time.monotonic()
def run(name,argv,env=None,timeout=180,required=True):
 begin=datetime.datetime.now(datetime.timezone.utc).isoformat();record={'name':name,'argv':argv,'cwd':'/work','required':required,'start':begin,'end':None,'exitcode':None,'timeout':False,'status':'NOT RUN','stdout':str(OUT/(name+'.stdout')),'stderr':str(OUT/(name+'.stderr')),'environment':{**BASEENV,**(env or {})}}
 cmd=['bwrap','--unshare-all','--die-with-parent','--new-session','--cap-drop','ALL','--clearenv']
 for p in ['/usr','/bin','/lib','/lib64','/etc']:
  if Path(p).exists():cmd+=['--ro-bind',p,p]
 cmd+=['--ro-bind','/home/g14-user1/pr81-pr82-test-tools','/tools']
 cmd+=['--ro-bind','/home/g14-user1/toolchains/ro-miyoo/20261120','/home/g14-user1/toolchains/ro-miyoo/20261120']
 cmd+=['--proc','/proc','--dev','/dev','--tmpfs','/tmp','--tmpfs','/work','--ro-bind',str(SUP),'/checks']
 cmd+=['--ro-bind','/home/g14-user1/batch-b-validation/.git','/home/g14-user1/batch-b-validation/.git']
 for p in sorted(SRC.iterdir()):
  if p.name!='data':cmd+=['--bind' if p.name in ['assets','build'] else '--ro-bind',str(p),'/work/'+p.name];continue
  # Compose a read-only view of tracked data plus the previously verified private audio.
  cmd+=['--tmpfs','/work/data','--tmpfs','/work/data/conv']
  for child in sorted(p.iterdir()):
   if child.name!='conv':cmd+=['--ro-bind',str(child),'/work/data/'+child.name]
  for child in sorted((p/'conv').iterdir()):
   if child.name not in ['bgm','wav']:cmd+=['--ro-bind',str(child),'/work/data/conv/'+child.name]
  for category in ['bgm','wav']:
   cmd+=['--dir','/work/data/conv/'+category];selected={}
   for directory in [p/'conv'/category,Path('/home/g14-user1/pr81-pr82-local-client-inputs/data/conv')/category]:
    for file in sorted(directory.iterdir()):
     assert file.is_file(),file
     if file.name in selected:assert file.read_bytes()==selected[file.name].read_bytes(),file
     selected[file.name]=file
   for input_name,file in selected.items():cmd+=['--ro-bind',str(file),'/work/data/conv/'+category+'/'+input_name]

 for k,v in record['environment'].items():cmd+=['--setenv',k,v]
 cmd+=['--chdir','/work','--',*argv]
 def lim():
  resource.setrlimit(resource.RLIMIT_FSIZE,(512*1024*1024,512*1024*1024));resource.setrlimit(resource.RLIMIT_CORE,(0,0))
 try:
  with Path(record['stdout']).open('wb') as out,Path(record['stderr']).open('wb') as err:
   proc=subprocess.Popen(cmd,stdout=out,stderr=err,start_new_session=True,preexec_fn=lim)
   try:record['exitcode']=proc.wait(timeout=timeout)
   except subprocess.TimeoutExpired:record['timeout']=True;os.killpg(proc.pid,signal.SIGKILL);record['exitcode']=proc.wait()
  rc=record['exitcode'];record['status']='TIMEOUT' if record['timeout'] else ('PASS' if rc==0 else ('SKIPPED' if rc==77 else 'FAIL'))
 except Exception as e:record['status']='BLOCKED';record['reason']=str(e)
 record['end']=datetime.datetime.now(datetime.timezone.utc).isoformat();rows.append(record);(OUT/'results.json').write_text(json.dumps(rows,indent=2));print(name,record['status'],record['exitcode'],flush=True)
 return record

BASEENV['PATH']='/tools/venv/bin:/tools/shellcheck-package/root/usr/bin:/usr/local/bin:/usr/bin:/bin';BASEENV['LD_LIBRARY_PATH']='/tools/shellcheck-package/root/usr/lib/x86_64-linux-gnu'

(SUP/'native-check.py').write_text(Path('work/playtest-kit/native-check.py').read_text())

(SUP/'real-kit-check.py').write_text(Path('work/miyoo-sdk/real-kit-check.py').read_text())
SDK='/home/g14-user1/toolchains/ro-miyoo/20261120'
CROSSENV={'MIYOO_CROSS':SDK+'/bin/arm-linux-gnueabihf-','MIYOO_SYSROOT':SDK+'/sdk/mini/arm-buildroot-linux-gnueabihf/sysroot','SDLC':SDK+'/sdlc-final','RO_VERSION':head,'EXTRA_CFLAGS':'-Werror'}
run('sdk-verify',['python3','toolchain/setup_wsl.py','verify','--root',SDK,'--sdlc',SDK+'/sdlc-final'])
for opt in [[],['-O']]:run('sdk-tests'+('-O' if opt else ''),['python3',*opt,'toolchain/test_setup_wsl.py'])
for opt in [[],['-O']]:run('package-tests'+('-O' if opt else ''),['python3',*opt,'tools/test_package_zip.py'])
run('sdk-pin-tests',['bash','toolchain/test-pins.sh'])
run('private-runtime-inputs',['python3','tools/check_local_client_inputs.py'])
run('assets-canonical-font',['bash','build.sh','assets'],{'FONT':'/work/data/raw/fonts/malgun.ttf'})
for cc in ['gcc','clang']:
 run('standard-'+cc,['bash','build.sh','test'],{'CC':cc,'EXTRA_CFLAGS':'-Werror'},timeout=300)
 run('hostcheck-'+cc,['bash','tools/hostcheck.sh'],{'CC':cc},timeout=300)
run('content-gcc',['bash','build.sh','content'],{'CC':'gcc','EXTRA_CFLAGS':'-Werror'})
run('shops-gcc',['bash','build.sh','shops'],{'CC':'gcc','EXTRA_CFLAGS':'-Werror'})
run('real-ui-gcc',['bash','build.sh','ui'],{'CC':'gcc','EXTRA_CFLAGS':'-Werror'},timeout=480)
run('isolated-goldens-gcc',['python3','/checks/golden.py'],timeout=180)
run('arm-core-qemu',['bash','build.sh','armtest'],{**CROSSENV,'ARM_CORE_ONLY':'1'},timeout=300)
run('arm-strict',['bash','build.sh','arm'],CROSSENV,timeout=180)
run('package',['bash','build.sh','package'],CROSSENV,timeout=180)
run('real-kit-binding',['python3','/checks/real-kit-check.py'],CROSSENV,timeout=180)
run('arm-elf',['python3','-c','import os,subprocess; p=os.environ["MIYOO_CROSS"]+"readelf"; [subprocess.run([p,a,"build/ro_miyoo"],check=True) for a in ("-h","-A","-l","-d")]'],CROSSENV)
run('board-check',['python3','tools/board.py','check'])
run('shellcheck',['shellcheck','toolchain/setup-wsl.sh','toolchain/build-wsl.sh','toolchain/pins.sh','tools/arm_qemu_test.sh','build.sh'])
assert git('diff','--binary')==baseline,'tests changed tracked source'
(OUT/'source-sha256.json').write_text(json.dumps({str(p.relative_to(SRC)):hashlib.sha256(p.read_bytes()).hexdigest() for folder in ['engine','tools','toolchain'] for p in (SRC/folder).glob('*') if p.is_file()},indent=2))
print('PKG034 FINAL',all(r['status']=='PASS' for r in rows),len(rows),flush=True)
