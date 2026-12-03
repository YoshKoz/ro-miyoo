#!/usr/bin/env python3
"""Trusted, synthetic ATLAS-01 acceptance tests. Swift may not edit this file."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
import atlas_catalog as app


def sample():
    return {'maps': {
        'prontera': {'status':'content','region':'rune','warps_out': [[2,3,'field',1,1],[2,3,'field',1,1]], 'spawns': [[1001,2], [1002,3]]},
        'field': {'status':'content','region':'rune','warps_out': [[1,1,'prontera',2,3], [0,0,'ghost',0,0]],'spawns': [[1001,1]]},
        'guild': {'status':'listed','region':None,'warps_out': [],'spawns': []}
    }}

class Catalog(unittest.TestCase):
    def test_scopes(self):
        r=app.audit(sample())
        self.assertEqual(r['catalogue_maps'],3)
        self.assertEqual(r['content_maps'],2)
        self.assertEqual(r['scope'],'catalogue metadata only')
    def test_counts(self):
        r=app.audit(sample())
        self.assertEqual((r['warp_links'],r['spawn_lines'],r['unique_mobs']),(4,3,2))
    def test_unknown_targets(self):
        self.assertEqual(app.audit(sample())['dangling_targets'],['field -> ghost'])
    def test_duplicate_warps(self):
        self.assertEqual(app.audit(sample())['duplicate_warps'],['prontera -> field @ 2,3'])
    def test_regions(self):
        self.assertEqual(app.audit(sample())['by_region'],{'rune':2})
    def test_no_fake_device_verification(self):
        self.assertEqual(app.audit(sample())['device_status'],'NOT_RUN')
    def test_empty(self):
        r=app.audit({'maps':{}})
        self.assertEqual((r['content_maps'],r['warp_links']), (0,0))
    def test_missing_maps_raises(self):
        with self.assertRaises((ValueError, KeyError, TypeError)):
            app.audit({'wrong':{}})

if __name__=='__main__':unittest.main()
