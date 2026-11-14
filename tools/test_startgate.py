#!/usr/bin/env python3
"""Host regressions for the runtime/startup gate (QA-017).

Each case is a log (or a real host run) that the gate has to judge the same way the target attempt will be judged.
The negatives are the interesting half: identity that matches but a backend that is missing, an SDL or texture
failure, a frame that never reached the target, a timeout, a stale log, missing cleanup and a changed candidate must
all end without DEVICE_READY.

Run: python3 tools/test_startgate.py   (also green under `python3 -O`: no bare asserts are used)
"""
from __future__ import annotations

import json
import subprocess
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import startgate

ROOT = Path(__file__).resolve().parent.parent


def log(video_drivers: str | None = "Mini", audio_drivers: str | None = "Miyoo Mini",
        backend_video: str | None = "Mini", backend_audio: str | None = "Miyoo Mini",
        window: int | None = 1, texture: int | None = 1,
        upload: int | None = 1, copy: int | None = 1, present: int | None = 1,
        seconds: str = "5", cleanup: bool = True, failure: str | None = None, sdl: str | None = "2.0.20",
        frame_driver: str | None = None) -> str:
    """A game log in the format engine/main.c emits. A None field is left out of the log."""
    lines = ["ro-miyoo test start: map=assets/maps/playtest.txt assets=assets MemAvailable=1 kB",
             "map prontera 312x392, 0 monsters, 16 warps, bgm -"]
    if sdl is not None:
        lines.append(f"startup sdl={sdl}")
    if video_drivers is not None:
        lines.append(f"startup video_drivers={video_drivers}")
    if audio_drivers is not None:
        lines.append(f"startup audio_drivers={audio_drivers}")
    if window is not None and texture is not None:
        lines.append(f"startup video window={window} renderer=software texture={texture}")
    if backend_video is not None and backend_audio is not None:
        lines.append(f"startup backend video={backend_video} audio={backend_audio}")
    if upload is not None and copy is not None and present is not None:
        driver = frame_driver if frame_driver is not None else backend_video
        lines.append(f"startup frame upload={upload} copy={copy} present={present} driver={driver}")
    if failure:
        lines.append(failure)
    lines.append(f"exit: {seconds} s, avg fps=59.8, peak VmHWM=32392 kB")
    if cleanup:
        lines.append("startup cleanup ok")
    return "\n".join(lines) + "\n"


def gate(text, *, exit_code=0, timed_out=False, age=1.0, identity=True, **fields):
    return startgate.evaluate(startgate.GateInputs(
        log_text=text, exit_code=exit_code, timed_out=timed_out, log_age_seconds=age, identity=identity, **fields))


def verdicts(text, **kwargs):
    return gate(text, **kwargs)


class Base(unittest.TestCase):
    def expect(self, text, *, ready, gate_name=None, **kwargs):
        result = verdicts(text, **kwargs)
        self.assertEqual(result["DEVICE_READY"]["verdict"], "PASS" if ready else "FAIL", result)
        if gate_name:
            self.assertEqual(result[gate_name]["verdict"], "PASS" if ready else "FAIL", result)
        return result


class Positives(Base):
    def test_good_attempt_is_device_ready(self):
        result = self.expect(log(), ready=True)
        for name in ("IDENTITY_OK", "RUNTIME_COMPATIBLE", "STARTUP_OK"):
            self.assertEqual(result[name]["verdict"], "PASS", result)

    def test_good_attempt_reports_the_measured_loop(self):
        self.assertIn("5 s loop", self.expect(log(seconds="5"), ready=True)["STARTUP_OK"]["reason"])

    def test_case_insensitive_driver_names(self):
        self.expect(log(video_drivers="mini", backend_video="MINI", backend_audio="miyoo mini"), ready=True)

    def test_longer_loop_and_other_sdl_patch_stay_ready(self):
        self.expect(log(seconds="30", sdl="2.0.20-1"), ready=True)


