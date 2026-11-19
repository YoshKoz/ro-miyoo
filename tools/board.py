#!/usr/bin/env python3
"""Task board: one card per file, one generated board view.

Agents work independently here because a claim touches exactly one small file.
Never hand-edit `BOARD.md`; regenerate it with `board.py render`. When two
branches disagree about `BOARD.md`, regenerate instead of merging.

    python3 tools/board.py check                  # CI gate
    python3 tools/board.py next                   # what to start now
    python3 tools/board.py claim ENG-004 --owner codex
    python3 tools/board.py finish ENG-004 --evidence playtest-results/x/RESULTS.md
"""
from __future__ import annotations

import argparse
import datetime
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CARDS_DIR = ROOT / "board" / "cards"
BOARD_PATH = ROOT / "BOARD.md"

STATUSES = ("ready", "claimed", "review", "blocked", "backlog", "done")
GATES = ("automated", "physical", "none")
PRIORITIES = ("high", "normal", "low")
MILESTONES = ("M0", "M1", "M2", "M3", "M4", "M5", "M6", "none")
UNCLAIMED = "unclaimed"

# Reading order of the rendered board; the first four are working columns.
COLUMNS = (
    ("ready", "Ready - unclaimed"),
    ("claimed", "Claimed"),
    ("review", "In review"),
    ("blocked", "Blocked"),
    ("backlog", "Backlog"),
    ("done", "Done"),
)

FIELDS = (
    "id", "title", "milestone", "lane", "priority", "status", "owner",
    "gate", "claimed-at", "depends-on", "pr", "evidence", "blocked-by",
    "updated",
)
LIST_FIELDS = ("depends-on", "evidence")
REQUIRED = ("id", "title", "milestone", "lane", "priority", "status", "owner",
            "gate", "updated")
ID_RE = re.compile(r"^[A-Z]{2,4}-\d{3}$")
LANE_RE = re.compile(r"^[a-z][a-z0-9-]*$")
CHECKBOX_RE = re.compile(r"^-\s\[( |x|X)\]\s+\S", re.MULTILINE)
SECTIONS = ("## Goal", "## Acceptance criteria", "## Touch points")


class CardError(Exception):
    """A card cannot be parsed or written."""


# --- front matter -----------------------------------------------------------

def _scalar(text):
    text = text.strip()
    if len(text) >= 2 and text[0] == text[-1] and text[0] in "\"'":
        return text[1:-1]
    return text


def _value(text):
    text = text.strip()
    if text.startswith("[") and text.endswith("]"):
        inner = text[1:-1].strip()
        if not inner:
            return []
        return [_scalar(item) for item in inner.split(",") if item.strip()]
    return _scalar(text)


def parse_card(path):
    """Return (front matter dict, body text) for one card file."""
    text = path.read_text(encoding="utf-8")
    lines = text.splitlines()
    if not lines or lines[0].strip() != "---":
        raise CardError(f"{path.name}: must open with a '---' front matter line")
    try:
        end = next(i for i, line in enumerate(lines[1:], 1) if line.strip() == "---")
    except StopIteration:
        raise CardError(f"{path.name}: front matter is not closed") from None
    data = {}
    for line in lines[1:end]:
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        if ":" not in line:
            raise CardError(f"{path.name}: not 'key: value': {line!r}")
        key, _, raw = line.partition(":")
        key = key.strip()
        if key not in FIELDS:
            raise CardError(f"{path.name}: unknown field {key!r}")
        if key in data:
            raise CardError(f"{path.name}: duplicate field {key!r}")
        data[key] = _value(raw)
    for key in LIST_FIELDS:
        data.setdefault(key, [])
        if not isinstance(data[key], list):
            raise CardError(f"{path.name}: {key} must be a list")
    return data, "\n".join(lines[end + 1:]).strip() + "\n"


def format_card(data, body):
    """Serialise front matter in canonical order, then the body."""
    lines = ["---"]
    for key in FIELDS:
        if key not in data:
            continue
        value = data[key]
        if key in LIST_FIELDS:
            lines.append(f"{key}: [{', '.join(value)}]")
        else:
            lines.append(f"{key}: {value}")
    lines.append("---")
    return "\n".join(lines) + "\n\n" + body.lstrip("\n")


def load_cards(cards_dir=CARDS_DIR):
    """Return every card as a dict with its path and body attached."""
    cards = []
    seen = {}
    for path in sorted(Path(cards_dir).glob("*.md")):
        data, body = parse_card(path)
        data["_path"] = path
        data["_body"] = body
        data["_file"] = path.name
        cid = data.get("id", "")
        if cid in seen:
            raise CardError(f"{path.name}: duplicate id {cid} (also in {seen[cid]})")
        seen[cid] = path.name
        cards.append(data)
    return cards


