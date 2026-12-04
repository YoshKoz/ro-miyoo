# Private asset workflow

This is the lifecycle for an authorized internal asset set. The central rules
are in [AGENTS.md](../AGENTS.md); exact inputs and accepted output hashes live
in [`config/assets.lock.json`](../config/assets.lock.json). Rights are not
changed by this workflow, and public distribution is not currently planned.

## Lifecycle

1. **Preserve sources.** Keep `data.grf` local, unchanged and outside Git.
   Record its SHA-256 read-only. Pin the extractor, rAthena checkout and
   converter; reject an unclean or unidentified source tree.
2. **Extract.** Use an isolated worktree and a new private output directory.
   Record the exact command and source identities. Verify the extractor
   produced each expected input before conversion; an exit code alone is not
   proof of output.
3. **Convert.** Convert only the maps named by the task, using a fresh
   destination. Never write into an existing converted set. Record versions,
   formats and output hashes.
4. **Apply AI corrections.** Record the responsible agent, reason, source map,
   exact changed files and reproducible patch. Keep binary-only changes as
   separately identified outputs until a content comparison proves their
   value. Do not silently replace any correction.
5. **Optimize for Miyoo.** Apply only measured, reversible optimizations.
   Preserve playable content; record the before/after hashes and relevant
   device budgets. A host result is not a device result.
6. **Verify.** Check completeness, supported formats, bounds, file integrity,
   map reachability, rendering, monsters, memory and required tests. Record
   `PASS`, `FAIL`, `BLOCKED` or `NOT RUN` per requirement; catalogue entries
   are not converted-map coverage.
7. **Approve.** Yoshi (through Yoshi's AI) selects the accepted version after
   reviewing source provenance, differences, corrections and evidence. Until
   approval, the candidate is not the project game world.
8. **Synchronize.** Large accepted sets sync directly between authorized
   machines using Syncthing or SSH/rsync, without a paid cloud or Git LFS.
   Copy to a new directory, verify the entire lock on both ends, then select
   it. Never merge into or delete an existing set during transfer.
9. **Integrate.** Track code, config, the lock and small approved patches in
   the private Git repository. The default private Git payload limit is 10 MiB
   per file and 50 MiB total under `asset-patches/`; larger generated assets
   stay out of Git. The storage checker enforces the limit.
10. **Recover.** On missing input, mismatch, partial sync or competing map
    change, record the mismatch and preserve both copies; use
    [asset recovery](asset-recovery.md). Never overwrite to make a check green.

## Current state

Three local candidates have 14, 14 and 25 maps; overlapping output checksums
differ, and their decor formats are not identical. The owner accepts that these
differences are expected and authorizes development against any candidate.
Record which candidate a build used; preserve all three.

No single accepted manifest is required to proceed. The separate G14
inventory, content comparison and device validation remain outstanding.
