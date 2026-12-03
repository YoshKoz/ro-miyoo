#!/usr/bin/env python3
"""Reproducible stdlib regression tests for converted-RO map and walkable-area routes.

This trusted, authored test file is NOT provided to the coding model. The pipeline
copies it into the final candidate only after Aider exits, and checks its SHA-256.
Usage: python3 tools/test_travel_audit.py /path/to/repository
"""
from __future__ import annotations
import json
import pathlib
import struct
import subprocess
import sys
import tempfile
import unittest

WARP = struct.Struct('<4H16s2H')
ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv)>1 and not sys.argv[1].startswith('-') else pathlib.Path(__file__).resolve().parents[1]
# unittest must not interpret a repository-path argument as a test name.
if len(sys.argv)>1 and not sys.argv[1].startswith('-'):
    del sys.argv[1]


def encoded_rinfo(warps):
    blob = bytearray(b'RINF' + bytes(16) + struct.pack('<H', 0) + struct.pack('<H', len(warps)))
    for x, y, xs, ys, dest, dx, dy in warps:
        blob.extend(WARP.pack(x,y,xs,ys,dest.encode('ascii')[:15].ljust(16,b'\0'),dx,dy))
    blob.extend(struct.pack('<H', 0))
    return bytes(blob)


def fixture(where):
    maps = where/'maps'; maps.mkdir()
    routes = {
        'town': [(1,1,0,0,'field',1,1), (1,1,0,0,'field',1,1), (2,1,0,0,'unconverted',1,1)],
        'field': [(1,1,0,0,'dungeon',1,1)],
        'dungeon': [(1,1,0,0,'town',1,1)],
        'island': []
    }
    cat = {'reference': {'rathena_commit':'test', 'grf_sha256':''},
           'totals': {'maps_content':len(routes)}, 'maps':{}}
    for name, warps in routes.items():
        (maps/(name+'.rmap')).write_bytes(b'RMAP'+struct.pack('<HH',4,4)+bytes(16))
        (maps/(name+'.rinfo')).write_bytes(encoded_rinfo(warps))
        cat['maps'][name] = {
          'warps_out': [[x,y,d,dx,dy] for x,y,xs,ys,d,dx,dy in warps],
          'spawns':[], 'shops':[], 'npcs':{}
        }
    catalog = where/'catalog.json'; catalog.write_text(json.dumps(cat))
    return maps, catalog


def invoke(tool, *args):
    return subprocess.run([sys.executable,'-B',str(ROOT/'tools'/tool),*map(str,args)],
                          cwd=ROOT, text=True, capture_output=True, timeout=60)


