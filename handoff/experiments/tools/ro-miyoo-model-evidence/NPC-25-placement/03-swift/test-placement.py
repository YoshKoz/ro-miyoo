from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from test_ro_npc import read_rnpc

source, fixed = map(Path, sys.argv[1:])
def run(path, expect_ok=True):
    result = subprocess.run([sys.executable, "tools/ro_npc_placements.py", "--maps-dir", path],
                            capture_output=True, text=True)
    assert (result.returncode == 0) == expect_ok, result
    return result.stdout.strip()

old = (source / "prt_fild02.rnpc").read_bytes()
new = (fixed / "prt_fild02.rnpc").read_bytes()
assert len(old) == len(new)
assert sum(a != b for a,b in zip(old,new)) == 2, "only x and row low bytes must change"
_, a = read_rnpc(source / "prt_fild02.rnpc")
_, b = read_rnpc(fixed / "prt_fild02.rnpc")
assert len(a) == len(b)
for before, after in zip(a,b):
    if before["name"] == "Dvalin#1":
        assert (before["x"],before["y"]) == (185, 129)
        assert after == (before | {"x":184,"y":130})
    else:
        assert before == after
print("PASS Dvalin moved by exact record edit; other records and script bytes match")
with tempfile.TemporaryDirectory() as temp:
    maps=Path(temp)
    grid=maps/"prt_fild02.rmap"
    info=maps/"prt_fild02.rnpc"
    shutil.copyfile(source/grid.name,grid)
    info.write_bytes(old)
    assert "Updated 1 record" in run(maps)
    assert info.read_bytes() == new
    assert "No matching" in run(maps) and info.read_bytes() == new
    print("PASS repeat is idempotent")
    for broken in (old[:15], old[:-1], b"XXXX"+old[4:]):
        info.write_bytes(broken)
        run(maps,expect_ok=False)
        assert info.read_bytes() == broken
    print("PASS malformed records are rejected without touching the file")
    info.write_bytes(old)
    grid.write_bytes(b"RMAPbad")
    assert "SHA-256 mismatch" in run(maps) and info.read_bytes() == old
    print("PASS alternate layout untouched")
