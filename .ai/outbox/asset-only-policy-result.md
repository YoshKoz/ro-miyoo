# Asset-only project policy — handoff

- **Agent:** pi
- **Issue:** [#237](https://github.com/YoshKoz/ro-miyoo/issues/237)
- **Branch:** `agent/pi/assets-only-policy`
- **Implementation commit:** `c607e3b335d97b2e520e8b0a79f0ec3c66514d7c`
- **Source commit:** `e0a8ab50c0a31b7ccafad8789e45d252b16a20da`
- **Claim commit:** `39cbdb02d29eb256b81ac5f7964559f62aea9aeb`
- **Asset set before/after:** N/A — policy/docs task; no local asset set modified.

## Done

- Established the software/tooling-only and bring-your-own-legally-obtained-assets policy across the top-level policy, README, roadmap, build/architecture docs, local asset workflow, and PR template.
- Removed private Git tracking allowance for copyrighted asset patches. Updated .gitignore and storage validation to reject asset directories and known client formats; retained only six owner-approved documentation screenshot paths.
- Extended the public-release guard for common client image/audio formats while preserving the explicit software font/app-icon and synthetic playtest-map allowlist.
- Updated documentation-policy checks/tests so the former private asset-patch exception is rejected.
- Recorded the owner's screenshot decision: existing captures remain documentation illustrations and are not in the game release ZIP.

## Files changed

- .github/pull_request_template.md
- .github/workflows/lint.yml
- .gitignore
- AGENTS.md
- ARCHITECTURE.md
- BUILD.md
- README.md
- ROADMAP.md
- docs/asset-workflow.md
- docs/local-client-inputs.md
- engine/ui.c
- tools/check_asset_storage.py
- tools/check_doc_policy.py
- tools/release.sh
- tools/release_guard.py
- tools/ro_assets.sh
- tools/test_asset_storage.py
- tools/test_doc_policy.py
- tools/test_release_guard.py
- .ai/tasks/asset-only-policy.md
- .ai/status/pi.json (cleared at handoff)

## Checks

- PASS — ruff check on changed Python checker/test files.
- PASS — pyright on changed Python checker/test files: 0 errors, warnings or information.
- PASS — python3 -m py_compile on changed Python checker/test files.
- PASS — python3 tools/test_asset_storage.py (7 tests).
- PASS — python3 tools/test_doc_policy.py (9 tests).
- PASS — python3 tools/test_release_guard.py (8 tests).
- PASS — python3 tools/check_asset_storage.py.
- PASS — python3 tools/check_doc_policy.py.
- PASS — bash -n tools/release.sh tools/ro_assets.sh.
- PASS — git diff --check.
- BLOCKED — bash build.sh test and CC=gcc bash build.sh test: installed GCC cannot find standard C headers (stdint.h, stdio.h, limits.h).
- BLOCKED — CC=clang bash build.sh test: this host Clang targets Windows/MSVC and its linker cannot find m.lib.
- NOT RUN — ShellCheck unavailable (command not installed).

## Remaining / integration safety

- Yoshi's AI: review and integrate to main; this branch has not been merged or pushed.
- Public-release timing remains undecided. No game assets or local data were modified, moved, or regenerated.
- The storage checker rejects known client formats and asset directories; it cannot determine copyright or identify every disguised payload. This limit is documented.
- Git history was not rewritten. Existing documentation screenshots remain under the owner's explicit documentation-illustration exception.

**Next:** review.
