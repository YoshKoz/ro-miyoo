import sys
import tempfile
from pathlib import Path
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import convert_ring as c

class PreflightTests(unittest.TestCase):
    def test_missing_source_blocks_no_data_written(self):
        self.assertIn('RO_DATA missing',c.verify_inputs(None)[0])

    def test_incomplete_rathena_blocks(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            (root/'data.grf').write_bytes(b'fake')
            (root/'extract-grf.mjs').write_bytes(b'fake')
            errors=c.verify_inputs(root,check_tools=False)
            self.assertTrue(any('rathena' in e for e in errors))

    def test_complete_source_shape_preflight(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            for name in ('data.grf','extract-grf.mjs','rathena/db/pre-re/mob_db.yml',
                         'rathena/npc/pre-re/scripts_main.conf'):
                p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b'fixture')
            self.assertEqual(c.verify_inputs(root,check_tools=False),[])

    def test_floor_for_free_space_is_nonzero(self):
        self.assertGreaterEqual(c.MIN_FREE,16*1024**3)