# --- validation ------------------------------------------------------------

def acceptance_boxes(body):
    """Return (total, unchecked) acceptance-criteria checkboxes."""
    section = body.split("## Acceptance criteria", 1)
    if len(section) < 2:
        return 0, 0
    block = re.split(r"^## ", section[1], maxsplit=1, flags=re.MULTILINE)[0]
    boxes = CHECKBOX_RE.findall(block)
    return len(boxes), sum(1 for box in boxes if box == " ")


def _deps_complete(card, done_ids):
    return all(dep in done_ids for dep in card["depends-on"])


def validate(cards, root=ROOT, today=None):
    """Return (errors, warnings). Structural only: this never scores the work."""
    errors, warnings = [], []
    today = today or datetime.date.today()
    by_id = {card.get("id"): card for card in cards}
    for card in cards:
        name = card["_file"]
        cid = card.get("id", "")
        if not ID_RE.match(cid):
            errors.append(f"{name}: id must look like ENG-004, got {cid!r}")
        if not name.startswith(cid):
            errors.append(f"{name}: file name must start with the id {cid}")
        for key in REQUIRED:
            if not str(card.get(key, "")).strip():
                errors.append(f"{name}: {key} is required")
        if len(card.get("title", "")) > 100:
            errors.append(f"{name}: title must be one short line (max 100 chars)")
        if card.get("milestone") not in MILESTONES:
            errors.append(f"{name}: milestone must be one of {', '.join(MILESTONES)}")
        if not LANE_RE.match(card.get("lane", "")):
            errors.append(f"{name}: lane must be lowercase words with dashes")
        if card.get("priority") not in PRIORITIES:
            errors.append(f"{name}: priority must be one of {', '.join(PRIORITIES)}")
        if card.get("status") not in STATUSES:
            errors.append(f"{name}: status must be one of {', '.join(STATUSES)}")
        if card.get("gate") not in GATES:
            errors.append(f"{name}: gate must be one of {', '.join(GATES)}")
        for marker in SECTIONS:
            if marker not in card["_body"]:
                errors.append(f"{name}: missing section {marker!r}")
        total, unchecked = acceptance_boxes(card["_body"])
        if total == 0:
            errors.append(f"{name}: acceptance criteria needs at least one checkbox")
        if cid in card["depends-on"]:
            errors.append(f"{name}: depends on itself")
        for dep in card["depends-on"]:
            if dep not in by_id:
                errors.append(f"{name}: depends on unknown card {dep}")
        for item in card["evidence"]:
            target = (Path(root) / item).resolve()
            if Path(root).resolve() not in target.parents or not target.is_file():
                errors.append(f"{name}: evidence file missing: {item}")
            elif target.stat().st_size == 0:
                errors.append(f"{name}: evidence file is empty: {item}")
        status = card.get("status")
        if status == "claimed":
            if card.get("owner") in ("", UNCLAIMED):
                errors.append(f"{name}: a claimed card needs an owner")
            if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", card.get("claimed-at", "")):
                errors.append(f"{name}: a claimed card needs claimed-at: YYYY-MM-DD")
            else:
                age = (today - datetime.date.fromisoformat(card["claimed-at"])).days
                if age > 14:
                    warnings.append(f"{name}: claimed {age} days ago; release or continue it")
        if status == "blocked" and not card.get("blocked-by", "").strip():
            errors.append(f"{name}: a blocked card needs blocked-by: <what it waits on>")
        if status in ("ready", "claimed") and unchecked:
            warnings.append(f"{name}: {unchecked} acceptance box(es) still open")
        if status == "done":
            if unchecked:
                errors.append(f"{name}: marked done with {unchecked} unchecked acceptance box(es)")
            if not card["evidence"] and card.get("gate") != "none":
                errors.append(f"{name}: done needs at least one evidence path")
    done_ids = {card.get("id") for card in cards if card.get("status") == "done"}
    for card in cards:
        if card.get("status") in ("ready", "claimed") and not _deps_complete(card, done_ids):
            missing = [d for d in card["depends-on"] if d not in done_ids]
            errors.append(f"{card['_file']}: cannot start before {', '.join(missing)} is done")
    errors.extend(_cycle_errors(cards))
    return errors, warnings


def _cycle_errors(cards):
    state, found = {}, []

    def walk(cid, trail):
        if state.get(cid) == "done":
            return
        if state.get(cid) == "open":
            found.append(" -> ".join(trail + [cid]))
            return
        state[cid] = "open"
        card = next((c for c in cards if c.get("id") == cid), None)
        for dep in (card["depends-on"] if card else []):
            walk(dep, trail + [cid])
        state[cid] = "done"

    for card in cards:
        walk(card.get("id"), [])
    return [f"dependency cycle: {cycle}" for cycle in found]


