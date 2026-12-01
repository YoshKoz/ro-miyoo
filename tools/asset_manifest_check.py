#!/usr/bin/env python3
"""Verify an accepted asset lock against a local converted asset directory."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path, PurePosixPath
from typing import Any

SHA256_RE = re.compile(r"^[0-9a-f]{64}$")
GIT_SHA_RE = re.compile(r"^[0-9a-f]{40}$")
MAP_RE = re.compile(r"^[a-z0-9_]+$")


def _is_text(value: Any) -> bool:
    return isinstance(value, str) and bool(value.strip())


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _safe_asset_path(root: Path, relative: Any) -> tuple[str | None, Path | None]:
    if not isinstance(relative, str) or not relative or "\\" in relative:
        return "output path must be a non-empty POSIX relative path", None
    path = PurePosixPath(relative)
    if path.is_absolute() or any(part in ("", ".", "..") for part in path.parts):
        return f"unsafe output path: {relative}", None
    candidate = root.joinpath(*path.parts)
    if candidate.is_symlink():
        return f"symlink output is not allowed: {relative}", None
    try:
        resolved = candidate.resolve(strict=True)
        resolved_root = root.resolve(strict=True)
    except OSError:
        return f"missing output file: {relative}", None
    if not resolved.is_relative_to(resolved_root) or not resolved.is_file():
        return f"output is not a regular file inside the asset root: {relative}", None
    return None, resolved


def verify_manifest(document: Any, asset_root: Path) -> tuple[str, list[str]]:
    if not isinstance(document, dict) or document.get("schemaVersion") != 1:
        return "FAIL", ["manifest must be a JSON object with schemaVersion 1"]
    status = document.get("status")
    if status == "BLOCKED":
        reasons = document.get("blockingReasons")
        if not isinstance(reasons, list) or not reasons:
            reasons = ["asset set is not accepted"]
        return "BLOCKED", [str(reason) for reason in reasons]
    if status != "ACCEPTED":
        return "FAIL", ["manifest status must be ACCEPTED or BLOCKED"]

    asset = document.get("assetSet")
    if not isinstance(asset, dict):
        return "FAIL", ["assetSet must be an object"]
    errors: list[str] = []
    for key in ("id", "revision", "converterVersion"):
        if not _is_text(asset.get(key)):
            errors.append(f"assetSet.{key} is required")
    for key in ("matchingGitCommit", "rathenaCommit"):
        if not isinstance(asset.get(key), str) or not GIT_SHA_RE.fullmatch(asset[key]):
            errors.append(f"assetSet.{key} must be a full 40-character commit")
    if not isinstance(asset.get("grfSha256"), str) or not SHA256_RE.fullmatch(asset["grfSha256"]):
        errors.append("assetSet.grfSha256 must be a 64-character SHA-256")
    if asset.get("rathenaWorkingTreeClean") is not True:
        errors.append("assetSet.rathenaWorkingTreeClean must be true")

    extractor = asset.get("extractor")
    if not isinstance(extractor, dict) or not _is_text(extractor.get("version")):
        errors.append("assetSet.extractor.version is required")
    if not isinstance(extractor, dict) or not isinstance(extractor.get("sha256"), str) \
            or not SHA256_RE.fullmatch(extractor["sha256"]):
        errors.append("assetSet.extractor.sha256 must be a 64-character SHA-256")

    for key in ("missingAssets", "optionalAssets", "deviatingAssets", "acceptedAiCorrections"):
        if not isinstance(asset.get(key), list):
            errors.append(f"assetSet.{key} must be an array")
    if isinstance(asset.get("missingAssets"), list) and asset["missingAssets"]:
        errors.append("accepted asset set cannot have missing assets")
    if isinstance(asset.get("deviatingAssets"), list) and asset["deviatingAssets"]:
        errors.append("accepted asset set cannot have unresolved deviations")

    verification = asset.get("verification")
    if not isinstance(verification, dict) or verification.get("status") != "PASS":
        errors.append("assetSet.verification.status must be PASS")
    if not isinstance(verification, dict) or not _is_text(verification.get("identity")):
        errors.append("assetSet.verification.identity is required")

    required_formats = asset.get("requiredMapFormats")
    maps = asset.get("maps")
    outputs = asset.get("outputChecksums")
    if not isinstance(required_formats, list) or not required_formats \
            or any(not isinstance(value, str) or not value.startswith(".") for value in required_formats):
        errors.append("assetSet.requiredMapFormats must list required extensions")
        required_formats = []
    if not isinstance(maps, list) or not maps:
        errors.append("assetSet.maps must contain the accepted map set")
        maps = []
    if not isinstance(outputs, list) or not outputs:
        errors.append("assetSet.outputChecksums must contain accepted output hashes")
        outputs = []
    if errors:
        return "FAIL", errors

    root = asset_root
    if not root.is_dir():
        return "FAIL", [f"asset root is not a directory: {root}"]
    output_paths: set[str] = set()
    output_records: dict[str, str] = {}
    for index, record in enumerate(outputs):
        if not isinstance(record, dict):
            errors.append(f"outputChecksums[{index}] must be an object")
            continue
        relative = record.get("path")
        expected = record.get("sha256")
        if not isinstance(expected, str) or not SHA256_RE.fullmatch(expected):
            errors.append(f"outputChecksums[{index}].sha256 must be a 64-character SHA-256")
            continue
        path_error, path = _safe_asset_path(root, relative)
        if path_error:
            errors.append(path_error)
            continue
        assert isinstance(relative, str) and path is not None
        if relative in output_paths:
            errors.append(f"duplicate output path: {relative}")
            continue
        output_paths.add(relative)
        output_records[relative] = expected
        actual = _sha256(path)
        if actual != expected:
            errors.append(f"SHA-256 mismatch: {relative}")

    seen_maps: set[str] = set()
    for index, map_record in enumerate(maps):
        if not isinstance(map_record, dict):
            errors.append(f"maps[{index}] must be an object")
            continue
        name = map_record.get("name")
        formats = map_record.get("requiredFormats", required_formats)
        if not isinstance(name, str) or not MAP_RE.fullmatch(name):
            errors.append(f"maps[{index}].name is invalid")
            continue
        if name in seen_maps:
            errors.append(f"duplicate map entry: {name}")
            continue
        seen_maps.add(name)
        if not isinstance(formats, list) or not formats:
            errors.append(f"maps[{index}].requiredFormats must be a non-empty array")
            continue
        for extension in formats:
            if not isinstance(extension, str) or not extension.startswith("."):
                errors.append(f"invalid required format for map {name}")
                continue
            expected_name = name + extension
            if not any(PurePosixPath(path).name == expected_name for path in output_paths):
                errors.append(f"required map output missing from lock: {expected_name}")

    actual_paths: set[str] = set()
    for path in root.rglob("*"):
        if path.is_symlink():
            errors.append(f"symlink found in asset root: {path.relative_to(root)}")
        elif path.is_file():
            actual_paths.add(path.relative_to(root).as_posix())
    for relative in sorted(actual_paths - output_paths):
        errors.append(f"unregistered asset file: {relative}")
    for relative in sorted(output_paths - actual_paths):
        errors.append(f"locked output is missing: {relative}")

    return ("FAIL", errors) if errors else ("PASS", [])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=Path("config/assets.lock.json"))
    parser.add_argument("--asset-root", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        document = json.loads(args.manifest.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        print(f"asset-lock: cannot read manifest: {error}", file=sys.stderr)
        return 1

    status, messages = verify_manifest(document, args.asset_root)
    for message in messages:
        stream = sys.stderr if status != "PASS" else sys.stdout
        print(f"asset-lock: {message}", file=stream)
    if status == "BLOCKED":
        print("asset-lock: BLOCKED; no asset set is accepted", file=sys.stderr)
        return 2
    if status == "FAIL":
        print(f"asset-lock: FAIL ({len(messages)} finding(s))", file=sys.stderr)
        return 1
    print("asset-lock: PASS; every required output matches the accepted lock")
    return 0


if __name__ == "__main__":
    sys.exit(main())
