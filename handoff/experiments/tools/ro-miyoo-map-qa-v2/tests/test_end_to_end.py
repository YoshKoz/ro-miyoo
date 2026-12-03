import json
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import mission


def git(*args):
    p=subprocess.run(['git', *map(str,args)],capture_output=True,text=True,check=True)
    return p.stdout.strip()


class MissionEvidenceE2E(unittest.TestCase):
    def test_real_quality_subprocess_in_git_worktree_reports_stale_rde2_as_findings(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            repo=root/'repo';repo.mkdir()
            git('-C',repo,'init','-b','main')
            git('-C',repo,'config','user.email','qa@test.local')
            git('-C',repo,'config','user.name','Map QA Test')
            (repo/'catalog').mkdir();(repo/'tools').mkdir()
            (repo/'catalog/world.json').write_text(json.dumps({'maps':{
                'prontera':{'status':'content','warps_out':[],'spawns':[]},
                'izlude':{'status':'content','warps_out':[],'spawns':[]}
            }}))
            (repo/'tools/ro_regions.py').write_text('''
def resolve_region(name, catalog):
    assert name == "world"
    return ["prontera", "izlude"]
def verify_profile(catalog, name):
    return {"ok": True}
''')
            git('-C',repo,'add','.')
            git('-C',repo,'commit','-m','synthetic source for tool smoke')
            sha=git('-C',repo,'rev-parse','HEAD')
            conv=root/'private-conv';(conv/'maps').mkdir(parents=True)
            (conv/'maps/prontera.rmap').write_bytes(b'RMAP'+struct.pack('<HH',1,1)+b'\0')
            (conv/'maps/prontera.rinfo').write_bytes(b'RINF'+bytes(16)+struct.pack('<HHH',0,0,0))
            (conv/'maps/prontera.rdec').write_bytes(b'RDE2'+bytes(20))
            orig_command=mission.command
            def selective_command(label,*args,**kwargs):
                if label.startswith('quality_'):
                    return orig_command(label,*args,**kwargs)
                return {'step':label,'status':'PASS','exit_code':0,'seconds':0,'log':'synthetic stub'}
            with patch.object(mission,'ROOT',root/'sessions'), \
                 patch.object(mission,'newest_main',return_value=sha), \
                 patch.object(mission,'command',side_effect=selective_command):
                rc=mission.main(['--repo',str(repo),'--conv',str(conv),'--skip-atlas02',
                                 '--no-render','--max-hours','0.25'])
            self.assertEqual(rc,0)
            sessions=list((root/'sessions').glob('map-qa-215-*'))
            self.assertEqual(len(sessions),1)
            out=sessions[0]
            state=json.loads((out/'state.json').read_text())
            world=state['coverage_findings']['world']
            self.assertEqual(world['denominator'],2)
            self.assertEqual(world['paired_converted'],1)
            self.assertEqual(world['missing'],1)
            self.assertEqual(world['legacy_rde2_count'],1)
            self.assertEqual(world['static_failure_maps'],['prontera'])
            self.assertEqual(state['status'],'COMPLETE_WITH_FINDINGS')
            self.assertEqual(state['runner_execution_status'],'COMPLETE_WITH_GAPS')
            summ=(out/'SUMMARY.md').read_text()
            self.assertIn('Map quality: **COMPLETE_WITH_FINDINGS**',summ)
            self.assertIn('**1/2** converted pairs',summ)
            self.assertNotIn('device_runtime: **PASS**',summ)

if __name__=='__main__':unittest.main()
