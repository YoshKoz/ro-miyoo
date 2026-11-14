"""Runtime startup gate: IDENTITY_OK, RUNTIME_COMPATIBLE and STARTUP_OK are separate proofs.

`docs/toolchain-startup-recovery.md` asks for three things that are easy to confuse:

* IDENTITY_OK        the staged candidate *is* the packet that was reviewed (hashes, manifest);
* RUNTIME_COMPATIBLE SDL reports its version and its video drivers, and the pinned Miyoo backend
                     ("mini") is among them;
* STARTUP_OK         that backend was actually opened, one texture upload + present happened, the
                     process exited cleanly, the log is from this run and cleanup is proven.

Only the combination may be reported as DEVICE_READY. A driver *list*, a successful link, an exit
code of 0 or a home-made READY marker are not enough: `evaluate()` refuses them on purpose.

The module is pure: it takes text and booleans, returns flags with reasons, and never touches a
device. `tools/devtest.py` feeds it real logs; `tools/test_startup_gate.py` feeds it mocks,
including one good mock that must pass.
"""
from __future__ import annotations

from typing import Any

EXPECTED_DRIVER = "mini"   # SDL's MI driver registers as "Mini"; comparison is case-insensitive
EXPECTED_SDL_VERSION = (2, 0, 20)
FALLBACK_DRIVERS = ("dummy", "offscreen", "x11", "wayland", "kmsdrm", "cocoa", "windows", "directfb")

PROBE_MARKER = "SDLPROBE_V1"


def _int(value, default=None):
    try:
        return int(value)
    except (TypeError, ValueError):
        return default


def parse_probe(text: str) -> dict:
    """Parse `tools/device/sdlprobe.c` output. Missing fields stay None, never guessed."""
    out: dict[str, Any] = {"marker": False, "version": None, "drivers": {}, "current": None,
                              "renderer": None, "frame": None, "ok": None}
    for line in text.splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == PROBE_MARKER:
            out["marker"] = True
        elif parts[:2] == ["probe", "version"] and len(parts) >= 3:
            bits = _int_version(parts[2])
            if bits:
                out["version"] = bits
        elif parts[:2] == ["probe", "driver"] and len(parts) >= 4:
            index = _int(parts[2])
            if index is not None:
                out["drivers"][index] = parts[3]
        elif parts[:2] == ["probe", "current"] and len(parts) >= 3:
            out["current"] = parts[2]
        elif parts[:2] == ["probe", "renderer"] and len(parts) >= 3:
            out["renderer"] = parts[2]
        elif parts[:2] == ["probe", "frame"] and len(parts) >= 3:
            out["frame"] = _int(parts[2])
        elif parts[:2] == ["probe", "ok"] and len(parts) >= 3:
            out["ok"] = _int(parts[2])
    return out


def _int_version(text: str):
    bits = text.split(".")
    if len(bits) != 3:
        return None
    values = tuple(_int(b) for b in bits)
    return values if all(v is not None for v in values) else None


def parse_game(text: str) -> dict:
    """Parse the game log lines the gate relies on: renderer, first frame, exit summary."""
    out: dict[str, Any] = {"render_driver": None, "first_frame": None, "exit": None, "map": None,
                              "run_id": None}
    for line in text.splitlines():
        if line.startswith("render driver: "):
            out["render_driver"] = line.split(": ", 1)[1].strip()
        elif line.startswith("first frame: "):
            fields = {}
            for token in line.split(": ", 1)[1].split():
                if "=" in token:
                    key, value = token.split("=", 1)
                    fields[key] = value
            out["first_frame"] = {"present": _int(fields.get("present")),
                                  "driver": fields.get("driver"),
                                  "t_ms": _int(str(fields.get("t", "")).rstrip("ms"))}
        elif line.startswith("exit: ") and "avg fps=" in line:
            out["exit"] = line
        elif line.startswith("map "):
            out["map"] = line.split()[1] if len(line.split()) > 1 else None
        elif line.startswith("run: "):
            out["run_id"] = line.split(": ", 1)[1].strip()
    return out


def identity_ok(candidate_sha: str, installed_sha: str, manifest_sha: str,
                installed_manifest_sha: str) -> tuple[bool, list[str]]:
    reasons = []
    if not candidate_sha or candidate_sha != installed_sha:
        reasons.append(f"installed binary {installed_sha or 'missing'} != candidate {candidate_sha or 'missing'}")
    if not manifest_sha or manifest_sha != installed_manifest_sha:
        reasons.append("staged asset manifest does not match the reviewed packet")
    return (not reasons, reasons)


