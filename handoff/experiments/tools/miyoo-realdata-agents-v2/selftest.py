#!/usr/bin/env python3
"""Offline deterministic tests of the trusted raw RINF/RMAP reference implementation."""
from pathlib import Path
import tempfile,unittest
import verify

class TrustedOracleTests(unittest.TestCase):
    def test_synthetic_directed_transitive_and_disconnected(self):
        with tempfile.TemporaryDirectory() as d:
            maps,_=verify.make_synthetic(Path(d))
            graph=verify.data_graph(maps)
            self.assertEqual(len(graph),4)
            self.assertEqual(verify.reach(graph,'town'),
                (['dungeon','field','town'],['island']))
            self.assertEqual(verify.reach(graph,'island'),(['island'],['dungeon','field','town']))
            route=verify.real_physical_route(maps)
            self.assertEqual(route['maps'][0],route['origin'])
            self.assertEqual(route['maps'][-1],route['target'])
            self.assertEqual(len(route['warps']),len(route['maps'])-1)
    def test_truncated_rinfo_and_unsafe_pair_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            maps,_=verify.make_synthetic(Path(d))
            p=maps/'town.rinfo';p.write_bytes(p.read_bytes()[:-2])
            with self.assertRaises(ValueError):verify.read_rinfo(p)
            with self.assertRaises(ValueError):verify.data_graph(maps)
    def test_duplicate_warps_are_not_deduplicated_in_source(self):
        with tempfile.TemporaryDirectory() as d:
            maps,_=verify.make_synthetic(Path(d))
            p=maps/'town.rinfo';p.write_bytes(verify.rinfo_payload([
                (1,1,0,0,'field',1,1),(1,1,0,0,'field',1,1)]))
            self.assertEqual(verify.data_graph(maps)['town'],['field','field'])
    def test_missing_map_is_never_reachable(self):
        with self.assertRaises(ValueError):verify.reach({'town':[]},'absent')

if __name__=='__main__':unittest.main(verbosity=2)
