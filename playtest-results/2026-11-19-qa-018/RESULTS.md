# QA-018 / WP-B01a — host-only regression evidence

Base main: d48bb6969f89b4825537411124081ddfebc84938. Explicit next-package instruction/reservation: issue #87. Board had no Ready task, so this narrowly scoped analysis/test card was created; no arbitrary gameplay task was selected.

Production ro_mob_scan.py, ro_db.py and ro_assets.sh are byte-unchanged. ro_db already selects monster IDs dynamically from map spawns. This work does not claim to complete scanner/pipeline integration, full reconversion, fallback behaviour or physical acceptance. The old WP-B01 description and its ro_jobs integration-guide reference need a separate specification update, not a blind duplicate implementation.

## Executed

- Scanner tests: original two preserved, five additional synthetic-fixture tests; 7/7 PASS.
- Same tests under python -O: 7/7 PASS.
- Standard host suite under GCC -Werror and Clang -Werror: PASS, exit 0; collected checks overlap, not additive unique assertions.
- Board check: PASS, 18 valid cards (open checkboxes at the initial claimed checkpoint were expected; final card reviewed separately).
- Mutation checks on separate throwaway module copies: missing default map, filtering bypass and lost cross-file totals all cause assertion failures. Mutation verification PASS; production code was not modified to create these mutations.

All fixtures use stdlib and synthetic text, no client assets, rAthena checkout, network, paid AI API or downloads. Sandbox source read-only, runtime tmp/build separate. A local Qwen proposal timed out after 180 seconds and no model output was applied. Codex completed the bounded test-only fixtures; model claims do not count as evidence.

## Remaining scope

Full WP-B01 integration remains not completed by this slice. Device tests and asset reconversion NOT RUN, irrelevant to these pure parser tests. Owner review/merge still required for this PR; a card in review is not done.

## Board-state correction

The current board.py finish command sets status=done, despite process documentation describing review before merge. It validated the acceptance/evidence fields, but the new owned card was explicitly set back to review and BOARD.md regenerated. No change to board.py was made. This observed tool/document mismatch is a separate follow-up, not an excuse to claim this unmerged task done.
