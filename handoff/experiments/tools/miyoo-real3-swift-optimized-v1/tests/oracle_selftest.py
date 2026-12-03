#!/usr/bin/env python3
"""Trusted independent oracle selftest using mock source modules, no RO source copied."""
from pathlib import Path
import subprocess, sys, tempfile

HERE=Path(__file__).resolve().parents[1]

def check(cmd):
    p=subprocess.run(cmd,capture_output=True,text=True,timeout=30)
    return p.returncode,(p.stdout+p.stderr)

with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    (root/'engine').mkdir();(root/'tools').mkdir()
    (root/'engine/ro_jobs.h').write_text('''#include <limits.h>
typedef enum {RO_JOB_NOVICE=0, RO_JOB_KNIGHT=1} RoJobId;
int ro_job_calc_max_hp(RoJobId,int,int); int ro_job_calc_max_sp(RoJobId,int,int);
''')
    impl='''#include "ro_jobs.h"
int ro_job_calc_max_hp(RoJobId job,int lv,int v){
  int base = lv>=99?10000:40;
  if(v<0)v=0;
  return (int)(((long long)base*(100+v))/100);
}
int ro_job_calc_max_sp(RoJobId job,int lv,int v){
  int base=lv>=99?10000:(job==0?11:13);
  if(v<0)v=0;
  return (int)(((long long)base*(100+v))/100);
}
'''
    fixed='''#include "ro_jobs.h"
int ro_job_calc_max_hp(RoJobId job,int lv,int v){
  long long base=lv>=99?10000:40;
  long long n = v<0?0:v;
  long long result=base*(100+n)/100;
  return result>INT_MAX?INT_MAX:(int)result;
}
int ro_job_calc_max_sp(RoJobId job,int lv,int v){
  long long base=lv>=99?10000:(job==0?11:13);
  long long n=v<0?0:v;
  long long result=base*(100+n)/100;
  return result>INT_MAX?INT_MAX:(int)result;
}
'''
    src=root/'engine/ro_jobs.c'
    cmd=['gcc','-std=c99','-O1','-g','-Wall','-Wextra','-Wno-unused-parameter',
         '-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(root/'engine'),str(src),
         str(HERE/'oracles/01_jobs_limits.c'),'-o',str(root/'jobs')]
    for tag,code,expect_ok in [('bad',impl,False),('good',fixed,True)]:
        src.write_text(code)
        rc,out=check(cmd)
        assert rc==0,(tag,'compile',out)
        rc,out=check([str(root/'jobs')])
        assert (rc==0)==expect_ok,(tag,rc,out)
        print('C oracle',tag,'PASS' if expect_ok else 'REJECTED')

    save_bad='''import re, struct

def const(src,name): return int(re.search(r"#define %s\\s+(\\d+)"%name,src).group(1))
def dump(path,name_len,max_inv,max_storage=32):
    b=open(path,'rb').read()
    ver=struct.unpack_from('<I',b,4)[0]
    return 'save.dat: v2 zeny=42 hp=100' if len(b)>100 else struct.unpack_from('<I',b,200)[0]
'''
    save_good='''import re, struct

def const(src,name): return int(re.search(r"#define %s\\s+(\\d+)"%name,src).group(1))
def dump(path,name_len,max_inv,max_storage=32):
    b=open(path,'rb').read()
    if len(b)<100: return 'truncated save'
    return 'save.dat: v2 zeny=42 hp=100'
'''
    (root/'engine/core.h').write_text('#define RO_NAME_LEN 16\n#define RO_MAX_INV 32\n#define RO_MAX_STORAGE 32\n')
    src=root/'tools/ro_save_dump.py'
    for tag,code,expect_ok in [('bad',save_bad,False),('good',save_good,True)]:
        src.write_text(code)
        rc,out=check([sys.executable,str(HERE/'oracles/02_save_truncation.py'),str(root)])
        assert (rc==0)==expect_ok,(tag,rc,out)
        print('Save oracle',tag,'PASS' if expect_ok else 'REJECTED')

    (root/'tools/ro_world.py').write_text('RENEWAL_LAYOUT=set()\n')
    reg_bad='''import struct

def read_rinfo(path):
    b=path.read_bytes()
    off=24
    n=struct.unpack_from('<H',b,off)[0];off+=2
    for i in range(n): k=b[off+53];off+=54+2*k
    return {'npcs':n,'spawns':0,'shops':0}
def start_node(region,spec):
    areas=[a for a in region.grid[spec][2] if a>=0]
    return spec,max(set(areas),key=areas.count)
'''
    reg_good='''import struct

def read_rinfo(path):
    b=path.read_bytes()
    off=24
    n=struct.unpack_from('<H',b,off)[0];off+=2
    for i in range(n):
        if len(b)<off+54: raise ValueError('truncated NPC record')
        k=b[off+53];off+=54+2*k
    return {'npcs':n,'spawns':0,'shops':0}
def start_node(region,spec):
    areas=[a for a in region.grid[spec][2] if a>=0]
    if not areas: raise ValueError('no walkable cells')
    return spec,max(set(areas),key=areas.count)
'''
    # The independent oracle uses a RINF header followed by three counters; use this minimal parser.
    src=root/'tools/region_gate.py'
    for tag,code,expect_ok in [('bad',reg_bad,False),('good',reg_good,True)]:
        src.write_text(code)
        rc,out=check([sys.executable,str(HERE/'oracles/03_region_corruption.py'),str(root)])
        assert (rc==0)==expect_ok,(tag,rc,out)
        print('Region oracle',tag,'PASS' if expect_ok else 'REJECTED')

print('ORACLE_SELFTEST=PASS 6/6 expected checks')
