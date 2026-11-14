"""Host regressions for the startup gate (QA-017).

`docs/toolchain-startup-recovery.md` lists the negatives that must be refused before a device may
claim STARTUP_OK. Every case here runs on the host against mocks: a fake probe and a fake game log,
plus one *good* mock start that must pass, so the gate cannot be "fixed" by refusing everything.

These tests do not and cannot finish QA-017: only a real target start does that.
"""
import subprocess
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from startup_gate import evaluate, parse_game, parse_probe  # noqa: E402

SHA = "a" * 64
MANIFEST = "b" * 64
VERSION = "probe version 2.0.20"

GOOD_PROBE = f"""SDLPROBE_V1
{VERSION}
probe drivers 2
probe driver 0 mini
probe driver 1 dummy
probe current mini
probe renderer software
probe frame 1
probe ok 1
"""

GOOD_GAME = """run: run-test
render driver: Miyoo Mini
first frame: present=1 driver=mini t=310ms
map prt_fild08 300x200, 0 monsters, 27 warps, bgm 08.mp3
exit: 5 s, avg fps=59.4, peak VmHWM=19344 kB
exit code: 0
"""


def gate(**overrides):
    kwargs: dict[str, Any] = {
        "candidate_sha": SHA, "installed_sha": SHA,
        "manifest_sha": MANIFEST, "installed_manifest_sha": MANIFEST,
        "probe_text": GOOD_PROBE, "game_text": GOOD_GAME,
        "probe_exit": 0, "game_exit": 0, "cleanup_ok": True, "deadline_ok": True,
        "log_fresh": True, "candidate_unchanged": True,
    }
    kwargs.update(overrides)
    return evaluate(**kwargs)


class ParseTests(unittest.TestCase):
    def test_probe_fields(self):
        probe = parse_probe(GOOD_PROBE)
        self.assertTrue(probe["marker"])
        self.assertEqual(probe["version"], (2, 0, 20))
        self.assertEqual(probe["drivers"], {0: "mini", 1: "dummy"})
        self.assertEqual(probe["current"], "mini")
        self.assertEqual(probe["frame"], 1)

    def test_game_first_frame(self):
        game = parse_game(GOOD_GAME)
        self.assertEqual(game["render_driver"], "Miyoo Mini")
        self.assertEqual(game["first_frame"], {"present": 1, "driver": "mini", "t_ms": 310})

    def test_missing_fields_stay_none(self):
        probe = parse_probe("SDLPROBE_V1\n")
        self.assertIsNone(probe["version"])
        self.assertIsNone(probe["current"])
        game = parse_game("")
        self.assertIsNone(game["first_frame"])
        self.assertIsNone(game["exit"])


class IdentityTests(unittest.TestCase):
    def test_good_mock_start_passes(self):
        result = gate()
        self.assertTrue(result["IDENTITY_OK"], result["reasons"])
        self.assertTrue(result["RUNTIME_COMPATIBLE"], result["reasons"])
        self.assertTrue(result["STARTUP_OK"], result["reasons"])
        self.assertTrue(result["DEVICE_READY"], result["reasons"])

    def test_changed_binary_fails_identity(self):
        result = gate(installed_sha="c" * 64)
        self.assertFalse(result["IDENTITY_OK"])
        self.assertFalse(result["DEVICE_READY"])

    def test_changed_manifest_fails_identity(self):
        result = gate(installed_manifest_sha="d" * 64)
        self.assertFalse(result["IDENTITY_OK"])

    def test_candidate_changed_during_run_fails_startup(self):
        result = gate(candidate_unchanged=False)
        self.assertTrue(result["IDENTITY_OK"])
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("candidate changed", " ".join(result["reasons"]["STARTUP_OK"]))


class RuntimeTests(unittest.TestCase):
    def test_identity_ok_but_backend_missing_is_refused(self):
        probe = GOOD_PROBE.replace("probe driver 0 mini", "probe driver 0 dummy").replace(
            "probe current mini", "probe current dummy")
        result = gate(probe_text=probe)
        self.assertTrue(result["IDENTITY_OK"])
        self.assertFalse(result["RUNTIME_COMPATIBLE"])
        self.assertIn("pinned backend", " ".join(result["reasons"]["RUNTIME_COMPATIBLE"]))
        self.assertFalse(result["DEVICE_READY"])

    def test_borrowed_sdl_version_is_refused(self):
        result = gate(probe_text=GOOD_PROBE.replace("2.0.20", "2.0.18"))
        self.assertFalse(result["RUNTIME_COMPATIBLE"])
        self.assertIn("pinned", " ".join(result["reasons"]["RUNTIME_COMPATIBLE"]))

    def test_sdl_capitalised_driver_name_is_the_same_backend(self):
        # The device probe reports SDL's real name: "Mini" (capital M).
        probe = GOOD_PROBE.replace("probe driver 0 mini", "probe driver 0 Mini").replace(
            "probe current mini", "probe current Mini")
        game = GOOD_GAME.replace("driver=mini", "driver=Mini")
        result = gate(probe_text=probe, game_text=game)
        self.assertTrue(result["RUNTIME_COMPATIBLE"], result["reasons"])
        self.assertTrue(result["STARTUP_OK"], result["reasons"])

    def test_probe_without_marker_is_refused(self):
        result = gate(probe_text=GOOD_PROBE.replace("SDLPROBE_V1\n", ""))
        self.assertFalse(result["RUNTIME_COMPATIBLE"])


