import tempfile,unittest,hashlib
from pathlib import Path
from stage_local_client_inputs import stage
class Stager(unittest.TestCase):
 def fixture(self,d):
  source=Path(d)/'source';root=Path(d)/'target';source.mkdir();root.mkdir();name='data/conv/bgm/fixture.mp3';p=source/name;p.parent.mkdir(parents=True);p.write_bytes(b'own synthetic fixture')
  return source,root,{'files':[{'path':name,'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'size':p.stat().st_size}]},name
 def test_plan_apply_and_repeat(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);self.assertEqual(stage(src,root,v)['status'],'READY');self.assertFalse((root/name).exists())
   self.assertEqual(stage(src,root,v,True)['status'],'PASS');self.assertEqual((root/name).read_bytes(),(src/name).read_bytes());self.assertEqual(stage(src,root,v,True)['copied'],[])
 def test_existing_different_file_is_not_overwritten(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);target=root/name;target.parent.mkdir(parents=True);target.write_bytes(b'keep existing')
   self.assertEqual(stage(src,root,v,True)['status'],'FAIL');self.assertEqual(target.read_bytes(),b'keep existing')
 def test_missing_input_prevents_all_writes(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);v['files'].append({'path':'data/conv/wav/missing.wav','sha256':'0'*64})
   self.assertEqual(stage(src,root,v,True)['status'],'BLOCKED');self.assertFalse((root/name).exists())
 def test_invalid_input_prevents_all_writes(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);(src/name).write_bytes(b'corrupt');self.assertEqual(stage(src,root,v,True)['status'],'FAIL');self.assertFalse((root/name).exists())
 def test_symlink_destination_is_rejected(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);outside=Path(d)/'outside';outside.mkdir();(root/'data').symlink_to(outside,target_is_directory=True)
   self.assertEqual(stage(src,root,v,True)['status'],'FAIL');self.assertEqual(list(outside.iterdir()),[])
 def test_source_change_after_preflight_is_detected(self):
  from unittest import mock
  import stage_local_client_inputs as stager
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);original=stager.check
   def changed(*args):
    result=original(*args);(src/name).write_bytes(b'changed after preflight');return result
   with mock.patch.object(stager,'check',side_effect=changed):result=stage(src,root,v,True)
   self.assertEqual(result['status'],'FAIL');self.assertEqual(result['copied'],[]);self.assertFalse((root/name).exists());self.assertEqual(list((root/name).parent.glob('.local-input-*')),[])
 def test_late_destination_is_not_overwritten(self):
  from unittest import mock
  import stage_local_client_inputs as stager
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);original=stager.os.link
   def collision(temporary,target):
    Path(target).write_bytes(b'arrived after preflight');return original(temporary,target)
   with mock.patch.object(stager.os,'link',side_effect=collision):result=stage(src,root,v,True)
   self.assertEqual(result['status'],'FAIL');self.assertEqual(result['copied'],[]);self.assertEqual((root/name).read_bytes(),b'arrived after preflight');self.assertEqual(list((root/name).parent.glob('.local-input-*')),[])
 def test_raw_inputs_require_all_selection(self):
  with tempfile.TemporaryDirectory() as d:
   src,root,v,name=self.fixture(d);raw='data/raw/synthetic.bin';p=src/raw;p.parent.mkdir(parents=True);p.write_bytes(b'own synthetic raw input');v['files'].append({'path':raw,'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'size':p.stat().st_size})
   self.assertEqual(stage(src,root,v)['planned'],[name]);self.assertEqual(stage(src,root,v,True)['copied'],[name]);self.assertFalse((root/raw).exists());self.assertEqual(stage(src,root,v,True,True)['copied'],[raw])
if __name__=='__main__':unittest.main()
