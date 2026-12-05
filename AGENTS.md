# RO Miyoo — agent instructions

This is the single mandatory project policy. Read it before every task, then
read the relevant documents in the hierarchy below. The repository is a
**private development environment**; a public release is not currently planned.

## Project boundaries

- Keep gameplay offline and self-contained. Match the C99 engine, software
  RGB565 renderer and Miyoo Mini Plus memory/performance limits.
- The project distributes software and tooling only. Users independently
  provide their own legally obtained game assets. Copyrighted game data is
  never included in the repository or public releases. The existing gameplay
  captures under `docs/media/` are documentation illustrations, not asset
  packages, and are not included in the game release ZIP.
- Use authentic pre-renewal content where the project supports it. Check the
  roadmap and current issue before changing scope.

## Asset safety

- Keep user-provided `data.grf`, extracted files, converted game assets and
  asset corrections local and outside Git. A read-only checksum and
  non-payload provenance metadata are allowed in the repository.
- Never add copyrighted source or derived game data to Git. `asset-patches/`
  is not an allowed storage location; corrections remain local with the
  corresponding asset set. Use only user-managed transfer between the user's
  own authorized machines; do not use paid Git LFS or another paid cloud service.
- Never regenerate into or overwrite an existing converted asset set. Use a
  new, empty versioned destination outside the repository. If a source, hash,
  format, manifest or output differs, record the mismatch, keep both copies and
  never overwrite an existing set.
- Protect personal saves, credentials, private logs and device access. Do not
  put secrets or personal data in Git, issues, prompts or synchronized assets.
- Public packaging or distribution requires a separate explicit owner decision.
  Any public release remains software/tooling only and the existing release
  guard remains in force.

The proposed issue/PR/discussion taxonomy is documented in [docs/github-workflow.md](docs/github-workflow.md) (issue #285; pending Yoshi's approval). Open issues represent work packages. PRs are optional issue-linked contributions; authorized direct integration remains allowed with the commit and evidence recorded on the issue. General coordination questions should not require a PR.

## Task protocol

Before each task:

1. Fetch the current remote status; record the source commit and worktree.
2. Read this file and the relevant policy/technical documents.
3. Check the GitHub issue, current owner, active branches, worktrees and open
   PRs for overlapping files or maps. Claim the agreed scope before editing.
4. Work only on your own branch or isolated worktree. Preserve unrelated work.

During work, modify only the agreed scope, keep unique map corrections
reproducible, run relevant regression checks and label every unavailable check
**NOT RUN** or **BLOCKED**—never PASS.

On delivery, record the responsible AI, issue, files changed, start/end commit,
asset set before/after, exact checks and results, open problems, and integration
safety. Yoshi's AI owns final integration to `main`. A pull request is optional
when the owner chooses controlled direct integration; never force-push or
rewrite history.

## Instruction hierarchy

1. `AGENTS.md` — mandatory project policy
2. `docs/ai-collaboration.md` — roles, claims, conflicts and integration
3. `docs/AUTONOMOUS_TEAM_CONTRACT.md` — autonomous execution and recovery
4. `docs/asset-workflow.md` — local user-provided asset lifecycle
5. `docs/development-environment.md` — pinned environment and verification
6. `BUILD.md`, `ARCHITECTURE.md` — technical execution
7. `ROADMAP.md` and GitHub Issues — goals and task ownership

Lower-level documents link to this policy instead of restating it. Technical
safety limits and explicit owner decisions remain in force.
