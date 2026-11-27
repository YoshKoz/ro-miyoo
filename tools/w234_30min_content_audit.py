#!/usr/bin/env python3
"""30-minute W2/W3/W4 local asset, maps, monsters, camera and memory investigation.

Private assets never leave local disk. No GitHub push, SDK/device activity or AI API calls.
Read-only original checkout; a detached Git worktree under --output is used for builds.
"""
from __future__ import annotations

import argparse
import collections
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import shutil
import subprocess
import sys
import time
import urllib.request

PRIORITY = ("prontera", "prt_fild08", "prt_in", "prt_fild07", "prt_fild06", "izlude", "prt_fild05")
SKIP = {".git", "node_modules", ".cache", ".venv", "venv", "build", "AppData", "Windows", "Program Files"}
REPO_PARENTS = ("RO_DATA", "RO_ASSET_ROOT")


def now():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def stamp(msg):
    print(now(), msg, flush=True)


def write_json(path, value):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n")
    tmp.replace(path)


def examine(root):
    """Return local, filesystem-only asset candidates. Do not follow symlink loops."""
    found = {"converted": [], "staged": [], "triplets": [], "grf": [], "rathena": [], "extractor": []}
    roots = []
    for key in REPO_PARENTS:
        if os.getenv(key):
            roots.append(Path(os.environ[key]).expanduser())
    h = Path.home()
    roots += [h / "ro-data", h / "projects", h / "src", h / "Downloads", h / "Documents", h / "games",
              Path("/mnt/c/Users/G14-user1/Documents"), Path("/mnt/c/Users/G14-user1/Downloads")]
    roots = list(dict.fromkeys(str(x.resolve()) for x in roots if x.is_dir()))
    start = time.monotonic()
    visited = 0
    for name in roots:
        base = Path(name)
        for dirname, dirs, files in os.walk(base, followlinks=False):
            if time.monotonic() - start > 70 or visited > 25000:
                break
            visited += 1
            p = Path(dirname)
            depth = len(p.relative_to(base).parts)
            if depth >= 6:
                dirs[:] = []
            else:
                dirs[:] = [d for d in dirs if d not in SKIP and not d.startswith(".")]
            names = set(files)
            if "data.grf" in names:
                found["grf"].append(str(p / "data.grf"))
            if "extract-grf.mjs" in names:
                found["extractor"].append(str(p / "extract-grf.mjs"))
            if "maps_athena.conf" in names and p.name == "conf":
                found["rathena"].append(str(p.parent))
            if p.name == "maps" and any(s.endswith(".rmap") for s in files):
                if p.parent.name == "conv":
                    found["converted"].append(str(p.parent))
                if p.parent.name == "assets":
                    found["staged"].append(str(p.parent))
        if time.monotonic() - start > 70 or visited > 25000:
            break
    for key in found:
        found[key] = sorted(set(found[key]))
    # RO_DATA triad may be split across folders, but only combine if explicit or same parent.
    candidates = [Path(os.environ["RO_DATA"]).expanduser()] if os.getenv("RO_DATA") else []
    candidates += [Path(g).parent for g in found["grf"]]
    for p in candidates:
        if (p / "data.grf").is_file() and (p / "extract-grf.mjs").is_file() and (p / "rathena/conf/maps_athena.conf").is_file():
            found["triplets"].append(str(p.resolve()))
    found["triplets"] = sorted(set(found["triplets"]))
    return found


def output_issue(issues, key, title, cause, remediation, evidence):
    issues.append({"roadmap_issue": key, "title": title, "cause_or_blocker": cause,
                   "next_work_package": remediation, "evidence": evidence,
                   "recovery": "Qwen reproduceert en repareert; Gemma reviewt; maximaal 3 herstelrondes; daarna budgetbegrensde Codex-escalatie"})


