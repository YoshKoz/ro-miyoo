"""Hidden, independent public/private archive packaging regression checks."""
from pathlib import Path
import tempfile
import sys
import zipfile
root=Path(sys.argv[1]);sys.path.insert(0,str(root/'tools'))
import package_zip, release_guard
assert release_guard.reason('../private.txt',lambda:b'') == 'unsafe path'
assert release_guard.reason('foo/../secret.txt',lambda:b'') == 'unsafe path'
assert release_guard.reason('App/ROMiyoo/assets/maps/evil.rmap',lambda:b'') is not None
assert release_guard.reason('App/ROMiyoo/assets/maps/playtest.txt',lambda:b'') is None
with tempfile.TemporaryDirectory() as td:
    d=Path(td); src=d/'App';src.mkdir()
    (src/'readme.txt').write_text('ok')
    dst=d/'normal.zip'
    assert package_zip.package(src,dst)==1
    with zipfile.ZipFile(dst) as z:
        assert z.namelist()==['readme.txt']
        assert z.read('readme.txt')==b'ok'
    assert release_guard.check(dst)==[]
    (src/'save.dat.bak').write_bytes(b'PRIVATE_SAVE')
    try:
        package_zip.package(src,d/'unsafe.zip')
    except ValueError as e:
        assert 'save' in str(e).lower(),str(e)
    else:
        raise AssertionError('private save backup was packaged')
print('ORACLE_OK: release paths, allow-list, normal archive, private save backup')
