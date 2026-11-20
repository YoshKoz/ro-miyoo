from pathlib import Path
import subprocess,os,json,datetime,shutil
repo=Path('/home/g14-user1/pkg034-wsl-build');root=Path('/home/g14-user1/toolchains/ro-miyoo/20261120');out=Path('outputs/miyoo-sdk/sdl-build');out.mkdir(exist_ok=True)
env={**os.environ,'MIYOO_CROSS':str(root/'bin/arm-linux-gnueabihf-'),'MIYOO_SYSROOT':str(root/'sdk/mini/arm-buildroot-linux-gnueabihf/sysroot'),'SDLC':str(root/'sdlc'),'GIT_OPTIONAL_LOCKS':'0'}
rows=[]
for name,argv,extra in [('pin-tests',['bash','toolchain/test-pins.sh'],{}),('verify-only',['bash','toolchain/build-wsl.sh',str(root/'sdlc')],{'VERIFY_ONLY':'1'}),('build',['bash','toolchain/build-wsl.sh',str(root/'sdlc')],{})]:
 start=datetime.datetime.now(datetime.timezone.utc).isoformat();print(name,'START',start,flush=True)
 with (out/(name+'.stdout')).open('wb') as stdout,(out/(name+'.stderr')).open('wb') as stderr:r=subprocess.run(argv,cwd=repo,env={**env,**extra},stdout=stdout,stderr=stderr)
 rows.append({'name':name,'argv':argv,'cwd':str(repo),'environment':{k:env[k] for k in ['MIYOO_CROSS','MIYOO_SYSROOT','SDLC']},'extra':extra,'start':start,'end':datetime.datetime.now(datetime.timezone.utc).isoformat(),'exit':r.returncode});(out/'results.json').write_text(json.dumps(rows,indent=2));print(name,'EXIT',r.returncode,flush=True)
 if name=='verify-only' and r.returncode==0:shutil.copyfile(root/'sdlc/out/inputs-manifest.txt',out/'verify-only-inputs-manifest.txt')
 if r.returncode:raise SystemExit(r.returncode)
shutil.copyfile(root/'sdlc/out/inputs-manifest.txt',out/'built-inputs-manifest.txt')
