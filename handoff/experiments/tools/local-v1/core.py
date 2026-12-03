"""Pure, testable security and protocol functions for the RO-Miyoo local runner.

Python stdlib only. The model never chooses shell commands, git options or files.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path, PurePosixPath
from typing import Any


class GateError(Exception):
    """A blocked operation; always fail closed."""


def sha256(data: bytes | str) -> str:
    if isinstance(data, str):
        data = data.encode("utf-8")
    return hashlib.sha256(data).hexdigest()


def parse_patch_reply(raw: str, *, files: set[str], max_edits: int = 2) -> dict:
    try:
        data = json.loads(raw)
    except (ValueError, TypeError) as e:
        raise GateError("Model returned invalid JSON") from e
    if not isinstance(data, dict) or set(data) != {"status", "edits", "summary"}:
        raise GateError("Wrong top-level schema")
    if data["status"] not in {"EDIT", "BLOCKED"}:
        raise GateError("Wrong status")
    if not isinstance(data["summary"], str) or not data["summary"].strip() or len(data["summary"]) > 500:
        raise GateError("Missing/oversized summary")
    edits = data["edits"]
    if not isinstance(edits, list) or len(edits) > max_edits:
        raise GateError("Too many edits")
    if data["status"] == "BLOCKED":
        if edits:
            raise GateError("BLOCKED must not contain edits")
        return data
    if not edits:
        raise GateError("EDIT requires at least one edit")
    for edit in edits:
        if not isinstance(edit, dict) or set(edit) != {"path", "old", "new"}:
            raise GateError("Invalid edit fields")
        p = edit["path"]
        if not isinstance(p, str) or p not in files:
            raise GateError("Model attempted unauthorized file")
        pp = PurePosixPath(p)
        if pp.is_absolute() or ".." in pp.parts or any(v in ("", ".") for v in p.split("/")):
            raise GateError("Unsafe path")
        if not all(isinstance(edit[k], str) for k in ("old", "new")):
            raise GateError("Edit must contain strings")
        if not edit["old"] or edit["old"] == edit["new"]:
            raise GateError("Empty or no-op replacement")
        if len(edit["old"]) > 9000 or len(edit["new"]) > 12000:
            raise GateError("Edit too large; split task")
    return data


def calculate_edits(root: Path, patch: dict, *, allow: set[str]) -> dict[str, bytes]:
    """Compute all edited bytes before writing anything. Reject ambiguous hunks."""
    new_content: dict[str, bytes] = {}
    for edit in patch["edits"]:
        name = edit["path"]
        if name not in allow:
            raise GateError("File not allowed")
        target = root / name
        if target.is_symlink() or not target.is_file():
            raise GateError("Target missing or symlink")
        if not target.resolve().is_relative_to(root.resolve()):
            raise GateError("Target escapes worktree")
        original = new_content.get(name, target.read_bytes())
        old, new = edit["old"].encode(), edit["new"].encode()
        if original.count(old) != 1:
            raise GateError("SEARCH text must match exactly once")
        changed = original.replace(old, new, 1)
        if changed == original:
            raise GateError("No actual change")
        new_content[name] = changed
    return new_content


def apply_edits(root: Path, patch: dict, *, allow: set[str]) -> list[str]:
    # All edits are first calculated and validated. No edits to other paths.
    result = calculate_edits(root, patch, allow=allow)
    for name, content in result.items():
        (root / name).write_bytes(content)
    return sorted(result)


def validate_ollama_reply(reply: Any, *, limit: int, max_context: int, reserve: int = 512) -> str:
    if not isinstance(reply, dict):
        raise GateError("Ollama response must be an object")
    if reply.get("done") is not True or reply.get("done_reason") != "stop":
        raise GateError(f"Ollama did not complete normally: {reply.get('done_reason')}")
    message = reply.get("message")
    if not isinstance(message, dict) or not isinstance(message.get("content"), str) or not message["content"].strip():
        raise GateError("Ollama produced no usable content (possibly only thinking)")
    prompted, generated = reply.get("prompt_eval_count"), reply.get("eval_count")
    if type(prompted) is not int or type(generated) is not int:
        raise GateError("Ollama missing real token counts")
    if prompted < 0 or generated <= 0 or generated > limit or prompted + generated + reserve > max_context:
        raise GateError("Token usage exceeded configured safe budget")
    return message["content"]


def parse_review_reply(raw: str, expected_hash: str) -> dict:
    try:
        data = json.loads(raw)
    except (ValueError, TypeError) as e:
        raise GateError("Reviewer invalid JSON") from e
    if not isinstance(data, dict) or set(data) != {"decision", "diff_sha256", "reason"}:
        raise GateError("Reviewer incorrect fields")
    if data["decision"] not in {"APPROVE", "REJECT"} or data["diff_sha256"] != expected_hash:
        raise GateError("Reviewer verdict is not bound to exact diff")
    if not isinstance(data["reason"], str) or not data["reason"].strip():
        raise GateError("Missing reviewer reasoning")
    return data


PATCH_SCHEMA = {
    "type": "object", "additionalProperties": False,
    "properties": {
        "status": {"type": "string", "enum": ["EDIT", "BLOCKED"]},
        "edits": {"type": "array", "maxItems": 2,
                  "items": {"type": "object", "additionalProperties": False,
                            "properties": {"path": {"type": "string"}, "old": {"type": "string"},
                                           "new": {"type": "string"}},
                            "required": ["path", "old", "new"]}},
        "summary": {"type": "string"}},
    "required": ["status", "edits", "summary"]}

REVIEW_SCHEMA = {
    "type": "object", "additionalProperties": False,
    "properties": {"decision": {"type": "string", "enum": ["APPROVE", "REJECT"]},
                   "diff_sha256": {"type": "string"}, "reason": {"type": "string"}},
    "required": ["decision", "diff_sha256", "reason"]}
