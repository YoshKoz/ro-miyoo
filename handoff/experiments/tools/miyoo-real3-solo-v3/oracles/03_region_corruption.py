"""Independent checks for corrupted map metadata and an unwalkable start area."""
import pathlib
import struct
import sys
import tempfile
root = pathlib.Path(sys.argv[1])
sys.path.insert(0, str(root / 'tools'))
import region_gate

with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d) / 'broken.rinfo'
    prefix = b'RINF' + b'\x00'*16 + struct.pack('<H', 0) + struct.pack('<H', 0)
    p.write_bytes(prefix + struct.pack('<H', 0))
    result = region_gate.read_rinfo(p)
    assert result['npcs'] == 0 and result['spawns'] == 0 and result['shops'] == 0, result
    p.write_bytes(prefix + struct.pack('<H', 1))
    try:
        region_gate.read_rinfo(p)
    except ValueError as e:
        assert 'truncat' in str(e).lower(), str(e)
    else:
        raise AssertionError('truncated NPC file falsely accepted')

class RegionStub:
    grid = {'empty': (2, 2, [-1]*4)}

try:
    region_gate.start_node(RegionStub(), 'empty')
except ValueError as e:
    assert 'walkable' in str(e).lower() or 'blocked' in str(e).lower(), str(e)
else:
    raise AssertionError('fully blocked start map falsely accepted')
print('ORACLE_OK region: empty valid NPCs + truncated NPC + blocked start')