# --- rendering -------------------------------------------------------------

def _cell(text):
    return str(text).replace("|", "\\|")


def _row(card):
    deps = ", ".join(card["depends-on"]) or "-"
    owner = card.get("owner") or UNCLAIMED
    extra = ""
    if card.get("status") == "blocked":
        extra = f" _(waits on: {card.get('blocked-by')})_"
    elif card.get("pr"):
        extra = f" _(#{card['pr']})_"
    return (f"| {card['id']} | {_cell(card['title'])}{extra} | {card['lane']} "
            f"| {card.get('milestone', 'none')} | {card.get('priority', 'normal')} "
            f"| {owner} | {deps} |")


def render(cards):
    """Return the canonical BOARD.md text for these cards."""
    ordered = []
    for status, _ in COLUMNS:
        same = [c for c in cards if c.get("status") == status]
        rank = {p: i for i, p in enumerate(PRIORITIES)}
        ordered.append((status, sorted(same, key=lambda c: (rank.get(c.get("priority"), 9), c["id"]))))
    counts = {status: len(group) for status, group in ordered}
    out = [
        "# Task board",
        "",
        "Generated from [`board/cards/`](board/cards) by `python3 tools/board.py render`.",
        "Do not edit this file by hand; edit one card, then regenerate.",
        "How to claim and finish work: [board/README.md](board/README.md).",
        "",
        "| Ready | Claimed | In review | Blocked | Backlog | Done |",
        "|---|---|---|---|---|---|",
        "| " + " | ".join(str(counts[s]) for s, _ in COLUMNS) + " |",
        "",
    ]
    for status, group in ordered:
        label = dict(COLUMNS)[status]
        out.append(f"## {label} ({len(group)})")
        out.append("")
        if not group:
            out.extend(["_Nothing here._", ""])
            continue
        out.extend([
            "| ID | Task | Lane | Milestone | Priority | Owner | Depends on |",
            "|---|---|---|---|---|---|---|",
        ])
        out.extend(_row(card) for card in group)
        out.append("")
    return "\n".join(out).rstrip() + "\n"


def write_board(cards, board_path=BOARD_PATH):
    board_path = Path(board_path)
    board_path.write_text(render(cards), encoding="utf-8")


def sync_errors(cards, board_path=BOARD_PATH, root=ROOT):
    """Report a stale BOARD.md. Regenerate, never merge, when it conflicts."""
    board_path = Path(board_path)
    if not board_path.is_file():
        return ["BOARD.md is missing; run `python3 tools/board.py render`"]
    if board_path.read_text(encoding="utf-8") != render(cards):
        return ["BOARD.md is out of date; run `python3 tools/board.py render`"]
    return []


# --- commands --------------------------------------------------------------

def _find(cards, card_id):
    for card in cards:
        if card.get("id") == card_id:
            return card
    raise CardError(f"unknown card id {card_id}")


def _save(card, root=ROOT):
    path = Path(card["_path"])
    path.write_text(format_card(card, card["_body"]), encoding="utf-8")
    write_board(load_cards(path.parent), Path(root) / "BOARD.md")


def cmd_check(args):
    cards = load_cards(args.cards_dir)
    errors, warnings = validate(cards, args.root)
    errors.extend(sync_errors(cards, Path(args.root) / "BOARD.md", args.root))
    for warning in warnings:
        print(f"WARN: {warning}")
    for error in errors:
        print(f"ERROR: {error}")
    if errors:
        return 1
    print(f"{len(cards)} cards valid; BOARD.md is current.")
    return 0


def cmd_render(args):
    cards = load_cards(args.cards_dir)
    write_board(cards, Path(args.root) / "BOARD.md")
    print(f"Wrote BOARD.md from {len(cards)} cards.")
    return 0


def cmd_list(args):
    cards = load_cards(args.cards_dir)
    rows = [
        card for card in cards
        if (args.status is None or card.get("status") == args.status)
        and (args.lane is None or card.get("lane") == args.lane)
        and (args.owner is None or card.get("owner") == args.owner)
    ]
    if args.json:
        keys = ("id", "title", "status", "owner", "lane", "milestone", "priority",
                "gate", "depends-on", "pr", "file")
        print(json.dumps([{k: card.get(k) for k in keys[:-1]} | {"file": card["_file"]}
                          for card in rows], indent=2))
        return 0
    for card in rows:
        print(f"{card['id']}  {card.get('status'):<8} {card.get('owner'):<12} "
              f"{card['title']}")
    return 0


