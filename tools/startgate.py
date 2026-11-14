#!/usr/bin/env python3
"""Runtime/startup verdicts for the Miyoo video backend (QA-017).

The host phase proved that a binary, an asset tree and a link succeed. This module judges the three separate
questions a target attempt has to answer, and it refuses to merge them into one vague "ready":

  IDENTITY_OK         the installed files are the ones that were built (caller supplies the hash comparison)
  RUNTIME_COMPATIBLE  the runtime SDL exposes exactly the Miyoo backends and nothing that could stand in for them
  STARTUP_OK          that backend was selected, a frame was uploaded and presented, and the process exited cleanly

Only the full combination is DEVICE_READY. A self-printed marker, a driver list, a present file or a successful link
never replaces the log of an actual run, and dummy/offscreen/X11/Wayland/KMSDRM never pass.

The values come from the game's own telemetry (`engine/main.c`, "startup <key>=<value>" lines) plus the exit code,
the log age and the caller's identity check. Callers: `tools/devtest.py` (startup phase) and `tools/test_startgate.py`.
"""
from __future__ import annotations

import re

# Derived from the pinned steward-fu/sdl2 source: src/video/mini/SDL_video_mini.c names its bootstrap "Mini" and
# src/audio/mini/SDL_audio_mini.c names its "Miyoo Mini". SDL compares a request case-insensitively but requires the
# same length, so "mini" cannot select the audio driver. See playtest-results/2026-11-14-host-build/c1e5423/backends.txt.
TARGET_VIDEO = "Mini"
TARGET_AUDIO = "Miyoo Mini"

# Anything in these lists means the runtime could open something other than the Miyoo backend, or that the process
# was told to (SDL_VIDEODRIVER=dummy and friends). The gate treats both as a failure, never as a fallback.
FORBIDDEN_VIDEO = ("dummy", "offscreen", "x11", "wayland", "kmsdrm", "vulkan", "evdev", "vivante", "rpi", "android")
FORBIDDEN_AUDIO = ("dummy", "disk", "alsa", "pulseaudio", "pipewire", "jack", "sndio", "oss", "dsp")

MIN_LOOP_SECONDS = 3.0      # the round asks for about five seconds of active loop; three is the floor we accept
STALE_LOG_SECONDS = 120     # a log written before the attempt started is not evidence for this attempt

_NO_MATCH = object()

# The Miyoo MI SDK writes coloured errors to stdout ("\x1b[1;31m[MI ERR ]…\x1b[0m"), sometimes glued to the start of
# the next line. Those bytes are noise, not telemetry: strip them before matching or a real backend line looks absent.
_ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")


def clean(text):
    """Remove terminal escape sequences a device library may interleave with the game's own log lines."""
    return _ANSI.sub("", text)


class GateInputs:
    """Everything the verdict needs about one attempt, gathered by the caller."""

    def __init__(self, *, log_text, exit_code, timed_out, log_age_seconds, identity, identity_detail="",
                 video=TARGET_VIDEO, audio=TARGET_AUDIO, min_loop_seconds=MIN_LOOP_SECONDS,
                 require_cleanup=True, require_audio=False):
        self.log_text = log_text
        self.exit_code = exit_code
        self.timed_out = timed_out
        self.log_age_seconds = log_age_seconds
        self.identity = identity            # True/False: installed candidate matches the built one
        self.identity_detail = identity_detail
        self.video = video
        self.audio = audio
        self.min_loop_seconds = min_loop_seconds
        self.require_cleanup = require_cleanup
        # Audio is a separate gate. Over SSH MainUI holds /dev/mi_ao, so the Miyoo audio device legitimately fails to
        # open (AGENTS.md): the video startup proof must not be blocked by that, but the log has to show what happened.
        self.require_audio = require_audio


def _field(text, pattern):
    match = re.search(pattern, text, re.MULTILINE)
    return match.group(1) if match else None


def _driver_list(value):
    return [name.strip() for name in (value or "").split(",") if name.strip()]


def parse(log_text):
    """Pull the gate's facts out of one game log. Missing fields stay None; the verdict decides what that means."""
    log_text = clean(log_text)
    facts = {
        "sdl": _field(log_text, r"^startup sdl=(\S+)$"),
        "video_drivers": _driver_list(_field(log_text, r"^startup video_drivers=(.*)$")),
        "audio_drivers": _driver_list(_field(log_text, r"^startup audio_drivers=(.*)$")),
        "window": _field(log_text, r"^startup video window=(\d+) renderer=.+? texture=(\d+)$"),
        "texture": _field(log_text, r"^startup video window=\d+ renderer=.+? texture=(\d+)$"),
        "renderer": _field(log_text, r"^startup video window=\d+ renderer=(.+?) texture=\d+$"),
        # The audio backend name contains a space ("Miyoo Mini"), so these two fields take the rest of the line.
        "backend_video": _field(log_text, r"^startup backend video=(.+?) audio=(.+)$"),
        "backend_audio": _field(log_text, r"^startup backend video=.+? audio=(.+)$"),
        "upload": _field(log_text, r"^startup frame upload=(\d+) copy=\d+ present=\d+"),
        "copy": _field(log_text, r"^startup frame upload=\d+ copy=(\d+) present=\d+"),
        "present": _field(log_text, r"^startup frame upload=\d+ copy=\d+ present=(\d+)"),
        "frame_driver": _field(log_text, r"^startup frame upload=\d+ copy=\d+ present=\d+ driver=(.+)$"),
        "loop_seconds": _field(log_text, r"^exit: (\d+(?:\.\d+)?) s,"),
        "cleanup": "startup cleanup ok" in log_text,
        "failures": re.findall(r"^startup fail .*$", log_text, re.MULTILINE),
    }
    return facts


