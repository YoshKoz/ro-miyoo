#!/usr/bin/env python3
"""Fingerprint-cached, conservative local pre-push validation."""
from __future__ import annotations

from contextlib import contextmanager
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
import time

CACHE_SCHEMA = 1
FULL_JOBS = (
    ("host-tests", "test", "gcc"),
    ("host-tests", "test", "clang"),
    ("host-tests", "strict", ""),
    ("host-tests", "golden-frames", ""),
    ("lint", "lint", ""),
    ("standalone-host", "synthetic-integration", ""),
)
DOC_FILES = {"BOARD.md", "CHANGELOG.md", "CONTRIBUTING.md", "README.md"}
DOC_PREFIXES = ("docs/", "board/")
SETUP_STEPS = {
    "Install clang",
    "Install the host SDL packages and a font",
    "Install host-only dependencies",
}
SUPPORTED_ACTIONS = {
    "actions/checkout",
    "astral-sh/setup-uv",
    "actions/upload-artifact",
}
TOOL_VERSIONS = (
    ("python3", ("--version",)),
    ("git", ("--version",)),
    ("bash", ("--version",)),
    ("gcc", ("--version",)),
    ("clang", ("--version",)),
    ("shellcheck", ("--version",)),
    ("uv", ("--version",)),
    ("pkg-config", ("--version",)),
)


def select_jobs(changed_paths: list[str] | tuple[str, ...], *,
                base_known: bool = True, event_name: str = "push") -> tuple[tuple[str, str, str], ...]:
    """Narrow only a known documentation-only push; all uncertain inputs run everything."""
    if event_name == "pull_request" or not base_known or not changed_paths:
        return FULL_JOBS
    paths = [path.replace("\\", "/").lstrip("./") for path in changed_paths]
    if all(path in DOC_FILES or path.startswith(DOC_PREFIXES) for path in paths):
        return (("lint", "lint", ""),)
    return FULL_JOBS


