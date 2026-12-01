# Development environment and asset identity

The same source and accepted asset set must be verifiable in Yoshi's, the
Antigravity and the G14 + Codex environments. Read [AGENTS.md](../AGENTS.md)
and [the asset workflow](asset-workflow.md) first.

## Required identity

Before map-dependent work, record and compare:

| Input | Current observed identity | Acceptance |
|---|---|---|
| OS / host | Windows 11 Pro x64, build 26300; WSL2 Arch Linux rolling, kernel `6.18.58.1-microsoft-standard-WSL2` | Record exact OS build and WSL/Linux distribution per machine |
| Game source | `origin/main` at `791d5bf871729307b5fffb17f1355f1b440dfe89` during inventory | Record exact commit; use a clean owned worktree |
| `data.grf` | SHA-256 `04e7ed042187e35f28d3d8d1d583899e0f59ec738020590130736f6617edcfbc` (read-only; sidecar matched) | Keep local and unchanged; compare hash without copying into Git |
| rAthena | `1ca3e7700939ea40120cb51a777f8681ba5e84ae` | Observed checkout is dirty; not accepted until clean and verified |
| `extract-grf.mjs` | SHA-256 `380d7f002e9fca0ca3f2a95c1a1e967edffb38ca8362bd7428ea9b008a153926` | No tagged version identified; checksum is the current identity |
| Converter | Unknown for the existing output sets | Pin exact source commit before conversion |
| Asset set | No accepted ID/revision | `BLOCKED`; do not run content/map work |
| Build toolchain | Historical target pin: ARM GCC 8.2.1; SDL2 port `0631abc8e8916db6f9bc7e2afd0c22913d092a29`; SDL2_image 2.8.1, SDL2_mixer 2.6.3, SDL2_ttf 2.20.2, json-c 0.15 | Confirm actual installed versions and `toolchain/pins.sh` on each machine |
| Required host tools | Node 18+, uv, Python 3, Git, GCC/Clang and relevant SDL SDK | Record exact installed versions; a minimum version is not a pinned identity |
| Current agent-shell tools (2026-12-01) | Windows: Python 3.14.10, Node v26.12.1, uv 0.13.10, Git 2.56.1.windows.1, GCC 16.2.0, Bash 5.3.20. WSL Arch: Python 3.14.10, Node v26.13.1, uv 0.13.10, GCC 16.2.1 | Snapshot of this host only; Antigravity and G14 environments remain unverified |

These are observed local values, not proof that all three environments match.
The source hash and extractor checksum do not identify which converter
generated an existing map set. The rAthena working tree contains local
modifications, so its HEAD alone is not an accepted source identity.

## Asset lock

`config/assets.lock.json` is the technical truth for accepted asset-set ID,
revision, source identities, required map formats, output SHA-256 values,
missing/optional/deviating files and accepted AI corrections. A Markdown note,
matching file count or successful build command cannot substitute for it.

The lock currently has no accepted asset set: the 14-map and 25-map candidates
disagree. Do not edit the lock to mark a candidate accepted until the source,
conversion toolchain, map differences and backup status are verified on both
machines and the owner approves it.

## Verification commands

Run these from an owned, clean worktree:

```sh
git fetch origin
git status --short --branch
git rev-parse HEAD
python3 tools/asset_manifest_check.py \
  --manifest config/assets.lock.json --asset-root /path/to/asset-set
python3 tools/test_dev_validate.py
python3 tools/dev_validate.py --mode host
```

The asset lock checker must exit 0 before asset-dependent tests. Exit 2 with
`BLOCKED`, nonzero mismatch, missing file or unknown version is not PASS.
`bash build.sh test` and synthetic host tests can run without real assets;
content/device results remain `NOT RUN` when their prerequisites or
authorization are absent. The current lock intentionally returns `BLOCKED`.

Each machine records the commands, tool versions, source commit, lock SHA-256,
asset-set ID and exact test outcomes in its handoff. Do not record credentials,
personal saves or private asset contents.
