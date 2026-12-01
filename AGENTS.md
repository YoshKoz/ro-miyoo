# RO Miyoo — agent instructions

This is the single mandatory project policy. Read it before every task, then
read the relevant documents in the hierarchy below. The repository is a
**private development environment**; a public release is not currently planned.

## Project boundaries

- Keep gameplay offline and self-contained. Match the C99 engine, software
  RGB565 renderer and Miyoo Mini Plus memory/performance limits.
- Use authentic pre-renewal content where the project supports it. Check the
  roadmap and current issue before changing scope.
- Assume internal asset permissions have been arranged for this workflow; that
  assumption does not change third-party rights or authorize public distribution.

## Asset safety

- Never modify, replace, rename or add `data.grf` to Git. Keep it local and
  outside the repository. A read-only checksum is allowed for provenance.
- Asset editing and private versioning are allowed under
  [the asset workflow](docs/asset-workflow.md). Small, approved files may be
  tracked only in `asset-patches/` and must pass the storage policy and lock
  checks. Large accepted sets sync directly between authorized machines; do
  not use paid Git LFS or another paid cloud service.
- Never regenerate into or overwrite an existing converted asset set. Use a
  new, empty versioned destination. If a source, hash, format, manifest or
  output differs from the accepted version, stop and report **BLOCKED** without
  changing assets.
- Protect personal saves, credentials, private logs and device access. Do not
  put secrets or personal data in Git, issues, prompts or synchronized assets.
- Public packaging or distribution requires a separate explicit owner decision.
  The existing public-release guard remains in force.

## Task protocol

Before each task:

1. Fetch the current remote status; record the source commit and worktree.
2. Read this file and the relevant policy/technical documents.
3. Check the GitHub issue, current owner, active branches, worktrees and open
   PRs for overlapping files or maps. Claim the agreed scope before editing.
4. For asset-dependent work, verify `config/assets.lock.json` and the required
   local source identities. A missing or mismatched version is **BLOCKED**.
5. Work only on your own branch or isolated worktree. Preserve unrelated work.

During work, modify only the agreed scope, keep unique map corrections
reproducible, run relevant regression checks and label every unavailable check
**NOT RUN** or **BLOCKED**—never PASS.

On delivery, record the responsible AI, issue, files changed, start/end commit,
asset set before/after, exact checks and results, open problems, and integration
safety. Yoshi's AI owns final integration to `main`. A pull request is optional
when the owner chooses controlled direct integration; never force-push or
rewrite history.

## Instruction hierarchy

1. `AGENTS.md` — mandatory rules and task protocol
2. `docs/ai-collaboration.md` — roles, claims, conflicts and integration
3. `docs/AUTONOMOUS_TEAM_CONTRACT.md` — autonomous execution and recovery
4. `docs/asset-workflow.md` — asset lifecycle and synchronization
5. `docs/development-environment.md` — pinned environment and verification
6. `docs/asset-recovery.md` — backups and non-destructive recovery
7. `BUILD.md`, `ARCHITECTURE.md` — technical execution
8. `ROADMAP.md` and GitHub Issues — goals and task ownership

Lower-level documents link to this policy instead of restating it. Technical
safety limits and explicit project-owner decisions remain in force.
