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
class BatchBManifestGuards(unittest.TestCase):
 def test_QA024_manifest_schema_and_size_are_validated(self):
  for value in [None, [], {'files':None}, {'files':[]}, {'files':[{'path':'data/conv/a.mp3','sha256':'not-a-hash'}]}, {'files':[{'path':7,'sha256':'0'*64}]}]:
   with self.subTest(value=value):
    with self.assertRaises(ValueError):m.check(Path('/tmp'),value)
  with tempfile.TemporaryDirectory() as d:
   r=Path(d);p=r/'data/conv/a.mp3';p.parent.mkdir(parents=True);p.write_bytes(b'x')
   v={'files':[{'path':'data/conv/a.mp3','sha256':hashlib.sha256(b'x').hexdigest(),'size':2}]}
   self.assertEqual(m.check(r,v)['status'],'FAIL')

 def test_QA025_paths_and_internal_symlink_parents_are_rejected(self):
  for name in ['README.md','data/conv/../secret','/tmp/outside','data\\conv\\a.mp3']:
   with self.subTest(name=name):
    with self.assertRaises(ValueError):m.check(Path('/tmp'),{'files':[{'path':name,'sha256':'0'*64}]},True)
  with tempfile.TemporaryDirectory() as d:
   r=Path(d);actual=r/'actual';actual.mkdir();(actual/'a.mp3').write_bytes(b'x');(r/'data').mkdir();(r/'data/conv').symlink_to(actual,target_is_directory=True)
   v={'files':[{'path':'data/conv/a.mp3','sha256':hashlib.sha256(b'x').hexdigest()}]}
   self.assertEqual(m.check(r,v)['status'],'FAIL')

 def test_QA026_large_input_is_streamed_not_read_into_memory(self):
  from unittest import mock
  with tempfile.TemporaryDirectory() as d:
   r=Path(d);p=r/'data/conv/a.mp3';p.parent.mkdir(parents=True);data=b'fixture'*400000;p.write_bytes(data)
   v={'files':[{'path':'data/conv/a.mp3','sha256':hashlib.sha256(data).hexdigest(),'size':len(data)}]}
   with mock.patch.object(Path,'read_bytes',side_effect=AssertionError('whole-file read forbidden')):
    self.assertEqual(m.check(r,v)['status'],'PASS')

if __name__=='__main__':unittest.main()
