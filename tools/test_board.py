"""Run: python3 -m unittest discover -s tools -p test_board.py"""
import contextlib
import datetime
import io
import tempfile
import unittest
from pathlib import Path

import board

CARD = """---
id: {id}
title: {title}
milestone: M3
lane: engine
priority: normal
status: {status}
owner: {owner}
gate: automated
{extra}depends-on: {deps}
evidence: {evidence}
updated: 2026-11-14
---

## Goal

Something checkable.

## Acceptance criteria

{boxes}

## Touch points

- `engine/`
"""

BOXES = "- [x] result one\n- [x] evidence recorded"


def card_text(cid="ENG-001", title="A card", status="ready", owner="unclaimed",
              deps="[]", evidence="[]", extra="", boxes=BOXES):
    return CARD.format(id=cid, title=title, status=status, owner=owner,
                       deps=deps, evidence=evidence, extra=extra, boxes=boxes)


class BoardTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.cards = self.root / "cards"
        self.cards.mkdir()
        (self.root / "evidence.txt").write_text("host: test passed\n", encoding="utf-8")

    def write(self, text, name=None):
        cid = text.split("id: ")[1].splitlines()[0]
        path = self.cards / (name or f"{cid}-card.md")
        path.write_text(text, encoding="utf-8")
        return path

    def check(self):
        cards = board.load_cards(self.cards)
        return board.validate(cards, self.root)

    def main(self, *argv):
        return board.main(["--root", str(self.root), "--cards-dir", str(self.cards), *argv])

    # --- parsing ---

    def test_parse_and_format_round_trip(self):
        path = self.write(card_text(deps="[ENG-002]", evidence="[evidence.txt]"))
        data, body = board.parse_card(path)
        self.assertEqual(data["depends-on"], ["ENG-002"])
        self.assertEqual(data["evidence"], ["evidence.txt"])
        self.assertEqual(board.parse_card(path)[0]["status"], "ready")
        rewritten = self.root / "rewritten.md"
        rewritten.write_text(board.format_card(data, body), encoding="utf-8")
        self.assertEqual(board.parse_card(rewritten), (data, body))

    def test_unknown_field_rejected(self):
        path = self.write(card_text(extra="colour: blue\n"))
        with self.assertRaises(board.CardError):
            board.parse_card(path)

    def test_duplicate_id_rejected(self):
        self.write(card_text(cid="ENG-001"), name="a.md")
        self.write(card_text(cid="ENG-001"), name="b.md")
        with self.assertRaises(board.CardError):
            board.load_cards(self.cards)

    # --- validation ---

    def test_valid_board(self):
        self.write(card_text())
        self.assertEqual(self.check(), ([], []))

    def test_acceptance_criteria_required(self):
        self.write(card_text(boxes="No boxes here."))
        errors, _ = self.check()
        self.assertTrue(any("acceptance criteria" in e for e in errors))

    def test_ready_card_with_unfinished_dependency(self):
        self.write(card_text(cid="ENG-001", status="backlog"))
        self.write(card_text(cid="ENG-002", deps="[ENG-001]"), name="ENG-002-card.md")
        errors, _ = self.check()
        self.assertTrue(any("cannot start before ENG-001" in e for e in errors))

    def test_dependency_cycle(self):
        self.write(card_text(cid="ENG-001", deps="[ENG-002]"))
        self.write(card_text(cid="ENG-002", deps="[ENG-001]"), name="ENG-002-card.md")
        errors, _ = self.check()
        self.assertTrue(any("dependency cycle" in e for e in errors))

    def test_unknown_dependency(self):
        self.write(card_text(deps="[ENG-999]"))
        errors, _ = self.check()
        self.assertTrue(any("unknown card ENG-999" in e for e in errors))

    def test_claim_needs_owner_and_date(self):
        self.write(card_text(status="claimed"))
        errors, _ = self.check()
        self.assertTrue(any("needs an owner" in e for e in errors))
        self.assertTrue(any("claimed-at" in e for e in errors))

    def test_blocked_needs_reason(self):
        self.write(card_text(status="blocked", owner="YoshKoz"))
        errors, _ = self.check()
        self.assertTrue(any("blocked-by" in e for e in errors))

    def test_done_needs_ticked_boxes_and_evidence(self):
        self.write(card_text(status="done", evidence="[evidence.txt]",
                             boxes="- [x] one\n- [ ] two"))
        errors, _ = self.check()
        self.assertTrue(any("unchecked acceptance" in e for e in errors))
        self.write(card_text(status="done"), name="ENG-001-card.md")
        errors, _ = self.check()
        self.assertTrue(any("evidence path" in e for e in errors))

    def test_missing_evidence_file(self):
        self.write(card_text(status="done", evidence="[gone.txt]"))
        errors, _ = self.check()
        self.assertTrue(any("evidence file missing" in e for e in errors))

    def test_stale_claim_warns(self):
        path = self.write(card_text(status="claimed", owner="codex",
                                    extra="claimed-at: 2026-01-01\n"))
        cards = board.load_cards(self.cards)
        _, warnings = board.validate(cards, self.root, today=datetime.date(2026, 2, 1))
        self.assertTrue(any("release or continue" in w for w in warnings))
        self.assertTrue(path.exists())

    # --- rendering ---

    def test_render_is_stable_and_counts_columns(self):
        self.write(card_text(cid="ENG-001"))
        self.write(card_text(cid="ENG-002", status="backlog"), name="ENG-002-card.md")
        cards = board.load_cards(self.cards)
        self.assertEqual(board.render(cards), board.render(list(reversed(cards))))
        text = board.render(cards)
        self.assertIn("## Ready - unclaimed (1)", text)
        self.assertIn("## Backlog (1)", text)
        self.assertIn("| 1 | 0 | 0 | 0 | 1 | 0 |", text)

    def test_stale_board_is_reported(self):
        self.write(card_text())
        cards = board.load_cards(self.cards)
        path = self.root / "BOARD.md"
        self.assertTrue(board.sync_errors(cards, path)[0].startswith("BOARD.md is missing"))
        board.write_board(cards, path)
        self.assertEqual(board.sync_errors(cards, path), [])
        path.write_text("hand edited\n", encoding="utf-8")
        self.assertNotEqual(board.sync_errors(cards, path), [])

    # --- commands ---

    def test_claim_release_and_finish(self):
        self.write(card_text())
        self.assertEqual(self.main("claim", "ENG-001", "--owner", "codex"), 0)
        data = board.parse_card(next(self.cards.glob("*.md")))[0]
        self.assertEqual((data["status"], data["owner"]), ("claimed", "codex"))
        self.assertTrue((self.root / "BOARD.md").is_file())
        self.assertEqual(self.main("list", "--status", "claimed", "--json"), 0)
        self.assertEqual(self.main("release", "ENG-001"), 0)
        self.assertEqual(self.main("finish", "ENG-001", "--evidence", "evidence.txt"), 0)
        data = board.parse_card(next(self.cards.glob("*.md")))[0]
        self.assertEqual(data["status"], "review")
        self.assertEqual(data["evidence"], ["evidence.txt"])

    def test_finish_preserves_already_done_card(self):
        path = self.write(card_text(status="done", evidence="[evidence.txt]"))
        before = path.read_bytes()
        self.assertEqual(self.main("finish", "ENG-001", "--evidence", "evidence.txt"), 1)
        self.assertEqual(path.read_bytes(), before)

    def test_claim_refuses_blocked_or_held_card(self):
        self.write(card_text(status="blocked", owner="YoshKoz",
                             extra="blocked-by: the device\n"))
        self.assertEqual(self.main("claim", "ENG-001", "--owner", "codex"), 1)
        self.assertEqual(self.main("claim", "ENG-001", "--owner", "codex", "--force"), 0)

    def test_finish_refuses_unticked_box(self):
        self.write(card_text(boxes="- [x] one\n- [ ] two"))
        self.assertEqual(self.main("finish", "ENG-001", "--evidence", "evidence.txt"), 1)

    def test_next_picks_high_priority_startable_card(self):
        self.write(card_text(cid="ENG-001", status="backlog"))
        self.write(card_text(cid="ENG-002"), name="ENG-002-card.md")
        self.write(card_text(cid="ENG-003"), name="ENG-003-card.md")
        path = self.cards / "ENG-003-card.md"
        path.write_text(path.read_text(encoding="utf-8").replace(
            "priority: normal", "priority: high"), encoding="utf-8")
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(self.main("next"), 0)
        self.assertTrue(out.getvalue().startswith("ENG-003"))
        self.assertEqual(self.main("render"), 0)
        self.assertEqual(self.main("check"), 0)


if __name__ == "__main__":
    unittest.main()