def _is_forbidden(name, forbidden):
    return name.lower() in {item.lower() for item in forbidden}


def runtime_verdict(facts, video=TARGET_VIDEO, audio=TARGET_AUDIO):
    """RUNTIME_COMPATIBLE: the target backend is compiled in and no substitute is available at run time."""
    if not facts["sdl"]:
        return False, "runtime SDL version missing from the log (no telemetry: rebuild the candidate)"
    for kind, values, want, forbidden in (("video", facts["video_drivers"], video, FORBIDDEN_VIDEO),
                                          ("audio", facts["audio_drivers"], audio, FORBIDDEN_AUDIO)):
        if not values:
            return False, f"runtime {kind} driver list missing from the log"
        if not any(name.lower() == want.lower() for name in values):
            return False, f"target {kind} backend {want!r} is not compiled into the runtime (has {values})"
        substitutes = [name for name in values if _is_forbidden(name, forbidden)]
        if substitutes:
            return False, f"runtime offers substitutes for the {kind} backend: {substitutes}"
    return True, f"SDL {facts['sdl']} exposes video {facts['video_drivers']} and audio {facts['audio_drivers']}"


def startup_verdict(gate, facts):
    """STARTUP_OK: that backend opened, a frame reached the target and the process ended cleanly."""
    if facts["failures"]:
        return False, "game reported " + "; ".join(line.strip() for line in facts["failures"][:2])
    if gate.timed_out:
        return False, "attempt hit the hard deadline (timeout): no clean exit proof"
    for key, want in (("video", gate.video),):
        have = facts[f"backend_{key}"]
        if not have:
            return False, f"selected {key} driver missing from the log"
        if _is_forbidden(have, FORBIDDEN_VIDEO):
            return False, f"selected {key} driver {have!r} is a forbidden substitute, not the Miyoo backend"
        if have.lower() != want.lower():
            return False, f"selected {key} driver {have!r}, expected {want!r}"
    audio = facts["backend_audio"] or "-"
    if _is_forbidden(audio, FORBIDDEN_AUDIO):
        return False, f"selected audio driver {audio!r} is a forbidden substitute"
    if gate.require_audio and audio.lower() != gate.audio.lower():
        return False, f"selected audio driver {audio!r}, expected {gate.audio!r}"
    if facts["window"] != "1" or facts["texture"] != "1":
        return False, "window or texture was not created"
    if (facts["upload"], facts["copy"], facts["present"]) != ("1", "1", "1"):
        return False, "no first frame reached the target (upload/copy/present must all be 1)"
    if facts["frame_driver"] and facts["frame_driver"].lower() != gate.video.lower():
        return False, f"the presented frame went through {facts['frame_driver']!r}, not {gate.video!r}"
    if facts["loop_seconds"] is None:
        return False, "active loop duration missing from the log"
    if float(facts["loop_seconds"]) < gate.min_loop_seconds:
        return False, f"active loop ran {facts['loop_seconds']} s, below the {gate.min_loop_seconds:g} s floor"
    if gate.require_cleanup and not facts["cleanup"]:
        return False, "missing cleanup proof (no 'startup cleanup ok' line: the process did not reach its own teardown)"
    if gate.log_age_seconds is not None and gate.log_age_seconds > STALE_LOG_SECONDS:
        return False, f"log is {gate.log_age_seconds:.0f} s old: stale, not evidence for this attempt"
    if gate.exit_code != 0:
        return False, f"process exited {gate.exit_code}, not 0"
    return True, (f"{gate.video} opened (audio {audio}), first frame uploaded and presented, "
                  f"{facts['loop_seconds']} s loop, clean exit and cleanup")


def evaluate(gate, facts=None):
    """Return per-gate verdicts plus the single overall verdict for one attempt."""
    facts = parse(gate.log_text) if facts is None else facts
    identity = bool(gate.identity)
    runtime, runtime_reason = runtime_verdict(facts, gate.video, gate.audio)
    startup, startup_reason = startup_verdict(gate, facts)
    verdicts = {
        "IDENTITY_OK": {"verdict": "PASS" if identity else "FAIL",
                        "reason": gate.identity_detail or ("candidate matches the built hashes" if identity
                                                           else "installed candidate does not match the build")},
        "RUNTIME_COMPATIBLE": {"verdict": "PASS" if runtime else "FAIL", "reason": runtime_reason},
        "STARTUP_OK": {"verdict": "PASS" if startup else "FAIL", "reason": startup_reason},
    }
    ready = identity and runtime and startup
    verdicts["DEVICE_READY"] = {"verdict": "PASS" if ready else "FAIL",
                                "reason": "identity, runtime and startup all pass" if ready else
                                          next(v["reason"] for v in (verdicts["IDENTITY_OK"], verdicts["RUNTIME_COMPATIBLE"],
                                                                     verdicts["STARTUP_OK"]) if v["verdict"] != "PASS")}
    return verdicts