class StartupTests(unittest.TestCase):
    def test_init_failure_is_not_startup_ok(self):
        probe = GOOD_PROBE.split("probe current")[0]
        result = gate(probe_text=probe, probe_exit=2)
        self.assertFalse(result["STARTUP_OK"])
        self.assertFalse(result["DEVICE_READY"])

    def test_frame_upload_failure_is_not_startup_ok(self):
        probe = GOOD_PROBE.replace("probe frame 1", "probe frame 0").replace("probe ok 1", "probe ok 0")
        result = gate(probe_text=probe, probe_exit=6)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("texture", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_game_without_first_frame_line_is_not_startup_ok(self):
        game = "\n".join(line for line in GOOD_GAME.splitlines() if not line.startswith("first frame"))
        result = gate(game_text=game)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("first presented frame", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_fallback_video_driver_in_game_log_is_refused(self):
        game = GOOD_GAME.replace("driver=mini", "driver=dummy")
        result = gate(game_text=game)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("fallback", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_missing_renderer_line_is_refused(self):
        game = "\n".join(line for line in GOOD_GAME.splitlines() if not line.startswith("render driver"))
        result = gate(game_text=game)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("renderer line", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_wrong_opened_driver_is_refused(self):
        game = GOOD_GAME.replace("driver=mini", "driver=dummy")
        result = gate(game_text=game)
        self.assertFalse(result["STARTUP_OK"])

    def test_nonzero_exit_is_refused(self):
        result = gate(game_exit=1)
        self.assertFalse(result["STARTUP_OK"])

    def test_timeout_is_refused(self):
        result = gate(deadline_ok=False)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("deadline", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_stale_log_is_refused(self):
        result = gate(log_fresh=False)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("stale", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_missing_cleanup_is_refused(self):
        result = gate(cleanup_ok=False)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("cleanup", " ".join(result["reasons"]["STARTUP_OK"]))

    def test_ready_marker_alone_is_not_enough(self):
        result = gate(probe_text="READY\n", game_text="READY\n")
        self.assertFalse(result["RUNTIME_COMPATIBLE"])
        self.assertFalse(result["STARTUP_OK"])
        self.assertFalse(result["DEVICE_READY"])

    def test_exit_zero_without_summary_is_refused(self):
        game = "\n".join(line for line in GOOD_GAME.splitlines() if not line.startswith("exit: "))
        result = gate(game_text=game)
        self.assertFalse(result["STARTUP_OK"])
        self.assertIn("exit summary", " ".join(result["reasons"]["STARTUP_OK"]))


class MockRunTests(unittest.TestCase):
    """Run a fake probe and a fake game as processes, then gate their real output files."""

    def run_mock(self, probe_body, game_body):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            probe = tmp / "sdlprobe"
            probe.write_text("#!/bin/sh\n" + textwrap.dedent(probe_body))
            probe.chmod(0o700)
            game = tmp / "game"
            game.write_text("#!/bin/sh\n" + textwrap.dedent(game_body))
            game.chmod(0o700)
            probe_reply = subprocess.run([str(probe)], capture_output=True, text=True, timeout=10)
            game_reply = subprocess.run([str(game)], capture_output=True, text=True, timeout=10)
        return probe_reply, game_reply

    def test_good_mock_processes_pass_the_gate(self):
        probe_reply, game_reply = self.run_mock(
            f"cat <<'EOF'\n{GOOD_PROBE}EOF\nexit 0\n",
            f"cat <<'EOF'\n{GOOD_GAME}EOF\nexit 0\n")
        result = gate(probe_text=probe_reply.stdout, game_text=game_reply.stdout,
                      probe_exit=probe_reply.returncode, game_exit=game_reply.returncode)
        self.assertTrue(result["DEVICE_READY"], result["reasons"])

    def test_dummy_backend_mock_fails_the_gate(self):
        probe = GOOD_PROBE.replace("probe driver 0 mini", "probe driver 0 dummy").replace(
            "probe current mini", "probe current dummy")
        game = GOOD_GAME.replace("Miyoo Mini", "dummy").replace("driver=mini", "driver=dummy")
        probe_reply, game_reply = self.run_mock(
            f"cat <<'EOF'\n{probe}EOF\nexit 0\n",
            f"cat <<'EOF'\n{game}EOF\nexit 0\n")
        result = gate(probe_text=probe_reply.stdout, game_text=game_reply.stdout,
                      probe_exit=probe_reply.returncode, game_exit=game_reply.returncode)
        self.assertFalse(result["DEVICE_READY"])
        self.assertFalse(result["RUNTIME_COMPATIBLE"])
        self.assertFalse(result["STARTUP_OK"])


if __name__ == "__main__":
    unittest.main()