class TravelAuditRegression(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='travel-audit-')
        self.addCleanup(self.tmp.cleanup)
        self.d = pathlib.Path(self.tmp.name)
        self.maps, self.cat = fixture(self.d)

    def run_mapcheck(self, start, label='reach'):
        out = self.d/(label+'.json')
        res = invoke('mapcheck.py','--catalog',self.cat,'--conv',self.d,
                     '--reachable-from',start,'--json',out)
        return res, json.loads(out.read_text()) if out.exists() else None

    def run_gate(self, start, target, label='route', names=None):
        out = self.d/(label+'.json')
        res = invoke('region_gate.py','--maps-dir',self.maps,
                     '--catalog',self.cat,'--start',start,'--trace-to',target,
                     '--out',out,*(names or ['town','field','dungeon','island']))
        return res, json.loads(out.read_text()) if out.exists() else None

    def test_mapcheck_directed_duplicate_cycle_disconnected(self):
        res, obj = self.run_mapcheck('town')
        self.assertIn(res.returncode,(0,1),res.stderr)
        self.assertIsNotNone(obj)
        self.assertEqual(obj['reachability'],{
            'start':'town','reachable':['dungeon','field','town'], 'unreachable':['island']})

    def test_mapcheck_isolated_start_not_reachable_backwards(self):
        res, obj = self.run_mapcheck('island','from_island')
        self.assertIn(res.returncode,(0,1),res.stderr)
        self.assertEqual(obj['reachability']['reachable'],['island'])
        self.assertEqual(obj['reachability']['unreachable'],['dungeon','field','town'])

    def test_unknown_start_fails_helpfully(self):
        res, obj = self.run_mapcheck('missing_map','unknown')
        self.assertNotEqual(res.returncode,0)
        self.assertIn('missing_map', res.stderr+res.stdout)

    def test_malformed_rinfo_never_claims_complete_reachability(self):
        # Original Swift patch FAILS: field is silently omitted from both
        # reachable/unreachable without a distinct incomplete marker.
        (self.maps/'field.rinfo').write_bytes(b'INVALID_RINFO')
        res, obj = self.run_mapcheck('town','corrupt')
        self.assertNotEqual(res.returncode,0,'bad .rinfo must fail the audit')
        combined = res.stderr + res.stdout + json.dumps(obj)
        self.assertIn('field.rinfo', combined)
        if obj is not None and isinstance(obj.get('reachability'),dict):
            info = obj['reachability']
            known = set(info['reachable']) | set(info['unreachable'])
            self.assertTrue('field' in known or obj.get('reachability_incomplete') is True,
                'corrupt .rinfo vanished from graph without an incomplete marker')

    def test_truncated_rinfo_fails_without_crash(self):
        # Header declares one NPC but omits the 54-byte NPC record.
        # The old read_rinfo has an unguarded b[off + 53] IndexError.
        (self.maps/'field.rinfo').write_bytes(b'RINF'+bytes(16)+struct.pack('<HHH',0,0,1))
        res, _ = self.run_mapcheck('town','truncated')
        self.assertNotEqual(res.returncode,0)
        self.assertNotIn('Traceback (most recent call last)',res.stderr)

    def test_region_shortest_route(self):
        res, obj = self.run_gate('town','dungeon')
        self.assertIn(res.returncode,(0,1,77),res.stderr)
        self.assertEqual(obj['route'],{
            'start':'town','target':'dungeon','reachable':True,
            'maps':['town','field','dungeon'],
            'warps':['town 1,1 -> field 1,1','field 1,1 -> dungeon 1,1']})

    def test_region_unreachable_island(self):
        res, obj = self.run_gate('town','island','island')
        self.assertIn(res.returncode,(0,1,77),res.stderr)
        self.assertEqual(obj['route'],{
            'start':'town','target':'island','reachable':False,'maps':[],'warps':[]})

    def test_region_origin_equals_target(self):
        res, obj = self.run_gate('town','town','same')
        self.assertIn(res.returncode,(0,1,77),res.stderr)
        self.assertEqual(obj['route']['maps'],['town'])
        self.assertEqual(obj['route']['warps'],[])
        self.assertIs(obj['route']['reachable'],True)

    def test_region_unknown_target(self):
        res, obj = self.run_gate('town','not_in_region','unknown_target')
        self.assertIn(res.returncode,(0,1,77),res.stderr)
        self.assertEqual(obj['route']['target'],'not_in_region')
        self.assertEqual(obj['route']['maps'],[])
        self.assertIs(obj['route']['reachable'],False)

    def test_region_invalid_origin_still_reports_route(self):
        res, obj = self.run_gate('not_in_region','field','invalid_origin')
        self.assertEqual(res.returncode,1,res.stderr)
        self.assertEqual(obj['route'],{
            'start':'not_in_region','target':'field','reachable':False,
            'maps':[],'warps':[]})
        self.assertEqual(obj['checks']['reach']['verdict'],'FAIL')

    def test_route_evidence_even_when_other_checks_fail(self):
        # Island cannot be reached, so reach check FAIL; route to dungeon still exists.
        res, obj = self.run_gate('town','dungeon','partial_fail')
        self.assertEqual(res.returncode,1)
        self.assertEqual(obj['checks']['reach']['verdict'],'FAIL')
        self.assertEqual(obj['route']['maps'],['town','field','dungeon'])

    def test_region_respects_separated_walkable_areas(self):
        # Vertical wall cuts town into two distinct 8-connected rooms. A warp
        # in the right-hand room must not be usable from the left-hand start.
        cells = bytes((1 if x==2 else 0) for y in range(3) for x in range(5))
        (self.maps/'town.rmap').write_bytes(b'RMAP'+struct.pack('<HH',5,3)+cells)
        (self.maps/'town.rinfo').write_bytes(encoded_rinfo([(4,1,0,0,'field',1,1)]))
        res, obj = self.run_gate('town:0,1','field','walled',names=['town','field'])
        self.assertIn(res.returncode,(0,1,77),res.stderr)
        self.assertIs(obj['route']['reachable'],False)
        self.assertEqual(obj['route']['maps'],[])

    def test_legacy_slice_without_new_flags(self):
        res = invoke('mapcheck.py','--catalog',self.cat,'--slice','town','field')
        self.assertEqual(res.returncode,0,res.stderr)
        self.assertIn('slice:',res.stdout)


if __name__=='__main__':
    unittest.main(verbosity=2)
