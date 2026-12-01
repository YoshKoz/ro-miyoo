# Non-destructive asset recovery

Use this procedure for a failed conversion, damaged or incomplete sync,
checksum mismatch, or competing map corrections. The policy is in
[AGENTS.md](../AGENTS.md); the lifecycle is in
[asset-workflow.md](asset-workflow.md).

## Backup locations and checksums

- Keep the original GRF at its existing local path and do not modify it.
- Before any asset operation, record the accepted lock and checksum inventory.
- Back up converted outputs to a new timestamped directory outside Git and
  outside the conversion destination. Verify the backup's file list, sizes and
  SHA-256 values before making changes.
- Retain both the previous accepted set and the new candidate until owner
  approval. Do not call an unverified copy a backup.

The current workspace has three preserved candidate locations, but no
independently verified backup/restore point and no accepted set. Do not use
them as overwrite targets.

## Restore without overwriting

1. Stop conversion, packaging and synchronization; record the failed command,
   source commit, asset-set ID and first error.
2. Leave the failed directory untouched for diagnosis. Select a new empty
   recovery destination; confirm it does not exist before copying.
3. Copy the previous accepted set from its retained backup without deleting or
   merging destination files.
4. Verify every required path, byte count and checksum against the accepted
   lock. Run the lock checker before selecting the restored set.
5. If any file is absent, extra or mismatched, leave the set unselected and
   report **BLOCKED**. Never restore by changing the lock to match damaged
   bytes.

## Competing corrections

Compare checksums first, then inspect differences with the relevant parser,
map QA and human review. Keep both versions under distinct IDs. Record the
original source, changed cells/objects, authoring agent and reproducible patch
for each correction. Yoshi's AI decides which one becomes accepted. A new
conversion is not permission to replace existing work.

## Failed conversion or partial sync

- A failed conversion is rolled back by selecting the retained accepted set,
  not by writing it over the failed output directory.
- For a partial transfer, resume only into a new temporary directory. Recheck
  every file; promote it to a new versioned destination only after the entire
  manifest matches. Do not use destructive sync options such as `rsync
  --delete` against an existing set.
- Missing source files, unsupported formats, incomplete map companions or
  inconsistent source identities remain **BLOCKED**. Do not substitute another
  GRF, extractor or rAthena tree without recording and approving the new
  provenance.

Keep logs and hash manifests free of credentials, personal saves and private
asset bytes. Use the private workflow only; public distribution requires a
separate owner decision.