class Identity(Base):
    def test_changed_candidate_invalidates_readiness(self):
        result = self.expect(log(), ready=False, gate_name="IDENTITY_OK", identity=False)
        self.assertEqual(result["STARTUP_OK"]["verdict"], "PASS", result)

    def test_identity_alone_is_not_ready(self):
        text = log(sdl=None, video_drivers=None, audio_drivers=None, window=None, texture=None,
                   backend_video=None, backend_audio=None, upload=None, copy=None, present=None, cleanup=False)
        result = self.expect(text, ready=False)
        self.assertEqual(result["IDENTITY_OK"]["verdict"], "PASS", result)
        self.assertEqual(result["RUNTIME_COMPATIBLE"]["verdict"], "FAIL", result)


class Runtime(Base):
    def test_backend_missing_from_runtime(self):
        result = self.expect(log(video_drivers="x11,dummy"), ready=False, gate_name="RUNTIME_COMPATIBLE")
        self.assertIn("dummy", result["RUNTIME_COMPATIBLE"]["reason"])

    def test_audio_backend_missing_from_runtime(self):
        self.expect(log(audio_drivers="alsa,dummy"), ready=False, gate_name="RUNTIME_COMPATIBLE")

    def test_audio_driver_name_must_match_the_port(self):
        # "mini" is four characters; the pinned port names its audio bootstrap "Miyoo Mini".
        self.expect(log(audio_drivers="Mini"), ready=False, gate_name="RUNTIME_COMPATIBLE")

    def test_runtime_without_telemetry(self):
        text = log(sdl=None, video_drivers=None)
        self.expect(text, ready=False, gate_name="RUNTIME_COMPATIBLE")

    def test_runtime_offering_a_substitute_is_refused(self):
        self.expect(log(audio_drivers="Miyoo Mini,dummy"), ready=False, gate_name="RUNTIME_COMPATIBLE")


class Startup(Base):
    def test_sdl_init_failure(self):
        text = log(window=None, texture=None, backend_video=None, backend_audio=None, upload=None, copy=None,
                   present=None, cleanup=False, failure="startup fail video_init err=No available video device")
        self.expect(text, ready=False, gate_name="STARTUP_OK")

    def test_window_failure(self):
        text = log(window=0, texture=0, backend_video=None, backend_audio=None, upload=None, copy=None, present=None,
                   cleanup=False, failure="startup fail video window=0 renderer=0 err=x")
        self.expect(text, ready=False, gate_name="STARTUP_OK")

    def test_texture_failure(self):
        text = log(window=1, texture=0, backend_video=None, backend_audio=None, upload=None, copy=None, present=None,
                   cleanup=False)
        self.expect(text, ready=False, gate_name="STARTUP_OK")

    def test_upload_failure(self):
        text = log(upload=0, failure="startup fail frame upload=0 copy=1 err=x", cleanup=False)
        self.expect(text, ready=False, gate_name="STARTUP_OK")

    def test_missing_first_frame(self):
        self.expect(log(upload=None, copy=None, present=None), ready=False, gate_name="STARTUP_OK")

    def test_wrong_backend_selected(self):
        result = self.expect(log(backend_video="dummy"), ready=False, gate_name="STARTUP_OK")
        self.assertIn("substitute", result["STARTUP_OK"]["reason"])

    def test_frame_presented_through_another_driver(self):
        self.expect(log(frame_driver="dummy"), ready=False, gate_name="STARTUP_OK")

    def test_timeout(self):
        self.expect(log(cleanup=False), ready=False, gate_name="STARTUP_OK", timed_out=True)

    def test_nonzero_exit(self):
        self.expect(log(), ready=False, gate_name="STARTUP_OK", exit_code=2)

    def test_stale_log(self):
        self.expect(log(), ready=False, gate_name="STARTUP_OK", age=startgate.STALE_LOG_SECONDS + 1)

    def test_missing_cleanup(self):
        self.expect(log(cleanup=False), ready=False, gate_name="STARTUP_OK")

    def test_loop_too_short(self):
        self.expect(log(seconds="1"), ready=False, gate_name="STARTUP_OK")

    def test_loop_missing(self):
        text = log().replace("exit: 5 s, avg fps=59.8, peak VmHWM=32392 kB\n", "")
        self.expect(text, ready=False, gate_name="STARTUP_OK")

    def test_audio_unavailable_under_ssh_still_proves_video_startup(self):
        # MainUI holds /dev/mi_ao during an ssh run, so the audio device legitimately fails; the video proof stands.
        result = self.expect(log(backend_audio="-"), ready=True)
        self.assertIn("audio -", result["STARTUP_OK"]["reason"])

    def test_audio_can_be_required_explicitly(self):
        result = self.expect(log(backend_audio="-"), ready=False, gate_name="STARTUP_OK", require_audio=True)
        self.assertIn("expected 'Miyoo Mini'", result["STARTUP_OK"]["reason"])

    def test_audio_substitute_selected(self):
        self.expect(log(backend_audio="alsa"), ready=False, gate_name="STARTUP_OK")

    def test_sdk_colour_codes_do_not_hide_the_telemetry(self):
        # Seen on the device: an MI SDK colour reset lands at the start of the next game line.
        text = log(backend_audio="-")
        text = text.replace("startup backend video=", "\x1b[0mstartup backend video=")
        text = text.replace("startup frame upload=", "\x1b[1;31m[MI ERR ]: MI_AO_DisableChn\x1b[0m\nstartup frame upload=")
        self.expect(text, ready=True)

    def test_renderer_name_with_a_space_still_parses(self):
        # The device reports renderer "Miyoo Mini", not a single token.
        text = log().replace("renderer=software", "renderer=Miyoo Mini")
        self.expect(text, ready=True)


