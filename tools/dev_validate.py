#!/usr/bin/env python3
"""Run existing RO Miyoo checks and write a private JSON and Markdown report."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
# Pass build inputs, without forwarding API tokens, Git credentials or RO_DATA.
ENV_KEYS = (
    "PATH", "HOME", "LANG", "LC_ALL", "TMPDIR", "CC", "EXTRA_CFLAGS", "FONT",
    "PKG_CONFIG_PATH", "PKG_CONFIG_LIBDIR", "MIYOO_CROSS", "MIYOO_SYSROOT",
    "SDLC", "UV_CACHE_DIR", "UV_OFFLINE",
)


def build_env():
    env = {key: os.environ[key] for key in ENV_KEYS if key in os.environ}
    env["EXTRA_CFLAGS"] = (env.get("EXTRA_CFLAGS", "") + " -Werror").strip()
    env.setdefault("UV_OFFLINE", "1")
    return env


def git(*args):
    return subprocess.check_output(
        ["git", *args], cwd=ROOT, env=build_env(), stderr=subprocess.DEVNULL,
        text=True,
    ).strip()


def repository():
    if Path(git("rev-parse", "--show-toplevel")) != ROOT:
        raise ValueError("validator must run from its own checkout")
    head = git("rev-parse", "HEAD")
    return {
        "head": head,
        "baseline": git("rev-parse", "--verify", "origin/main^{commit}"),
        "branch": git("rev-parse", "--abbrev-ref", "HEAD"),
        "dirty": bool(git("status", "--porcelain")),
    }


def run_check(out, env, name, command, scope, required=False, unavailable=None):
    result = dict(name=name, command=command, scope=scope, required=required,
                  status="NOT RUN", exit_code=None, reason="", log=None, reported_skips=[])
    if unavailable:
        result.update(status="BLOCKED" if required else "NOT RUN", reason=unavailable)
        return result
    log = f"{name}.log"
    result["log"] = log
    with (out / log).open("wb") as stream:
        try:
            rc = subprocess.run(command, cwd=ROOT, env=env, stdout=stream,
                                stderr=subprocess.STDOUT).returncode
        except OSError:
            result.update(status="BLOCKED", reason="Could not launch command")
            return result
    result["exit_code"] = rc
    # The existing suites emit their own dependency skips and sanitizer diagnostics.
    font_missing = lsan_fatal = skip_marker = False
    with (out / log).open(errors="replace") as stream:
        for line in stream:
            if line.startswith(("test_decor: NOT RUN", "decor cache: NOT RUN")):
                result["reported_skips"].append(line.strip())
            skip_marker |= line.startswith(f"{name}:") and "NOT RUN" in line
            font_missing |= line.startswith("BLOCKED: install fonts-liberation")
            lsan_fatal |= "LeakSanitizer has encountered a fatal error" in line
    if rc == 77 and skip_marker:
        result.update(status="BLOCKED" if required else "NOT RUN",
                      reason="Existing check reported unavailable inputs")
    elif rc == 0:
        result["status"] = "PASS"
    elif name == "hostcheck" and rc == 2 and font_missing:
        result.update(reason="Host fixture font unavailable")
    elif lsan_fatal:
        result.update(status="BLOCKED", reason="LeakSanitizer could not complete")
    else:
        result["status"] = "FAIL"
    return result


def validate(out, mode, repo, env):
    results = []

    def check(name, command, scope, required=False, unavailable=None):
        result = run_check(out, env, name, command, scope, required, unavailable)
        results.append(result)
        print(f"{name}: {result['status']}", flush=True)

    missing = [tool for tool in ("bash", env.get("CC") or "gcc", "python3")
               if not shutil.which(tool)]
    host = "Missing host tools (bash, selected C compiler or python3)" if missing else None

    def sdl(*packages):
        if host:
            return host
        if not shutil.which("pkg-config") or subprocess.run(
            ["pkg-config", "--exists", *packages], env=env,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        ).returncode:
            return "Missing pkg-config or SDL development packages: " + ", ".join(packages)
        return None

    check("core", ["bash", "build.sh", "test"], "host and synthetic NPC fixtures", True, host)
    check("hostcheck", ["bash", "tools/hostcheck.sh"], "synthetic SDL integration",
          unavailable=sdl("sdl2", "SDL2_ttf", "SDL2_mixer"))

    maps = ()
    map_error = None
    if mode == "content" and not host:
        listing = subprocess.run(
            ["bash", "tools/ro_assets.sh", "--list-maps"], cwd=ROOT, env=env,
            capture_output=True, text=True,
        )
        if listing.returncode == 0 and listing.stdout.split():
            maps = tuple(f"maps/{name}.rmap" for name in listing.stdout.split())
        else:
            map_error = "Could not determine the default conversion slice"
    route = ("maps/prontera.rmap", "maps/prt_fild08.rmap", "maps/prt_in.rmap")
    db = ("db/mobs.rdb", "db/items.rdb")
    for name, files, packages in (
        ("content", maps + db,
         ("sdl2", "SDL2_mixer")),
        ("ui", ("maps/playtest.txt",) + route + db,
         ("sdl2", "SDL2_ttf", "SDL2_mixer")),
        ("shops", (route[0], route[2]) + db,
         ("sdl2", "SDL2_ttf")),
    ):
        reason = "Host mode selected"
        if mode == "content":
            reason = sdl(*packages) or (map_error if name == "content" else None)
            absent = [file for file in files if not (ROOT / "assets" / file).is_file()]
            if not reason and absent:
                shown = ", ".join(absent[:4])
                if len(absent) > 4:
                    shown += f", and {len(absent) - 4} more"
                reason = "Missing staged inputs: " + shown
        check(name, ["bash", "build.sh", name], "locally staged RO conversion",
              mode == "content", reason)

    cross = env.get("MIYOO_CROSS") or "/opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-"
    sdl_dir = Path(env.get("SDLC") or "/tmp/sdlc")
    sdk = all(shutil.which(cross + tool) for tool in ("gcc", "strip")) and all(
        (ROOT / sdl_dir / "install/lib" / f"lib{lib}.a").is_file()
        for lib in ("SDL2", "SDL2_ttf", "SDL2_mixer", "json-c")
    )
    env["RO_VERSION"] = repo["head"]
    check("arm", ["bash", "build.sh", "arm"], "ARM cross-build only",
          unavailable=host or (None if sdk else "Miyoo SDK unavailable"))
    return results


def exit_code(results):
    return int(any(row["status"] == "FAIL" or
                   (row["required"] and row["status"] != "PASS") for row in results))


def write_report(out, mode, repo, results):
    code = exit_code(results)
    report = dict(mode=mode, repository=repo, checks=results, exit_code=code)
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    lines = [
        "# RO Miyoo validation", "", f"Mode `{mode}` · exit {code}", "",
        f"- HEAD `{repo.get('head', 'unavailable')}`",
        f"- Local origin/main `{repo.get('baseline', 'unavailable')}`",
        f"- Branch `{repo.get('branch', 'unavailable')}` · dirty {repo.get('dirty', 'unknown')}", "",
        "| Check | Scope | Required | Result | Exit | Log or reason |",
        "| --- | --- | --- | --- | --- | --- |",
    ]
    for row in results:
        log = f"[log]({row['log']})" if row["log"] else ""
        detail = " · ".join(filter(None, [log, row["reason"], *row.get("reported_skips", [])]))
        rc = row["exit_code"] if row["exit_code"] is not None else "—"
        lines.append(f"| {row['name']} | {row['scope']} | {'yes' if row['required'] else 'no'}"
                     f" | {row['status']} | {rc} | {detail} |")
    (out / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("host", "content"), default="host",
                        help="content mode requires an owner-staged RO conversion")
    args = parser.parse_args()
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="dev-validate-", dir=build))
    print(f"Private report: {out}", flush=True)
    repo = {}
    with (build / ".dev-validate.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            repo = repository()
        except BlockingIOError:
            reason = "Another validator is using this checkout"
        except (OSError, ValueError, subprocess.CalledProcessError):
            reason = "Expected a Git checkout with a local origin/main reference"
        else:
            return write_report(out, args.mode, repo, validate(out, args.mode, repo, build_env()))
    blocked = dict(name="preflight", scope="repository", command=None, required=True,
                   status="BLOCKED", reason=reason, exit_code=None, log=None)
    return write_report(out, args.mode, repo, [blocked])


if __name__ == "__main__":
    raise SystemExit(main())
