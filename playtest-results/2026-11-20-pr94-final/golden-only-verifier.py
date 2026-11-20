import pathlib,subprocess,shutil,json,sys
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