def make_cache_key(*, commit: str, workflow_fingerprint: str, test_inputs_fingerprint: str,
                   toolchain_fingerprint: str, runner_fingerprint: str,
                   jobs: tuple[tuple[str, str, str], ...] | list[tuple[str, str, str]]) -> str:
    identity = {
        "schema": CACHE_SCHEMA,
        "commit": commit,
        "workflows": workflow_fingerprint,
        "test_inputs": test_inputs_fingerprint,
        "toolchain": toolchain_fingerprint,
        "runner": runner_fingerprint,
        "jobs": [list(job) for job in jobs],
    }
    return hashlib.sha256(
        json.dumps(identity, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()


def _git(source: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", "-C", str(source), *args],
        check=check,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )


def _tree_fingerprint(source: Path, sha: str) -> str:
    return _git(source, "rev-parse", "--verify", f"{sha}^{{tree}}").stdout.strip()


def _changed_paths(source: Path, sha: str) -> tuple[list[str], bool]:
    base = _git(source, "merge-base", sha, "refs/heads/main", check=False)
    if base.returncode:
        return [], False
    changed = _git(source, "diff", "--name-only", base.stdout.strip(), sha)
    return changed.stdout.splitlines(), True


def _all_workflow_files(source: Path, sha: str) -> list[tuple[str, str]]:
    listing = _git(source, "ls-tree", "-r", "--name-only", sha, "--", ".github/workflows")
    return [
        (path, _git(source, "show", f"{sha}:{path}").stdout)
        for path in sorted(listing.stdout.splitlines())
    ]


def _fingerprint_workflows(files: list[tuple[str, str]]) -> str:
    digest = hashlib.sha256()
    for path, content in files:
        digest.update(path.encode())
        digest.update(b"\0")
        digest.update(content.encode())
        digest.update(b"\0")
    return digest.hexdigest()


def _fingerprint_toolchain(env: dict[str, str]) -> str:
    versions: dict[str, str] = {"platform": platform.platform()}
    for command, args in TOOL_VERSIONS:
        executable = shutil.which(command, path=env.get("PATH"))
        if executable is None:
            versions[command] = "missing"
            continue
        result = subprocess.run(
            [executable, *args], env=env, text=True, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, check=False, timeout=15,
        )
        versions[command] = f"{executable}:{result.returncode}:{result.stdout.strip()[:500]}"

    python = shutil.which("python3", path=env.get("PATH"))
    if python is not None:
        result = subprocess.run(
            [python, "-c", "import yaml; print('PyYAML', yaml.__version__)"],
            env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            check=False, timeout=15,
        )
        versions["python-packages"] = f"{result.returncode}:{result.stdout.strip()[:500]}"

    pkg_config = shutil.which("pkg-config", path=env.get("PATH"))
    if pkg_config is not None:
        result = subprocess.run(
            [pkg_config, "--modversion", "sdl2", "SDL2_ttf", "SDL2_mixer"],
            env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            check=False, timeout=15,
        )
        versions["sdl-packages"] = f"{result.returncode}:{result.stdout.strip()[:500]}"

    uv = shutil.which("uv", path=env.get("PATH"))
    if uv is not None:
        result = subprocess.run(
            [
                uv, "run", "--quiet", "--no-project", "--with", "numpy", "--with", "pillow",
                "python", "-c",
                "import numpy, PIL; print('numpy', numpy.__version__); print('Pillow', PIL.__version__)",
            ],
            env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            check=False, timeout=120,
        )
        versions["uv-test-dependencies"] = f"{result.returncode}:{result.stdout.strip()[:500]}"

    for name in ("CC", "EXTRA_CFLAGS", "FONT"):
        value = env.get(name, "")
        versions[f"env:{name}"] = value
        if name == "FONT" and value and Path(value).is_file():
            versions["font-sha256"] = hashlib.sha256(Path(value).read_bytes()).hexdigest()
    if not env.get("FONT"):
        for font in (
            Path("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"),
            Path("/usr/share/fonts/liberation/LiberationSans-Regular.ttf"),
            Path("/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf"),
        ):
            if font.is_file():
                versions["default-font-sha256"] = hashlib.sha256(font.read_bytes()).hexdigest()
                break
    return hashlib.sha256(
        json.dumps(versions, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()


def _runner_fingerprint() -> str:
    explicit = os.environ.get("RO_CI_RUNNER_SHA256")
    if explicit:
        return explicit
    raise RuntimeError("The dispatcher did not provide the local CI runner fingerprint")


def _read_cache(path: Path, key: str) -> dict | None:
    try:
        result = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    if result.get("status") == "passed" and result.get("key") == key:
        return result
    return None


def _write_cache(path: Path, result: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w", encoding="utf-8", dir=path.parent, prefix=path.name + ".",
            suffix=".tmp", delete=False,
        ) as handle:
            temporary = Path(handle.name)
            json.dump(result, handle, sort_keys=True)
            handle.write("\n")
        os.replace(temporary, path)
    finally:
        if temporary is not None and temporary.exists():
            temporary.unlink()


@contextmanager
def _exclusive_lock(path: Path):
    import fcntl

    path.parent.mkdir(parents=True, exist_ok=True)
    handle = path.open("a")
    started = time.monotonic()
    fcntl.flock(handle.fileno(), fcntl.LOCK_EX)
    try:
        yield time.monotonic() - started
    finally:
        fcntl.flock(handle.fileno(), fcntl.LOCK_UN)
        handle.close()


def _workflow_job(workflow_files: list[tuple[str, str]], workflow: str, job: str) -> list[dict]:
    try:
        import yaml
    except ImportError as error:
        raise RuntimeError(f"Local CI requires PyYAML: {error}") from error
    path = f".github/workflows/{workflow}.yml"
    content = next((text for name, text in workflow_files if name == path), None)
    if content is None:
        raise ValueError(f"Workflow not found in tested commit: {path}")
    config = yaml.safe_load(content) or {}
    jobs = config.get("jobs") or {}
    if job not in jobs:
        raise ValueError(f"Job {workflow}/{job} not found in tested commit")
    return jobs[job].get("steps") or []


def _run_job(source: Path, sha: str, workflow_files: list[tuple[str, str]],
             workflow: str, job: str, compiler: str) -> bool:
    label = f"{workflow}/{job} {compiler}".strip()
    started = time.monotonic()
    print(f"RUN {label} {sha}", flush=True)
    with tempfile.TemporaryDirectory(prefix="ro-miyoo-ci-job-") as checkout:
        subprocess.run(["git", "clone", "-q", "--shared", "--no-checkout", str(source), checkout], check=True)
        subprocess.run(["git", "checkout", "-q", "--detach", sha], cwd=checkout, check=True)
        steps = _workflow_job(workflow_files, workflow, job)
        env = os.environ.copy()
        env["PATH"] = str(Path.home() / ".local/share/ro-miyoo-ci/bin") + ":" + env["PATH"]
        for step in steps:
            if step.get("name") in SETUP_STEPS:
                continue
            if "uses" in step:
                action = step["uses"].split("@")[0]
                if action in SUPPORTED_ACTIONS:
                    continue
                raise RuntimeError(f"{label}: unsupported workflow action {step['uses']}")
            variables = {}
            for name, value in step.get("env", {}).items():
                text = str(value).replace("${{ matrix.cc }}", compiler)
                text = text.replace("${{ github.event.repository.private }}", "unknown")
                if "${{" in text:
                    raise RuntimeError(f"{label}: unresolved workflow expression in env {name}: {value}")
                variables[name] = text
            step_label = step.get("name", "unnamed step")
            step_started = time.monotonic()
            print(f"  STEP {label}: {step_label}", flush=True)
            result = subprocess.run(
                ["bash", "-eo", "pipefail", "-c", step["run"]],
                cwd=checkout,
                env=env | variables,
                check=False,
            )
            if result.returncode:
                elapsed = time.monotonic() - started
                print(
                    f"FAILED STEP {label} / {step_label} "
                    f"(exit {result.returncode}, step {time.monotonic() - step_started:.2f}s; "
                    f"job {elapsed:.2f}s)",
                    file=sys.stderr,
                    flush=True,
                )
                return False
            print(
                f"  PASS STEP {label}: {step_label} "
                f"({time.monotonic() - step_started:.2f}s)",
                flush=True,
            )
    print(f"PASS {label} ({time.monotonic() - started:.2f}s)", flush=True)
    return True


def _run_revision(source: Path, sha: str, runner_fingerprint: str, *,
                  force_full: bool = False) -> bool:
    changed, base_known = _changed_paths(source, sha)
    jobs = FULL_JOBS if force_full else select_jobs(changed, base_known=base_known)
    if force_full:
        reason = "forced full validation"
    elif not base_known:
        reason = "no reliable main merge-base; using full validation"
    elif jobs == FULL_JOBS:
        reason = "relevant or unknown changes; using full validation"
    else:
        reason = "documentation-only changes; running lint"
    print(f"CI {sha}: {reason}", flush=True)

    tree = _tree_fingerprint(source, sha)
    workflow_files = _all_workflow_files(source, sha)
    workflow_fp = _fingerprint_workflows(workflow_files)
    inputs_fp = hashlib.sha256(
        json.dumps({"tree": tree, "changed": sorted(changed)}, sort_keys=True).encode()
    ).hexdigest()
    env = os.environ.copy()
    env["PATH"] = str(Path.home() / ".local/share/ro-miyoo-ci/bin") + ":" + env["PATH"]
    toolchain_fp = _fingerprint_toolchain(env)
    key = make_cache_key(
        commit=sha,
        workflow_fingerprint=workflow_fp,
        test_inputs_fingerprint=inputs_fp,
        toolchain_fingerprint=toolchain_fp,
        runner_fingerprint=runner_fingerprint,
        jobs=jobs,
    )
    cache_home = Path.home() / ".cache" / "ro-miyoo-ci"
    result_path = cache_home / "results" / f"{sha}-{key}.json"
    lock_path = cache_home / "locks" / f"{sha}-{key}.lock"
    with _exclusive_lock(lock_path) as waited:
        if waited > 0.05:
            print(f"WAIT {sha}: validation lock held for {waited:.2f}s", flush=True)
        cached = _read_cache(result_path, key)
        if cached is not None:
            print(
                f"CACHE HIT {sha}: {len(jobs)} job(s) passed in "
                f"{cached.get('elapsed_seconds', 0):.2f}s; no rerun",
                flush=True,
            )
            return True

        started = time.monotonic()
        print(f"CI {sha}: running {len(jobs)} job(s), cache key {key[:12]}", flush=True)
        failed = False
        for index, (workflow, job, compiler) in enumerate(jobs, 1):
            print(f"[{index}/{len(jobs)}] ", end="", flush=True)
            if not _run_job(source, sha, workflow_files, workflow, job, compiler):
                failed = True
        elapsed = time.monotonic() - started
        if failed:
            print(
                f"CI FAILED {sha} after {elapsed:.2f}s; failure was not cached",
                file=sys.stderr,
                flush=True,
            )
            return False
        _write_cache(result_path, {
            "status": "passed",
            "key": key,
            "sha": sha,
            "jobs": [list(job) for job in jobs],
            "elapsed_seconds": elapsed,
            "completed_at": datetime.now(timezone.utc).isoformat(),
        })
        print(f"CI PASSED {sha}: {len(jobs)} job(s) in {elapsed:.2f}s; result cached", flush=True)
        return True


def _unique(values: list[str]) -> list[str]:
    return list(dict.fromkeys(value for value in values if value))


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    force_full = "--full" in args
    args = [arg for arg in args if arg != "--full"]
    revisions = _unique(args)
    if not revisions:
        print("Local CI: no revisions to validate; nothing to do.", flush=True)
        return 0
    source = Path.cwd()
    runner_fingerprint = _runner_fingerprint()
    succeeded = True
    for sha in revisions:
        object_type = _git(source, "cat-file", "-t", sha, check=False)
        if object_type.returncode or object_type.stdout.strip() != "commit":
            print(f"Local CI: {sha!r} is not an available commit object", file=sys.stderr, flush=True)
            succeeded = False
            continue
        try:
            succeeded = _run_revision(
                source, sha, runner_fingerprint, force_full=force_full
            ) and succeeded
        except (OSError, subprocess.SubprocessError, KeyError, ValueError, RuntimeError) as error:
            print(f"Local CI FAILED {sha}: {error}", file=sys.stderr, flush=True)
            succeeded = False
    return 0 if succeeded else 1


if __name__ == "__main__":
    sys.exit(main())
