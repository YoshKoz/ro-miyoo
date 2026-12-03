"""Hidden local-client input manifest/staging checks, synthetic input only."""
from pathlib import Path
import tempfile,hashlib,sys
root=Path(sys.argv[1]);sys.path.insert(0,str(root/'tools'))
import check_local_client_inputs as v
import stage_local_client_inputs as s
name='data/conv/audio/ambient.wav';payload=b'synthetic-test-content\0'*1024
sha=hashlib.sha256(payload).hexdigest()
item={'path':name,'sha256':sha,'size':len(payload)}
try:
    v.validate_manifest({'files':[dict(item),dict(item)]})
except ValueError as e:
    assert 'duplicate' in str(e).lower(),str(e)
else:
    raise AssertionError('duplicate manifest entries accepted')
with tempfile.TemporaryDirectory() as td:
    d=Path(td);source=d/'source';target=d/'target';source.mkdir();target.mkdir()
    (source/name).parent.mkdir(parents=True)
    (source/name).write_bytes(payload)
    m={'files':[item]}
    assert v.check(source,m)['status']=='PASS'
    first=s.stage(source,target,m,apply=False)
    assert first['status']=='READY' and first['copied']==[],first
    assert not (target/name).exists(),'dry run wrote a file'
    applied=s.stage(source,target,m,apply=True)
    assert applied['status']=='PASS' and applied['copied']==[name],applied
    assert (target/name).read_bytes()==payload
    assert v.check(target,m)['status']=='PASS'
    again=s.stage(source,target,m,apply=True)
    assert again['status']=='PASS' and again['copied']==[],again
    (target/name).write_bytes(b'conflicting-private-file')
    rejected=s.stage(source,target,m,apply=True)
    assert rejected['status']=='FAIL' and rejected['copied']==[],rejected
    assert (target/name).read_bytes()==b'conflicting-private-file'
print('ORACLE_OK: manifest duplicates, dry-run, apply, checksum, idempotency, no overwrite')
