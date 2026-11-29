#!/usr/bin/env python3
"""Actual POSIX wrappers against fake local executables; no SSH/device/proprietary data."""
import copy
import hashlib
import json
import os
from pathlib import Path
import signal
import shlex
import subprocess
import tempfile
import time
import unittest
import contextlib
import io
from types import SimpleNamespace
from unittest.mock import patch

from device_evidence import (driver_rows, game_log, parse_save, same_saved_state,
                             validate_full_route, validate_shop, validate_warp_soak, yaw_log)
from devtest import ROOT, SOAK_WARPS, Runner, main, make_route, make_warp_soak, plan, route_command


def log():
    rows = ["run: test", "loaded save disposable", "map prt_fild08 10x10"]
    for t in range(10, 80, 10):
        rows += [f"perf t={t}s fps=60.0 worst_frame=17ms VmRSS=20000 kB VmHWM=21000 kB MemAvailable=30000 kB mons=1",
                 f"prof t={t}s ms/frame: draw=1.0 ground=0.5 copy=0.1 present=0.1 busy_max=3.0 cells/frame=100 sprites/frame=1 ground_submits/frame=100"]
    return "\n".join(rows + ["exit code: 0"]) + "\n"


def state(name="prontera", gold=1000, inv=None):
    return {"ok": 1, "pid": 123, "map": name, "gold": gold,
            "inv": {"501": 3} if inv is None else inv, "x": 100, "y": 200,
            "hp": 44, "max_hp": 44, "paused": 0, "inv_slots": [501] + [0] * 23}


