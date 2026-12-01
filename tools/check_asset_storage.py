#!/usr/bin/env python3
"""Enforce private asset storage, size, secret and lock rules for Git files."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path, PurePosixPath
from typing import Any

MAX_ASSET_FILE_BYTES = 10 * 1024 * 1024
MAX_TRACKED_ASSET_BYTES = 50 * 1024 * 1024
CLIENT_SUFFIXES = {
    ".gat", ".gnd", ".rsw", ".rsm", ".spr", ".act", ".rmap", ".rinfo",
    ".rdec", ".rgnd", ".rnpc", ".rdb", ".bmp", ".tga", ".mp3", ".wav",
}
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")
GIT_SHA_RE = re.compile(r"^[0-9a-f]{40}$")
MAP_RE = re.compile(r"^[a-z0-9_]+$")
def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _sensitive_reason(path: PurePosixPath) -> str | None:
    name = path.name.lower()
    if name == "data.grf" or name.endswith(".grf"):
        return "data.grf and other GRF archives must stay outside Git"
    if name == "save.dat" or name.startswith("save.dat."):
        return "personal save file"
    if name in {".env", "authorized_keys"} or name.endswith((".pem", ".key")):
        return "credential or secret file"
    if name.startswith("id_rsa") or name.startswith("id_ed25519"):
        return "private key"
    if any(part.lower() == "device-private" for part in path.parts):
        return "private device evidence"
    return None


def _correction_checksums(lock: Any) -> dict[str, str]:
    if not isinstance(lock, dict):
        return {}
    asset = lock.get("assetSet")
    if not isinstance(asset, dict):
        return {}
    entries = asset.get("acceptedAiCorrections")
    if not isinstance(entries, list):
        return {}
    result: dict[str, str] = {}
    for entry in entries:
        if isinstance(entry, dict) and isinstance(entry.get("path"), str) \
                and isinstance(entry.get("sha256"), str):
            result[entry["path"]] = entry["sha256"]
    return result


def _accepted_lock_errors(lock: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(lock, dict) or lock.get("status") != "ACCEPTED":
        return ["tracked asset patches require an ACCEPTED config/assets.lock.json"]
    asset = lock.get("assetSet")
    if not isinstance(asset, dict):
        return ["accepted asset lock must contain assetSet metadata"]

    for key in ("id", "revision", "converterVersion"):
        if not isinstance(asset.get(key), str) or not asset[key].strip():
            errors.append(f"accepted asset lock requires assetSet.{key}")
    for key in ("matchingGitCommit", "rathenaCommit"):
        if not isinstance(asset.get(key), str) or not GIT_SHA_RE.fullmatch(asset[key]):
            errors.append(f"assetSet.{key} must be a full 40-character commit")
    if not isinstance(asset.get("grfSha256"), str) or not SHA256_RE.fullmatch(asset["grfSha256"]):
        errors.append("assetSet.grfSha256 must be a 64-character SHA-256")
    if asset.get("rathenaWorkingTreeClean") is not True:
        errors.append("assetSet.rathenaWorkingTreeClean must be true")

    extractor = asset.get("extractor")
    if not isinstance(extractor, dict) or not isinstance(extractor.get("version"), str) \
            or not extractor["version"].strip():
        errors.append("assetSet.extractor.version is required")
    if not isinstance(extractor, dict) or not isinstance(extractor.get("sha256"), str) \
            or not SHA256_RE.fullmatch(extractor["sha256"]):
        errors.append("assetSet.extractor.sha256 must be a 64-character SHA-256")

    for key in ("missingAssets", "optionalAssets", "deviatingAssets", "acceptedAiCorrections"):
        if not isinstance(asset.get(key), list):
            errors.append(f"assetSet.{key} must be an array")
    for key in ("missingAssets", "deviatingAssets"):
        if isinstance(asset.get(key), list) and asset[key]:
            errors.append(f"accepted asset set cannot have {key}")

    verification = asset.get("verification")
    if not isinstance(verification, dict) or verification.get("status") != "PASS" \
            or not isinstance(verification.get("identity"), str) \
            or not verification["identity"].strip():
        errors.append("assetSet.verification must have PASS status and an identity")

    formats = asset.get("requiredMapFormats")
    maps = asset.get("maps")
    outputs = asset.get("outputChecksums")
    if not isinstance(formats, list) or not formats or any(
        not isinstance(value, str) or not value.startswith(".") for value in formats
    ):
        errors.append("assetSet.requiredMapFormats must list required extensions")
    if not isinstance(maps, list) or not maps:
        errors.append("assetSet.maps must contain the accepted map set")
    if not isinstance(outputs, list) or not outputs:
        errors.append("assetSet.outputChecksums must contain accepted output hashes")
    output_paths: set[str] = set()
    if isinstance(outputs, list):
        for record in outputs:
            if not isinstance(record, dict):
                errors.append("assetSet.outputChecksums contains a non-object entry")
                continue
            relative = record.get("path")
            output_path = PurePosixPath(relative) if isinstance(relative, str) else PurePosixPath()
            if not isinstance(relative, str) or not relative or "\\" in relative \
                    or output_path.is_absolute() or ".." in output_path.parts:
                errors.append("assetSet.outputChecksums contains an unsafe path")
                continue
            if relative in output_paths:
                errors.append(f"duplicate output checksum path: {relative}")
            output_paths.add(relative)
            digest = record.get("sha256")
            if not isinstance(digest, str) or not SHA256_RE.fullmatch(digest):
                errors.append(f"assetSet.outputChecksums has an invalid SHA-256: {relative}")

    if isinstance(maps, list):
        seen_maps: set[str] = set()
        for record in maps:
            if not isinstance(record, dict) or not isinstance(record.get("name"), str) \
                    or not MAP_RE.fullmatch(record["name"]):
                errors.append("assetSet.maps contains an invalid map entry")
                continue
            name = record["name"]
            if name in seen_maps:
                errors.append(f"duplicate map in assetSet.maps: {name}")
            seen_maps.add(name)
            map_formats = record.get("requiredFormats", formats)
            if not isinstance(map_formats, list) or not map_formats:
                errors.append(f"assetSet.maps[{name}].requiredFormats must be non-empty")
                continue
            for extension in map_formats:
                if not isinstance(extension, str) or not extension.startswith("."):
                    errors.append(f"assetSet.maps[{name}] has an invalid required format")
                elif not any(PurePosixPath(path).name == name + extension for path in output_paths):
                    errors.append(f"assetSet.outputChecksums is missing {name + extension}")

    corrections = asset.get("acceptedAiCorrections")
    if isinstance(corrections, list):
        seen: set[str] = set()
        for record in corrections:
            if not isinstance(record, dict):
                errors.append("acceptedAiCorrections contains a non-object entry")
                continue
            relative = record.get("path")
            digest = record.get("sha256")
            path = PurePosixPath(relative) if isinstance(relative, str) else PurePosixPath()
            if not isinstance(relative, str) or not relative.startswith("asset-patches/") \
                    or "\\" in relative or ".." in path.parts or path.is_absolute():
                errors.append("acceptedAiCorrections paths must be safe asset-patches/ paths")
                continue
            if relative in seen:
                errors.append(f"duplicate acceptedAiCorrections path: {relative}")
            seen.add(relative)
            if not isinstance(digest, str) or not SHA256_RE.fullmatch(digest):
                errors.append(f"acceptedAiCorrections SHA-256 is invalid: {relative}")
    return errors


def validate_asset_files(
    root: Path,
    tracked_paths: list[str],
    repository_visibility: str,
    lock: Any,
    lfs_paths: set[str] | None = None,
) -> list[str]:
    errors: list[str] = []
    visibility = repository_visibility.strip().lower()
    if visibility == "true":
        visibility = "private"
    elif visibility == "false":
        visibility = "public"
    lfs_paths = lfs_paths or set()
    corrections = _correction_checksums(lock)
    asset_paths: list[tuple[str, Path]] = []

    for relative in tracked_paths:
        path = PurePosixPath(relative)
        if path.is_absolute() or ".." in path.parts or "\\" in relative:
            errors.append(f"unsafe tracked path: {relative}")
            continue
        reason = _sensitive_reason(path)
        if reason:
            errors.append(f"{relative}: {reason}")
            continue
        lowered = relative.lower()
        if lowered.startswith(("data/", "assets/")):
            errors.append(f"{relative}: generated/source asset storage is not a Git location")
            continue
        in_patch_dir = lowered.startswith("asset-patches/")
        if path.suffix.lower() in CLIENT_SUFFIXES and not in_patch_dir:
            errors.append(f"{relative}: client-format file must be reviewed under asset-patches/")
            continue
        if not in_patch_dir:
            continue
        if relative in lfs_paths:
            errors.append(f"{relative}: Git LFS filters are not allowed")
        full = root.joinpath(*path.parts)
        if full.is_symlink() or not full.is_file():
            errors.append(f"{relative}: asset patch must be a regular file")
            continue
        size = full.stat().st_size
        if size > MAX_ASSET_FILE_BYTES:
            errors.append(
                f"{relative}: {size} bytes exceeds {MAX_ASSET_FILE_BYTES}-byte per-file limit"
            )
        asset_paths.append((relative, full))

    total = sum(path.stat().st_size for _, path in asset_paths)
    if total > MAX_TRACKED_ASSET_BYTES:
        errors.append(
            f"asset-patches total {total} bytes exceeds {MAX_TRACKED_ASSET_BYTES}-byte limit"
        )
    if asset_paths and visibility != "private":
        errors.append("asset-patches require a verified private repository")

    if asset_paths:
        errors.extend(_accepted_lock_errors(lock))
        for relative, full in asset_paths:
            try:
                with full.open("rb") as stream:
                    prefix = stream.read(80)
            except OSError as error:
                errors.append(f"{relative}: cannot read file: {error}")
                continue
            if prefix.startswith(b"version https://git-lfs.github.com/spec/v1"):
                errors.append(f"{relative}: Git LFS pointer found; paid LFS is not permitted")
            expected = corrections.get(relative)
            if expected is None:
                errors.append(f"{relative}: checksum is missing from acceptedAiCorrections")
            elif expected != _sha256(full):
                errors.append(f"{relative}: checksum differs from acceptedAiCorrections")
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


def _lfs_filter_paths(root: Path, paths: list[str]) -> set[str]:
    result: set[str] = set()
    for relative in paths:
        if not relative.lower().startswith("asset-patches/"):
            continue
        attr = subprocess.run(
            ["git", "check-attr", "filter", "--", relative],
            cwd=root,
            capture_output=True,
            text=True,
            check=False,
        )
        if attr.returncode != 0:
            raise RuntimeError(f"git check-attr failed for {relative}: {attr.stderr.strip()}")
        if attr.stdout.rstrip().endswith(": filter: lfs"):
            result.add(relative)
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--repository-visibility",
        default="unknown",
        choices=("private", "public", "unknown", "true", "false"),
        help="verified GitHub repository visibility; asset files require private",
    )
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--manifest", type=Path, default=Path("config/assets.lock.json"))
    args = parser.parse_args(argv)
    root = args.root.resolve()
    manifest_path = args.manifest
    if not manifest_path.is_absolute():
        manifest_path = root / manifest_path
    try:
        lock = json.loads(manifest_path.read_text(encoding="utf-8"))
        paths = _tracked_files(root)
        lfs_paths = _lfs_filter_paths(root, paths)
    except (OSError, UnicodeError, json.JSONDecodeError, RuntimeError) as error:
        print(f"asset-storage: cannot inspect repository: {error}", file=sys.stderr)
        return 2

    errors = validate_asset_files(root, paths, args.repository_visibility, lock, lfs_paths)
    for error in errors:
        print(f"asset-storage: {error}", file=sys.stderr)
    if errors:
        print(f"asset-storage: FAIL ({len(errors)} finding(s))", file=sys.stderr)
        return 1
    print("asset-storage: PASS; tracked files satisfy storage policy")
    return 0


if __name__ == "__main__":
    sys.exit(main())