class RealHostBinary(Base):
    """The real binary on the host's dummy driver: identity and runtime are fine, startup must not pass."""

    def build(self):
        binary = ROOT / "build" / "ro_host"
        if binary.is_file():
            return binary
        return None

    def test_dummy_host_run_is_not_device_ready(self):
        binary = self.build()
        if binary is None:
            self.skipTest("build/ro_host missing (run ./build.sh host) - NOT RUN, not a pass")
        if not (ROOT / "assets" / "maps" / "playtest.txt").is_file():
            self.skipTest("assets/ not staged (run ./build.sh assets) - NOT RUN, not a pass")
        save = Path(self.id().replace(".", "-") + ".dat")
        try:
            result = subprocess.run([str(binary), "--run-ms", "1500", "--save-path", str(save), "--new"],
                                    cwd=str(ROOT), capture_output=True, text=True, timeout=90,
                                    check=False,
                                    env={"SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy",
                                         "PATH": "/usr/bin:/bin"})
        finally:
            save.unlink(missing_ok=True)
        self.assertEqual(result.returncode, 0, result.stderr[-500:])
        facts = startgate.parse(result.stdout)
        self.assertEqual(facts["backend_video"], "dummy", facts)
        verdict = startgate.evaluate(startgate.GateInputs(
            log_text=result.stdout, exit_code=result.returncode, timed_out=False, log_age_seconds=1.0, identity=True))
        self.assertEqual(verdict["IDENTITY_OK"]["verdict"], "PASS", verdict)
        self.assertEqual(verdict["RUNTIME_COMPATIBLE"]["verdict"], "FAIL", verdict)
        self.assertEqual(verdict["STARTUP_OK"]["verdict"], "FAIL", verdict)
        self.assertEqual(verdict["DEVICE_READY"]["verdict"], "FAIL", verdict)
        (ROOT / "build").mkdir(exist_ok=True)
        (ROOT / "build" / "startgate-host-dummy.json").write_text(
            json.dumps({"stdout": result.stdout, "verdicts": verdict}, indent=2) + "\n")


class Reporting(Base):
    def test_verdicts_are_json_serialisable(self):
        result = verdicts(log())
        json.dumps(result)
        self.assertEqual(sorted(result), ["DEVICE_READY", "IDENTITY_OK", "RUNTIME_COMPATIBLE", "STARTUP_OK"])

    def test_first_failing_gate_names_the_problem(self):
        result = verdicts(log(backend_video="dummy"))
        self.assertEqual(result["DEVICE_READY"]["verdict"], "FAIL")
        self.assertIn("substitute", result["DEVICE_READY"]["reason"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
