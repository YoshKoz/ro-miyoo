"""Independent checks of the repository's real save inspector."""
import importlib.util
import pathlib
import struct
import sys
import tempfile

root = pathlib.Path(sys.argv[1])
source = root / 'tools' / 'ro_save_dump.py'
spec = importlib.util.spec_from_file_location('ro_save_dump', source)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
text = (root / 'engine' / 'core.h').read_text(encoding='utf-8')
name_len = mod.const(text, 'RO_NAME_LEN')
max_inv = mod.const(text, 'RO_MAX_INV')
max_storage = mod.const(text, 'RO_MAX_STORAGE')

def valid_v2():
    b = b'ROMS' + struct.pack('<I', 2)
    b += struct.pack('<IIffBHHI', 100, 1, 23., 42., 0, 3, 5, 50)
    b += struct.pack('<6H', 3, 4, 5, 6, 7, 8)
    b += struct.pack('<III', 100, 60, 42)
    b += struct.pack('<BH', 0, 0) * max_inv
    b += b'\x00\x00'  # zero monsters and ground items in v2
    return b

with tempfile.TemporaryDirectory() as d:
    path = pathlib.Path(d) / 'save.dat'
    path.write_bytes(valid_v2())
    result = mod.dump(str(path), name_len, max_inv, max_storage)
    assert 'v2' in result and 'zeny=42' in result and 'hp=100' in result, result
    for bad in (b'ROMS', b'ROMS'+struct.pack('<I', 9)+b'\0'*10, b'ROMS'+struct.pack('<I', 2)+b'\0'*12):
        path.write_bytes(bad)
        result = mod.dump(str(path), name_len, max_inv, max_storage)
        assert isinstance(result, str) and ('truncat' in result.lower() or 'incomplete' in result.lower()), result
    print('ORACLE_OK save: valid v2 + three truncated saves')
