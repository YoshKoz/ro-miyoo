"""Hidden realistic synthetic rAthena load-chain and multiplicity checks."""
from pathlib import Path
import tempfile,sys
root=Path(sys.argv[1]);sys.path.insert(0,str(root/'tools'))
import ro_world,mapcheck
with tempfile.TemporaryDirectory() as td:
    d=Path(td)
    for name in ('npc/pre-re/scripts_main.conf','npc/pre-re/other.conf','npc/warps/a.txt','npc/warps/b.txt','npc/warps/c.txt'):
        p=d/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('')
    (d/'npc/pre-re/scripts_main.conf').write_text(
        'npc: npc/warps/a.txt\nnpc: npc/warps/b.txt\nimport: npc/pre-re/other.conf\ndelnpc: npc/warps/a.txt\n')
    (d/'npc/pre-re/other.conf').write_text('npc: npc/warps/c.txt\n')
    files,missing=ro_world.load_chain(d,'npc/pre-re/scripts_main.conf')
    assert missing==[],missing
    assert files==['npc/warps/b.txt','npc/warps/c.txt'],files
    assert ro_world.load_chain(d,'npc/pre-re/scripts_main.conf')[0]==files
missing=mapcheck.dropped(['izlude','izlude','prontera','geffen','geffen'],['izlude','prontera'])
assert dict(missing)=={'izlude':1,'geffen':2},dict(missing)
assert not mapcheck.dropped(['izlude','izlude'],['izlude','izlude'])
print('ORACLE_OK: recursive imports, delete NPC, stable order, repeated warp destinations')