class EvidenceTests(unittest.TestCase):
    def test_valid_camera(self):
        self.assertEqual(yaw_log(log(), "test")["active_seconds"], 60)

    def test_camera_fault_matrix(self):
        faults = {
            "zero ground": log().replace("cells/frame=100", "cells/frame=0"),
            "missing ground": log().replace("cells/frame=100", "unused=100"),
            "high RSS": log().replace("VmRSS=20000", "VmRSS=50000"),
            "high HWM": log().replace("VmHWM=21000", "VmHWM=49152"),
            "missing HWM": log().replace("VmHWM=21000", "missing=21000"),
            "slow": log().replace("fps=60.0", "fps=29.9"),
            "bad exit": log().replace("exit code: 0", "exit code: 1"),
            "no exit": log().replace("exit code: 0", ""),
            "duplicate exit": log() + "exit code: 0\n",
            "wrong run": log().replace("run: test", "run: old"),
            "crash": log() + "Segmentation fault\n",
            "NUL": log() + "\0",
            "fixture fallback": log() + "no valid save at disposable\n",
            "placeholder ground": log() + "no ground mesh for map, drawing placeholder tiles\n",
            "short": log().replace("t=70s", "t=69s"),
            "gap": log().replace("t=40s", "t=42s"),
            "duplicate time": log().replace("t=40s", "t=30s"),
            "missing profile": log().replace("prof t=40s", "other t=40s"),
            "malformed number": log().replace("fps=60.0", "fps=NaN"),
        }
        for name, text in faults.items():
            with self.subTest(name=name), self.assertRaises(ValueError):
                yaw_log(text, "test")

    def test_soak_requires_30_minutes(self):
        with self.assertRaises(ValueError):
            yaw_log(log(), "test", 1800)

    def test_runtime_map_and_yaw_are_bound(self):
        text = log().replace("mons=1", "mons=1 map=prt_fild08 yaw=3")
        yaw_log(text, "test", 60, "prt_fild08", 3)
        for name, angle in (("prontera", 3), ("prt_fild08", 4)):
            with self.assertRaises(ValueError):
                yaw_log(text, "test", 60, name, angle)
        with self.assertRaises(ValueError):
            yaw_log(log(), "test", 60, "prt_fild08", 3)

    def test_cached_ground_is_not_a_false_failure(self):
        text = log().replace("mons=1", "mons=1 map=prt_fild08 yaw=0").replace("cells/frame=100", "cells/frame=0")
        yaw_log(text, "test", 60, "prt_fild08", 0)
        with self.assertRaises(ValueError):
            yaw_log(text.replace("ground_submits/frame=100", "ground_submits/frame=0"),
                    "test", 60, "prt_fild08", 0)

    def test_driver_valid(self):
        self.assertEqual(len(driver_rows(json.dumps(state()) + "\n", ["st"], 0, 123)), 1)

    def test_driver_fault_matrix(self):
        faults = [
            (json.dumps(state()), 1), ('{"ok": 0, "map":"prt_in"}', 0),
            ('{"ok":true}', 0), ('{"ok":1.0}', 0),
            ('{"ok":0,"ok":1,"map":"prt_in"}', 0),
            (json.dumps(state()) + "\nnoise", 0), ("", 0), ("not JSON", 0),
            ('{"ok":1,"map":"prt_in"}', 0),
        ]
        for text, rc in faults:
            with self.subTest(text=text, rc=rc), self.assertRaises(ValueError):
                driver_rows(text, ["st"], rc, 123)

    def test_wrong_game_pid(self):
        with self.assertRaises(ValueError):
            driver_rows(json.dumps(state()), ["st"], 0, 456)

    def test_whitespace_does_not_hide_failure(self):
        with self.assertRaises(ValueError):
            driver_rows(' { "ok" : 0 } ', ["tap 57"], 0)

    def test_save_parser_rejects_substring_tricks(self):
        for text in ("LOAD FAILED", "dump map=prt_in zeny=10 hp=44/44 pos=1,2 inv=0:501x1 junk\n",
                     "dump map=prt_in zeny=10 hp=44/44 pos=1,2 inv=0:501x1 0:502x1 \n"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                parse_save(text)

    def test_shop_cases(self):
        for case in ("S01", "S02", "S04", "S05", "S06", "S07"):
            before, after = state("prt_in"), state("prt_in")
            if case == "S02":
                after.update(gold=900, inv={"501": 5})
            if case == "S04":
                after.update(gold=1025, inv={"501": 2})
            if case == "S05":
                before.update(gold=10, inv={}); after = copy.deepcopy(before)
            if case == "S06":
                before.update(inv={str(i): 1 for i in range(600, 624)}, inv_slots=list(range(600, 624)))
                after = copy.deepcopy(before)
            validate_shop(case, before, after, 50)
            after["gold"] += 1
            with self.subTest(case=case), self.assertRaises(ValueError):
                validate_shop(case, before, after, 50)

    def test_healing_requires_paused_item_observation(self):
        before = state("prontera")
        before.update(hp=10, paused=1)
        after = copy.deepcopy(before)
        after.update(hp=30, inv={"501": 2})
        validate_shop("S03", before, after, 50)
        after["paused"] = 0
        with self.assertRaises(ValueError):
            validate_shop("S03", before, after, 50)

    def test_full_route_requires_order_and_transactions(self):
        labels = ["start-town", "entered-shop", "bought-one", "bought-two", "returned-town"]
        rows = [state(), state("prt_in"), state("prt_in", 950, {"501": 4}),
                state("prt_in", 900, {"501": 5}), state("prontera", 900, {"501": 5})]
        rows[2]["paused"] = rows[3]["paused"] = 1
        validate_full_route(["st"] * 5, rows, labels, 50)
        for bad in (labels[::-1], labels[:-1]):
            with self.assertRaises(ValueError):
                validate_full_route(["st"] * 5, rows, bad, 50)
        rows[-1]["gold"] = 1000
        with self.assertRaises(ValueError):
            validate_full_route(["st"] * 5, rows, labels, 50)

    def test_reload_compares_whole_state(self):
        for key, wrong in (("gold", 999), ("map", "prt_in"), ("inv", {}), ("x", 999), ("y", 999)):
            right = state()
            right[key] = wrong
            with self.subTest(key=key), self.assertRaises(ValueError):
                same_saved_state(state(), right)

    def test_expanded_plan(self):
        cases = plan("expanded")
        self.assertEqual(len([c for c in cases if c["kind"] == "yaw"]), 24)
        self.assertEqual(len({c["id"] for c in cases}), len(cases))
        self.assertEqual([c["ms"] for c in cases if c["kind"] == "soak"], [1820000])

    def test_route_uses_actual_warp_destinations_not_guessed_constants(self):
        town = {"warps": [{"x": 9, "y": 8, "dest": "prt_in", "dx": 5, "dy": 5}]}
        interior = {"tool": {"x": 5, "y": 6},
                    "warps": [{"x": 3, "y": 4, "dest": "prontera", "dx": 9, "dy": 8}]}
        route = make_route(town, interior, 2)
        commands = [r["send"] for r in route["steps"]]
        self.assertIn("go 9 8 warp", commands)
        self.assertIn("go 3 4 warp", commands)
        self.assertEqual(commands.count("tap 108"), 2)

    def test_warp_soak_alternates_town_and_interior(self):
        town = {"warps": [{"x": 1, "y": 1, "dest": "prt_in", "dx": 50, "dy": 50},
                          {"x": 9, "y": 8, "dest": "prt_in", "dx": 5, "dy": 5}]}
        interior = {"tool": {"x": 5, "y": 6},
                    "warps": [{"x": 49, "y": 49, "dest": "prontera", "dx": 1, "dy": 2},
                              {"x": 3, "y": 4, "dest": "prontera", "dx": 9, "dy": 9}]}
        spec = make_warp_soak(town, interior)
        commands = [r["send"] for r in spec["steps"]]
        for command in commands:
            route_command(command)
        # The Tool Dealer door (already walked by the full route) and the exit of the room it opens into.
        self.assertEqual([c for c in commands if c.startswith("go ")],
                         ["go 9 8 warp", "go 3 4 warp"] * (SOAK_WARPS // 2))
        labels = [r.get("checkpoint", "") for r in spec["steps"]]
        self.assertEqual([x for x in labels if x][-1], f"warp-{SOAK_WARPS:02}")
        with self.assertRaises(ValueError):
            make_warp_soak({"warps": []}, interior)
        self.assertEqual([c["kind"] for c in plan("warps")], ["warps"])

    def test_warp_soak_validation(self):
        n = 4
        labels = ["start-town"] + [f"warp-{i:02}" for i in range(1, n + 1)]
        rows = [state()] + [state("prt_in" if i % 2 else "prontera") for i in range(1, n + 1)]
        commands = ["st"] * len(rows)
        text = log()
        result = validate_warp_soak(commands, rows, labels, text, n)
        self.assertEqual((result["warps"], result["min_fps"], len(result["samples"])), (n, 60.0, 7))
        faults = {
            "stuck in town": (lambda r, t: r[3].update(map="prontera"), text),
            "gold changed": (lambda r, t: r[2].update(gold=1), text),
            "low fps": (lambda r, t: None, text.replace("t=40s fps=60.0", "t=40s fps=29.9")),
            "RSS over budget": (lambda r, t: None, text.replace("VmHWM=21000", "VmHWM=49152", 1)),
            "no active window": (lambda r, t: None, "\n".join(l for l in text.splitlines()
                                                                if not l.startswith("perf t=") or "t=10s" in l)),
        }
        for name, (mutate, bad_text) in faults.items():
            bad = copy.deepcopy(rows)
            mutate(bad, bad_text)
            with self.subTest(name), self.assertRaises(ValueError):
                validate_warp_soak(commands, bad, labels, bad_text, n)
        with self.assertRaises(ValueError):
            validate_warp_soak(commands, rows, labels[:-1] + ["warp-09"], text, n)

    def test_dry_run_has_no_transport(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(main(["expanded", "--dry-run"]), 3)

    def test_route_refuses_power_key_shell_and_unbounded_wait(self):
        for text in ("tap 116", "tap 57 9999999", "wait 9999999999", "go -1 3",
                     "tap 57; reboot", "shot personal", "hold 999999 116"):
            with self.subTest(command=text), self.assertRaises(ValueError):
                route_command(text)
        for text in ("attach", "st", "tap 57", "go 134 170 warp", "near 126 123 2", "wait 100"):
            route_command(text)

    def test_missing_authorization_has_no_transport(self):
        with self.assertRaises(ValueError):
            main(["expanded"])

    def test_transport_errors_not_swallowed(self):
        with tempfile.TemporaryDirectory() as tmp:
            def remote(*args):
                return SimpleNamespace(returncode=1, stderr=b"fault", stdout=b"plausible old PASS")
            runner = Runner(SimpleNamespace(app="/fake", host="unused"), Path(tmp), remote)
            with self.assertRaises(ValueError):
                runner.ssh("never executed")

    def test_preflight_failure_reports_all_not_run(self):
        with tempfile.TemporaryDirectory() as tmp:
            runner = Runner(SimpleNamespace(app="/fake", host="unused", phase="expanded",
                                            package=Path(tmp)), Path(tmp))
            self.assertEqual(runner.run(), 2)
            rows = json.loads((Path(tmp) / "results.json").read_text())
            self.assertEqual(rows[0]["verdict"], "BLOCKED")
            self.assertTrue(all(row["verdict"] == "NOT RUN" for row in rows[1:]))


@unittest.skipIf(os.name == "nt", "requires Linux/POSIX device helpers; run the Ubuntu CI job")
class WrapperTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.app = Path(self.temp.name)
        self.fixture = self.app / "fixture.dat"
        self.fixture.write_bytes(b"input")
        self.game = self.app / "ro_miyoo"
        self.game.write_text("#!/bin/sh\nexit \"${FAKE_RC:-0}\"\n")
        self.game.chmod(0o700)
        # Never inspect, pause or interact with real host/game/MainUI processes.
        bin_dir = self.app / "bin"; bin_dir.mkdir()
        (bin_dir / "pidof").write_text("#!/bin/sh\nexit 1\n")
        (bin_dir / "pidof").chmod(0o700)
        self.env = {**os.environ, "PATH": str(bin_dir) + ":" + os.environ["PATH"],
                    "RO_APP": str(self.app), "RO_CASE": str(self.app / "case"),
                    "RO_RUN_ID": "test", "RO_LOCK": str(self.app / "lock"),
                    "RO_CASE_SECONDS": "3", "RO_START_DELAY": "0"}

    def command(self):
        self.env["RO_BINARY_SHA"] = hashlib.sha256(self.game.read_bytes()).hexdigest()
        return ["sh", str(ROOT / "tools/device/run_camera.sh"), "map.rmap", "1000", "0", str(self.fixture)]

    def run_camera(self):
        return subprocess.run(self.command(), env=self.env, capture_output=True, timeout=12)

    def test_success_releases_own_lock(self):
        self.assertEqual(self.run_camera().returncode, 0)
        self.assertFalse((self.app / "lock").exists())
        self.assertIn("cleanup: OK", (self.app / "case/status").read_text())

    def test_game_failure_propagates(self):
        self.env["FAKE_RC"] = "7"
        self.assertEqual(self.run_camera().returncode, 7)

    def test_stale_case_is_rejected(self):
        (self.app / "case").mkdir()
        self.assertNotEqual(self.run_camera().returncode, 0)

    def test_other_owner_lock_untouched(self):
        lock = self.app / "lock"; lock.mkdir()
        (lock / "owner").write_text("someone-else")
        self.assertNotEqual(self.run_camera().returncode, 0)
        self.assertEqual((lock / "owner").read_text(), "someone-else")

    def test_wrong_binary_rejected(self):
        command = self.command()
        self.env["RO_BINARY_SHA"] = "0" * 64
        self.assertNotEqual(subprocess.run(command, env=self.env, capture_output=True).returncode, 0)

    def test_hung_game_is_bounded_and_cleaned(self):
        self.game.write_text("#!/bin/sh\nexec sleep 30\n")
        self.env["RO_CASE_SECONDS"] = "1"
        self.assertEqual(self.run_camera().returncode, 124)
        self.assertFalse((self.app / "lock").exists())

    def test_interrupt_reaps_child_before_unlock(self):
        self.game.write_text("#!/bin/sh\nexec sleep 30\n")
        proc = subprocess.Popen(self.command(), env=self.env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.addCleanup(lambda: proc.poll() is None and proc.kill())
        deadline = time.monotonic() + 3
        while not (self.app / "case/game.pid").exists() and time.monotonic() < deadline:
            time.sleep(0.01)
        self.assertTrue((self.app / "case/game.pid").exists())
        proc.send_signal(signal.SIGTERM)
        proc.communicate(timeout=10)
        self.assertEqual(proc.returncode, 143)
        self.assertFalse((self.app / "lock").exists())

    def test_default_save_never_touched(self):
        personal = self.app / "save.dat"; personal.write_bytes(b"personal")
        self.run_camera()
        self.assertEqual(personal.read_bytes(), b"personal")

    def test_nested_wrapper_failure_propagates_and_unlocks(self):
        self.game.write_text("#!/bin/sh\nexec sleep 30\n")
        keytap = self.app / "keytap"
        keytap.write_text("#!/bin/sh\nexit 9\n"); keytap.chmod(0o700)
        self.command()
        result = subprocess.run(["sh", str(ROOT / "tools/device/shoprun.sh"),
                                 str(self.fixture), "30000", "map.rmap", "57"],
                                env=self.env, capture_output=True, timeout=12)
        self.assertEqual(result.returncode, 9, result.stderr.decode())
        self.assertFalse((self.app / "lock").exists())

    def test_nested_wrapper_success(self):
        keytap = self.app / "keytap"
        keytap.write_text("#!/bin/sh\nexit 0\n"); keytap.chmod(0o700)
        self.command()
        result = subprocess.run(["sh", str(ROOT / "tools/device/shoprun.sh"),
                                 str(self.fixture), "1000", "map.rmap"],
                                env=self.env, capture_output=True, timeout=12)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertTrue((self.app / "case/game.log").exists())
        self.assertFalse((self.app / "lock").exists())

    def test_driver_stdin_redirection_happens_in_the_child(self):
        # BusyBox ash does not give a background child the stdin of a function-call
        # redirection: `session_spawn ./rod < file` starved rod on the device (empty
        # driver.jsonl, exit 0, every shop/route case failed the reply count). A host
        # dash/bash happily passes it, so only a source assertion catches a regression.
        text = (ROOT / "tools/device/route_run.sh").read_text()
        self.assertIn("exec ./rod <", text)
        self.assertNotIn('session_spawn ./rod < "$commands"', text)

    def test_driver_process_failure_propagates_and_unlocks(self):
        self.game.write_text("#!/bin/sh\nexec sleep 30\n")
        rod = self.app / "rod"
        rod.write_text("#!/bin/sh\nprintf '{\"ok\":1,\"map\":\"prt_in\"}\\n'\nexit 7\n")
        rod.chmod(0o700)
        commands = self.app / "commands"; commands.write_text("attach\nst\n")
        self.command()
        result = subprocess.run(["sh", str(ROOT / "tools/device/route_run.sh"),
                                 str(self.fixture), "30000", str(commands), "map.rmap"],
                                env=self.env, capture_output=True, timeout=12)
        self.assertEqual(result.returncode, 7, result.stderr.decode())
        self.assertIn("driver exit: 7", (self.app / "case/status").read_text())
        self.assertFalse((self.app / "lock").exists())

    def test_driver_receives_command_file(self):
        # Regression for 9e16bf8: a POSIX sh gives a background job /dev/null as stdin, so
        # `session_spawn ./rod < file` handed rod nothing; it answered nothing and exited 0.
        self.game.write_text("#!/bin/sh\nexec sleep 2\n"); self.env["RO_CASE_SECONDS"] = "10"
        rod = self.app / "rod"
        rod.write_text("#!/bin/sh\n"
                       "while read -r line; do printf '{\"ok\":1,\"cmd\":\"%s\"}\\n' \"$line\"; done\n")
        rod.chmod(0o700)
        keytap = self.app / "keytap"
        keytap.write_text("#!/bin/sh\nexit 0\n"); keytap.chmod(0o700)
        commands = self.app / "commands"; commands.write_text("attach\nst\nwait 1\n")
        self.command()
        result = subprocess.run(["sh", str(ROOT / "tools/device/route_run.sh"),
                                 str(self.fixture), "3000", str(commands), "map.rmap"],
                                env=self.env, capture_output=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        lines = (self.app / "case/driver.jsonl").read_text().splitlines()
        self.assertEqual([json.loads(line)["cmd"] for line in lines], ["attach", "st", "wait 1"])
        self.assertIn("driver exit: 0", (self.app / "case/status").read_text())
        self.assertFalse((self.app / "lock").exists())

    def test_mainui_resumed_after_failure(self):
        ui = subprocess.Popen(["sleep", "30"])
        self.addCleanup(lambda: ui.poll() is None and (ui.terminate(), ui.wait()))
        fake = self.app / "bin/pidof"
        fake.write_text(f'#!/bin/sh\n[ "$1" = MainUI ] || exit 1\necho {ui.pid}\n')
        self.env["FAKE_RC"] = "7"
        self.assertEqual(self.run_camera().returncode, 7)
        self.assertNotIn("T", Path(f"/proc/{ui.pid}/stat").read_text().split(") ", 1)[1].split()[0])

    def test_already_stopped_mainui_not_resumed(self):
        ui = subprocess.Popen(["sleep", "30"])
        def finish():
            ui.send_signal(signal.SIGCONT); ui.terminate(); ui.wait()
        self.addCleanup(finish)
        ui.send_signal(signal.SIGSTOP)
        deadline = time.monotonic() + 2
        while Path(f"/proc/{ui.pid}/stat").read_text().split(") ", 1)[1][0] != "T":
            self.assertLess(time.monotonic(), deadline)
        fake = self.app / "bin/pidof"
        fake.write_text(f'#!/bin/sh\n[ "$1" = MainUI ] || exit 1\necho {ui.pid}\n')
        self.assertNotEqual(self.run_camera().returncode, 0)
        self.assertEqual(Path(f"/proc/{ui.pid}/stat").read_text().split(") ", 1)[1][0], "T")

    def test_invalid_mainui_pid_never_signals_process_group(self):
        fake = self.app / "bin/pidof"
        fake.write_text('#!/bin/sh\n[ "$1" = MainUI ] || exit 1\necho 0\n')
        command = self.command()
        # Even a regression must never issue a real PID-0 signal in this test.
        code = 'kill() { printf "signal\\n" >> "$RO_APP/signals"; return 0; }; . "$0" "$@"'
        result = subprocess.run(["sh", "-c", code, command[1]] + command[2:],
                                env=self.env, capture_output=True, timeout=12)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse((self.app / "signals").exists())


@unittest.skipIf(os.name == "nt", "requires Linux/POSIX device helpers; run the Ubuntu CI job")
class InputHelperTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.directory = Path(cls.temp.name)
        cls.keytap = cls.directory / "keytap"
        cls.rod = cls.directory / "rod"
        subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-o", str(cls.keytap),
                        str(ROOT / "tools/device/keytap.c")], check=True)
        subprocess.run(["gcc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "engine"),
                        "-o", str(cls.rod), str(ROOT / "tools/device/rod.c"),
                        str(ROOT / "engine/core.c"), str(ROOT / "engine/npcvm.c"), str(ROOT / "engine/ro_jobs.c"),
                        str(ROOT / "engine/assets.c"), "-lm"], check=True)

    def test_protocol_before_input_open(self):
        for tool, expected in ((self.keytap, b"KEYTAP_OWNED_V1\n"), (self.rod, b"ROD_OWNED_V1\n")):
            self.assertEqual(subprocess.check_output([str(tool), "--protocol"]), expected)

    def test_keytap_rejects_invalid_script_before_input(self):
        for args in ([], ["0"], ["0", "116"], ["-1", "57"], ["0", "57:99999"],
                     ["0", "57", "bad"], ["0"] + ["57"] * 201):
            with self.subTest(args=args[:3]):
                self.assertEqual(subprocess.run([str(self.keytap)] + args, capture_output=True).returncode, 64)

    def test_keytap_io_failure_not_success(self):
        result = subprocess.run([str(self.keytap), "0", "57:0"],
                                env={**os.environ, "KEYTAP_DEVICE": "/dev/full"}, capture_output=True)
        self.assertEqual(result.returncode, 1)

    def test_keytap_signal_releases_key(self):
        dest = self.directory / "input"; dest.touch()
        proc = subprocess.Popen([str(self.keytap), "0", "57:5000"],
                                env={**os.environ, "KEYTAP_DEVICE": str(dest)})
        self.addCleanup(lambda: proc.poll() is None and (proc.kill(), proc.wait()))
        deadline = time.monotonic() + 3
        while dest.stat().st_size == 0 and time.monotonic() < deadline:
            time.sleep(0.01)
        self.assertGreater(dest.stat().st_size, 0)
        proc.terminate()
        self.assertEqual(proc.wait(timeout=3), 143)
        import struct
        rows = list(struct.iter_unpack("llHHi", dest.read_bytes()))
        self.assertEqual([(r[3], r[4]) for r in rows if r[2] == 1], [(57, 1), (57, 0)])

    def test_rod_without_owned_pid_rejected_before_input(self):
        env = {k: v for k, v in os.environ.items() if k not in ("ROD_PID", "ROD_START")}
        result = subprocess.run([str(self.rod)], input=b"tap 57\n", env=env, capture_output=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn(b"owned ROD_PID", result.stderr)


class BatchTests(unittest.TestCase):
    def test_safe_failures_do_not_skip_remaining_cases(self):
        with tempfile.TemporaryDirectory() as tmp:
            runner = Runner(SimpleNamespace(app="/fake", host="unused", phase="shops"), Path(tmp))
            def attempt(case):
                runner.cleanup_known = True
                if case["id"] == "S01":
                    raise ValueError("assertion")
            with patch.object(runner, "prepare"), patch.object(runner, "case", side_effect=attempt):
                self.assertEqual(runner.run(), 1)
            self.assertEqual([r["verdict"] for r in runner.rows], ["FAIL"] + ["PASS"] * 6)

    def test_uncertain_cleanup_stops_batch(self):
        with tempfile.TemporaryDirectory() as tmp:
            runner = Runner(SimpleNamespace(app="/fake", host="unused", phase="shops"), Path(tmp))
            def attempt(case):
                runner.cleanup_known = False
                raise ValueError("transport disappeared")
            with patch.object(runner, "prepare"), patch.object(runner, "case", side_effect=attempt):
                self.assertEqual(runner.run(), 1)
            self.assertEqual([r["verdict"] for r in runner.rows], ["FAIL"] + ["NOT RUN"] * 6)


class CaseProtocolTests(unittest.TestCase):
    """Run the actual orchestrator's case path with a completely fake remote filesystem."""
    def exercise(self, fault=None):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        out = Path(temp.name)
        args = SimpleNamespace(app="/fake", host="unused")
        runner = Runner(args, out)
        runner.bin_sha, runner.shop_index, runner.price = "a" * 64, 2, 50
        runner.cleanup_known = False
        commands = []
        remote_state = state("prt_in", 10, {})
        def put(path, data):
            if path.endswith("-commands.txt"):
                commands.extend(data.decode().splitlines())
        def ssh(command, *args, **kwargs):
            filename = Path(shlex.split(command)[-1]).name
            log_text = f"run: {runner.run_id}\nloaded save disposable\nmap prt_in 10x10\nexit code: 0\n"
            if fault == "game-exit":
                log_text = log_text.replace("exit code: 0", "")
            status = f"run: {runner.run_id}\ndriver exit: 0\ncleanup: OK\n"
            if fault == "stale":
                status = "run: old\ndriver exit: 0\ncleanup: OK\n"
            if fault == "cleanup":
                status = status.replace("cleanup: OK\n", "")
            values = {"status": status.encode(), "game.log": log_text.encode(),
                      "input.dat": b"input", "save.dat": b"input" if fault == "save" else b"changed",
                      "game.pid": b"123 999\n", "ps-before.txt": b"before",
                      "ps-after.txt": b"after", "driver.stderr": b""}
            if filename == "driver.jsonl":
                rows, snapshots = [], 0
                for cmd in commands:
                    if cmd in ("attach", "st"):
                        row = copy.deepcopy(remote_state)
                        if cmd == "st":
                            row["paused"] = 1 if snapshots in (1, 2) else 0
                            snapshots += 1
                        rows.append(row)
                    else:
                        rows.append({"ok": 1})
                if fault == "driver-false":
                    rows[-1]["ok"] = 0
                if fault == "inventory":
                    rows[-1]["inv"] = {"501": 1}
                return ("\n".join(json.dumps(r) for r in rows) + "\n").encode()
            return values[filename]
        def remote(*args):
            return SimpleNamespace(returncode=1 if fault == "remote-exit" else 0,
                                   stdout=b"looks fine", stderr=b"")
        with patch.object(runner, "put", side_effect=put), patch.object(runner, "identity"), \
                patch.object(runner, "ssh", side_effect=ssh), patch.object(runner, "remote", side_effect=remote), \
                patch.object(runner, "dump", return_value=remote_state):
            runner.case({"id": "S05", "kind": "shop", "map": "prt_in", "ms": 90000})
        return runner

    def test_complete_case_can_pass(self):
        self.assertIn("S05", self.exercise().saves)

    def test_case_faults_cannot_pass(self):
        for fault in ("remote-exit", "stale", "cleanup", "game-exit", "save", "driver-false", "inventory"):
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                self.exercise(fault)


@unittest.skipIf(os.name == "nt", "requires Linux/POSIX device helpers; run the Ubuntu CI job")
class IdentityTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.app = Path(temp.name)
        (self.app / "assets").mkdir()
        asset = self.app / "assets/fixture"; asset.write_bytes(b"original data")
        for name in ("ro_miyoo", "rod", "keytap"):
            (self.app / name).write_bytes(name.encode())
        self.runner = Runner(SimpleNamespace(app=str(self.app), host="unused", package=self.app), self.app)
        work = Path(self.runner.work); work.mkdir(parents=True)
        manifest = hashlib.sha256(asset.read_bytes()).hexdigest() + "  assets/fixture\n"
        (work / "assets.sha256").write_text(manifest)
        self.runner.bin_sha = hashlib.sha256(b"ro_miyoo").hexdigest()
        self.runner.tool_shas = {name: hashlib.sha256(name.encode()).hexdigest() for name in ("rod", "keytap")}
        self.runner.script_shas = {}
        self.runner.asset_manifest_sha = hashlib.sha256(manifest.encode()).hexdigest()
        def local_only(host, command, data=None, seconds=30):
            return subprocess.run(["sh", "-c", command], input=data, capture_output=True, timeout=seconds)
        self.runner.remote = local_only

    def test_exact_package_identity(self):
        self.runner.identity()

    def test_binary_swap_rejected(self):
        (self.app / "ro_miyoo").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            self.runner.identity()

    def test_matching_local_and_remote_tool_swap_still_rejected(self):
        (self.app / "rod").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            self.runner.identity()

    def test_extra_stale_assets_rejected(self):
        (self.app / "assets/stale").write_bytes(b"stale")
        with self.assertRaises(ValueError):
            self.runner.identity()

    def test_modified_asset_rejected(self):
        (self.app / "assets/fixture").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            self.runner.identity()

    def test_modified_remote_manifest_rejected(self):
        (Path(self.runner.work) / "assets.sha256").write_text("")
        with self.assertRaises(ValueError):
            self.runner.identity()


if __name__ == "__main__":
    unittest.main()
