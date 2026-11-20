#!/usr/bin/env python3
"""Synthetic refusal/transport tests. These never constitute a physical-device PASS."""
import argparse
import copy
import json
from pathlib import Path
import shutil
import struct
import tempfile
import unittest
import zipfile

import playtest_kit as k


def replace(path, obj):
    path.write_text(json.dumps(obj, allow_nan=False))


def snapshot(gold=10000, count=0, hp=10):
    return {"schema":1,"save_version":8,"persistent":{"map":"prt_in","position":[48,96],"level":1,"exp":0,
            "job_id":0,"job_level":1,"job_exp":0,"bash_lv":0,"gold":gold,"status_points":40,"stats":[1]*6,
            "inventory":[[501,count]] if count else [],"storage":[],"equipment":[0]*7,"refine":[0,0],"cards":[0,0],
            "palettes":[0,0],"weapon_ele":0,"respawn":["prontera",156,208]},
            "volatile":{"hp":hp,"max_hp":40,"sp":10,"max_sp":10},
            "expected":{"potion_id":501,"buy_price":50,"sell_price":25,"str_cost":2,"bash_sp":8}}


def log(commit, seconds=150, fps=60, hwm=12000):
    out = [f"ro-miyoo {commit} start: map=x assets=assets MemAvailable=123 kB"]
    for t in range(10,seconds+1,10):
        out += [f"perf t={t}s fps={fps} worst_frame=20ms VmRSS=10000 kB VmHWM={hwm} kB MemAvailable=100000 kB mons=3 map=prt_fild08 yaw=0",
                f"prof t={t}s ms/frame: tick=0.1 draw=1.0 ground=0.5 copy=0.1 present=0.1 busy_max=5.0 cells/frame=12.0 ground_submits/frame=1.0"]
    return "\n".join(out)+"\nexit code: 0\n"


class KitTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(); self.root = Path(self.temp.name)
        self.kit = self.root/"kit"; self.kit.mkdir(); (self.kit/"sessions").mkdir()
        self.app = self.root/"app"; self.app.mkdir(); (self.app/"assets").mkdir()
        (self.app/"assets/a.txt").write_text("original synthetic asset")
        self.binary = self.app/"ro_miyoo"
        b = bytearray(100); b[:7] = b"\x7fELF\x01\x01\x01"; struct.pack_into("<HH",b,16,2,40); struct.pack_into("<I",b,36,0x400)
        self.binary.write_bytes(b)
        self.commit = "a"*40
        assets = k.inventory(self.app/"assets")
        self.meta = {"schema":1,"source":{"commit":self.commit,"tree":"b"*40,"status":""},
                     "asset_inventory_sha256":k.identity(assets),"installed_assets_sha256":k.identity(assets),
                     "helper":{"sha256":"c"*64,"bytes":100}}
        k.write(self.kit/"kit.json", self.meta); k.write(self.kit/"private-assets.json",assets)
        self.fixture_hash = {"sha256":"d"*64,"bytes":100}
        k.write(self.kit/"fixtures.json",{"shop-ready.dat":{**self.fixture_hash,"snapshot":snapshot()}})
        self.result = {"schema":1,"tester":"Synthetic tester","device":"synthetic","onion":"synthetic","cpu_policy":"test","volume":"on",
                       "checks":[{"id":p,"status":"NOT RUN","session":"","start_s":None,"end_s":None,"physical_confirmed":False,"observation":"","evidence":[]} for p in k.PHASES],
                       "restart_sessions":[],"state_checks":{},"owner_signoff":"PENDING"}
        k.write(self.kit/"result.json",self.result)
        self.record = {"commit":self.commit,"tree":"b"*40,"clean":True,"asset_inventory_sha256":self.meta["asset_inventory_sha256"],
                       "compiler":"synthetic","sdk_pins":"synthetic","commands":"synthetic","readelf":"synthetic","library_closure":"synthetic","ro_version":self.commit}
        self.receipt = self.root/"receipt.json"; k.write(self.receipt,self.record)
        self.package = self.root/"package.zip"
        self.zip()

    def tearDown(self): self.temp.cleanup()

    def zip(self, wrong_binary=False, wrong_asset=False, duplicate=False):
        with zipfile.ZipFile(self.package,"w") as z:
            z.writestr("App/ROMiyoo/ro_miyoo", b"wrong" if wrong_binary else self.binary.read_bytes())
            z.writestr("App/ROMiyoo/assets/a.txt", "wrong" if wrong_asset else "original synthetic asset")
            if duplicate: z.writestr("../escape", "bad")

    def bind(self):
        k.bind(argparse.Namespace(kit=self.kit,binary=self.binary,package=self.package,build_record=self.receipt))

    def session(self,name="s1",body=None):
        k.begin(argparse.Namespace(kit=self.kit,app=self.app,session=name,fixture="new-character"))
        (self.app/"log.txt").write_text(body or log(self.commit))
        trace = [{"t":t,"map":"prt_fild08","x":48,"y":96,"yaw":0,"lv":1,"hp":10,"sp":10,"zeny":0,"kind":kind,"msg":name}
                 for t,kind in ((0,"start"),(5998,"quit"),(5999,"save"))]
        (self.app/"trace.jsonl").write_text("\n".join(json.dumps(t) for t in trace)+"\n")
        if name != "s1":
            with (self.app/"log.txt").open("a") as f: f.write(f"synthetic-session {name}\n")
        return k.capture(argparse.Namespace(kit=self.kit,session=name,save=[]))

    def all_phase_claims(self):
        for c in self.result["checks"]:
            c.update(status="PASS",session="s1",start_s=0,end_s=150,physical_confirmed=True,observation="Synthetic observation, not device evidence",
                     evidence=["sessions/s1/raw/log.txt"])
        replace(self.kit/"result.json",self.result)

    def state(self,snap=None):
        return {"schema":1,"save":self.fixture_hash,"snapshot":snap or snapshot(),
                "execution":{"exit":0,"helper":self.meta["helper"],"assets_sha256":self.meta["asset_inventory_sha256"]}}

    def test_unbound_draft_not_pass_and_export_reproducible(self):
        self.assertEqual(k.validate(self.kit)["status"],"BLOCKED")
        out=self.root/"public"; k.export(argparse.Namespace(kit=self.kit,out=out))
        self.assertEqual(k.verify_public(argparse.Namespace(out=out)),77)

    def test_real_gate_rejects_host_wrong_abi_and_flags(self):
        for offset,fmt,value in ((18,"H",62),(36,"I",0),(36,"I",0x600)):
            b=bytearray(self.binary.read_bytes()); struct.pack_into("<"+fmt,b,offset,value)
            test=self.root/f"bad-{value}";test.write_bytes(b)
            with self.assertRaises(ValueError): k.arm_elf(test)

    def test_binary_and_asset_package_mismatch(self):
        for bad_bin,bad_asset in ((True,False),(False,True)):
            self.zip(bad_bin,bad_asset)
            with self.assertRaises(ValueError): self.bind()
        self.zip(duplicate=True)
        with self.assertRaises(ValueError): self.bind()

    def test_record_dirty_source_stamp_and_asset_mismatch(self):
        for key,value in (("clean",False),("commit","e"*40),("ro_version","old"),("asset_inventory_sha256","0"*64)):
            bad=dict(self.record);bad[key]=value;replace(self.receipt,bad)
            with self.assertRaises(ValueError): self.bind()

    def test_binding_and_captures_are_not_overwritten(self):
        self.bind()
        with self.assertRaises(FileExistsError): self.bind()
        self.session()
        with self.assertRaises(ValueError): k.capture(argparse.Namespace(kit=self.kit,session="s1",save=[]))
        with self.assertRaises(FileExistsError): k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s1",fixture="new-character"))

    def test_stale_log_and_trace_refused_but_retained(self):
        self.bind();self.session()
        k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s2",fixture="new-character"))
        self.assertEqual(k.capture(argparse.Namespace(kit=self.kit,session="s2",save=[])),1)
        self.assertTrue((self.kit/"sessions/s2/raw/log.txt").is_file())
        with self.assertRaises(ValueError): k.session_check(self.kit,"s2")

    def test_changed_build_capture_keeps_diagnostic_files(self):
        self.bind(); k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s1",fixture="new-character"))
        self.binary.write_bytes(b"changed")
        (self.app/"log.txt").write_text("crash log\n");(self.app/"trace.jsonl").write_text("broken\n")
        self.assertEqual(k.capture(argparse.Namespace(kit=self.kit,session="s1",save=[])),1)
        self.assertEqual((self.kit/"sessions/s1/raw/log.txt").read_text(),"crash log\n")

    def test_resume_personal_unknown_save_and_new_character_extra_slots_refused(self):
        self.bind();(self.app/"save.dat").write_bytes(b"unknown personal save")
        for fixture in ("new-character","resume","shop-ready.dat"):
            with self.assertRaises(ValueError): k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s1",fixture=fixture))
        self.assertFalse((self.kit/"sessions/s1").exists())

    def test_raw_log_hash_and_source_version_exit_crash_rejections(self):
        self.bind();self.session()
        raw=self.kit/"sessions/s1/raw/log.txt"; original=raw.read_bytes();raw.write_text("changed")
        with self.assertRaises(ValueError):k.session_check(self.kit,"s1")
        raw.write_bytes(original)
        for n,body in enumerate((log("e"*40),log(self.commit).replace("exit code: 0","exit code: 1"),log(self.commit)+"Segmentation fault\n"),2):
            self.session("s"+str(n),body)
            with self.assertRaises(ValueError): k.session_check(self.kit,"s"+str(n))

    def test_public_excludes_raw_saves_private_assets_and_local_paths(self):
        self.bind();self.session()
        (self.kit/"secret.dat").write_bytes(b"personal")
        (self.kit/"secret.grf").write_bytes(b"client")
        out=self.root/"public";k.export(argparse.Namespace(kit=self.kit,out=out))
        self.assertFalse(list(out.rglob("*.dat")));self.assertFalse(list(out.rglob("*.grf")))
        self.assertNotIn(str(self.app),(out/"sessions/s1/begin.json").read_text())
        self.assertEqual(k.verify_public(argparse.Namespace(out=out)),77)
        (out/"sessions/s1/raw/log.txt").write_text("mutated")
        with self.assertRaises(ValueError):k.verify_public(argparse.Namespace(out=out))

    def test_path_escape_and_internal_external_symlink_refusals(self):
        for name in ("../x","/tmp/x","a/../x","a/./x","a//b",".git/config","a\\b",""):
            with self.assertRaises(ValueError):k.safe(self.kit,name)
        (self.kit/"link").symlink_to(self.app,target_is_directory=True)
        with self.assertRaises(ValueError):k.safe(self.kit,"link/log.txt")
        (self.kit/"inside").symlink_to(self.kit/"result.json")
        with self.assertRaises(ValueError):k.safe(self.kit,"inside")

    def test_duplicate_nonfinite_json_refused_even_optimized(self):
        for text in ('{"a":1,"a":2}','{"a":NaN}','{"a":Infinity}'):
            with self.assertRaises(ValueError):k.loads(text)

    def test_numeric_deltas_prices_and_unrelated_losses(self):
        before=self.state(); after=self.state(snapshot(gold=9900,count=2))
        self.assertEqual(k.compare_snapshots(before,after,"buy2")["status"],"PASS")
        after["snapshot"]["persistent"]["gold"]+=1
        with self.assertRaises(ValueError): k.compare_snapshots(before,after,"buy2")
        after=self.state(snapshot(gold=9900,count=2));after["snapshot"]["persistent"]["storage"]=[[501,2]]
        with self.assertRaises(ValueError):k.compare_snapshots(before,after,"buy2")
        # Merchant-derived prices, never a hard-coded 50/25 assumption.
        before["snapshot"]["expected"]["buy_price"]=38
        after=self.state(snapshot(gold=9924,count=2));k.compare_snapshots(before,after,"buy2")

    def test_use_sell_stat_and_reload_refusals(self):
        before=self.state(snapshot(count=2));after=self.state(snapshot(count=1,hp=20));k.compare_snapshots(before,after,"use1")
        after["snapshot"]["volatile"]["hp"]=10
        with self.assertRaises(ValueError):k.compare_snapshots(before,after,"use1")
        after=self.state(snapshot(gold=10025,count=1));k.compare_snapshots(before,after,"sell1")
        before=self.state();after=copy.deepcopy(before);after["snapshot"]["persistent"]["stats"][0]+=1;after["snapshot"]["persistent"]["status_points"]-=2
        k.compare_snapshots(before,after,"str1")
        after["snapshot"]["persistent"]["status_points"]+=1
        with self.assertRaises(ValueError):k.compare_snapshots(before,after,"str1")
        after=copy.deepcopy(before);after["snapshot"]["volatile"]["hp"]+=1;k.compare_snapshots(before,after,"reload")
        after["snapshot"]["persistent"]["position"][0]+=1
        with self.assertRaises(ValueError):k.compare_snapshots(before,after,"reload")

    def test_physical_claim_requires_actual_windows_hwm_and_observation(self):
        self.bind();self.session();self.all_phase_claims()
        r=k.validate(self.kit);self.assertEqual(r["errors"],[]);self.assertEqual(r["status"],"BLOCKED")
        for field,value in (("physical_confirmed",False),("start_s",True),("end_s",30)):
            bad=copy.deepcopy(self.result);bad["checks"][2][field]=value;replace(self.kit/"result.json",bad)
            self.assertEqual(k.validate(self.kit)["status"],"FAIL")
        replace(self.kit/"result.json",self.result)
        for i,body in enumerate((log(self.commit,fps=25),log(self.commit,hwm=50000),log(self.commit,seconds=60)),2):
            name="s"+str(i);self.session(name,body);bad=copy.deepcopy(self.result);bad["checks"][2]["session"]=name
            replace(self.kit/"result.json",bad);self.assertEqual(k.validate(self.kit)["status"],"FAIL")

    def test_functional_failure_is_never_acceptance_and_can_be_exported(self):
        self.result["checks"][0]["status"]="FAIL";replace(self.kit/"result.json",self.result)
        out=self.root/"public";k.export(argparse.Namespace(kit=self.kit,out=out))
        self.assertEqual(k.verify_public(argparse.Namespace(out=out)),1)

    def test_bfs_avoids_blocked_cells_and_refuses_unreachable(self):
        m={"name":"synthetic","width":5,"height":4,"walk":["#####","#...#","#.#.#","#####"]}
        self.assertEqual(k.walk_path(m,[1,1],[[3,2]])[-1],[3,2])
        with self.assertRaises(ValueError):k.walk_path(m,[1,1],[[3,2]],{(2,1)})

    def test_duplicate_phase_missing_phase_and_unknown_status_refused(self):
        for mutation in (lambda r:r["checks"].pop(),lambda r:r["checks"][0].update(id="P02"),lambda r:r["checks"][0].update(status="SKIPPED")):
            bad=copy.deepcopy(self.result);mutation(bad);replace(self.kit/"result.json",bad)
            with self.assertRaises(ValueError):k.validate(self.kit)

    def test_evidence_links_cannot_rename_arbitrary_file_into_export(self):
        self.result["state_checks"]={"buy2":{"before":"secret.dat","after":"secret.dat"}}
        replace(self.kit/"result.json",self.result)
        with self.assertRaises(ValueError): k.export(argparse.Namespace(kit=self.kit,out=self.root/"public"))

    def test_public_extra_file_or_missing_file_refused(self):
        out=self.root/"public";k.export(argparse.Namespace(kit=self.kit,out=out));(out/"secret.txt").write_text("unexpected")
        with self.assertRaises(ValueError):k.verify_public(argparse.Namespace(out=out))

    def test_complete_synthetic_dossier_roundtrip_and_delta_mutation(self):
        self.bind()
        for n in range(1,6): self.session("s"+str(n))
        self.all_phase_claims()
        self.result.update(owner_signoff="ACCEPT",restart_sessions=["s"+str(n) for n in range(1,6)],
                           restart_observations={"s"+str(n):{"physical_confirmed":True,"return_to_onion":True,"observation":"synthetic"} for n in range(1,6)})
        states=self.kit/"states";states.mkdir()
        pairs={"buy2":(snapshot(),snapshot(gold=9900,count=2)),
               "use1":(snapshot(count=2),snapshot(count=1,hp=20)),
               "sell1":(snapshot(count=1),snapshot(gold=10025)),
               "str1":(snapshot(),snapshot()),"reload":(snapshot(),snapshot())}
        pairs["str1"][1]["persistent"]["stats"][0]+=1;pairs["str1"][1]["persistent"]["status_points"]-=2
        cap_path=self.kit/"sessions/s1/capture.json";cap=k.read(cap_path)
        for i,(action,(before,after)) in enumerate(pairs.items()):
            refs={}
            for j,(label,body) in enumerate((("before",before),("after",after))):
                # Native-inspector provenance is mocked ONLY in this explicitly synthetic transport test.
                sid=f"checkpoint-{i}-{j}";folder=self.kit/"sessions"/sid;(folder/"raw").mkdir(parents=True)
                begin=k.read(self.kit/"sessions/s1/begin.json");begin["id"]=sid;k.write(folder/"begin.json",begin)
                checkpoint=copy.deepcopy(cap);checkpoint["id"]=sid;checkpoint["begin_sha256"]=k.digest(folder/"begin.json")
                for name in ("log.txt","trace.jsonl"):shutil.copyfile(self.kit/"sessions/s1/raw"/name,folder/"raw"/name)
                raw=folder/"raw/save.dat";raw.write_text(json.dumps(body));sha=k.digest(raw)
                checkpoint["files"]["save.dat"]=sha;k.write(folder/"capture.json",checkpoint)
                doc=self.state(body);doc["save"]=sha
                name=f"states/{action}-{label}.json";k.write(self.kit/name,doc);refs[label]=name
            self.result["state_checks"][action]=refs
        replace(cap_path,cap);replace(self.kit/"result.json",self.result)
        self.assertEqual(k.validate(self.kit)["status"],"READY FOR HUMAN REVIEW")
        out=self.root/"public-complete";k.export(argparse.Namespace(kit=self.kit,out=out))
        self.assertEqual(k.verify_public(argparse.Namespace(out=out)),0)
        self.assertFalse(list(out.rglob("*.dat")))
        # Not just a positive mirror test: authentic-hash state with a wrong purchase is rejected.
        path=self.kit/"states/buy2-after.json";bad=k.read(path);bad["snapshot"]["persistent"]["gold"]+=1;replace(path,bad)
        self.assertEqual(k.validate(self.kit)["status"],"FAIL")

    def test_restart_log_alone_does_not_prove_physical_onion_return(self):
        self.bind()
        for n in range(1,6): self.session("s"+str(n))
        self.result["restart_sessions"]=["s"+str(n) for n in range(1,6)];replace(self.kit/"result.json",self.result)
        self.assertEqual(k.validate(self.kit)["status"],"FAIL")

    def test_libraries_and_launcher_are_bound_too(self):
        self.bind();(self.app/"launch.sh").write_text("different launcher")
        with self.assertRaises(ValueError):k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s1",fixture="new-character"))

    def test_source_mutated_during_copy_is_detected_without_deleting_evidence(self):
        src=self.root/"src";src.write_text("initial");dst=self.root/"dst"
        original=k.digest;calls=0
        def changing(path):
            nonlocal calls
            calls+=1
            if calls==2:src.write_text("changed")
            return original(path)
        from unittest.mock import patch
        with patch.object(k,"digest",side_effect=changing):
            with self.assertRaises(ValueError):k.copy_new(src,dst)
        self.assertTrue(dst.is_file())

    def test_trace_malformed_or_reversed_is_not_valid_evidence(self):
        self.bind();self.session()
        path=self.kit/"sessions/s1/raw/trace.jsonl";cap_path=self.kit/"sessions/s1/capture.json"
        originals=path.read_text().splitlines()
        for content in ('{"a":1}\n',originals[1]+"\n"+originals[0]+"\n"+originals[2]+"\n",'{"t":NaN}\n'):
            path.write_text(content);cap=k.read(cap_path);cap["files"]["trace.jsonl"]=k.digest(path);replace(cap_path,cap)
            with self.assertRaises(ValueError):k.session_check(self.kit,"s1")

    def test_measured_phase_cannot_extend_past_log(self):
        self.bind();self.session();self.all_phase_claims();self.result["checks"][0]["end_s"]=1000
        replace(self.kit/"result.json",self.result);self.assertEqual(k.validate(self.kit)["status"],"FAIL")

    def test_landing_resolution_and_warp_footprint(self):
        m={"name":"synthetic","width":5,"height":4,"walk":["#####","#...#","#.#.#","#####"]}
        self.assertEqual(k.landing_cell(m,[2,2]),[1,1])
        warp={"cell":[2,2],"radius":[1,1]}
        self.assertIn([1,1],k.trigger_cells(warp))
        self.assertEqual(len(k.trigger_cells(warp)),9)

    def test_media_requires_clean_png_and_preserves_raw_bytes(self):
        import zlib
        def chunk(kind,data):return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
        png=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",640,480,8,2,0,0,0))
        png+=chunk(b"IDAT",zlib.compress((b"\0"+bytes(640*3))*480))+chunk(b"IEND",b"")
        src=self.root/"frame.png";src.write_bytes(png)
        k.attach(argparse.Namespace(kit=self.kit,png=src,id="hud",reviewed_by="Yoshi",caption="synthetic approved frame"))
        self.result["media"]=["media/hud.json"];replace(self.kit/"result.json",self.result)
        out=self.root/"public";k.export(argparse.Namespace(kit=self.kit,out=out))
        self.assertEqual((out/"media/hud.png").read_bytes(),png)
        bad=self.root/"bad.png";bad.write_bytes(png+b"secret")
        with self.assertRaises(ValueError):k.png_check(bad)
        bad.write_bytes(png[:-12]+chunk(b"tEXt",b"private metadata")+chunk(b"IEND",b""))
        with self.assertRaises(ValueError):k.png_check(bad)
        bad.write_bytes(b"not PNG")
        with self.assertRaises(ValueError):k.png_check(bad)

    def test_unreferenced_failed_capture_cannot_be_cherry_picked_away(self):
        self.bind();self.session(body=log(self.commit)+"Segmentation fault\n")
        self.assertEqual(k.validate(self.kit)["status"],"FAIL")

    def test_planned_corrupt_fixture_refusal_is_distinct_from_crash(self):
        self.bind();self.session(body=log(self.commit)+"no valid save; isolated fixture rejected\n")
        root=self.kit/"sessions/s1";begin=k.read(root/"begin.json");begin["fixture"]="truncated.dat";replace(root/"begin.json",begin)
        cap=k.read(root/"capture.json");cap["begin_sha256"]=k.digest(root/"begin.json");replace(root/"capture.json",cap)
        k.session_check(self.kit,"s1")
        raw=root/"raw/log.txt";raw.write_text(raw.read_text()+"Segmentation fault\n")
        cap["files"]["log.txt"]=k.digest(raw);replace(root/"capture.json",cap)
        with self.assertRaises(ValueError):k.session_check(self.kit,"s1")

    def test_binding_checks_for_a_concurrently_changed_artifact(self):
        from unittest.mock import patch
        original=k.digest;seen=0
        def mutate(path):
            nonlocal seen
            if Path(path)==self.binary:
                seen+=1
                if seen==2:self.binary.write_bytes(b"changed during binding")
            return original(path)
        with patch.object(k,"digest",side_effect=mutate):
            with self.assertRaises(ValueError):self.bind()
        self.assertFalse((self.kit/"binding.json").exists())

    def test_edited_warning_list_cannot_hide_stale_raw_capture(self):
        self.bind();self.session()
        k.begin(argparse.Namespace(kit=self.kit,app=self.app,session="s2",fixture="new-character"))
        k.capture(argparse.Namespace(kit=self.kit,session="s2",save=[]))
        path=self.kit/"sessions/s2/capture.json";bad=k.read(path);bad["warnings"]=[];replace(path,bad)
        with self.assertRaises(ValueError):k.session_check(self.kit,"s2")

    def test_wrong_candidate_save_is_not_valid_numeric_evidence(self):
        self.bind();self.session(body=log("e"*40))
        raw=self.kit/"sessions/s1/raw/save.dat";raw.write_text("synthetic checkpoint")
        path=self.kit/"sessions/s1/capture.json";cap=k.read(path);row=k.digest(raw);cap["files"]["save.dat"]=row;replace(path,cap)
        self.assertTrue(k.known_save(self.kit,row))
        self.assertFalse(k.known_save(self.kit,row,valid_session=True))

    def test_capture_manifest_cannot_name_arbitrary_private_files(self):
        self.bind();self.session();path=self.kit/"sessions/s1/capture.json";bad=k.read(path)
        bad["files"]["save.dat.secret"]={"sha256":"f"*64,"bytes":100};replace(path,bad)
        with self.assertRaises(ValueError):k.session_check(self.kit,"s1",public=True)

    def test_helper_missing_content_retains_not_run_exit(self):
        from unittest.mock import patch
        import subprocess
        with patch.object(k.subprocess,"run",return_value=subprocess.CompletedProcess(["helper"],77,"","real DB required")):
            with self.assertRaises(k.Blocked): k.helper(self.binary,"maps",self.app/"assets")

    def test_cli_validation_keeps_failure_exit(self):
        self.result["checks"][0]["status"]="FAIL";replace(self.kit/"result.json",self.result)
        self.assertEqual(k.main(["validate","--kit",str(self.kit)]),1)
        self.assertEqual(k.main(["verify-public","--out",str(self.root/"missing")]),1)


if __name__ == "__main__":
    unittest.main()
