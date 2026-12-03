#!/usr/bin/env python3
# Enforce software/tooling-only Git storage for client game data.
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path, PurePosixPath

DESCRIPTION = "No copyrighted client game data may be tracked in Git."
CLIENT_SUFFIXES = {
    ".grf", ".gpf", ".gat", ".gnd", ".rsw", ".rsm", ".spr", ".act",
    ".pal", ".str", ".rmap", ".rinfo", ".rdec", ".rgnd", ".rnpc",
    ".rdb", ".bmp", ".tga", ".png", ".jpg", ".jpeg", ".gif", ".webp",
    ".mp3", ".wav", ".ogg", ".flac", ".mid", ".midi", ".ttf", ".otf",
}
# Owner-approved captures are documentation illustrations, not asset packages.
# Keep this allowlist narrow; it does not permit images in release packages.
DOCUMENTATION_SCREENSHOTS = {
    "docs/media/izlude-host.png",
    "docs/media/prontera-host.png",
    "docs/media/prontera-shop-stall.png",
    "docs/media/prt_castle-host.png",
    "docs/media/prt_fild08-host.png",
    "docs/media/shop-buy-host.png",
}
ASSET_DIRECTORIES = {"asset-patches", "assets", "data"}


def _sensitive_reason(path: PurePosixPath) -> str | None:
    name = path.name.lower()
    parts = tuple(part.lower() for part in path.parts)
    if name == "save.dat" or name.startswith("save.dat."):
        return "personal save file"
    if name in {".env", "authorized_keys"} or name.endswith((".pem", ".key")):
        return "credential or secret file"
    if name.startswith(("id_rsa", "id_ed25519")):
        return "private key"
    if "device-private" in parts:
        return "private device evidence"
    if any(part in ASSET_DIRECTORIES for part in parts):
        return "source or derived game assets must stay outside Git"
    relative = path.as_posix().lower()
    if path.suffix.lower() in CLIENT_SUFFIXES and relative not in DOCUMENTATION_SCREENSHOTS:
        return "copyrighted client game data must stay outside Git"
    return None


def validate_tracked_paths(tracked_paths: list[str]) -> list[str]:
    errors: list[str] = []
    for relative in tracked_paths:
        path = PurePosixPath(relative)
        if path.is_absolute() or ".." in path.parts or "\\" in relative:
            errors.append(f"unsafe tracked path: {relative}")
            continue
        reason = _sensitive_reason(path)
        if reason:
            errors.append(f"{relative}: {reason}")
    return errors


def _tracked_files(root: Path) -> list[str]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached"],
        cwd=root,
        capture_output=True,
        check=False,
    )
    if result.returncode != 0:
        detail = result.stderr.decode("utf-8", errors="replace").strip()
        raise RuntimeError(f"git ls-files failed: {detail}")
    return [entry.decode("utf-8") for entry in result.stdout.split(b"\0") if entry]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=DESCRIPTION)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(argv)
    root = args.root.resolve()
    try:
        paths = _tracked_files(root)
    except (OSError, UnicodeError, RuntimeError) as error:
        print(f"asset-storage: cannot inspect repository: {error}", file=sys.stderr)
        return 2

    errors = validate_tracked_paths(paths)
    for error in errors:
        print(f"asset-storage: {error}", file=sys.stderr)
    if errors:
        print(f"asset-storage: FAIL ({len(errors)} finding(s))", file=sys.stderr)
        return 1
    print("asset-storage: PASS; tracked files satisfy the software/tooling-only boundary")
    return 0


if __name__ == "__main__":
    sys.exit(main())
