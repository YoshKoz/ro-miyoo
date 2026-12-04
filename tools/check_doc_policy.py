#!/usr/bin/env python3
"""Find current documentation that contradicts the shared project policy."""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

HISTORICAL_PATHS = {
    "CHANGELOG.md",
    "docs/W234_30MIN_AUDIT.md",
    "docs/g14-inkling-real-code-benchmark-20261130.md",
}

RULES: tuple[tuple[str, re.Pattern[str]], ...] = (
    (
        "private asset storage exception",
        re.compile(
            r"\b(?:assets?|asset\s+patches?|patches?)\s+(?:may|can|are allowed to)\s+"
            r"(?:be\s+)?(?:tracked|stored|committed)\b"
            r"|\b(?:small|approved|authorized)\s+files\s+(?:may|can)\s+be\s+"
            r"(?:tracked|stored|committed)\b"
            r"|\bsmall,?\s+approved\s+files\s+(?:may|can)\s+be\s+"
            r"(?:tracked|stored|committed)\b",
            re.IGNORECASE,
        ),
    ),
    (
        "PR-only integration rule",
        re.compile(
            r"\bmain\s+(?:takes|requires)\s+changes?\s+through\s+(?:a\s+)?pull request only"
            r"|\b(?:PR|pull request)s?\s+(?:are\s+)?(?:mandatory|required)\s+for\s+every task",
            re.IGNORECASE,
        ),
    ),
    (
        "fixed current model assignment",
        re.compile(
            r"\b(?:always use|must use|use)\s+(?:Qwen|Gemma|Inkling|Swift)"
            r"[\w.:-]*|\bQwen[\w.:-]*\s+(?:builds|codes)\b.{0,80}\bGemma[\w.:-]*\s+(?:reviews|reviewer)\b",
            re.IGNORECASE,
        ),
    ),
    (
        "public release presented as a goal",
        re.compile(
            r"\b(?:goal|plan|planned|next step|current objective)\b.{0,80}"
            r"\b(?:public|GitHub)\s+release\b|\b(?:public|GitHub)\s+release\b.{0,80}"
            r"\b(?:goal|plan|planned|next step|current objective)\b",
            re.IGNORECASE,
        ),
    ),
    (
        "unverified full map coverage claim",
        re.compile(
            r"\b(?:all\s+526\b.{0,30}\b(?:maps?|coverage)\b"
            r"|526\s+maps?\b.{0,30}\ball\b"
            r"|full\b.{0,30}\b526\b.{0,30}\b(?:maps?|coverage)\b)"
            r".{0,80}\b(?:verified|playable|complete|passed|pass|done)\b",
            re.IGNORECASE,
        ),
    ),
)
NEGATIVE_CONTEXT = re.compile(
    r"\b(?:not planned|not currently planned|no public release|blocked|unverified|"
    r"not verified|not accepted|not complete|not playable|remains open)\b",
    re.IGNORECASE,
)


def is_historical(relative: str) -> bool:
    if relative in HISTORICAL_PATHS:
        return True
    return relative.startswith("playtest-results/")


def check_text(text: str) -> list[str]:
    findings: list[str] = []
    for number, line in enumerate(text.splitlines(), start=1):
        if NEGATIVE_CONTEXT.search(line):
            continue
        for label, pattern in RULES:
            if pattern.search(line):
                findings.append(f"line {number}: {label}")
    return findings


def markdown_files(root: Path) -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=root,
        capture_output=True,
        check=False,
    )
    if result.returncode != 0:
        detail = result.stderr.decode("utf-8", errors="replace").strip()
        raise RuntimeError(f"git ls-files failed: {detail}")
    paths = []
    for entry in result.stdout.split(b"\0"):
        if not entry:
            continue
        relative = entry.decode("utf-8")
        if not relative.lower().endswith(".md") or is_historical(relative):
            continue
        path = root.joinpath(*relative.split("/"))
        if path.is_file():
            paths.append(path)
    return paths


def check_repository(root: Path) -> list[str]:
    findings: list[str] = []
    for path in markdown_files(root):
        relative = path.relative_to(root).as_posix()
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeError) as error:
            findings.append(f"{relative}: cannot read: {error}")
            continue
        findings.extend(f"{relative}: {item}" for item in check_text(text))
    return findings


def main() -> int:
    root = Path(__file__).resolve().parents[1]
    try:
        findings = check_repository(root)
    except RuntimeError as error:
        print(f"doc-policy: {error}", file=sys.stderr)
        return 2
    for finding in findings:
        print(f"doc-policy: {finding}", file=sys.stderr)
    if findings:
        print(f"doc-policy: FAIL ({len(findings)} contradiction(s))", file=sys.stderr)
        return 1
    print("doc-policy: PASS; active Markdown has no known policy contradictions")
    return 0


if __name__ == "__main__":
    sys.exit(main())
