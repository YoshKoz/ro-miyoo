#!/usr/bin/env python3
"""Trusted, synthetic ATLAS-03 storage acceptance tests."""
import tempfile
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
import atlas_storage as app

class Storage(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.conv=Path(self.temp.name)
        (self.conv/'maps').mkdir()
        (self.conv/'decor'/'town').mkdir(parents=True)
        (self.conv/'maps'/'town.rmap').write_bytes(b'A'*32)
        (self.conv/'maps'/'town.rinfo').write_bytes(b'B'*16)
        (self.conv/'decor'/'town'/'view.png').write_bytes(b'X'*100)
        (self.conv/'maps'/'field.rmap').write_bytes(b'X'*4)
    def test_pairs(self):
        r=app.audit(self.conv,['town','field'])
        self.assertEqual(r['paired_count'],1)
        self.assertEqual(r['missing_rinfo'],['field'])
    def test_bytes(self):
        r=app.audit(self.conv,['town','field'])
        self.assertEqual(r['total_disk_bytes'],152)
        self.assertEqual(r['decor_disk_bytes'],100)
    def test_largest(self):
        r=app.audit(self.conv,['town','field'])
        self.assertEqual(r['largest_maps'][0]['map'],'town')
        self.assertEqual(r['largest_maps'][0]['disk_bytes'],148)
    def test_no_fake_ram(self):
        r=app.audit(self.conv,['town','field'])
        self.assertIsNone(r['device_rss_mib'])
        self.assertEqual(r['device_status'],'NOT_RUN')
    def test_empty(self):
        r=app.audit(self.conv,[])
        self.assertEqual(r['map_count'],0)
        self.assertEqual(r['total_disk_bytes'],0)
    def test_missing_directory(self):
        r=app.audit(self.conv/'absent',['town'])
        self.assertEqual(r['missing_rmap'],['town'])
        self.assertEqual(r['missing_rinfo'],['town'])
    def test_sorted(self):
        r=app.audit(self.conv,['field','town','field'])
        self.assertEqual(r['map_count'],2)
        self.assertEqual([x['map'] for x in r['largest_maps']],['town','field'])

if __name__=='__main__':unittest.main()
