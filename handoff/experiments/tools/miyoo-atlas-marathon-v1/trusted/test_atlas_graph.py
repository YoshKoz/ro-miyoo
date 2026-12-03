#!/usr/bin/env python3
"""Trusted, synthetic ATLAS-02 graph acceptance tests."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
import atlas_graph as app


def sample():
    def node(targets,status='content'):
        return {'status':status,'warps_out':[[0,0,x,0,0] for x in targets]}
    return {'maps':{'prontera':node(['field','inn']), 'field':node(['prontera']),
                    'inn':node(['dead']), 'dead':node([]), 'island':node([]),
                    'unused':node(['prontera'],'listed')}}

class Graph(unittest.TestCase):
    def test_reachable(self):
        r=app.audit(sample())
        self.assertEqual(r['reachable_count'],4)
        self.assertEqual(r['unreachable'],['island'])
    def test_scc(self):
        r=app.audit(sample())
        self.assertEqual(r['scc_sizes'],[2,1,1,1])
    def test_edges(self):
        r=app.audit(sample())
        self.assertEqual((r['nodes'],r['edges']),(5,4))
    def test_one_way_components(self):
        r=app.audit(sample())
        self.assertEqual(r['cross_component_edges'],2)
    def test_all_cycle(self):
        s={'maps':{x:{'status':'content','warps_out':[[0,0,y,0,0]]} for x,y in [('a','b'),('b','c'),('c','a')]}}
        r=app.audit(s,start='a')
        self.assertEqual(r['scc_sizes'],[3])
        self.assertEqual(r['unreachable'],[])
    def test_stable_ordering(self):
        a=app.audit(sample()); b=app.audit(sample())
        self.assertEqual(a,b)
    def test_start_missing_fails(self):
        with self.assertRaises(ValueError):
            app.audit(sample(),start='missing')
    def test_device_not_run(self):
        self.assertEqual(app.audit(sample())['device_status'],'NOT_RUN')

if __name__=='__main__':unittest.main()