class Runner:
    def __init__(self, args):
        self.args = args
        self.repo = args.repo.resolve()
        self.out = args.output.resolve()
        self.out.mkdir(parents=True, exist_ok=False)
        self.work = self.out / "source"
        self.start = time.monotonic()
        self.end = self.start + args.minutes * 60
        self.results = {"mission": "W2/#160 + W3/#161 + W4/#162 playable content evidence",
                        "started_utc": now(), "source_repo": str(self.repo),
                        "budget_minutes": args.minutes, "work_packages": [], "findings": [],
                        "map_yaw": [], "assets": {}, "tests": [], "device": "NOT_RUN",
                        "codex_calls": 0, "premium_calls": 0}
        self.report()

    def remain(self):
        return max(0.0, self.end - time.monotonic())

    def report(self):
        self.results["elapsed_seconds"] = round(time.monotonic()-self.start, 1)
        self.results["remaining_seconds"] = round(self.remain(), 1)
        write_json(self.out / "report.json", self.results)

    def step(self, name, cmd, duration=120, cwd=None, env=None, required=None):
        if self.remain() < 5:
            item = {"name": name, "status": "NOT_RUN", "reason": "30-minute budget exhausted"}
            self.results["tests"].append(item)
            return item
        if required and not required():
            item = {"name": name, "status": "NOT_RUN", "reason": "prerequisite missing"}
            self.results["tests"].append(item)
            return item
        t = time.monotonic()
        log = self.out / ("test_%03d.log" % (len(self.results["tests"]) + 1))
        timeout = max(1, int(min(duration, self.remain()-2)))
        stamp("START " + name + " [max " + str(timeout) + "s]")
        status = "BLOCKED"
        exitcode = None
        try:
            with log.open("w") as f:
                p = subprocess.Popen(cmd, cwd=cwd or self.work, env=env, stdout=f,
                                     stderr=subprocess.STDOUT, start_new_session=True)
                try:
                    exitcode = p.wait(timeout=timeout)
                except subprocess.TimeoutExpired:
                    os.killpg(p.pid, signal.SIGTERM)
                    try:
                        p.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        os.killpg(p.pid, signal.SIGKILL)
                        p.wait(timeout=2)
                    status = "TIMEOUT"
                else:
                    status = "PASS" if exitcode == 0 else "NOT_RUN" if exitcode == 77 else "FAIL"
        except OSError as e:
            status = "BLOCKED"
            log.write_text(str(e))
        item = {"name": name, "status": status, "exit_code": exitcode,
                "seconds": round(time.monotonic()-t, 1), "log": str(log)}
        self.results["tests"].append(item)
        stamp(name + " => " + status + " (" + str(item["seconds"]) + "s)")
        self.report()
        return item

    def discover(self):
        stamp("MAP-01: discovering locally available game content")
        candidates = examine(self.repo)
        self.results["assets"]["discovery"] = candidates
        self.report()
        return candidates

    def choose_content(self, candidates):
        # Prioritize the existing original checkout, then other known locations.
        conv = [str(self.repo / "data/conv")] if (self.repo / "data/conv/maps").is_dir() else []
        staged = [str(self.repo / "assets")] if (self.repo / "assets/maps").is_dir() else []
        conv += candidates["converted"]
        staged += candidates["staged"]
        conv = [x for x in dict.fromkeys(conv) if any(Path(x,"maps").glob("*.rmap"))]
        staged = [x for x in dict.fromkeys(staged) if any(Path(x,"maps").glob("*.rmap"))]
        return (Path(conv[0]) if conv else None, Path(staged[0]) if staged else None)

    def make_worktree(self):
        stamp("Preparing detached, local-only build worktree")
        cmd = ["git", "-C", str(self.repo), "worktree", "add", "--detach", str(self.work), self.args.ref]
        self.step("isolated-worktree", cmd, duration=60, cwd=self.repo)
        if not (self.work / "build.sh").is_file():
            raise RuntimeError("Cannot create isolated worktree")
        rev = subprocess.check_output(["git", "-C", str(self.work), "rev-parse", "HEAD"], text=True).strip()
        self.results["source_sha"] = rev

    def link_content(self, conv, staged):
        if conv is not None:
            (self.work / "data").mkdir(exist_ok=True)
            (self.work / "data/conv").symlink_to(conv.resolve(), target_is_directory=True)
            self.results["assets"]["selected_converted"] = str(conv)
            return "converted"
        if staged is not None:
            (self.work / "assets").symlink_to(staged.resolve(), target_is_directory=True)
            self.results["assets"]["selected_staged"] = str(staged)
            return "staged"
        return None

    def convert_if_possible(self, candidates):
        if not candidates["triplets"]:
            return False
        folder = Path(candidates["triplets"][0])
        if not shutil.which("node") or not shutil.which("uv"):
            output_issue(self.results["findings"], 161, "Conversion cannot start", "Missing node or uv",
                         "Install existing BUILD.md prerequisites and run local converter", "tools/ro_assets.sh")
            return False
        # First connected playable slice. A larger run may be infeasible within 30 minutes.
        self.results["assets"]["ro_data_triad"] = str(folder)
        r = self.step("MAP-01 convert connected Prontera slice", ["bash", "tools/ro_assets.sh",
               str(folder/"data.grf"), str(folder/"extract-grf.mjs"), str(folder/"rathena"),
               "prontera", "prt_fild08", "prt_in"], duration=min(720, max(1, int(self.remain()*0.43))))
        return r["status"] == "PASS"

    def inventory(self):
        assets = self.work / "assets"
        maps = assets / "maps"
        names = sorted(p.stem for p in maps.glob("*.rmap")) if maps.is_dir() else []
        if not names:
            return []
        self.results["assets"]["staged_map_count"] = len(names)
        by_category = {}
        for label in ("maps", "sprites", "decor", "db", "icons", "ui", "bgm", "wav", "fonts"):
            d = assets / label
            n = b = 0
            if d.is_dir():
                for root, dirs, files in os.walk(d):
                    for f in files:
                        p = Path(root) / f
                        try:
                            n += 1
                            b += p.stat().st_size
                        except OSError:
                            pass
            by_category[label] = {"files": n, "disk_bytes": b, "loaded_in_game": "NOT_RUN"}
        self.results["assets"]["inventory"] = by_category
        self.report()
        return sorted(names, key=lambda x: (PRIORITY.index(x) if x in PRIORITY else 1000, x))

    def asset_integrity(self, max_seconds=100):
        """Examine every staged file until bounded time; validate known magic, and image decode if Pillow exists."""
        assets = self.work / "assets"
        expected = {".rmap": (b"RMAP",), ".rinfo": (b"RINF",),
                    ".rspr": (b"RSPR",), ".rgnd": (b"RGND",),
                    ".rdec": (b"RDE3", b"RDE4"),
                    ".png": (b"\x89PNG\r\n\x1a\n",)}
        try:
            from PIL import Image
        except ImportError:
            Image = None
        todo = []
        for path in assets.rglob("*") if assets.is_dir() else ():
            if path.is_file() and path.suffix.lower() in expected:
                todo.append(path)
        stats = {"found": len(todo), "header_checked": 0, "header_failed": 0,
                 "image_decode_pass": 0, "image_decode_fail": 0,
                 "image_decode_not_run": 0, "remaining_not_run": 0,
                 "pillow_available": Image is not None, "failure_examples": []}
        until = time.monotonic() + min(max_seconds, max(0, self.remain()-10))
        for i, path in enumerate(todo):
            if time.monotonic() >= until:
                stats["remaining_not_run"] = len(todo)-i
                break
            ext = path.suffix.lower()
            try:
                with path.open("rb") as f:
                    header = f.read(max(len(magic) for magic in expected[ext]))
                if not any(header.startswith(magic) for magic in expected[ext]):
                    raise ValueError("bad header: " + ext)
                stats["header_checked"] += 1
                if ext == ".png":
                    if Image is None:
                        stats["image_decode_not_run"] += 1
                    else:
                        try:
                            with Image.open(path) as im:
                                if im.width * im.height > 16_000_000:
                                    stats["image_decode_not_run"] += 1
                                else:
                                    im.load()
                                    stats["image_decode_pass"] += 1
                        except Exception as e:
                            stats["image_decode_fail"] += 1
                            if len(stats["failure_examples"]) < 20:
                                stats["failure_examples"].append({"file": str(path.relative_to(assets)), "error": str(e)[:150]})
            except Exception as e:
                stats["header_failed"] += 1
                if len(stats["failure_examples"]) < 20:
                    stats["failure_examples"].append({"file": str(path.relative_to(assets)), "error": str(e)[:150]})
        if stats["header_failed"] or stats["image_decode_fail"]:
            output_issue(self.results["findings"], 161, "Corrupted or undecodable assets",
                         "Structural header or PNG decoding failed for staged real content",
                         "Locate converter/source asset and fix then re-run full render matrix", "asset_integrity")
        self.results["assets"]["integrity"] = stats
        stamp("AST-01 integrity: " + str(stats["header_checked"]) + " headers, " +
              str(stats["image_decode_pass"]) + " decoded PNGs, " +
              str(stats["header_failed"] + stats["image_decode_fail"]) + " failures")
        self.report()

    def run_camera(self, name, yaw):
        # Each cell runs the actual host game loop against the staged real map.
        save = self.out / "probe.sav"
        env = os.environ.copy()
        env.update({"SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"})
        cmd = [str(self.work / "build/ro_host"), "--map", str(self.work / "assets/maps" / (name+".rmap")),
               "--assets", str(self.work / "assets"), "--run-ms", str(self.args.frame_ms),
               "--yaw", str(yaw), "--new", "--save-path", str(save)]
        r = self.step(f"MAP-02 render {name} yaw={yaw}", cmd, duration=self.args.frame_ms / 1000 + 25,
                      env=env)
        logtxt = Path(r["log"]).read_text(errors="replace") if Path(r["log"]).exists() else ""
        prof = next((ln for ln in reversed(logtxt.splitlines()) if ln.startswith("prof t=")), None)
        perf = next((ln for ln in reversed(logtxt.splitlines()) if ln.startswith("perf t=")), None)
        valid = r["status"] == "PASS" and bool(prof and perf)
        def extract(pattern, s):
            match = re.search(pattern, s or "")
            return float(match.group(1)) if match else None
        datum = {"map": name, "yaw": yaw,
                 "host_runtime": "PASS" if valid else "FAIL" if r["status"] == "PASS" else r["status"],
                 "host_peak_kib": extract(r"\bVmHWM=(\d+)", perf),
                 "draw_ms": extract(r"\bdraw=([0-9.]+)", prof),
                 "cells_per_frame": extract(r"\bcells/frame=([0-9.]+)", prof),
                 "sprites_per_frame": extract(r"\bsprites/frame=([0-9.]+)", prof),
                 "visual_correctness": "NOT_RUN", "device_ram_48m": "NOT_RUN",
                 "device_fps_60": "NOT_RUN", "log": r["log"]}
        if r["status"] == "PASS" and not valid:
            output_issue(self.results["findings"], 161, f"Missing gameplay frame evidence {name} yaw={yaw}",
                         "Process exited without prof/perf evidence", "Inspect game startup and host logs", r["log"])
        if datum["host_runtime"] == "FAIL":
            output_issue(self.results["findings"], 161, f"Camera/game loop FAIL {name} yaw={yaw}",
                         "Host game failed to load or render this map", "Reproduce on same map/yaw and fix engine/asset path", r["log"])
        if datum["host_peak_kib"] is not None and datum["host_peak_kib"] > 200 * 1024:
            output_issue(self.results["findings"], 160, f"Host memory spike {name} yaw={yaw}",
                         "Host peak > 200MiB (not Miyoo proof)", "Profile decor/texture/caches and retest", r["log"])
        self.results["map_yaw"].append(datum)
        self.report()

    def local_agents(self):
        """Local Ollama-only diagnosis; agent advice is NOT an implemented fix."""
        problems = self.results["findings"][:8]
        if not problems or self.remain() < 45:
            self.results["agent_triage"] = "NOT_RUN (no findings or no time)"
            return
        def api(path, payload=None, timeout=30):
            raw = json.dumps(payload).encode() if payload is not None else None
            request = urllib.request.Request("http://127.0.0.1:11434" + path, data=raw,
                  headers={"Content-Type": "application/json"} if raw else {})
            with urllib.request.urlopen(request, timeout=timeout) as response:
                return json.load(response)
        try:
            names = {x.get("name") for x in api("/api/tags", timeout=3).get("models", [])}
            if not {"qwen3.5:9b", "gemma4:e4b"} <= names:
                self.results["agent_triage"] = "NOT_RUN (local Qwen/Gemma not both available)"
                return
            brief = json.dumps(problems, ensure_ascii=False)[:8500]
            common = ("These are RO-Miyoo roadmap W2/W3/W4 game content problems. "
                      "Prioritize in-game playability. Do not claim tests passed. "
                      "No proprietary asset bytes, no SSH, no modifications to main. "
                      "Give shortest safe reproducible fix work packages; "
                      "compiler/test failures require retries with evidence. ")
            payload = {"model": "qwen3.5:9b", "messages": [{"role": "user", "content": common + brief}],
                       "stream": False, "think": False, "options": {"num_predict": 1100, "num_ctx": 4096}}
            q = api("/api/chat", payload, timeout=min(60, max(10, self.remain()-10)))
            proposal = q.get("message", {}).get("content", "")[:4500]
            if not proposal:
                raise ValueError("Qwen supplied no concrete diagnosis")
            payload["model"] = "gemma4:e4b"
            payload["messages"] = [{"role": "user", "content": common +
                    " Independently review and correct the following recovery plan against actual evidence: " + proposal +
                    "\nFINDINGS: " + brief}]
            g = api("/api/chat", payload, timeout=min(60, max(10, self.remain()-10)))
            self.results["agent_triage"] = {"status": "ADVICE_ONLY_NOT_EXECUTED",
                    "qwen_proposed": proposal, "gemma_reviewed": g.get("message", {}).get("content", "")[:4500]}
            stamp("Local Qwen+Gemma triaged failures (advice only; fixes still unexecuted)")
        except Exception as exc:
            self.results["agent_triage"] = "NOT_RUN (" + str(exc)[:180] + ")"
        self.report()

    def write_handoff(self):
        lines = ["# RO-Miyoo W2/W3/W4 — concrete repair handoff", "",
                 "Koers: improve playable content, cameras, monsters, loaded assets and Miyoo performance.",
                 "Qwen builds/reproduces, Gemma reviews and advises (up to 3 meaningful rounds),",
                 "Codex only on an explicit budget-capped escalation. No unapproved device testing.",
                 "", "Each fix returns to its parent issue. No LAB benchmark detours.", "",
                 "Source revision: " + self.results.get("source_sha", "NOT_RUN"), ""]
        for i, issue in enumerate(self.results["findings"], 1):
            lines += [f"## WP {i}: issue #{issue['roadmap_issue']} — {issue['title']}",
                      "Cause/blocker: " + issue["cause_or_blocker"],
                      "Build/verify: " + issue["next_work_package"],
                      "Evidence: " + issue["evidence"], ""]
        if not self.results["findings"]:
            lines += ["No defect confirmed by this run. Inspect NOT_RUN coverage before declaring complete."]
        (self.out / "AGENT_HANDOFF.md").write_text("\n".join(lines) + "\n")

    def go(self):
        stamp("KOERS W2/#160 W3/#161 W4/#162: playable maps, monsters, asset loading, <=48MiB device")
        candidates = self.discover()
        self.make_worktree()
        conv, staged = self.choose_content(candidates)
        kind = self.link_content(conv, staged)
        if kind is None and self.remain() > 200 and self.convert_if_possible(candidates):
            kind = "converted"
        if kind == "converted":
            self.step("AST-01 stage converted content", ["bash", "build.sh", "assets"], duration=300)
        elif kind is None:
            output_issue(self.results["findings"], 161, "Real client asset set unavailable",
                "No converted maps, staged assets or usable GRF/extractor/rAthena trio in searched roots",
                "Restore local data into RO_DATA; resume real-content map load/render tests", "asset discovery")
            stamp("No real converted assets: do NOT assert any real map success")
        names = self.inventory()
        self.results["assets"]["maps"] = names
        self.report()
        if names:
            self.asset_integrity(max_seconds=100)
            # Missing per-map runtime metadata has an immediate playable impact.
            for name in names:
                map_root = self.work / "assets/maps"
                if not (map_root / (name + ".rinfo")).is_file():
                    output_issue(self.results["findings"], 162, f"Missing spawns/warps on {name}",
                                 "Staged .rinfo not present for loaded .rmap",
                                 "Reconvert map .rinfo, validate monsters and warps", name)
            self.step("MAP-01 compare converted maps/warps/spawns with catalogue", ["python3", "tools/mapcheck.py", "--conv", "data/conv", "--json", str(self.out / "mapcheck.json")],
                      duration=100, required=lambda: (self.work / "data/conv/maps").is_dir())
            checkpath = self.out / "mapcheck.json"
            if checkpath.is_file():
                try:
                    mapcheck = json.loads(checkpath.read_text())
                    for entry in mapcheck.get("rows", []):
                        if entry.get("mobs_missing") or entry.get("warps_extra"):
                            output_issue(self.results["findings"], 162 if entry.get("mobs_missing") else 161,
                                         "Converted map diverges from catalogue: " + entry["map"],
                                         "Missing monster IDs or unexpected warp targets",
                                         "Inspect converter mapping, reproduce and correct; retest region", str(checkpath))
                except (ValueError, KeyError) as exc:
                    output_issue(self.results["findings"], 161, "Mapcheck report malformed",
                                 str(exc), "Fix report parsing before claiming complete map validation", str(checkpath))
            # Real region reachability across the first playable town/field/interior.
            cmaps = self.work / "data/conv/maps"
            if cmaps.is_dir() and all((cmaps / (m + ".rmap")).is_file() and
                   (cmaps / (m + ".rinfo")).is_file()
                   for m in ("prontera", "prt_fild08", "prt_in")):
                self.step("MAP-01 real Prontera warp reachability and return paths",
                          ["python3", "tools/region_gate.py", "--maps-dir", "data/conv/maps",
                           "--start", "prontera", "prontera", "prt_fild08", "prt_in",
                           "--out", str(self.out / "region_gate.json")],
                          duration=120)
            if cmaps.is_dir():
                self.step("MAP-01 generate camera/monster work queue", ["python3", "tools/roadmap_map_matrix.py", "--catalog", "catalog/world.json", "--conv", "data/conv", "--out", str(self.out / "map_queue.json")],
                          duration=30, required=lambda: (self.work / "tools/roadmap_map_matrix.py").is_file())
        else:
            self.step("MAP-01 catalogue reachability slice", ["python3", "tools/mapcheck.py", "--slice", "prontera", "prt_fild08", "prt_in"], duration=30)
        # Existing unit/engine tests once, then content-specific stages. Auto-continue on ordinary failures.
        self.step("engine and damage/skills/asset parser regressions", ["bash", "build.sh", "test"], duration=150)
        has_sdl = shutil.which("pkg-config") is not None and subprocess.run(["pkg-config", "--exists", "sdl2", "SDL2_ttf", "SDL2_mixer"]).returncode == 0
        self.results["assets"]["sdl_host_available"] = has_sdl
        if has_sdl:
            self.step("decor-cache and view-matrix regression", ["bash", "build.sh", "decor-check"], duration=150)
            if names:
                self.step("AST-01 actual packaged content runtime tests", ["bash", "build.sh", "content"], duration=180)
                host = self.step("MAP-02 compile native host renderer", ["bash", "build.sh", "host"], duration=120)
                if host["status"] == "PASS":
                    # Breadth-first: first one camera per map (useful coverage), then
                    # high-density 140-monster soak, then revisit the remaining angles.
                    for name in names:
                        if self.remain() < self.args.frame_ms/1000 + 20 + 150:
                            break
                        self.run_camera(name, 0)
                    stress_map = "prt_fild08" if "prt_fild08" in names else names[0]
                    env = os.environ.copy()
                    env.update({"SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"})
                    if self.remain() > 130:
                        self.step("MEM-01 high-density demo combat + render soak",
                                  [str(self.work / "build/ro_host"), "--map",
                                   str(self.work / "assets/maps" / (stress_map + ".rmap")),
                                   "--assets", str(self.work / "assets"), "--demo",
                                   "--run-ms", "60000", "--yaw", "0", "--new",
                                   "--save-path", str(self.out / "stress.sav")],
                                  duration=80, env=env)
                    for yaw in range(1, 16):
                        for name in names:
                            if self.remain() < self.args.frame_ms/1000 + 20 + 90:
                                break
                            self.run_camera(name, yaw)
                        if self.remain() < self.args.frame_ms/1000 + 20 + 90:
                            break
                    if self.remain() >= 90:
                        self.step("MEM-01 repeated-map 100x load/warp cache soak", ["bash", "build.sh", "soak"], duration=min(240, self.remain()-5))
                    # Spend remaining budget on long field+monster+asset render soaks,
                    # not on repeating the same fast unit tests.
                    for i in range(32):
                        if self.remain() < 135:
                            break
                        name = names[i % len(names)]
                        yaw = (i * 4) % 16
                        self.step(f"MEM-01 long 120s monster/render soak {name} yaw={yaw}",
                                  [str(self.work / "build/ro_host"), "--map",
                                   str(self.work / "assets/maps" / (name + ".rmap")),
                                   "--assets", str(self.work / "assets"), "--demo",
                                   "--run-ms", "120000", "--yaw", str(yaw),
                                   "--new", "--save-path", str(self.out / "longsoak.sav")],
                                  duration=130, env=env)
            else:
                self.step("host synthetic travel/combat/shop integration", ["bash", "tools/hostcheck.sh"], duration=180)
        else:
            output_issue(self.results["findings"], 161, "Host SDL libraries missing",
                "sdl2, SDL2_ttf or SDL2_mixer not available to pkg-config",
                "Install SDL2/TTF/mixer development dependencies; rerun content and camera tests", "dependency preflight")
        if not names and self.remain() > 80:
            self.step("W2 ARM/Cortex-A7 logic and save portability (non-device)",
                      ["bash", "build.sh", "armtest"], duration=min(150, self.remain()-5))
        # Remaining time: local Qwen/Gemma diagnosis. Does not itself apply code edits.
        self.local_agents()
        self.write_handoff()
        # Create smallest evidence-backed work packages from runtime findings.
        self.results["work_packages"] = list(self.results["findings"])
        self.results["finished_utc"] = now()
        self.results["status"] = ("PARTIAL" if names and self.results["map_yaw"]
                                  else "BLOCKED_REAL_CONTENT" if not names else "PARTIAL")
        self.report()
        stamp("RESULT " + self.results["status"] + " maps=" + str(len(names)) +
              " yaw-cells=" + str(len(self.results["map_yaw"])) +
              " findings=" + str(len(self.results["findings"])))
        stamp("Evidence " + str(self.out / "report.json"))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--repo", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--minutes", type=int, default=30)
    ap.add_argument("--frame-ms", type=int, default=11500)
    ap.add_argument("--ref", default="origin/feat/w234-thirty-minute-content-audit",
                    help="Existing git ref to audit in isolated worktree")
    a = ap.parse_args()
    if not 5 <= a.minutes <= 30 or not 11000 <= a.frame_ms <= 30000:
        ap.error("Duration must be 5–30m and frame window >=11s")
    if not (a.repo / "build.sh").is_file() or not (a.repo / "ROADMAP.md").is_file():
        ap.error("--repo must be RO-Miyoo checkout")
    r = Runner(a)
    try:
        r.go()
    except KeyboardInterrupt:
        r.results["status"] = "INTERRUPTED"
        r.report()
        return 130
    except Exception as e:
        r.results["status"] = "BLOCKED"
        r.results["error"] = type(e).__name__ + ": " + str(e)
        r.report()
        stamp("BLOCKED " + str(e))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())