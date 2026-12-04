#!/usr/bin/env python3
"""Positive and negative tests for active-document policy checks."""
from __future__ import annotations

import unittest

import check_doc_policy as policy


class DocumentPolicyTests(unittest.TestCase):
    def test_private_asset_storage_exceptions_are_detected(self) -> None:
        examples = (
            "Approved asset patches may be tracked in private Git.",
            "Small, approved files may be tracked only under asset-patches/.",
        )
        for text in examples:
            with self.subTest(text=text):
                findings = policy.check_text(text)
                self.assertTrue(any("private asset storage exception" in item for item in findings))

    def test_software_only_asset_policy_is_consistent(self) -> None:
        text = "Copyrighted game data is never included in the repository or public releases."
        self.assertEqual(policy.check_text(text), [])

    def test_pr_only_rule_is_detected(self) -> None:
        self.assertIn(
            "PR-only integration rule",
            policy.check_text("Main takes changes through a pull request only.")[0],
        )

    def test_fixed_model_assignment_is_detected(self) -> None:
        self.assertIn(
            "fixed current model assignment",
            policy.check_text("Always use Qwen3.5 9B.")[0],
        )

    def test_release_goal_is_detected(self) -> None:
        self.assertIn(
            "public release presented as a goal",
            policy.check_text("The current goal is the first GitHub release.")[0],
        )

    def test_unverified_full_map_claim_is_detected(self) -> None:
        self.assertIn(
            "unverified full map coverage claim",
            policy.check_text("All 526 maps are verified and playable.")[0],
        )
        self.assertEqual(
            policy.check_text("All 39 job classes are included; 25 of 526 maps are playable."),
            [],
        )

    def test_current_policy_exceptions_pass(self) -> None:
        text = """Never include copyrighted game data in Git; local assets stay outside the repository.
A pull request is not mandatory for every task.
A public release is not currently planned.
All 526 maps remain unverified."""
        self.assertEqual(policy.check_text(text), [])

    def test_historical_documents_are_exempt(self) -> None:
        for path in (
            "CHANGELOG.md",
            "docs/W234_30MIN_AUDIT.md",
            "playtest-results/old/RESULTS.md",
        ):
            with self.subTest(path=path):
                self.assertTrue(policy.is_historical(path))

    def test_active_documents_are_checked(self) -> None:
        self.assertFalse(policy.is_historical("docs/asset-workflow.md"))
        self.assertFalse(policy.is_historical("docs/development-harness.md"))


if __name__ == "__main__":
    unittest.main()
