# Private asset workflow implementation report

**Date:** 2026-12-01
**Branch:** `agent/shared-asset-workflow`
**Base:** `791d5bf871729307b5fffb17f1355f1b440dfe89`
**Implementation commit:** `b632ff71a74f074138e2d92f3c529e9caffa6e61`
**Integration:** local commit only; not pushed or merged.

## Outcome

Collaboration, private asset handling, environment identity, recovery and
documentation policies are updated. Machine-readable asset inventory,
manifest verification, tracked-asset storage enforcement and active-document
policy checks are added. **No candidate asset set was accepted or changed.**

The source inventory remains **BLOCKED**: three local candidate sets differ,
the converter identity is unknown, the rAthena checkout is dirty, and G14
inventory plus two-machine verification are outstanding.

## Asset evidence and decisions

- The GitHub repository was verified as private.
- The local `data.grf` SHA-256 is
  `04e7ed042187e35f28d3d8d1d583899e0f59ec738020590130736f6617edcfbc`; its
  adjacent sidecar matched. Hashing was read-only.
- `extract-grf.mjs` SHA-256 is
  `380d7f002e9fca0ca3f2a95c1a1e967edffb38ca8362bd7428ea9b008a153926`; no
  tagged version was identified.
- rAthena HEAD is `1ca3e7700939ea40120cb51a777f8681ba5e84ae`, but its working tree
  has local changes and is not accepted as a clean source.
- Observed candidates: 14-map RDE3 (`active-data-14`), 14-map RDE4
  (`shared-assets-14`) and 25-map RDE4 (`pr188-derived-25`). None is approved.
- Over 14 common maps, active-data vs shared-assets differs in 26 of 56 common
  files; active-data vs PR-derived differs in 26 of 56; shared-assets vs
  PR-derived differs in 28 of 70. There has been no content-level correction
  review. The separate G14 set was not inventoried.
- The lock is deliberately `BLOCKED`, with no accepted ID, maps or output
  hashes. Real map/build/device verification was not run.

## Changes

- **Policy and collaboration:** `AGENTS.md`, `docs/ai-collaboration.md`,
  `docs/AUTONOMOUS_TEAM_CONTRACT.md`, `CONTRIBUTING.md`,
  `CODE_OF_CONDUCT.md`, `SECURITY.md`, `.github/pull_request_template.md`.
  Roles, task claims, overlap checks, owner-controlled non-forced integration,
  safe stop conditions and private asset rules are documented.
- **Asset/environment workflow:** `docs/asset-workflow.md`,
  `docs/asset-recovery.md`, `docs/development-environment.md`,
  `config/assets.lock.json`, `.gitattributes`, `.gitignore`. Small tracked
  patches are limited to `asset-patches/`, 10 MiB per file and 50 MiB total;
  larger sets remain outside Git and sync by verified private transfer. Git
  LFS is disallowed. The environment guide records this host as Windows 11 Pro
  build 26300 with WSL2 Arch Linux; Antigravity and G14 environments remain
  unverified.
- **Verification and CI:** `tools/asset_manifest_check.py`,
  `tools/check_asset_storage.py`, `tools/check_doc_policy.py` and their three
  test files; `.github/workflows/lint.yml`. Release guard documentation now
  clarifies that public distribution is not planned and remains separately
  guarded.
- **Project status and guidance:** `README.md`, `ARCHITECTURE.md`, `BUILD.md`,
  `ROADMAP.md`, `CHANGELOG.md`, `docs/ROADMAP_MAP_DELIVERY.md`,
  `docs/development-harness.md`, `docs/local-client-inputs.md`,
  `docs/sources.md`, `docs/perf-budget.md`, `docs/device-harness-hardening.md`,
  `docs/toolchain-startup-recovery.md`, `packaging/PLAYTEST.md`,
  `docs/W234_30MIN_AUDIT.md`, six `docs/LAB-*.md` files,
  `docs/g14-inkling-real-code-benchmark-20261130.md`, and
  `playtest-results/2026-11-30-w2-device-core-soak/15a0e70/RESULTS.md`.
  Current map coverage is explicitly blocked; historical evidence is labeled
  as historical rather than current acceptance.

No GRF, converted map, save, device-private evidence or other real asset payload
was added, replaced or deleted.

## Validation

**Passed**

- `tools/test_asset_manifest_check.py`: 8 tests, normal and `python -O`.
- `tools/test_asset_storage.py`: 12 tests, normal and `python -O`.
- `tools/test_doc_policy.py`: 8 tests, normal and `python -O`.
- `tools/check_asset_storage.py --repository-visibility private` and
  `tools/check_doc_policy.py`.
- The asset-lock CLI returned exit 2 with the expected `BLOCKED` findings.
- `config/assets.lock.json` parsed as JSON; `.github/workflows/lint.yml`
  parsed as YAML; `git diff --check` passed.
- Links added by this change resolved. `tools/test_release_guard.py` passed in
  WSL (8 tests). Existing physical-evidence, devtest-expectations, startgate,
  save-dump, world, region, NPC and script-census tests passed in the runs
  recorded during this work.

**Not green / not run**

- The existing device-harness suite failed in this Windows/WSL worktree:
  Windows lacks Linux input headers/POSIX signals; WSL encountered CRLF in
  existing `tools/device/session.sh`. This task did not change that harness.
  `.gitattributes` now specifies LF for shell scripts; the current worktree was
  not normalized wholesale.
- Full CI parity, cross-machine checks, asset conversion, real-content map
  checks, Miyoo tests and public packaging were not run. Real-content checks
  are blocked by the asset lock and device work requires its existing
  authorization gates.
- A repository-wide Markdown link scan also found old missing links in
  `CHANGELOG.md`; none were introduced by this change. New and changed link
  targets passed the targeted check.

## Deliberately deferred overlap

Issue #216 is open and has no formal assignee; its latest technical handoff
directs Antigravity to implement the overlapping conversion/preflight/map-QA
P0 fixes. No open PR was present. To avoid competing with that handoff,
`build.sh`, `tools/ro_assets.sh`, `tools/mapcheck.py` and
`tools/agent_preflight.py` were not changed or added. The incomplete-asset
build gate and a standalone task preflight remain **NOT COMPLETE** pending
scope coordination with the #216 work. No conversion was attempted.