def cmd_next(args):
    cards = load_cards(args.cards_dir)
    done_ids = {card["id"] for card in cards if card.get("status") == "done"}
    rank = {p: i for i, p in enumerate(PRIORITIES)}
    startable = [c for c in cards
                 if c.get("status") == "ready" and _deps_complete(c, done_ids)
                 and (args.lane is None or c.get("lane") == args.lane)]
    startable.sort(key=lambda c: (rank.get(c.get("priority"), 9), c["id"]))
    if not startable:
        print("No unclaimed card is startable right now; check Backlog or Blocked.")
        return 0
    card = startable[0]
    print(f"{card['id']}  {card['title']}")
    print(f"gate: {card['gate']}  lane: {card['lane']}  milestone: {card['milestone']}")
    print(f"card: board/cards/{card['_file']}")
    return 0


def cmd_claim(args):
    cards = load_cards(args.cards_dir)
    card = _find(cards, args.id)
    if card.get("status") not in ("ready", "backlog"):
        if not args.force:
            raise CardError(f"{args.id} is {card.get('status')}, not ready; use --force to override")
    done_ids = {c["id"] for c in cards if c.get("status") == "done"}
    missing = [d for d in card["depends-on"] if d not in done_ids]
    if missing and not args.force:
        raise CardError(f"{args.id} waits on {', '.join(missing)}; use --force to override")
    if card.get("owner") not in (None, "", UNCLAIMED) \
            and card.get("owner") != args.owner and not args.force:
        raise CardError(f"{args.id} is held by {card['owner']}; use --force to take it over")
    card.update({"status": "claimed", "owner": args.owner,
                 "claimed-at": datetime.date.today().isoformat(),
                 "updated": datetime.date.today().isoformat()})
    _save(card, args.root)
    print(f"Claimed {args.id} for {args.owner}. Regenerated BOARD.md.")
    return 0


def cmd_release(args):
    cards = load_cards(args.cards_dir)
    card = _find(cards, args.id)
    if args.owner and card.get("owner") != args.owner:
        raise CardError(f"{args.id} is held by {card.get('owner')}, not {args.owner}")
    card.update({"status": "ready", "owner": UNCLAIMED, "claimed-at": "",
                 "updated": datetime.date.today().isoformat()})
    _save(card, args.root)
    print(f"Released {args.id} back to Ready.")
    return 0


def cmd_finish(args):
    cards = load_cards(args.cards_dir)
    card = _find(cards, args.id)
    if card.get("status") == "done":
        raise CardError(f"{args.id} is already done; finish cannot reopen it")
    if card.get("owner") not in (None, "", UNCLAIMED) and args.owner \
            and card.get("owner") != args.owner:
        raise CardError(f"{args.id} is held by {card.get('owner')}, not {args.owner}")
    _total, unchecked = acceptance_boxes(card["_body"])
    if unchecked:
        raise CardError(f"{args.id} still has {unchecked} unchecked acceptance box(es); "
                        "tick them or leave the card in review")
    evidence = list(card["evidence"])
    for item in args.evidence or []:
        if not (Path(args.root) / item).is_file():
            raise CardError(f"evidence path does not exist: {item}")
        if item not in evidence:
            evidence.append(item)
    if not evidence and card.get("gate") != "none":
        raise CardError(f"{args.id} needs --evidence for a {card.get('gate')} gate")
    card.update({"status": "review", "evidence": evidence,
                 "updated": datetime.date.today().isoformat()})
    _save(card, args.root)
    print(f"{args.id} is in review. Regenerated BOARD.md; open a PR with the evidence.")
    return 0


def build_parser():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=str(ROOT), help="repository root")
    parser.add_argument("--cards-dir", default=str(CARDS_DIR), help="card directory")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("check", help="validate every card and the generated board")
    sub.add_parser("render", help="rewrite BOARD.md")
    for name, help_text in (("list", "list cards"), ("next", "show what to start")):
        sub.add_parser(name, help=help_text).add_argument("--lane")
    sub.choices["list"].add_argument("--status")
    sub.choices["list"].add_argument("--owner")
    sub.choices["list"].add_argument("--json", action="store_true")
    claim = sub.add_parser("claim", help="take a card")
    claim.add_argument("id")
    claim.add_argument("--owner", required=True)
    claim.add_argument("--force", action="store_true")
    release = sub.add_parser("release", help="put a card back to Ready")
    release.add_argument("id")
    release.add_argument("--owner")
    finish = sub.add_parser("finish", help="submit a card for review")
    finish.add_argument("id")
    finish.add_argument("--owner")
    finish.add_argument("--evidence", action="append", default=[])
    return parser


COMMANDS = {
    "check": cmd_check, "render": cmd_render, "list": cmd_list,
    "next": cmd_next, "claim": cmd_claim, "release": cmd_release,
    "finish": cmd_finish,
}


def main(argv=None):
    args = build_parser().parse_args(argv)
    try:
        return COMMANDS[args.command](args)
    except CardError as exc:
        print(f"ERROR: {exc}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
