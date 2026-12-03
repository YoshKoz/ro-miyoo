# User-provided local client inputs

RO-Miyoo distributes software and tooling only. Each user independently
provides their own legally obtained game assets. Copyrighted game data is never
included in the repository or public releases. Gameplay captures under
`docs/media/` are documentation illustrations, not client asset packages, and
are not included in the game release ZIP. Follow
[AGENTS.md](../AGENTS.md#asset-safety),
[the local asset workflow](asset-workflow.md) and
[the development environment](development-environment.md).

## Source inputs

- Keep the user's `data.grf` local, unchanged and outside Git.
- Keep the external extractor and rAthena checkout versioned and identifiable.
- Record SHA-256 values and other non-payload provenance for the source,
  extractor and local converted outputs in `config/assets.lock.json`. Hashing
  is read-only; never rewrite source files.
- The lock is currently **BLOCKED**. Local 14-map and 25-map candidates disagree,
  so these inputs do not currently identify one selected local game world.

The previously recorded 158 raw inputs and 19 audio files were removed from a
PR tip, not deleted from the owner's disk. The historical
`docs/local-client-inputs.json` contains metadata for that earlier set. It is
not the current asset lock or permission to include or replace game data.

## Local storage and transfer

- Original, extracted and converted game assets, plus corrections and patches,
  remain local and outside Git.
- The repository may contain software, tooling and non-payload provenance
  metadata only. `asset-patches/` is not an allowed storage path.
- A user may transfer their own local asset set between their own authorized
  machines using user-managed Syncthing or SSH/rsync, outside Git. Do not use
  paid Git LFS or paid cloud storage.
- Saves, credentials, device keys and personal logs are never part of an asset
  set or transfer.

For a large-set transfer, record the asset-set ID, relative file list, sizes
and SHA-256 checksums on the sending machine. Copy to a **new destination
directory** on the receiver, verify every file against the same manifest, then
select it only after the complete set matches. Do not merge over an existing
directory. A missing file, unexpected file, hash mismatch or competing
correction is **BLOCKED**; preserve both copies for owner review.

Run the checksum verifier against the local lock and asset set:

```sh
python3 tools/asset_manifest_check.py \
  --manifest config/assets.lock.json \
  --asset-root /path/to/asset-set
```

Exit 0 means the local output files match their registered checksums. A blocked
lock is **BLOCKED**; missing, extra or mismatched files are failures. This
command verifies outputs only; it does not grant permission to extract,
convert, publish or overwrite assets.

## Historical repository note

Earlier PRs removed newly added raw/audio payloads from their tips and retained
metadata only. That historical cleanup remains unchanged. Current storage
rules are defined by the central policy and local asset workflow.