def runtime_compatible(probe: dict, expected: str = EXPECTED_DRIVER,
                       expected_version: tuple = EXPECTED_SDL_VERSION) -> tuple[bool, list[str]]:
    reasons = []
    if not probe.get("marker"):
        reasons.append("probe did not identify itself (SDLPROBE_V1 missing)")
    if probe.get("version") is None:
        reasons.append("probe did not report an SDL version")
    elif expected_version and probe["version"] != expected_version:
        reasons.append(f"SDL runtime {'.'.join(map(str, probe['version']))} != pinned "
                       f"{'.'.join(map(str, expected_version))}")
    available = set(probe.get("drivers", {}).values())
    if not any(_same_driver(name, expected) for name in available):
        # A driver list without the pinned backend means a borrowed or wrong SDL build.
        reasons.append(f"pinned backend '{expected}' is not among the available video drivers "
                       f"({', '.join(sorted(available)) or 'none reported'})")
    return (not reasons, reasons)


def _same_driver(name, expected: str) -> bool:
    """SDL names the Miyoo driver "Mini"; a case-only difference is the same backend."""
    return isinstance(name, str) and name.lower() == expected.lower()


def startup_ok(probe: dict, game: dict, *, probe_exit: int, game_exit: int, cleanup_ok: bool,
               deadline_ok: bool, log_fresh: bool, candidate_unchanged: bool,
               expected: str = EXPECTED_DRIVER) -> tuple[bool, list[str]]:
    reasons = []
    if probe_exit != 0:
        reasons.append(f"probe exited {probe_exit}")
    if not _same_driver(probe.get("current"), expected):
        reasons.append(f"probe opened video driver '{probe.get('current')}', expected '{expected}'")
    if probe.get("frame") != 1:
        reasons.append("probe did not upload a texture/frame")
    if probe.get("ok") != 1:
        reasons.append("probe did not report a presented frame")
    # "render driver:" is SDL's *renderer* name (software/Miyoo Mini), not the video driver;
    # the video driver is proven by the first-frame line below.
    if not game.get("render_driver"):
        reasons.append("game log has no renderer line")
    first = game.get("first_frame")
    if not first or first.get("present") != 1:
        reasons.append("game log has no first presented frame")
    elif not _same_driver(first.get("driver"), expected):
        reasons.append(f"game presented on driver '{first.get('driver')}', expected '{expected}'")
    if game.get("exit") is None:
        reasons.append("game log has no exit summary")
    if game_exit != 0:
        reasons.append(f"game exited {game_exit}")
    if not cleanup_ok:
        reasons.append("cleanup is not proven (no 'cleanup: OK')")
    if not deadline_ok:
        reasons.append("run exceeded the agreed hard deadline")
    if not log_fresh:
        reasons.append("log is stale or from another run")
    if not candidate_unchanged:
        reasons.append("candidate changed while it was running")
    presented_on = (game.get("first_frame") or {}).get("driver")
    fallback = (isinstance(presented_on, str) and presented_on.lower() in FALLBACK_DRIVERS) or \
        (isinstance(probe.get("current"), str) and probe["current"].lower() in FALLBACK_DRIVERS)
    if fallback:
        reasons.append("a fallback video driver (dummy/offscreen/X11/...) was used")
    return (not reasons, reasons)


def evaluate(*, candidate_sha: str, installed_sha: str, manifest_sha: str,
             installed_manifest_sha: str, probe_text: str, game_text: str,
             probe_exit: int, game_exit: int, cleanup_ok: bool, deadline_ok: bool,
             log_fresh: bool, candidate_unchanged: bool,
             expected: str = EXPECTED_DRIVER, expected_version: tuple = EXPECTED_SDL_VERSION) -> dict:
    """Return the three gates plus DEVICE_READY, each with the reasons that decided it."""
    probe = parse_probe(probe_text)
    game = parse_game(game_text)
    identity, identity_reasons = identity_ok(candidate_sha, installed_sha, manifest_sha,
                                             installed_manifest_sha)
    runtime, runtime_reasons = runtime_compatible(probe, expected, expected_version)
    startup, startup_reasons = startup_ok(probe, game, probe_exit=probe_exit, game_exit=game_exit,
                                         cleanup_ok=cleanup_ok, deadline_ok=deadline_ok,
                                         log_fresh=log_fresh, candidate_unchanged=candidate_unchanged,
                                         expected=expected)
    return {
        "IDENTITY_OK": identity,
        "RUNTIME_COMPATIBLE": runtime,
        "STARTUP_OK": startup,
        "DEVICE_READY": identity and runtime and startup,
        "reasons": {"IDENTITY_OK": identity_reasons, "RUNTIME_COMPATIBLE": runtime_reasons,
                    "STARTUP_OK": startup_reasons},
        "probe": probe,
        "game": game,
    }
