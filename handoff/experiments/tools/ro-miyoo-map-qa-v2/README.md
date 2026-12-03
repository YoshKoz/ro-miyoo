# RO-Miyoo Map QA v2 — RDE2 legacy fix and first-ring conversion gate

**Status:** Local tools and synthetic tests verified in ChatGPT runtime; actual G14 source `data.grf`, RTX, installed converted assets and Miyoo unavailable here. Never infer physical-device or actual rendered visual PASS from host tests.

## Why v2 exists

G14 found `RDE2` magic on all three original `.rdec` files (prontera, prt_fild08, prt_in). `tools/ro_decor.py` on main generates `RDE4` by default, while `engine/assets.c::ro_rdec_parse` accepts only `RDE3/RDE4`. The v1 audit correctly rejected these but its message was generic; the v1 mission reported a confusing `MAP_QA_PASS` despite 210/213 maps missing. The renderer's yaw-0 `cells/frame=0` is an expected consequence of a ground chunk-cache fast path, not proof of missing ground.

V2:
- Reports each RDEC format and rejects RDE2 as **LEGACY_UNSUPPORTED**, with a regeneration action. Do NOT overwrite the magic to RDE3/RDE4; binary layouts differ.
- Independently validates RDE3/RDE4 metadata structure/limits (1/8/16 views, type/instance counts, body length, anchors, coordinates, flags, footprints).
- Separates tool execution (`runner_execution_status`) and actual content findings (`COMPLETE_WITH_FINDINGS`); includes 213 world vs 578 content coverage. Does not label host as device or screenshot review.
- Preserves 8-yaw host proof and adds the yaw-0 chunkcache explanation.
- Skips Atlas-02 automatically because its approved source is already on `main` (`791d5bf...`). No AI jobs or PRs in this v2 run.
- Offers **optional local first-ring conversion** of exactly the canonical 25 Prontera maps in a private, isolated Git worktree with source provided via `RO_DATA`, no overwrite of user's current three maps, and no Git push. Conversion is followed by the same latest-main Map QA. Data is retained locally for inspection, not published.

## Install on G14

Download the ZIP into Windows Downloads; in WSL:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/ro-miyoo-map-qa-v2.zip -d "$HOME"
bash "$HOME/ro-miyoo-map-qa-v2/run.sh" --selftest
```

### A. Recheck existing 3 maps, with accurate findings

```bash
bash "$HOME/ro-miyoo-map-qa-v2/run.sh"
# Examine MAP_QA_V2_LOG printed by launcher. No data are altered.
```

### B. Plan, then convert the first 25 maps locally

The project requires a full **user-owned** `RO_DATA` directory containing `data.grf`, `extract-grf.mjs`, and `rathena/` with `db/pre-re/mob_db.yml` and `npc/pre-re/scripts_main.conf`. `node`, `uv`, Git, Bash and at least 16 GiB free are required. No cloud API is used for client data. An offline uv cache is required (`UV_OFFLINE=1`); missing cached packages block cleanly.

```bash
# Set this only if it is not already defined in the WSL environment:
# export RO_DATA='/absolute/path/to/your/private/source-root'

bash "$HOME/ro-miyoo-map-qa-v2/run.sh" --preflight-ring
bash "$HOME/ro-miyoo-map-qa-v2/run.sh" --convert-ring --max-hours 16
```

You can pass `--ro-data /absolute/source-root` explicitly to either command instead of environment variable. If source inputs are missing, the preflight **blocks** and lists the missing paths; do not generate fake data or guess client paths. A conversion pass does **not** overwrite the existing `/mnt/c/Users/g14/Documents/GitHub/ro-miyoo/data/conv` assets. Output goes to a private per-run `~/miyoo-realdata-agent-runs/first-ring-*/private-data/conv`, followed by latest-main QA and 8-yaw host profiler in an independent worktree. The original source remains read-only. Produced private data can be large; convert only the 25 canonical first-ring maps, not all 213 at once.

If conversion errors, inspect `first-ring-*/convert-25.log`; if QA errors, inspect `first-ring-*/quality-after-conversion.log` and the referenced `map-qa-215-*/SUMMARY.md`. The workflow never directly pushes content or code to GitHub. Model-based source fixes still require Swift + Inkling independent approval, fail-closed tests, and an exact non-force SHA lease.

## Safety / interpretation

Do not treat the output format update as proving all sprites and decor pixels visually correct. The on-disk RDEC parser is separate from SDL host rendering, and host perf is separate from the Miyoo's actual FPS/RAM/20-warp-soak. All proprietary GRF, raw extracts, sprites, PNGs, saves and screenshots remain private locally. Only sanitized findings should be copied to GitHub.

**Verified package-level tests:** 28 standalone tests (v2 map QA, mission, preflight and synthetic Git-worktree smoke test) + 22 bundled Atlas v4 mock/integration tests; synthetic end-to-end mission smoke test where available. *These do not execute the real local RO client asset conversion.*
