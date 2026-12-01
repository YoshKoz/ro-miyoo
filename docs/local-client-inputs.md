# Local client inputs and private asset sync

This page covers authorized internal use only. The project assumes the owner
has arranged permissions for internal asset use and sharing; it does not change
third-party rights or authorize public distribution. Follow
[AGENTS.md](../AGENTS.md#asset-safety),
[asset workflow](asset-workflow.md) and
[development environment](development-environment.md).

## Source inputs

- Keep the owner's `data.grf` local, unchanged and outside Git.
- Keep the external extractor and rAthena checkout versioned and identifiable.
- Record SHA-256 values for the GRF, extractor and accepted converted outputs
  in `config/assets.lock.json`. Hashing is read-only; never rewrite source files.
- The lock is currently **BLOCKED**. Local 14-map and 25-map candidates disagree,
  so these inputs do not currently identify one accepted game world.

The previously recorded 158 raw inputs and 19 audio files were removed from a
PR tip, not deleted from the owner's disk. The historical
`docs/local-client-inputs.json` contains metadata for that earlier set. This
does not prohibit future authorized private syncing; do not treat it as the
current asset lock or as a permission to replace existing files.

## Storage and transfer

- Source GRF and unchanged generated assets remain local.
- Small approved assets or reproducible text patches may be stored in the
  private Git repository only under the paths and limits in the asset policy.
- Large accepted binary sets sync directly between authorized machines using
  Syncthing or SSH/rsync. Do not use paid Git LFS or paid cloud storage.
- Saves, credentials, device keys and personal logs are never part of an asset
  set or sync job.

For a large-set transfer, record the accepted asset-set ID, relative file list,
sizes and SHA-256 checksums on the sending machine. Copy to a **new destination
directory** on the receiver, verify every file against the same manifest, then
select it only after the complete set matches. Do not merge over an existing
directory. A missing file, unexpected file, hash mismatch or competing
correction is **BLOCKED**; preserve both copies for owner review.

Run the checksum verifier against the accepted lock and local set:

```sh
python3 tools/asset_manifest_check.py \
  --manifest config/assets.lock.json \
  --asset-root /path/to/asset-set
```

Exit 0 means the accepted output files match their registered checksums. A
blocked lock is **BLOCKED**; missing, extra or mismatched files are failures.
This command verifies outputs only; it does not grant permission to extract,
convert, publish or overwrite assets.

## Historical repository note

Earlier PRs removed newly added raw/audio payloads from their tips and retained
metadata only. That historical cleanup remains unchanged. Current allowed
storage and versioning rules are defined by the central policy and lock above.
