# Asset-only project policy

- **Issue:** [#237](https://github.com/YoshKoz/ro-miyoo/issues/237)
- **Ownership:** pi
- **Branch:** `agent/pi/assets-only-policy`
- **Status:** in progress
- **Source commit:** `e0a8ab50c0a31b7ccafad8789e45d252b16a20da`

## Goal

Establish that RO-Miyoo distributes software and tooling only. Users independently provide their own legally obtained game assets. Copyrighted game data is never included in the repository or public releases.

## Scope

- Align `AGENTS.md`, `docs/asset-workflow.md`, `README.md`, `ROADMAP.md` and relevant local-input documentation.
- Remove the private Git exception for copyrighted asset patches.
- Update the asset-storage checker and regression tests to enforce the repository boundary.
- Keep the existing public-release decision separate; do not make a release decision.

## Acceptance criteria

- Policy and user-facing documentation state the same asset boundary.
- User-supplied originals and derived game assets remain local/outside Git; no copyrighted asset patch is accepted under `asset-patches/` or elsewhere.
- Existing release guard remains in force and consistent with the policy.
- Relevant documentation-policy and asset-storage tests pass, or unavailable checks are explicitly reported.

## Non-goals / safety

- Do not modify, move, regenerate, inspect for content, or delete local game assets.
- Do not modify `data.grf` or change the independent decision about public-release timing.
- Preserve unrelated work and keep changes scoped to policy, documentation, enforcement and tests.
