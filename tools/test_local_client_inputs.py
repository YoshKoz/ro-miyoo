import importlib.util,unittest,tempfile,hashlib
from pathlib import Path
s=importlib.util.spec_from_file_location('checker',Path(__file__).with_name('check_local_client_inputs.py'));m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
class Inputs(unittest.TestCase):
 def test_verified_and_missing_and_corrupt(self):
  with tempfile.TemporaryDirectory() as d:
   r=Path(d);f=r/'data/conv/bgm/test.mp3';f.parent.mkdir(parents=True);b=b'fixture audio bytes, not client material';manifest={'files':[{'path':'data/conv/bgm/test.mp3','sha256':hashlib.sha256(b).hexdigest()}]}
   self.assertEqual(m.check(r,manifest)['status'],'BLOCKED');f.write_bytes(b);self.assertEqual(m.check(r,manifest)['status'],'PASS');f.write_bytes(b'corrupt');self.assertEqual(m.check(r,manifest)['status'],'FAIL')
 def test_escape(self):
  with self.assertRaises(ValueError):m.check(Path('/tmp'),{'files':[{'path':'../outside','sha256':'0'}]})
 def test_empty_is_not_pass(self):
  with self.assertRaises(ValueError):m.check(Path('/tmp'),{'files':[]})
if __name__=='__main__':unittest.main()
