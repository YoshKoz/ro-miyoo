#!/usr/bin/env python3
"""Offline bootstrap refusal tests; no download, system package or device execution."""
import copy
import hashlib
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import setup_wsl as s


class Response(io.BytesIO):
    def geturl(self):return "https://github.com/example/pinned"


class SetupTests(unittest.TestCase):
    def setUp(self):self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)
    def tearDown(self):self.temp.cleanup()
    def archive(self,entries):
        path=self.root/("archive-"+str(len(list(self.root.glob('*.gz'))))+".tar.gz")
        with tarfile.open(path,"w:gz") as tf:
            for name,kind,body in entries:
                info=tarfile.TarInfo(name)
                if kind=="file":info.size=len(body);tf.addfile(info,io.BytesIO(body))
                elif kind=="link":info.type=tarfile.SYMTYPE;info.linkname=body;tf.addfile(info)
                else:info.type=tarfile.FIFOTYPE;tf.addfile(info)
        return path

    def test_plan_is_read_only(self):
        target=self.root/"sdk-new";before=set(self.root.iterdir())
        self.assertEqual(s.main(["plan","--root",str(target)]),0)
        self.assertEqual(set(self.root.iterdir()),before)

    def test_existing_root_never_installed_over(self):
        target=self.root/"sdk";target.mkdir();marker=target/"keep";marker.write_bytes(b"existing")
        with self.assertRaises(ValueError):s.install(target,s.lock())
        self.assertEqual(marker.read_bytes(),b"existing")

    def test_source_and_symlink_root_refused(self):
        with self.assertRaises(ValueError):s.root_path(s.REPO/"fake-sdk")
        link=self.root/"linked";link.symlink_to(self.root,target_is_directory=True)
        with self.assertRaises(ValueError):s.root_path(link/"sdk")
        with self.assertRaises(ValueError):s.root_path("/")
        with self.assertRaises(ValueError):s.root_path(Path.home())

    def test_locked_download_success_and_no_overwrite(self):
        payload=b"original SDK test bytes";row={"url":"https://github.com/test/sdk","bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()};dest=self.root/"sdk.gz"
        with patch.object(s.urllib.request,"urlopen",return_value=Response(payload)):s.download(row,dest)
        self.assertEqual(dest.read_bytes(),payload)
        with self.assertRaises(ValueError):s.download(row,dest)

    def test_wrong_download_hash_size_and_tls_keep_partial(self):
        for i,(body,want,digest) in enumerate(((b"abc",4,hashlib.sha256(b"abc").hexdigest()),(b"abc",3,"0"*64),(b"abcd",3,"0"*64))):
            dest=self.root/f"bad{i}";row={"url":"https://github.com/test/sdk","bytes":want,"sha256":digest}
            with patch.object(s.urllib.request,"urlopen",return_value=Response(body)):
                with self.assertRaises(ValueError):s.download(row,dest)
            self.assertFalse(dest.exists());self.assertTrue(dest.with_name(dest.name+".partial").exists())

    def test_download_rejects_a_non_https_redirect(self):
        row={"url":"https://github.com/test/sdk","bytes":3,"sha256":hashlib.sha256(b"abc").hexdigest()};response=Response(b"abc")
        response.geturl=lambda:"http://insecure.invalid/sdk"
        with patch.object(s.urllib.request,"urlopen",return_value=response):
            with self.assertRaises(ValueError):s.download(row,self.root/"bad-redirect")
        self.assertFalse((self.root/"bad-redirect").exists())

    def test_lock_agrees_with_authoritative_pins(self):
        data=s.lock();bad=copy.deepcopy(data);bad["archives"][0]["sha256"]="f"*64
        path=self.root/"lock.json";path.write_text(json.dumps(bad))
        with self.assertRaises(ValueError):s.lock(path)
        bad=copy.deepcopy(data);bad["steward"]["commit"]="f"*40;path.write_text(json.dumps(bad))
        with self.assertRaises(ValueError):s.lock(path)

    def test_archive_relocates_only_known_paths_inside_sdk(self):
        archive=self.archive([("prebuilt/bin/tool","file",b"original"),("mini/bin/tool","link","/opt/prebuilt/bin/tool"),
                              (s.SYSROOT+"/usr/sbin/xtables-legacy-multi","file",b"target"),
                              (s.SYSROOT+"/usr/bin/iptables-xml","link","/usr/sbin/xtables-legacy-multi")])
        dest=self.root/"sdk";changes=s.extract_sdk(archive,dest)
        self.assertEqual(len(changes),2);self.assertEqual((dest/"mini/bin/tool").read_bytes(),b"original")
        self.assertTrue((dest/s.SYSROOT/"usr/bin/iptables-xml").resolve().is_relative_to(dest))
        with self.assertRaises(ValueError):s.extract_sdk(archive,dest)

    def test_archive_path_traversal_absolute_and_special_files_refused(self):
        for i,entry in enumerate((("../escape","file",b"bad"),("/tmp/escape","file",b"bad"),("mini/pipe","fifo",None))):
            archive=self.archive([entry]);dest=self.root/f"sdk{i}"
            with self.assertRaises(ValueError):s.extract_sdk(archive,dest)
            self.assertFalse(dest.exists())

    def test_unknown_absolute_and_escaping_relative_links_refused(self):
        for i,target in enumerate(("/etc/passwd","../../../outside")):
            archive=self.archive([("mini/bin/bad","link",target)]);dest=self.root/f"sdk{i}"
            with self.assertRaises((ValueError,tarfile.TarError)):s.extract_sdk(archive,dest)
            self.assertFalse((dest/"mini/bin/bad").exists())

    def test_cpu_wrapper_respects_explicit_cpu_and_quotes_arguments(self):
        root=self.root/"sdk with space";bin_=root/"bin";real=root/"sdk/prebuilt/bin";bin_.mkdir(parents=True);real.mkdir(parents=True)
        tool="arm-linux-gnueabihf-gcc";backend=real/tool;backend.write_text('#!/usr/bin/python3\nimport json,sys\nprint(json.dumps(sys.argv[1:]))\n');backend.chmod(0o755)
        wrapper=bin_/tool;wrapper.write_text(s.wrapper_text(tool));wrapper.chmod(0o755)
        for explicit in ([],["-mcpu=cortex-a7"],["-march=armv7-a"]):
            literal="$(touch should-not-exist)"
            r=subprocess.run([str(wrapper),*explicit,literal],capture_output=True,text=True,check=True);args=json.loads(r.stdout)
            self.assertIn(literal,args);self.assertEqual(sum(a.startswith('-march=') for a in args),0 if explicit and explicit[0].startswith('-mcpu=') else 1)
            self.assertIn('--sysroot='+str(root/"sdk"/s.SYSROOT),args)
        self.assertFalse((Path.cwd()/"should-not-exist").exists())

    def test_activation_quotes_paths_without_changing_cc_path(self):
        root=self.root/"quote' and space";root.mkdir();file=root/"env.sh";file.write_text(s.env_text(root,root/"sdlc"))
        r=subprocess.run(["bash","-c",'. "$1"; printf "%s\\n" "$MIYOO_CROSS" "$MIYOO_SYSROOT" "$SDLC"',"test",str(file)],capture_output=True,text=True,check=True)
        self.assertEqual(r.stdout.splitlines(),[str(root/"bin/arm-linux-gnueabihf-"),str(root/"sdk"/s.SYSROOT),str(root/"sdlc")])
        self.assertNotIn("export CC=",file.read_text());self.assertNotIn("export PATH=",file.read_text())

    def test_elf_gate_rejects_host_and_wrong_abi(self):
        b=bytearray(52);b[:7]=b"\x7fELF\x01\x01\x01";struct.pack_into("<H",b,18,40);struct.pack_into("<I",b,36,0x5000400)
        p=self.root/"gate";p.write_bytes(b);s.elf(p)
        for offset,fmt,value in ((18,"H",62),(36,"I",0x5000200)):
            bad=bytearray(b);struct.pack_into("<"+fmt,bad,offset,value);p.write_bytes(bad)
            with self.assertRaises(ValueError):s.elf(p)

    def test_arm_runner_uses_scoped_cross_prefix(self):
        env={**os.environ,"MIYOO_CROSS":str(self.root/"scoped-prefix-"),"MIYOO_TOOLCHAIN":str(self.root/"legacy"),"ARM_OUT":str(self.root/"out"),"ARM_CORE_ONLY":"1"}
        r=subprocess.run(["bash",str(s.REPO/"tools/arm_qemu_test.sh")],env=env,capture_output=True,text=True)
        self.assertEqual(r.returncode,77);self.assertIn(str(self.root/"scoped-prefix-gcc"),r.stderr)

    def test_arm_runner_missing_emulator_is_not_run(self):
        prefix=self.root/"arm-";compiler=Path(str(prefix)+"gcc");compiler.write_text("#!/bin/sh\nexit 99\n");compiler.chmod(0o755)
        env={**os.environ,"MIYOO_CROSS":str(prefix),"QEMU_ARM":str(self.root/"missing-qemu"),"ARM_OUT":str(self.root/"out"),"ARM_CORE_ONLY":"1"}
        r=subprocess.run(["bash",str(s.REPO/"tools/arm_qemu_test.sh")],env=env,capture_output=True,text=True)
        self.assertEqual(r.returncode,77);self.assertIn("not installed",r.stderr)

    def test_cli_missing_environment_is_failure_without_install(self):
        root=self.root/"missing";self.assertEqual(s.main(["verify","--root",str(root)]),1);self.assertFalse(root.exists())


if __name__=="__main__":unittest.main()
