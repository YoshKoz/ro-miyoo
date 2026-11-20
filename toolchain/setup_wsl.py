#!/usr/bin/env python3
"""Pinned, user-local SDK setup. No sudo, shell-profile edit, deployment, reset or cleanup.

plan is read-only; install requires a new root. Failures and partial output are retained.
Python >=3.12 is required for tarfile's data filter. See BUILD.md for the existing host prerequisites.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import posixpath
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tarfile
import urllib.request

REPO = Path(__file__).resolve().parent.parent
LOCK_PATH = Path(__file__).with_name("miyoo-sdk-lock.json")
SYSROOT = "mini/arm-buildroot-linux-gnueabihf/sysroot"
TOOLS = ("ar","as","addr2line","elfedit","gprof","nm","objcopy","objdump","ranlib","readelf","size","strings","strip","c++filt")
HOST = ("gcc","g++","make","autoconf","automake","libtoolize","git","cmake","pkg-config","file","tar","patch")
LIBS = ("libSDL2.a","libSDL2_image.a","libSDL2_mixer.a","libSDL2_ttf.a","libjson-c.a")


def need(ok, message):
    if not ok: raise ValueError(message)


def sha(path):
    with Path(path).open("rb") as stream: return hashlib.file_digest(stream,"sha256").hexdigest()


def json_new(path, obj):
    with Path(path).open("x") as stream: json.dump(obj,stream,indent=2,allow_nan=False);stream.write("\n")


def lock(path=LOCK_PATH):
    obj=json.loads(Path(path).read_text());need(obj.get("schema")==1,"unknown SDK lock schema")
    for row in [obj["sdk"],*obj["archives"]]:
        need(re.fullmatch(r"[a-f0-9]{64}",row["sha256"]) and type(row["bytes"]) is int and row["bytes"]>0,"invalid lock hash/size")
        need(row["url"].startswith("https://github.com/") and row["file"]==Path(row["file"]).name,"noncanonical upstream lock")
    # SDL pins remain the single authority; refuse a stale duplicate installer lock.
    pins=(REPO/"toolchain/pins.sh").read_text()
    need("PIN_STEWARD_COMMIT="+obj["steward"]["commit"] in pins and "PIN_JSONC_COMMIT="+obj["jsonc"]["commit"] in pins,"git lock disagrees with pins.sh")
    for row in obj["archives"]: need(row["file"]+"|"+row["sha256"] in pins,"archive lock disagrees with pins.sh")
    return obj


def root_path(path):
    path=Path(path).expanduser().absolute()
    need(len(path.parts)>=3 and path!=Path.home(),"use a dedicated SDK directory")
    need(not any(p.is_symlink() for p in (path,*path.parents)),"symlink SDK root/ancestor refused")
    need(not path.is_relative_to(REPO),"SDK must be outside source repository")
    return path


def download(row, destination):
    destination=Path(destination);partial=destination.with_name(destination.name+".partial")
    need(not destination.exists() and not partial.exists(),"download exists; retained data is not overwritten")
    h=hashlib.sha256();size=0
    with urllib.request.urlopen(row["url"],timeout=60) as source,partial.open("xb") as target:
        need(source.geturl().startswith("https://"),"download redirected away from HTTPS")
        for chunk in iter(lambda:source.read(1024*1024),b""):
            size+=len(chunk);need(size<=row["bytes"],"download exceeds pinned size")
            target.write(chunk);h.update(chunk)
    need(size==row["bytes"] and h.hexdigest()==row["sha256"],"download size/SHA-256 mismatch; partial retained")
    partial.rename(destination)


def extract_sdk(archive, destination):
    destination=Path(destination);need(not destination.exists(),"SDK directory exists")
    changes=[]
    def filter_(member, path):
        if member.issym() and member.linkname.startswith("/"):
            old=member.linkname
            if old.startswith("/opt/prebuilt/"): target="prebuilt/"+old[len("/opt/prebuilt/"):]
            elif old.startswith("/opt/mini/"): target="mini/"+old[len("/opt/mini/"):]
            elif member.name.startswith(SYSROOT+"/") and (old.startswith("/usr/share/fontconfig/") or old=="/usr/sbin/xtables-legacy-multi"): target=SYSROOT+old
            else: raise ValueError("unrecognized absolute SDK link: "+member.name+" -> "+old)
            relocated=posixpath.relpath(target,posixpath.dirname(member.name))
            changes.append({"file":member.name,"original":old,"relocated":relocated})
            member=member.replace(linkname=relocated,deep=False)
        return tarfile.data_filter(member,path)
    with tarfile.open(archive,"r:gz") as tf:
        members=tf.getmembers();need(len(members)<=100000 and sum(m.size for m in members)<=12*1024**3,"SDK extraction size/count cap")
        for m in members:
            p=PurePosixPath(m.name)
            need(not p.is_absolute() and ".." not in p.parts and p.parts and p.parts[0] in ("mini","prebuilt"),"unsafe SDK member: "+m.name)
            need(m.isfile() or m.isdir() or m.issym() or m.islnk(),"special SDK file refused")
        destination.mkdir(mode=0o700);tf.extractall(destination,members=members,filter=filter_)
    return changes


def wrapper_text(tool):
    return '''#!/bin/sh
set -eu
sdk_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
have_cpu=0
for arg in "$@"; do
    case "$arg" in -mcpu=*|-march=*) have_cpu=1 ;; esac
done
if [ "$have_cpu" -eq 0 ]; then set -- -march=armv7-a -mtune=cortex-a7 "$@"; fi
exec "$sdk_root/sdk/prebuilt/bin/TOOL" --sysroot="$sdk_root/sdk/mini/arm-buildroot-linux-gnueabihf/sysroot" -B"$sdk_root/bin/" -mfpu=neon-vfpv4 -mfloat-abi=hard "$@"
'''.replace("TOOL",tool)


def env_text(root,sdlc):
    return "# Source only for cross builds; no global CC/PATH or startup files changed.\n"+"".join(
        "export "+name+"="+shlex.quote(str(value))+"\n" for name,value in (
            ("RO_MIYOO_SDK_ROOT",root),("MIYOO_CROSS",root/"bin/arm-linux-gnueabihf-"),
            ("MIYOO_SYSROOT",root/"sdk"/SYSROOT),("SDLC",sdlc)))


def wrappers(root,sdlc):
    root=Path(root);bin_=root/"bin";bin_.mkdir()
    for name in ("gcc","g++","cpp"):
        p=bin_/("arm-linux-gnueabihf-"+name);p.write_text(wrapper_text(p.name));p.chmod(0o755)
    for name in TOOLS:
        p=bin_/("arm-linux-gnueabihf-"+name);target=root/"sdk/prebuilt/bin"/p.name
        need(target.is_file(),"missing SDK binutil "+p.name);p.symlink_to(os.path.relpath(target,bin_))
    for name in ("arm-linux-gnueabihf-ld","arm-linux-gnueabihf-ld.bfd","ld"):
        (bin_/name).symlink_to("../sdk/prebuilt/arm-linux-gnueabihf/bin/ld.bfd")
    (bin_/"as").symlink_to("../sdk/prebuilt/arm-linux-gnueabihf/bin/as")
    (bin_/"cmake").symlink_to("../sdk/mini/bin/cmake")
    with (root/"env.sh").open("x") as stream:stream.write(env_text(root,sdlc))


def clone(row, destination, run):
    need(not Path(destination).exists(),"source destination exists")
    run(["git","init","-q",str(destination)])
    run(["git","-C",str(destination),"remote","add","origin",row["url"]])
    run(["git","-C",str(destination),"fetch","--depth","1","origin",row["commit"]])
    run(["git","-C",str(destination),"-c","advice.detachedHead=false","switch","--detach","FETCH_HEAD"])


def environment(root,sdlc):
    return {**os.environ,"MIYOO_CROSS":str(root/"bin/arm-linux-gnueabihf-"),"MIYOO_SYSROOT":str(root/"sdk"/SYSROOT),"SDLC":str(sdlc),"GIT_OPTIONAL_LOCKS":"0"}


def elf(path):
    with Path(path).open("rb") as stream:b=stream.read(52)
    need(len(b)==52 and b[:7]==b"\x7fELF\x01\x01\x01" and struct.unpack_from("<H",b,18)[0]==40,"not ELF32 little-endian ARM: "+str(path))
    flags=struct.unpack_from("<I",b,36)[0];need(flags&0x400 and not flags&0x200,"wrong hard-float ABI")


def verify(root,sdlc,obj):
    need(sha(root/"downloads"/obj["sdk"]["file"])==obj["sdk"]["sha256"],"SDK archive changed")
    need(sha(root/"sdk/prebuilt/bin/arm-linux-gnueabihf-gcc")==obj["sdk"]["compiler_sha256"],"compiler backend changed")
    for name in ("gcc","g++","cpp"):
        p=root/"bin"/("arm-linux-gnueabihf-"+name);need(p.read_text()==wrapper_text(p.name),"compiler wrapper changed")
    need((root/"env.sh").read_text()==env_text(root,sdlc),"activation file changed")
    for name in (*("arm-linux-gnueabihf-"+n for n in TOOLS),"as","ld","cmake","arm-linux-gnueabihf-ld","arm-linux-gnueabihf-ld.bfd"):
        p=root/"bin"/name;need(p.is_symlink() and p.resolve().is_relative_to(root/"sdk") and p.is_file(),"unexpected/missing tool link "+name)
    for row in obj["archives"]:need(sha(sdlc/"steward/dependency"/row["file"])==row["sha256"],"SDL archive changed")
    for label,folder in (("steward",sdlc/"steward"),("jsonc",sdlc/"steward/dependency/json-c")):
        actual=subprocess.run(["git","-C",str(folder),"rev-parse","HEAD"],capture_output=True,text=True,check=True).stdout.strip();need(actual==obj[label]["commit"],label+" pin changed")
    subprocess.run(["bash","-c",'. "$1"; pin_sdl_backend "$2"',"pins",str(REPO/"toolchain/pins.sh"),str(sdlc/"install/include/SDL2/SDL_config.h")],check=True)
    libraries={name:sha(sdlc/"install/lib"/name) for name in LIBS}
    for name in ("hello","fulltest"):elf(sdlc/"out"/name)
    compiler=root/"bin/arm-linux-gnueabihf-gcc"
    version=subprocess.run([str(compiler),"--version"],capture_output=True,text=True,check=True).stdout.splitlines()[0]
    sysroot=subprocess.run([str(compiler),"-print-sysroot"],capture_output=True,text=True,check=True).stdout.strip();need(sysroot==str(root/"sdk"/SYSROOT),"wrong effective compiler sysroot")
    return {"status":"PASS (host build only)","root":str(root),"sdlc":str(sdlc),"compiler":version,"sysroot":sysroot,"library_sha256":libraries,"device":"NOT RUN"}


def install(root,obj):
    need(not root.exists(),"installation root exists; use a new root; no files removed")
    missing=[name for name in HOST if not shutil.which(name)];need(not missing,"missing host tools: "+", ".join(missing)+"; install documented Ubuntu prerequisites first")
    root.mkdir(parents=True,mode=0o700);(root/"downloads").mkdir();(root/"logs").mkdir();records=[]
    def run(argv,extra=None):
        i=len(records);start=datetime.datetime.now(datetime.timezone.utc).isoformat();r=subprocess.run(argv,cwd=REPO,env={**environment(root,root/"sdlc"),**(extra or {})},capture_output=True,text=True)
        (root/"logs"/f"{i:02}.stdout").write_text(r.stdout);(root/"logs"/f"{i:02}.stderr").write_text(r.stderr)
        records.append({"argv":argv,"cwd":str(REPO),"environment":{k:environment(root,root/"sdlc")[k] for k in ("MIYOO_CROSS","MIYOO_SYSROOT","SDLC")},"extra":extra or {},"start":start,"end":datetime.datetime.now(datetime.timezone.utc).isoformat(),"exit":r.returncode,"stdout":f"logs/{i:02}.stdout","stderr":f"logs/{i:02}.stderr"});(root/"commands.json").write_text(json.dumps(records,indent=2));r.check_returncode()
    download(obj["sdk"],root/"downloads"/obj["sdk"]["file"])
    json_new(root/"sdk-relocation.json",extract_sdk(root/"downloads"/obj["sdk"]["file"],root/"sdk"))
    wrappers(root,root/"sdlc")
    (root/"sdlc").mkdir();clone(obj["steward"],root/"sdlc/steward",run)
    deps=root/"sdlc/steward/dependency";deps.mkdir()
    for row in obj["archives"]:download(row,deps/row["file"])
    clone(obj["jsonc"],deps/"json-c",run)
    run(["bash","toolchain/test-pins.sh"])
    run(["bash","toolchain/build-wsl.sh",str(root/"sdlc")],{"VERIFY_ONLY":"1"})
    run(["bash","toolchain/build-wsl.sh",str(root/"sdlc")])
    report=verify(root,root/"sdlc",obj);json_new(root/"installation.json",report);return report


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("action",choices=("plan","install","verify"),nargs="?",default="plan")
    p.add_argument("--root",default=str(Path.home()/"toolchains/ro-miyoo/20261120"));p.add_argument("--sdlc",help="verify a recorded alternative build within the same root")
    args=p.parse_args(argv)
    try:
        obj=lock();root=root_path(args.root);sdlc=Path(args.sdlc).absolute() if args.sdlc else root/"sdlc"
        need(sdlc.is_relative_to(root) and not any(p.is_symlink() for p in (sdlc,*sdlc.parents)),"SDL build must be inside this SDK root without symlink ancestors")
        need(not args.sdlc or args.action=="verify","--sdlc is only for verify")
        need(sys.version_info>=(3,12),"Python >=3.12 required for safe archive extraction")
        if args.action=="plan":report={"action":"plan only, no files changed","root":str(root),"already_exists":root.exists(),"download_bytes":sum(r["bytes"] for r in [obj["sdk"],*obj["archives"]]),"missing_host_tools":[n for n in HOST if not shutil.which(n)],"sdk_sha256":obj["sdk"]["sha256"]}
        elif args.action=="verify":report=verify(root,sdlc,obj)
        else:report=install(root,obj)
        print(json.dumps(report,indent=2));return 0
    except (ValueError,OSError,KeyError,tarfile.TarError,subprocess.SubprocessError) as error:
        print("FAIL: "+str(error)+". Partial files/logs retained; nothing cleaned or deployed.",file=sys.stderr);return 1


if __name__=="__main__":sys.exit(main())
