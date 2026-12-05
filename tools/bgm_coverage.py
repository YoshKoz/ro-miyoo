#!/usr/bin/env python3
"""Audit the local client's map music against the pre-renewal single-player catalogue."""

import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
import sys

from ro_regions import MULTI_MAP_RE

# The client table uses # delimiters and may have a trailing '+' (observed in
# the original table). Accept both slash spellings used for BGM paths.
TABLE_ROW = re.compile(
    r"([a-z0-9_@-]+)\.rsw\s*#\s*bgm[/\\]+([^/#\\]+\.mp3)\s*#\+?\s*(?://.*)?",
    re.IGNORECASE | re.ASCII,
)


def catalogue_maps(data):
    catalogue = json.loads(data)
    if not isinstance(catalogue, dict) or not isinstance(catalogue.get("maps"), dict):
        raise ValueError("catalogue must contain a maps object")
    maps = []
    for name, row in catalogue["maps"].items():
        if not isinstance(row, dict) or row.get("status") not in {"content", "listed"}:
            raise ValueError(f"{name}: invalid catalogue map record")
        if row["status"] == "content" and not MULTI_MAP_RE.search(name):
            maps.append(name)
    if not maps:
        raise ValueError("catalogue has no single-player content maps")
    return sorted(maps)


def client_table(path, data):
    text = data.decode("utf-8-sig" if data.startswith(b"\xef\xbb\xbf") else "cp949")
    tracks = defaultdict(set)
    for number, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        row = TABLE_ROW.fullmatch(line)
        if row is None:
            raise ValueError(f"{path}:{number}: invalid map-to-MP3 row")
        map_name, track = row.groups()
        tracks[map_name.casefold()].add(track.strip().casefold())
    if not tracks:
        raise ValueError(f"{path}: empty client mapping")
    return tracks


def local_tracks(directory):
    files = defaultdict(list)
    for path in sorted(directory.iterdir()):
        if path.suffix.casefold() == ".mp3" and path.is_file():
            files[path.name.casefold()].append(path.name)
    if not files:
        raise ValueError(f"{directory}: no local MP3 files")
    return files


def audit(catalogue, table, bgm):
    catalogue_bytes = catalogue.read_bytes()
    table_bytes = table.read_bytes()
    maps = catalogue_maps(catalogue_bytes)
    mapping = client_table(table, table_bytes)
    local = local_tracks(bgm)
    by_map = {name: sorted(mapping.get(name.casefold(), ())) for name in maps}
    by_track = defaultdict(list)
    for name, tracks in by_map.items():
        for track in tracks:
            by_track[track].append(name)
    missing = sorted(by_track.keys() - local.keys())
    collisions = {track: local[track] for track in sorted(local) if len(local[track]) > 1}
    unmapped = [name for name, tracks in by_map.items() if not tracks]
    ambiguous = [name for name, tracks in by_map.items()
                 if len(tracks) > 1 or any(track in collisions for track in tracks)]
    covered = sum(len(tracks) == 1 and len(local.get(tracks[0], ())) == 1
                  for tracks in by_map.values())
    return {
        "sources": {
            "catalogue": {"path": str(catalogue.resolve()), "sha256": hashlib.sha256(catalogue_bytes).hexdigest()},
            "mp3nametable": {"path": str(table.resolve()), "sha256": hashlib.sha256(table_bytes).hexdigest()},
            "bgm_dir": str(bgm.resolve()),
        },
        "counts": {"maps": len(maps), "covered_maps": covered, "unique_tracks": len(by_track),
                   "local_mp3s": sum(map(len, local.values())), "maps_without_mapping": len(unmapped),
                   "missing_tracks": len(missing), "ambiguous_maps": len(ambiguous)},
        "by_map": by_map,
        "by_track": {track: {"maps": by_track[track], "local_files": local.get(track, [])}
                     for track in sorted(by_track)},
        "maps_without_mapping": unmapped,
        "maps_with_ambiguous_mapping": ambiguous,
        "missing_tracks": missing,
        "ambiguous_local_tracks": collisions,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", required=True, type=Path, help="path to catalog/world.json")
    parser.add_argument("--mp3table", required=True, type=Path, help="original client mp3nametable.txt")
    parser.add_argument("--bgm-dir", required=True, type=Path, help="local client BGM directory")
    args = parser.parse_args()
    try:
        report = audit(args.catalog, args.mp3table, args.bgm_dir)
    except (OSError, ValueError) as error:
        print(f"BGM audit: {error}", file=sys.stderr)
        return 2
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
