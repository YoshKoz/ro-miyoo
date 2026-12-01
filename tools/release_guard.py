#!/usr/bin/env python3
"""Refuse a public-release ZIP that carries client data from someone's own data.grf.

    python3 tools/release_guard.py build/ROMiyoo-release.zip

The package target remains a technical guard; a public release is not currently planned and would
require an explicit owner decision. If authorized, it ships only the engine, synthetic playtest map,
free font and conversion tools. Everything converted from data.grf (maps, sprites, decor, UI, icons,
sounds, music) stays out of the public package, so App/ROMiyoo/assets/ is an allow-list. The Malgun
Gothic subset is refused too: it is Microsoft's, not ours to ship.

Exit 0 = clean, 1 = client data found (every offending entry is printed), 2 = unreadable ZIP.
"""
import sys
import zipfile
from pathlib import PurePosixPath

# Raw client formats, the engine formats tools/ro_convert.py and ro_db.py write from them, and the image
# and sound formats the client data arrives in. Refused anywhere in the ZIP.
BLOCKED_SUFFIXES = {'.grf', '.gpf', '.gat', '.gnd', '.rsw', '.rsm', '.spr', '.act', '.pal', '.str',
                    '.rmap', '.rgnd', '.rspr', '.rdec', '.rinfo', '.rnpc', '.rdb', '.bmp', '.tga', '.mp3', '.wav'}
# Everything under App/ROMiyoo/assets/ is client data unless it is on this list (build.sh package_release
# stages exactly these): the synthetic map from tools/gen_playtest_map.py and the Liberation Sans font.
ASSET_ROOT = PurePosixPath('App/ROMiyoo/assets')
ALLOWED_ASSETS = {'maps/playtest.txt', 'fonts/ro_font.ttf'}
# The name table of Malgun Gothic and of a tools/ro_font.py subset of it (UTF-16BE and ASCII records).
MALGUN_MARKERS = ('Malgun Gothic'.encode('utf-16-be'), b'Malgun Gothic')


def reason(name, read):
    """Why the ZIP entry `name` must not ship, or None. `read()` returns its bytes."""
    if name.endswith('/'):
        return None
    path = PurePosixPath(name)
    if path.is_absolute() or '..' in path.parts or '\\' in name:
        return 'unsafe path'
    if path.suffix.lower() in BLOCKED_SUFFIXES:
        return 'client format ' + path.suffix.lower()
    # The SD card is FAT: the engine finds Assets/ as easily as assets/, so compare case-blind.
    folded = PurePosixPath(name.lower())
    if not folded.is_relative_to(ASSET_ROOT.as_posix().lower()):
        return None
    rel = folded.relative_to(ASSET_ROOT.as_posix().lower()).as_posix()
    if rel not in ALLOWED_ASSETS:
        return f"not on the release asset allow-list ({', '.join(sorted(ALLOWED_ASSETS))})"
    if path.suffix.lower() in {'.ttf', '.otf'} and any(m in read() for m in MALGUN_MARKERS):
        return 'Malgun Gothic font (Microsoft licence, not redistributable)'
    return None


def check(zip_path):
    """Return [(entry, reason)] for every entry that must not ship."""
    bad = []
    with zipfile.ZipFile(zip_path) as archive:
        for info in archive.infolist():
            why = reason(info.filename, lambda i=info: archive.read(i))
            if why:
                bad.append((info.filename, why))
    return bad


def main(argv):
    if len(argv) != 2:
        print('usage: release_guard.py <release.zip>', file=sys.stderr)
        return 2
    try:
        bad = check(argv[1])
    except (OSError, zipfile.BadZipFile) as error:
        print(f'release-guard: cannot read {argv[1]}: {error}', file=sys.stderr)
        return 2
    for name, why in bad:
        print(f'release-guard: {name}: {why}', file=sys.stderr)
    if bad:
        print(f'release-guard: FAIL, {len(bad)} entries must not ship', file=sys.stderr)
        return 1
    print(f'release-guard: ok, no client data in {argv[1]}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
