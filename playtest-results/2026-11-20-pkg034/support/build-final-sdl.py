from pathlib import Path
import subprocess,json,os,datetime,shutil,sys
repo=Path('/home/g14-user1/pkg034-wsl-build');sys.path.insert(0,str(repo/'toolchain'));import setup_wsl as setup
root=Path('/home/g14-user1/toolchains/ro-miyoo/20261120');final=root/'sdlc-final';out=Path('outputs/miyoo-sdk/final-sdl');out.mkdir(exist_ok=True)
if final.exists() or (root/'bin.initial').exists():raise RuntimeError('final build or backup exists')
(root/'bin').rename(root/'bin.initial');(root/'env.sh').rename(root/'env.sh.initial');setup.wrappers(root,final)
final.mkdir();pin=setup.lock();records=[]
def run(name,argv,env=None):
 start=datetime.datetime.now(datetime.timezone.utc).isoformat();print(name,'START',flush=True)
 with (out/(name+'.stdout')).open('wb') as stdout,(out/(name+'.stderr')).open('wb') as stderr:r=subprocess.run(argv,cwd=repo,env={**setup.environment(root,final),**(env or {})},stdout=stdout,stderr=stderr)
 records.append({'name':name,'argv':argv,'cwd':str(repo),'start':start,'end':datetime.datetime.now(datetime.timezone.utc).isoformat(),'exit':r.returncode});(out/'results.json').write_text(json.dumps(records,indent=2));print(name,r.returncode,flush=True);r.check_returncode()
run('clone-steward',['git','clone','-q','--no-local','--no-checkout',str(root/'sdlc/steward'),str(final/'steward')])
run('pin-steward',['git','-C',str(final/'steward'),'switch','--detach',pin['steward']['commit']])
deps=final/'steward/dependency';deps.mkdir()
for row in pin['archives']:
 src=root/'sdlc/steward/dependency'/row['file'];dst=deps/row['file'];shutil.copyfile(src,dst)
 if setup.sha(src)!=row['sha256'] or setup.sha(dst)!=row['sha256']:raise RuntimeError('dependency copy mismatch')
run('clone-jsonc',['git','clone','-q','--no-local','--no-checkout',str(root/'sdlc/steward/dependency/json-c'),str(deps/'json-c')])
run('pin-jsonc',['git','-C',str(deps/'json-c'),'switch','--detach',pin['jsonc']['commit']])
run('verify-only',['bash','toolchain/build-wsl.sh',str(final)],{'VERIFY_ONLY':'1'})
shutil.copyfile(final/'out/inputs-manifest.txt',out/'verify-only-inputs-manifest.txt')
run('build',['bash','toolchain/build-wsl.sh',str(final)])
shutil.copyfile(final/'out/inputs-manifest.txt',out/'built-inputs-manifest.txt')
report=setup.verify(root,final,pin);setup.json_new(root/'installation.json',report);(out/'verification.json').write_text(json.dumps(report,indent=2));print('FINAL SDK VERIFY PASS',report['compiler'],flush=True)
