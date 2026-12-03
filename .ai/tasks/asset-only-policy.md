# Asset-only project policy

- **Issue:** [#237](https://github.com/YoshKoz/ro-miyoo/issues/237)
- **Ownership:** pi
- **Branch:** `agent/pi/assets-only-policy`
- **Status:** in progress
- **Source commit:** `e0a8ab50c0a31b7ccafad8789e45d252b16a20da`
- **Required asset set:** not applicable; no local assets are modified
- **Claim expiry:** 2026-12-03 18:00 Europe/Amsterdam

## Goal

Establish that RO-Miyoo distributes software and tooling only. Users independently provide their own legally obtained game assets. Copyrighted game data is never included in the repository or public releases.

## Scope

- Align `AGENTS.md`, `docs/asset-workflow.md`, `README.md`, `ROADMAP.md`, local-input/build docs and the PR template.
- Remove the private Git exception for copyrighted asset patches.
- Update the asset-storage and release guards plus regression tests to enforce the repository and release boundaries.
- Keep the existing public-release decision separate; do not make a release decision.

## Acceptance criteria

- Policy and user-facing documentation state the same asset boundary.
- User-supplied originals and derived game assets remain local/outside Git; no copyrighted asset patch is accepted under `asset-patches/` or elsewhere.
- Existing release guard remains in force and consistent with the policy.
- Documentation-policy, asset-storage and release-guard checks pass, or unavailable checks are explicitly reported.

## Decision recorded

The owner explicitly treats the six existing `docs/media/` gameplay screenshots
as documentation illustrations, not game-data packages. Keep them; do not
include them in the game release ZIP.

## Verification

- `python3 -m py_compile` on changed Python files
- `python3 tools/test_asset_storage.py`
- `python3 tools/test_doc_policy.py`
- `python3 tools/test_release_guard.py`
- `python3 tools/check_asset_storage.py`
- `python3 tools/check_doc_policy.py`
- `bash -n tools/release.sh tools/ro_assets.sh`
- `git diff --check`

## Results

- PASS: ruff, pyright, Python compile checks, asset-storage,
  documentation-policy and release-guard tests, both policy checkers, shell
  syntax checks and git diff --check.
- BLOCKED: bash build.sh test; GCC lacks standard C headers (stdint.h, stdio.h,
  limits.h). CC=clang reaches linking but cannot find m.lib under the installed
  Windows/MSVC target.
- NOT RUN: ShellCheck is not installed; bash -n passed for the changed shell
  scripts.

## Non-goals / safety

- Do not modify, move, regenerate, inspect for content, or delete local game assets.
- Do not modify `data.grf` or change the independent decision about public-release timing.
- Preserve unrelated work and keep changes scoped to policy, documentation, enforcement and tests.
