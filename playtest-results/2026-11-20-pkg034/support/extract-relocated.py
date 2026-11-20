from pathlib import Path,PurePosixPath
import tarfile,json,os,posixpath,datetime
root=Path('/home/g14-user1/toolchains/ro-miyoo/20261120');archive=root/'downloads/mini_toolchain-v1.0.tar.gz';dest=root/'sdk';changes=[]
if dest.exists():raise RuntimeError('SDK directory exists, no overwrite')
sysroot='mini/arm-buildroot-linux-gnueabihf/sysroot'
def relocate(member,path):
 if member.issym() and member.linkname.startswith('/'):
  old=member.linkname
  if old.startswith('/opt/prebuilt/'):target='prebuilt/'+old[len('/opt/prebuilt/'):]
  elif old.startswith('/opt/mini/'):target='mini/'+old[len('/opt/mini/'):]
  elif member.name.startswith(sysroot+'/') and (old.startswith('/usr/share/fontconfig/') or old == '/usr/sbin/xtables-legacy-multi'):
   target=sysroot+old
  else:raise ValueError('unknown absolute SDK link '+member.name+' -> '+old)
  new=posixpath.relpath(target,posixpath.dirname(member.name))
  changes.append({'file':member.name,'original_target':old,'relocated_target':new})
  member=member.replace(linkname=new,deep=False)
 return tarfile.data_filter(member,path)
with tarfile.open(archive,'r:gz') as tf:
 members=tf.getmembers();total=sum(m.size for m in members)
 for m in members:
  p=PurePosixPath(m.name)
  if p.is_absolute() or '..' in p.parts or not p.parts or p.parts[0] not in ('mini','prebuilt') or not (m.isfile() or m.isdir() or m.issym() or m.islnk()):raise ValueError('unsafe member '+m.name)
 if total>12*1024**3:raise ValueError('unpacked size cap exceeded')
 dest.mkdir(mode=0o700);tf.extractall(dest,members=members,filter=relocate)
Path('outputs/miyoo-sdk/sdk-relocation.json').write_text(json.dumps({'archive_sha256':'8addff71be4b015a4e1aef51e43635e50978d558a1675f5b1664124e8437d071','unpacked_bytes':total,'absolute_links_relocated':changes},indent=2))
print('Extracted',total,'bytes; relocated',len(changes),'known absolute symlinks',flush=True)
for p in sorted(dest.rglob('*')):
 if p.name in ('ld','ld.bfd','arm-linux-gnueabihf-ld','arm-linux-gnueabihf-ld.bfd') and '/bin/' in str(p):print(p.relative_to(dest),'->',os.readlink(p) if p.is_symlink() else 'regular file',flush=True)
