from pathlib import Path
import os,json,subprocess,datetime,hashlib
root=Path('/home/g14-user1/toolchains/ro-miyoo/20261120');bin_=root/'bin';bin_.mkdir();rows=[]
for name in ('gcc','g++','cpp'):
 tool='arm-linux-gnueabihf-'+name
 text='''#!/bin/sh
set -eu
sdk_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
exec "$sdk_root/sdk/prebuilt/bin/TOOL" --sysroot="$sdk_root/sdk/mini/arm-buildroot-linux-gnueabihf/sysroot" -B"$sdk_root/bin/" -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard "$@"
'''.replace('TOOL',tool)
 p=bin_/tool;p.write_text(text);p.chmod(0o755);rows.append({'file':p.name,'kind':'compiler wrapper','sha256':hashlib.sha256(p.read_bytes()).hexdigest()})
for name in ('ar','as','addr2line','elfedit','gprof','nm','objcopy','objdump','ranlib','readelf','size','strings','strip','c++filt'):
 tool='arm-linux-gnueabihf-'+name;target=root/'sdk/prebuilt/bin'/tool
 if not target.exists():raise RuntimeError('missing SDK tool '+tool)
 (bin_/tool).symlink_to(os.path.relpath(target,bin_));rows.append({'file':tool,'target':os.readlink(bin_/tool)})
for name in ('arm-linux-gnueabihf-ld','arm-linux-gnueabihf-ld.bfd','ld'):
 (bin_/name).symlink_to('../sdk/prebuilt/arm-linux-gnueabihf/bin/ld.bfd');rows.append({'file':name,'target':os.readlink(bin_/name)})
(bin_/'as').symlink_to('../sdk/prebuilt/arm-linux-gnueabihf/bin/as')
(bin_/'cmake').symlink_to('../sdk/mini/bin/cmake')
env='''# Source this file only in the terminal used for Miyoo cross builds. No startup files are changed.
export RO_MIYOO_SDK_ROOT='ROOT'
export MIYOO_CROSS='ROOT/bin/arm-linux-gnueabihf-'
export MIYOO_SYSROOT='ROOT/sdk/mini/arm-buildroot-linux-gnueabihf/sysroot'
export SDLC='ROOT/sdlc'
'''.replace('ROOT',str(root));(root/'env.sh').write_text(env)
Path('outputs/miyoo-sdk/wrappers.json').write_text(json.dumps({'reason':'vendor Buildroot wrapper hardcodes /opt/prebuilt; real official GCC is used with explicit sysroot/ARMv7/Cortex-A7/NEON/hard-float and BFD in user prefix','wrappers':rows},indent=2))
out=root/'probes';out.mkdir();(out/'hello.c').write_text('#include <stdio.h>\nint main(void) { puts("ro-miyoo ARM toolchain probe"); return 0; }\n')
argv=[str(bin_/'arm-linux-gnueabihf-gcc'),'-Wall','-Wextra','-Werror',str(out/'hello.c'),'-o',str(out/'hello')]
r=subprocess.run(argv,capture_output=True,text=True);Path('outputs/miyoo-sdk/compiler-probe.json').write_text(json.dumps({'argv':argv,'exit':r.returncode,'stdout':r.stdout,'stderr':r.stderr},indent=2));r.check_returncode()
print('Compiler probe built',out/'hello',flush=True)
for argv in [[str(bin_/'arm-linux-gnueabihf-gcc'),'--version'],['file',str(out/'hello')],[str(bin_/'arm-linux-gnueabihf-readelf'),'-h',str(out/'hello')],[str(bin_/'arm-linux-gnueabihf-readelf'),'-l',str(out/'hello')]]:
 r=subprocess.run(argv,capture_output=True,text=True,check=True);print(r.stdout)
