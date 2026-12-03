"""Hidden integrity checks for physical-test evidence, never makes hardware PASS claim."""
from pathlib import Path
import tempfile,sys,json
root=Path(sys.argv[1]);sys.path.insert(0,str(root/'tools'))
import device_evidence,check_physical_evidence
valid_log='run: synthetic-001\nexit code: 0\n'
device_evidence.game_log(valid_log,'synthetic-001')
try:
    device_evidence.game_log(valid_log+'exit code: 0\n','synthetic-001')
except ValueError:
    pass
else:
    raise AssertionError('duplicate clean exit incorrectly accepted')
with tempfile.TemporaryDirectory() as td:
    d=Path(td);(d/'evidence.txt').write_text('synthetic, not real physical evidence')
    checks=[]
    for n in range(1,7):
        checks.append({'id':f'P{n:02}','status':'PASS','physical_confirmed':True,
                       'session':'synthetic','observation':'synthetic oracle',
                       'start_s':0,'end_s':130 if n==3 else 10,'evidence':['evidence.txt']})
    report={'build':{'commit':'a'*40,'binary_sha256':'b'*64},
            'tester':'synthetic', 'device':'synthetic','cpu_policy':'synthetic','volume':'synthetic',
            'checks':checks}
    p=d/'dossier.json';p.write_text(json.dumps(report))
    assert check_physical_evidence.check(p)==([],0)
    report['checks'][0].pop('physical_confirmed')
    p.write_text(json.dumps(report))
    errors,failures=check_physical_evidence.check(p)
    assert errors and any('physical confirmation' in e.lower() for e in errors),errors
print('ORACLE_OK: one successful exit, no duplicate exit, explicit physical confirmation required')
