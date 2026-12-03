# User-provided local asset workflow

This workflow covers local processing of game assets that each user provides
independently and has legally obtained. RO-Miyoo distributes software and
tooling only: copyrighted game data is never included in the repository or
public releases. The central rules are in [AGENTS.md](../AGENTS.md); the
[`config/assets.lock.json`](../config/assets.lock.json) records provenance and
hash metadata, not asset payloads. This workflow does not grant rights or
authorize sharing or redistribution.

## Lifecycle

1. **Preserve sources.** Keep the user's `data.grf` local, unchanged and
   outside Git. Record its SHA-256 read-only. Pin the extractor, rAthena
   checkout and converter; reject an unclean or unidentified source tree.
2. **Extract.** Use an isolated worktree and a new local output directory
   outside the repository. Record the exact command and source identities.
   Verify the extractor produced each expected input before conversion; an
   exit code alone is not proof of output.
3. **Convert.** Convert only the maps needed for the task, using a fresh local
   destination outside Git. Never write into an existing converted set. Record
   versions, formats and output hashes in non-payload metadata.
4. **Apply corrections.** Record the responsible agent, reason, source map,
   exact changed files and reproducible patch locally. Corrections and patches
   derived from copyrighted game data also stay outside Git. Never silently
   replace any correction.
5. **Optimize for Miyoo.** Apply only measured, reversible optimizations.
   Preserve playable content; record the before/after hashes and relevant
   device budgets. A host result is not a device result.
6. **Verify.** Check completeness, supported formats, bounds, file integrity,
   map reachability, rendering, monsters, memory and required tests. Record
   `PASS`, `FAIL`, `BLOCKED` or `NOT RUN` per requirement; catalogue entries
   are not converted-map coverage.
7. **Select locally.** The owner selects a local candidate after reviewing
   source provenance, differences, corrections and evidence. Until then, it is
   not the selected local game world.
8. **Transfer if needed.** The user may transfer their own accepted set between
   their own authorized machines using user-managed Syncthing or SSH/rsync,
   outside Git. Do not use paid Git LFS or another paid cloud service. Copy to
   a new directory, verify the entire lock on both ends, then select it. Never
   merge into or delete an existing set during transfer.
9. **Keep the repository asset-free.** Track software, tooling and non-payload
   configuration or provenance metadata only. Never track original, extracted,
   converted or corrected copyrighted game data, including patches under
   `asset-patches/`. The storage checker rejects known client formats and
   asset directories; it does not establish rights or identify every disguised
   payload.
10. **Recover.** On missing input, mismatch, partial sync or competing map
    change, stop with **BLOCKED**. Preserve both copies and use
    [asset recovery](asset-recovery.md); never overwrite to make a check green.

## Current state

The current lock is **BLOCKED**. Three local candidates have 14, 14 and 25
maps; overlapping output checksums differ, and their decor formats are not
identical. No candidate is selected, and no content-level decision has been
made about which differences are improvements. Preserve all three.

The workflow is ready for use only after the owner accepts one complete,
versioned manifest and verifies its local files. The separate G14 inventory,
content comparison, device validation and safe conversion gate remain
outstanding.
