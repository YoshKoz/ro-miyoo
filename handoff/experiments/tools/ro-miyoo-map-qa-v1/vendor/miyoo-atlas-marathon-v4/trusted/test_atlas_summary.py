#!/usr/bin/env python3
"""Trusted, synthetic ATLAS-04 report acceptance tests."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
import atlas_summary as app

class Summary(unittest.TestCase):
    def test_counts(self):
        a=app.audit([{'name':'one','status':'PASS'},{'name':'two','status':'FAIL'},
                     {'name':'three','status':'NOT_RUN'},{'name':'four','status':'WARN'}])
        self.assertEqual(a['counts'],{'PASS':1,'FAIL':1,'NOT_RUN':1,'WARN':1})
    def test_overall_failure(self):
        self.assertEqual(app.audit([{'name':'x','status':'FAIL'}])['overall'],'FAIL')
    def test_not_run_not_pass(self):
        self.assertEqual(app.audit([{'name':'x','status':'NOT_RUN'}])['overall'],'INCOMPLETE')
    def test_warn_not_pass(self):
        self.assertEqual(app.audit([{'name':'x','status':'WARN'}])['overall'],'INCOMPLETE')
    def test_all_pass(self):
        self.assertEqual(app.audit([{'name':'x','status':'PASS'}])['overall'],'PASS')
    def test_empty(self):
        self.assertEqual(app.audit([])['overall'],'INCOMPLETE')
    def test_unrecognized_fails_closed(self):
        with self.assertRaises(ValueError):
            app.audit([{'name':'x','status':'MAGIC'}])
    def test_device_never_claimed(self):
        self.assertEqual(app.audit([{'name':'x','status':'PASS'}])['device_status'],'NOT_RUN')

if __name__=='__main__':unittest.main()
