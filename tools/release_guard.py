#!/usr/bin/env python3
"""Refuse a public-release ZIP that carries copyrighted client game data.

    python3 tools/release_guard.py build/ROMiyoo-release.zip

The package target remains a technical guard; a public release is not currently planned and would
require an explicit owner decision. If authorized, it ships only the engine, synthetic playtest map,
free font and conversion tools. Everything converted from client data stays out of the public package.
The Malgun Gothic subset is refused too: it is Microsoft's, not ours to ship.

Exit 0 = clean, 1 = client data found (every offending entry is printed), 2 = unreadable ZIP.
"""
import sys
import zipfile
from pathlib import PurePosixPath

# Refuse client source, derived engine formats and common image/audio formats anywhere in the ZIP.
BLOCKED_SUFFIXES = {
    ".grf", ".gpf", ".gat", ".gnd", ".rsw", ".rsm", ".spr", ".act", ".pal", ".str",
    ".rmap", ".rgnd", ".rspr", ".rdec", ".rinfo", ".rnpc", ".rdb",
    ".bmp", ".tga", ".png", ".jpg", ".jpeg", ".gif", ".webp",
    ".mp3", ".wav", ".ogg", ".flac", ".mid", ".midi", ".ttf", ".otf",
}
ASSET_ROOT = PurePosixPath("App/ROMiyoo/assets")
ALLOWED_ASSETS = {"maps/playtest.txt", "fonts/ro_font.ttf"}
ALLOWED_SOFTWARE_RESOURCES = {
    "app/romiyoo/assets/fonts/ro_font.ttf",
    "app/romiyoo/icon.png",
}
MALGUN_MARKERS = ("Malgun Gothic".encode("utf-16-be"), b"Malgun Gothic")


def reason(name, read):
    """Explain why ZIP entry name must not ship; read returns its bytes."""
    if name.endswith("/"):
        return None
    path = PurePosixPath(name)
    if path.is_absolute() or ".." in path.parts or "\\" in name:
        return "unsafe path"
    normalized = path.as_posix().lower()
    suffix = path.suffix.lower()
    if suffix in BLOCKED_SUFFIXES and normalized not in ALLOWED_SOFTWARE_RESOURCES:
        return "client format " + suffix
    if not PurePosixPath(normalized).is_relative_to(ASSET_ROOT.as_posix().lower()):
        return None
    rel = PurePosixPath(normalized).relative_to(ASSET_ROOT.as_posix().lower()).as_posix()
    if rel not in ALLOWED_ASSETS:
        return f"not on the release asset allow-list ({', '.join(sorted(ALLOWED_ASSETS))})"
    if suffix in {".ttf", ".otf"} and any(marker in read() for marker in MALGUN_MARKERS):
        return "Malgun Gothic font (Microsoft licence, not redistributable)"
    return None


def check(zip_path):
    """Return every ZIP entry that must not ship, with its reason."""
    bad = []
    with zipfile.ZipFile(zip_path) as archive:
        for info in archive.infolist():
            why = reason(info.filename, lambda i=info: archive.read(i))
            if why:
                bad.append((info.filename, why))
    return bad


def main(argv):
    if len(argv) != 2:
        print("usage: release_guard.py <release.zip>", file=sys.stderr)
        return 2
    try:
        bad = check(argv[1])
    except (OSError, zipfile.BadZipFile) as error:
        print(f"release-guard: cannot read {argv[1]}: {error}", file=sys.stderr)
        return 2
    for name, why in bad:
        print(f"release-guard: {name}: {why}", file=sys.stderr)
    if bad:
        print(f"release-guard: FAIL, {len(bad)} entries must not ship", file=sys.stderr)
        return 1
    print(f"release-guard: ok, no client data in {argv[1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
