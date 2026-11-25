#!/usr/bin/env python3
"""LAN executor only. Never execute this against a Miyoo from a cloud agent."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import shlex
import startgate
import subprocess
import sys
import tempfile
import time
import uuid

from device_evidence import (driver_rows, game_log, parse_save, require, same_saved_state,
                             validate_full_route, validate_shop, validate_warp_soak, yaw_log)

ROOT = Path(__file__).resolve().parent.parent
MAPS = ("prontera", "prt_fild08", "prt_in")
IDENTITY_SECONDS = 300  # full asset hash on the device (2026-11-25: 12,475 files, 96 s)
SOAK_WARPS = 20  # plan phase 4 region gate: no crash over 20 warps in a row
GAME_KEYS = {103, 108, 105, 106, 57, 29, 42, 56, 28, 1, 97}


def route_command(command):
    require(re.fullmatch(r"(?:attach|st|tap \d+(?: \d+)?|wait \d+|go \d+ \d+(?: warp)?|near \d+ \d+ \d+)",
                         command) is not None, "unsupported route command")
    words = command.split()
    if words[0] == "tap":
        require(int(words[1]) in GAME_KEYS and (len(words) < 3 or int(words[2]) <= 5000),
                "unsafe key or hold duration")
    if words[0] == "wait":
        require(int(words[1]) <= 60000, "unbounded driver wait")
    require(all(int(w) <= 65535 for w in words[1:] if w.isdigit()), "numeric command overflow")


def make_route(town, interior, index):
    tool = interior["tool"]
    require(tool is not None, "Tool Dealer metadata missing")
    doors = [w for w in town["warps"] if w["dest"] == "prt_in"]
    exits = [w for w in interior["warps"] if w["dest"] == "prontera"]
    require(bool(doors) and bool(exits), "town/interior warp metadata missing")
    entrance = min(doors, key=lambda w: abs(w["dx"] - tool["x"]) + abs(w["dy"] - tool["y"]))
    leave = min(exits, key=lambda w: abs(w["x"] - tool["x"]) + abs(w["y"] - tool["y"]))
    steps = [{"send": "attach"}, {"send": "st", "checkpoint": "start-town"},
             {"send": f"go {entrance['x']} {entrance['y']} warp"},
             {"send": "st", "checkpoint": "entered-shop"},
             {"send": f"near {tool['x']} {tool['y']} 1"}, {"send": "tap 29"}]
    steps += [{"send": "tap 108"} for _ in range(index)]
    steps += [{"send": "tap 57"}, {"send": "st", "checkpoint": "bought-one"},
              {"send": "tap 57"}, {"send": "st", "checkpoint": "bought-two"},
              {"send": "tap 29"}, {"send": f"go {leave['x']} {leave['y']} warp"},
              {"send": "st", "checkpoint": "returned-town"}]
    return {"schema": 1, "method": "package warp/NPC metadata, real walk/input, no teleport",
            "steps": steps}


def make_warp_soak(town, interior, warps=SOAK_WARPS):
    """Town door and its interior exit, taken `warps` times in a row through real walk/input."""
    doors = [w for w in town["warps"] if w["dest"] == "prt_in"]
    require(bool(doors), "town has no warp into prt_in")
    tool = interior.get("tool")
    # The Tool Dealer door is the one the full route already walks on the device; any door otherwise.
    door = doors[0] if tool is None else min(doors, key=lambda w: abs(w["dx"] - tool["x"]) + abs(w["dy"] - tool["y"]))
    exits = [w for w in interior["warps"] if w["dest"] == "prontera"]
    require(bool(exits), "prt_in has no warp back to town")
    # The exit of the room the door leads to: nearest to where the door puts the player.
    leave = min(exits, key=lambda w: abs(w["x"] - door["dx"]) + abs(w["y"] - door["dy"]))
    steps = [{"send": "attach"}, {"send": "st", "checkpoint": "start-town"}]
    for i in range(1, warps + 1):
        target = door if i % 2 else leave
        steps += [{"send": f"go {target['x']} {target['y']} warp"}, {"send": "st", "checkpoint": f"warp-{i:02}"}]
    return {"schema": 1, "method": "package warp metadata, real walk/input, no teleport", "steps": steps}


def plan(phase):
    if phase == "startup":
        # Exactly one attempt, minimal original data, bounded by the game itself and by session.sh's deadline.
        return [{"id": "startup", "kind": "startup", "map": "prontera", "ms": 5000}]
    cases = []
    if phase in ("yaw", "all", "expanded"):
        for name in MAPS if phase == "expanded" else ("prt_fild08",):
            cases += [{"id": f"yaw-{name}-{y}", "kind": "yaw", "map": name,
                       "yaw": y, "ms": 75000} for y in range(0, 16, 2)]  # 16 camera steps; the eight 45-degree angles
    if phase in ("shops", "all", "expanded"):
        cases += [{"id": f"S{i:02}", "kind": "shop", "map": "prontera" if i == 3 else "prt_in",
                   "ms": 90000} for i in range(1, 8)]
    if phase in ("route", "all", "expanded"):
        cases += [{"id": "full-route", "kind": "route", "map": "prontera", "ms": 600000},
                  {"id": "route-reload", "kind": "reload", "map": "prontera", "ms": 60000}]
    if phase == "warps":
        cases += [{"id": "warp-soak", "kind": "warps", "map": "prontera", "ms": 600000}]
    if phase in ("soak", "expanded"):
        cases += [{"id": "soak-field", "kind": "soak", "map": "prt_fild08",
                   "yaw": 3, "ms": 1820000}]
    return cases


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def transport(host, command, data=None, seconds=30):
    return subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8",
                           "-o", "ServerAliveInterval=5", "-o", "ServerAliveCountMax=2",
                           host, command], input=data, capture_output=True, timeout=seconds, check=False)


class Runner:
    def __init__(self, args, out, remote=transport):
        self.args, self.out, self.remote = args, out, remote
        self.run_id = out.name
        self.work = f"{args.app}/devtest/{self.run_id}"
        self.rows = []
        self.saves = {}

    def ssh(self, command, data=None, seconds=30):
        reply = self.remote(self.args.host, command, data, seconds)
        require(reply.returncode == 0,
                f"transport/remote exit {reply.returncode}: {reply.stderr.decode(errors='replace')[:300]}")
        return reply.stdout

    def put(self, path, content):
        self.ssh(f"umask 077; set -C; cat > {shlex.quote(path)}", content)

    def prepare(self):
        pkg = self.args.package
        require((pkg / "ro_miyoo").is_file(), "package binary missing")
        binary = (pkg / "ro_miyoo").read_bytes()
        self.bin_sha = digest(pkg / "ro_miyoo")
        self.tool_shas = {}
        require(b"map=%s yaw=%d" in binary and b"ground_submits/frame" in binary,
                "rebuild the ARM game: map/yaw telemetry protocol missing")
        require(b"startup video_drivers=" in binary and b"startup cleanup ok" in binary,
                "rebuild the ARM game: startup-gate telemetry missing (QA-017)")
        for name, marker in (("rod", b"ROD_OWNED_V1"), ("keytap", b"KEYTAP_OWNED_V1")):
            require((pkg / name).is_file() and marker in (pkg / name).read_bytes(),
                    f"rebuild/package {name}: owned-process input protocol missing")
            self.tool_shas[name] = digest(pkg / name)
        files = sorted((pkg / "assets").rglob("*"))
        require(any(p.is_file() for p in files), "package assets missing")
        manifest = "".join(f"{digest(p)}  {p.relative_to(pkg).as_posix()}\n" for p in files if p.is_file())
        self.asset_manifest_sha = hashlib.sha256(manifest.encode()).hexdigest()
        (self.out / "assets.sha256").write_text(manifest)
        self.ssh(f"umask 077; mkdir -p {shlex.quote(self.args.app + '/devtest')} && mkdir {shlex.quote(self.work)}")
        self.put(f"{self.work}/assets.sha256", manifest.encode())
        self.script_shas = {}
        for name in ("session.sh", "run_camera.sh", "shoprun.sh", "route_run.sh", "startup_run.sh"):
            source = ROOT / "tools/device" / name
            self.script_shas[name] = digest(source)
            self.put(f"{self.work}/{name}", source.read_bytes())
        (self.out / "candidate.json").write_text(json.dumps({
            "binary_sha256": self.bin_sha, "tool_sha256": self.tool_shas,
            "asset_manifest_sha256": self.asset_manifest_sha, "helper_sha256": self.script_shas},
            indent=2) + "\n")
        self.ssh(f"chmod 700 {shlex.quote(self.work)}/*.sh")
        self.savetool = self.out / "savetool"
        subprocess.run(["gcc", "-std=gnu99", "-O1", "-I", str(ROOT / "engine"),
                        "-o", str(self.savetool), str(ROOT / "engine/core.c"), str(ROOT / "engine/npcvm.c"), str(ROOT / "engine/ro_jobs.c"),
                        str(ROOT / "engine/assets.c"), str(ROOT / "tools/device/savetool.c"), "-lm"], check=True)
        self.fixtures = {}
        self.shop_index = self.price = None
        for name, kind, map_name in [(m, "camera", m) for m in MAPS] + [
                ("shop", "shop", "prt_in"), ("poor", "poor", "prt_in"), ("full", "full", "prt_in"),
                ("injured", "field", "prontera"), ("route", "route", "prontera")]:
            dest = self.out / f"fixture-{name}.dat"
            result = subprocess.run([str(self.savetool), "make", kind,
                                     str(pkg / f"assets/maps/{map_name}.rmap"), str(dest)],
                                    cwd=pkg, capture_output=True, text=True, check=True)
            (self.out / f"fixture-{name}.txt").write_text(result.stdout)
            self.fixtures[name] = dest
            self.put(f"{self.work}/fixture-{name}.dat", dest.read_bytes())
            if name == "shop":
                item = re.search(r"\[(\d+)\]501=.*?@(\d+)(?: |$)", result.stdout, re.M)
                if item is None:
                    raise ValueError("Tool Dealer does not offer Red Potion")
                self.shop_index, self.price = map(int, item.groups())
                require(self.price > 10 and self.price <= 500, "fixtures unsuitable for current potion price")
        self.identity()
        info = {}
        for name in ("prontera", "prt_in"):
            result = subprocess.run([str(self.savetool), "info", str(pkg / f"assets/maps/{name}.rmap")],
                                    cwd=pkg, capture_output=True, text=True, check=True)
            info[name] = json.loads(result.stdout)
            (self.out / f"route-info-{name}.json").write_text(result.stdout)
        self.route_error = None
        try:
            self.route_spec = (json.loads(self.args.route.read_text()) if self.args.route else
                               make_route(info["prontera"], info["prt_in"], self.shop_index))
        except (ValueError, KeyError, TypeError) as exc:
            self.route_error = str(exc)
        self.warp_error = None
        try:
            self.warp_spec = make_warp_soak(info["prontera"], info["prt_in"])
        except (ValueError, KeyError, TypeError) as exc:
            self.warp_error = str(exc)

    def identity(self):
        app, work = shlex.quote(self.args.app), shlex.quote(self.work)
        tools = "".join(f" && test \"$(sha256sum {name} | cut -d' ' -f1)\" = {sha}"
                        for name, sha in self.tool_shas.items())
        tools += "".join(f" && test \"$(sha256sum {shlex.quote(self.work + '/' + name)} | cut -d' ' -f1)\" = {sha}"
                         for name, sha in self.script_shas.items())
        result = self.ssh(f"cd {app} && test \"$(sha256sum ro_miyoo | cut -d' ' -f1)\" = {self.bin_sha}{tools}"
                          f" && test \"$(sha256sum {work}/assets.sha256 | cut -d' ' -f1)\" = {self.asset_manifest_sha}"
                          # One hash pass: cmp of the sorted list catches changed, missing and extra files alike.
                          # 12k assets on the SD card take ~100 s, hence the longer timeout.
                          f" && find assets -type f -print0 | xargs -0 sha256sum | LC_ALL=C sort -k2 > {work}/actual-assets.sha256"
                          f" && cmp {work}/assets.sha256 {work}/actual-assets.sha256 && ps", seconds=IDENTITY_SECONDS)
        (self.out / "last-identity.txt").write_bytes(result)

    def one_attempt(self):
        """A candidate gets exactly one target start in this round; a retry needs a new candidate and appointment."""
        for record in sorted((ROOT / "playtest-results").rglob("startup-attempt.json")):
            try:
                data = json.loads(record.read_text())
            except (OSError, ValueError):
                continue
            if data.get("candidate_sha256") == self.bin_sha:
                require(False, f"BLOCKED: candidate {self.bin_sha[:12]} already had its single startup attempt "
                                f"({record.name} in {record.parent.name}); a further attempt needs a new candidate "
                                "and a new explicit appointment")

    def dump(self, path, map_name):
        result = subprocess.run([str(self.savetool), "dump", str(path),
                                 str(self.args.package / f"assets/maps/{map_name}.rmap")],
                                cwd=self.args.package, capture_output=True, text=True, check=True)
        return parse_save(result.stdout)

    def case(self, case):
        self.cleanup_known = True  # No game has been scheduled yet.
        ident, kind, map_name = case["id"], case["kind"], case["map"]
        directory = self.out / ident
        directory.mkdir()
        remote_case = f"{self.work}/{ident}"
        fixture = map_name
        commands, labels = ["attach", "st"], ["", ""]
        if kind == "shop":
            fixture = {"S03": "injured", "S05": "poor", "S06": "full"}.get(ident, "shop")
            if ident == "S07":
                require("S02" in self.saves, "S02 did not produce reload source")
                self.put(f"{self.work}/fixture-S07.dat", self.saves["S02"].read_bytes())
                fixture = "S07"
            elif ident == "S03":
                commands += ["tap 28", "st", "tap 57", "st", "tap 29"]
            else:
                commands += ["tap 29"]  # shop
                if ident == "S04":
                    commands += ["tap 106"]
                elif ident != "S01":
                    index = self.shop_index
                    if index is None:
                        raise ValueError("shop fixture index missing")
                    commands += ["tap 108"] * index
                commands += ["st"]
                if ident != "S01":
                    commands += ["tap 57", "st"]
                    if ident == "S02":
                        commands += ["tap 57", "st"]
                commands += ["tap 29"]
            commands += ["st"]
        elif kind == "route":
            require(self.route_error is None, f"BLOCKED: route metadata: {self.route_error}")
            spec = self.route_spec
            commands = [row["send"] for row in spec["steps"]]
            labels = [row.get("checkpoint", "") for row in spec["steps"]]
            require(len(commands) <= 200 and commands and commands[0] == "attach", "invalid route script")
            for item in commands:
                route_command(item)
            require([label for label in labels if label] ==
                    ["start-town", "entered-shop", "bought-one", "bought-two", "returned-town"],
                    "BLOCKED: full route checkpoint order missing")
            require(all(c == "st" for c, label in zip(commands, labels) if label),
                    "BLOCKED: route checkpoints must be state reads")
            (directory / "route-spec.json").write_text(json.dumps(spec, indent=2) + "\n")
            fixture = "route"
        elif kind == "warps":
            require(self.warp_error is None, f"BLOCKED: warp metadata: {self.warp_error}")
            commands = [row["send"] for row in self.warp_spec["steps"]]
            labels = [row.get("checkpoint", "") for row in self.warp_spec["steps"]]
            for item in commands:
                route_command(item)
            (directory / "route-spec.json").write_text(json.dumps(self.warp_spec, indent=2) + "\n")
            fixture = "route"
        elif kind == "reload":
            require("full-route" in self.saves, "full route did not produce reload source")
            self.put(f"{self.work}/fixture-route-reload.dat", self.saves["full-route"].read_bytes())
            fixture = "route-reload"
        if kind in ("shop", "route", "reload", "warps"):
            self.put(f"{self.work}/{ident}-commands.txt", ("\n".join(commands) + "\n").encode())
            invocation = ["sh", f"{self.work}/route_run.sh", f"{self.work}/fixture-{fixture}.dat",
                          str(case["ms"]), f"{self.work}/{ident}-commands.txt",
                          f"assets/maps/{map_name}.rmap"]
        elif kind == "startup":
            self.one_attempt()
            invocation = ["sh", f"{self.work}/startup_run.sh", f"assets/maps/{map_name}.rmap", str(case["ms"])]
        else:
            invocation = ["sh", f"{self.work}/run_camera.sh", f"assets/maps/{map_name}.rmap",
                          str(case["ms"]), str(case["yaw"]), f"{self.work}/fixture-{fixture}.dat"]
        env = {"RO_APP": self.args.app, "RO_CASE": remote_case, "RO_RUN_ID": self.run_id,
               "RO_BINARY_SHA": self.bin_sha, "RO_CASE_SECONDS": str(case["ms"] // 1000 + 45)}
        command = " ".join(f"{k}={shlex.quote(v)}" for k, v in env.items()) + " " + shlex.join(invocation)
        (directory / "command.txt").write_text(command + "\n")
        self.cleanup_known = False
        self.identity()
        rc = None
        try:
            reply = self.remote(self.args.host, command, None, case["ms"] // 1000 + 75)
            rc = reply.returncode
            (directory / "transport.stdout").write_bytes(reply.stdout)
            (directory / "transport.stderr").write_bytes(reply.stderr)
        finally:
            (directory / "exit.json").write_text(json.dumps({"remote_exit": rc}) + "\n")
        # Collect only fresh run-specific paths. A failed transfer never reuses a local file.
        (directory / "status").write_bytes(self.ssh(f"cat {shlex.quote(remote_case + '/status')}"))
        status = (directory / "status").read_text()
        require(status.splitlines()[0:1] == [f"run: {self.run_id}"] and status.endswith("cleanup: OK\n"),
                "missing cleanup proof: stop this batch; do not clear lock manually")
        self.cleanup_known = True
        errors = {}
        filenames = ["game.log", "ps-before.txt", "ps-after.txt", "save.dat", "game.pid"]
        if kind != "startup":
            filenames.append("input.dat")
        if kind in ("shop", "route", "reload", "warps"):
            filenames += ["driver.jsonl", "driver.stderr"]
        for filename in filenames:
            try:
                content = self.ssh(f"cat {shlex.quote(remote_case + '/' + filename)}")
                (directory / filename).write_bytes(content)
            except (ValueError, OSError, subprocess.SubprocessError) as exc:
                errors[filename] = str(exc)
        (directory / "collection-errors.json").write_text(json.dumps(errors, indent=2) + "\n")
        require(rc == 0 or kind == "startup", f"remote case exited {rc}; see collected logs")
        require(not errors, f"missing/failed evidence: {errors}")
        text = (directory / "game.log").read_text()
        game_log(text, self.run_id)
        if kind == "startup":
            # Judge the three gates separately; only the full combination may be DEVICE_READY. A non-zero exit is not
            # itself a failure: the gate has to say why, so the report shows a reason instead of a bare BLOCKED.
            age = max(0.0, time.time() - (directory / "game.log").stat().st_mtime)
            verdicts = startgate.evaluate(startgate.GateInputs(
                log_text=text, exit_code=rc, timed_out=rc == 124, log_age_seconds=age, identity=True,
                identity_detail="installed binary, helpers and asset manifest match the build"))
            (directory / "startup-verdict.json").write_text(json.dumps(verdicts, indent=2) + "\n")
            (self.out / "startup-attempt.json").write_text(json.dumps({
                "candidate_sha256": self.bin_sha, "run": self.run_id, "case": ident, "remote_exit": rc,
                "source_commit": subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"],
                                                          text=True).strip(),
                "verdicts": verdicts}, indent=2) + "\n")
            failed = [name for name in ("IDENTITY_OK", "RUNTIME_COMPATIBLE", "STARTUP_OK")
                      if verdicts[name]["verdict"] != "PASS"]
            require(not failed, "startup gate: " + "; ".join(
                f"{name} {verdicts[name]['verdict']}: {verdicts[name]['reason']}" for name in failed))
            require((directory / "save.dat").stat().st_size > 0,
                    "game wrote no save: it did not reach its own teardown")
            self.cleanup_known = False
            self.identity()
            self.cleanup_known = True
            (directory / "validated.json").write_text(json.dumps({"gate": verdicts}, indent=2) + "\n")
            return
        require(re.search(rf"^map {re.escape(map_name)} ", text, re.M) is not None,
                "game did not load the requested map")
        require((directory / "save.dat").read_bytes() != (directory / "input.dat").read_bytes(),
                "save was not rewritten")
        if kind in ("yaw", "soak"):
            result = yaw_log(text, self.run_id, 1800 if kind == "soak" else 60, map_name, case["yaw"])
            require(self.dump(directory / "save.dat", map_name)["map"] == map_name,
                    "camera/soak changed map (for example on death)")
        else:
            raw = (directory / "driver.jsonl").read_bytes()
            require("driver exit: 0\n" in status, "missing driver success status")
            pid = int((directory / "game.pid").read_text().split()[0])
            rows = driver_rows(raw.decode(), commands, 0, pid)
            states = [r for c, r in zip(commands, rows) if c == "st"]
            before = after = None
            if kind == "shop":
                if ident not in ("S03", "S07"):
                    require(states[1]["paused"] == 1, "shop was never opened")
                if ident == "S03":
                    before, after = states[1], states[2]
                else:
                    before, after = states[0], states[-1]
                validate_shop(ident, before, after, self.price)
                if ident == "S07":
                    same_saved_state(self.dump(self.saves["S02"], map_name), states[0])
            elif kind == "route":
                validate_full_route(commands, rows, labels, self.price)
            elif kind == "warps":
                soak = validate_warp_soak(commands, rows, labels, text, SOAK_WARPS)
            else:
                same_saved_state(self.dump(self.saves["full-route"], map_name), states[0])
            same_saved_state(states[-1], self.dump(directory / "save.dat", map_name))
            result = {"commands": commands, "snapshots": states}
            if kind == "warps":
                result.update(soak)
            if kind == "shop":
                if before is None or after is None:
                    raise ValueError("shop before/after state missing from the driver rows")
                result["transaction"] = {
                    "case": ident, "item_id": 501, "unit_price": self.price,
                    "gold_before": before["gold"], "gold_after": after["gold"],
                    "hp_before": before["hp"], "hp_after": after["hp"],
                    "tick_before": before.get("tick"), "tick_after": after.get("tick"),
                    "inventory_before": json.dumps(before["inv"], sort_keys=True),
                    "inventory_after": json.dumps(after["inv"], sort_keys=True)}
        self.cleanup_known = False
        self.identity()
        self.cleanup_known = True
        self.saves[ident] = directory / "save.dat"
        (directory / "validated.json").write_text(json.dumps(result, indent=2) + "\n")

    def run(self):
        try:
            self.prepare()
        except (ValueError, OSError, subprocess.SubprocessError) as exc:
            self.rows = [{"id": "preflight", "verdict": "BLOCKED", "reason": str(exc)}]
            self.rows += [{**case, "verdict": "NOT RUN", "reason": "preflight incomplete"}
                          for case in plan(self.args.phase)]
            self.report()
            return 2
        for case in plan(self.args.phase):
            try:
                self.case(case)
                self.rows.append({**case, "verdict": "PASS"})
            except (ValueError, OSError, KeyError, TypeError, subprocess.SubprocessError) as exc:
                self.rows.append({**case, "verdict": "BLOCKED" if "BLOCKED:" in str(exc) else "FAIL",
                                  "reason": str(exc)})
                # Continue after a safely cleaned assertion failure; never after uncertain cleanup/identity.
                if not self.cleanup_known:
                    break
        completed = {row["id"] for row in self.rows}
        self.rows += [{**case, "verdict": "NOT RUN", "reason": "earlier case incomplete/failed"}
                      for case in plan(self.args.phase) if case["id"] not in completed]
        if self.args.phase == "expanded":
            self.rows.append({"id": "map-object-visual-audit", "verdict": "BLOCKED",
                              "reason": "nonzero ground counters do not prove benches/trees/buildings; local private frames and pipeline audit required"})
        if self.args.phase == "preflight":
            self.rows.append({"id": "preflight", "verdict": "PASS",
                              "reason": "package/tool identity and fixture preparation only; no game started"})
        self.report()
        return 1 if any(r["verdict"] == "FAIL" for r in self.rows) else (
            3 if any(r["verdict"] != "PASS" for r in self.rows) else 0)

    def report(self):
        (self.out / "results.json").write_text(json.dumps(self.rows, indent=2) + "\n")
        lines = ["# Device integration results", "",
                 "Requested environment: device via named LAN executor; injected software input, not physical controls.",
                 "Missing cases are incomplete, not passes. Visual objects/audio require separate evidence.", "",
                 f"Binary SHA-256: `{getattr(self, 'bin_sha', 'not identified')}`.",
                 f"Run: `{self.run_id}`.", "", "| Case | Verdict | Detail |", "|---|---|---|"]
        for row in self.rows:
            detail = str(row.get("reason", "see unique case logs and validated.json")).replace("|", "/").replace("\n", " ")
            lines.append(f"| {row['id']} | {row['verdict']} | {detail} |")
        (self.out / "RESULTS.md").write_text("\n".join(lines) + "\n")
        samples, transactions = [], []
        for row in self.rows:
            data = self.out / row["id"] / "validated.json"
            if not data.is_file():
                continue
            measured = json.loads(data.read_text())
            samples += [{"case": row["id"], "map": row.get("map"), "yaw": row.get("yaw"), **sample}
                        for sample in measured.get("samples", [])]
            if "transaction" in measured:
                transactions.append(measured["transaction"])
        for filename, values in (("yaw.csv", samples), ("transactions.csv", transactions)):
            if values:
                with (self.out / filename).open("w", newline="") as stream:
                    writer = csv.DictWriter(stream, fieldnames=list(values[0]))
                    writer.writeheader()
                    writer.writerows(values)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("phase", choices=("preflight", "startup", "yaw", "shops", "route", "soak", "warps", "all",
                                                "expanded"))
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--host", default="miyoo")
    p.add_argument("--app", default="/mnt/SDCARD/App/ROMiyoo")
    p.add_argument("--package", type=Path)
    p.add_argument("--executor-session")
    p.add_argument("--route", type=Path)
    p.add_argument("--out", type=Path)
    args = p.parse_args(argv)
    if args.dry_run:
        print(json.dumps({"environment": "NOT RUN", "cases": plan(args.phase)}, indent=2))
        return 3
    require(bool(args.executor_session) and args.package is not None,
            "BLOCKED: explicit owner-appointed --executor-session and --package required")
    require(re.fullmatch(r"[a-zA-Z0-9_.@-]+", args.host) is not None and not args.host.startswith("-"),
            "invalid SSH host alias")
    require(re.fullmatch(r"/[a-zA-Z0-9_./-]+", args.app) is not None and ".." not in args.app.split("/"),
            "invalid app directory")
    package = args.package
    if package is None:
        raise ValueError("BLOCKED: explicit owner-appointed --executor-session and --package required")
    args.package = package.resolve()
    require(subprocess.check_output(["git", "-C", str(ROOT), "status", "--porcelain",
                                     "--untracked-files=no"], text=True) == "",
            "commit tracked source changes before device execution")
    parent = args.out or ROOT / "playtest-results/device-private"
    parent.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="run-" + uuid.uuid4().hex[:10] + "-", dir=parent)).resolve()
    (out / "assignment.json").write_text(json.dumps({
        "executor_session": args.executor_session,
        "source_commit": subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip(),
        "plan": plan(args.phase)}, indent=2) + "\n")
    print(f"Private evidence: {out}", flush=True)
    return Runner(args, out).run()


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        print(f"BLOCKED/FAIL: {error}", file=sys.stderr)
        sys.exit(2)
