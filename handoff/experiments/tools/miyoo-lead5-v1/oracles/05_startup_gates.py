"""Hidden cross-module fail-closed startup verdict checks; does not run Miyoo."""
from pathlib import Path
import sys
root=Path(sys.argv[1]);sys.path.insert(0,str(root/'tools'))
import startgate,startup_gate
bad=startgate.GateInputs(log_text='',exit_code=1,timed_out=True,log_age_seconds=0,identity=True)
verdict=startgate.evaluate(bad)
assert verdict['IDENTITY_OK']['verdict']=='PASS'
assert verdict['DEVICE_READY']['verdict']=='FAIL',verdict
probe='SDLPROBE_V1\nprobe version 2.0.20\nprobe driver 0 mini\nprobe current mini\nprobe frame 1\nprobe ok 1\n'
game='render driver: software\nfirst frame: present=1 driver=mini t=2ms\nexit: 5 s, avg fps=50\nrun: synthetic-001\n'
options=dict(candidate_sha='a'*64,installed_sha='a'*64,
             manifest_sha='b'*64,installed_manifest_sha='b'*64,
             probe_text=probe,game_text=game,probe_exit=0,game_exit=0,
             cleanup_ok=True,deadline_ok=True,log_fresh=True,candidate_unchanged=True)
valid=startup_gate.evaluate(**options)
assert valid['IDENTITY_OK'] and valid['RUNTIME_COMPATIBLE'] and valid['STARTUP_OK'],valid
assert valid['DEVICE_READY'],valid
failed=startup_gate.evaluate(**{**options,'game_exit':1})
assert failed['IDENTITY_OK'] and failed['RUNTIME_COMPATIBLE'] and not failed['STARTUP_OK'],failed
assert failed['DEVICE_READY'] is False,failed
print('ORACLE_OK: independent identity, runtime, startup, combined device-ready gate')
