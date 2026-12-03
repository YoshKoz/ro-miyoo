# G14 RO-Miyoo Map Access & Quality Marathon v1

GitHub coordination: [Atlas #214](https://github.com/YoshKoz/ro-miyoo/issues/214) and [Map QA #215](https://github.com/YoshKoz/ro-miyoo/issues/215).

**One start command** finishes the remaining Atlas graph verification first, then audits map access/quality. This package embeds the **unchanged** `miyoo-atlas-marathon-v4` strict Swift + Inkling runner. No PRs; Atlas-02 can push only after immutable trusted tests, offline Podman full GCC `-Werror`, real-data read-only checks, Inkling negative control plus independent APPROVE, and normal SHA-lease protected non-force push. The map QA phase is **strictly read-only**.

## What the two map sets mean

- **213** maps in `tools/ro_regions.py` `world` SCC: connected via *catalogue warps*. Not proof of conversion, loading or visual quality.
- **25** maps staged or converted in the last written `ROADMAP.md`: historical count, **not automatically the number on this G14**.
- **526** roadmap single-player eligible maps vs **578** maps with content in the catalogue: different scopes. This tool audits the 213 world profile **and** all `status=content` entries, and records the actual paired converted files without equating these counts.

## One-time launch on G14 WSL

Download `ro-miyoo-map-qa-v1.zip` into Windows `Downloads`, then:

```bash
FILE="/mnt/c/Users/g14/Downloads/ro-miyoo-map-qa-v1.zip"
test -f "$FILE" || { echo "Download eerst de ZIP"; exit 1; }
unzip -oq "$FILE" -d "$HOME"
bash "$HOME/ro-miyoo-map-qa-v1/run.sh" --selftest
bash "$HOME/ro-miyoo-map-qa-v1/run.sh"
```

This runs in background; prints `MAP_QA_STARTED`, `MAP_QA_LOG`. For a known converted data root, provide `--conv /absolute/path/to/data/conv` after `run.sh`. Without one, it probes known existing local paths and selects the directory containing the most `.rmap` files, then logs its choice. If none are available, converted checks become `NOT_RUN` or `MISSING`, never fictitious `PASS`.

Recommended: laptop plugged in; Windows sleep disabled. The run is bounded to **18 hours** by default, with up to 9 hours for v4 Atlas-02, and at most eight main-race retries within that; actual duration may be much shorter.

## Stages

1. Run **only ATLAS-02** via the preserved v4 independent Swift/Inkling gate. Already merged modules #01/#03/#04 are skipped. Even if Atlas-02 fails, subsequent read-only QA can complete.
2. Fetch latest `origin/main`, verify its SHA remotely, create isolated detached worktree. Original checkout and private converted data remain untouched.
3. Independently scan every entry in the **`world` profile** and the broader **content catalogue** for converted `.rmap/.rinfo` pairs, byte-level validation, 8-neighbor connected ground components, blocked warp destinations, unavailable warp targets and directed return-path SCC. Report all mismatches per map.
4. Check optional sidecars (`.rgnd`, `.rdec`, ground PNG), decor storage and up to four full-decode PNG samples per map if Pillow is installed. No client images are copied into reports; if Pillow missing, decode is `NOT_RUN`.
5. Run existing upstream tools `ro_regions.py --verify`, `world_graph.py`, `mapcheck.py`, `roadmap_map_matrix.py` on the checked-out latest main. Some conversion gaps are expected and remain visible, not all treated as engine failures.
6. If local converted files and temporary disk space are adequate, **stage assets into disposable detached worktree**, build current-main `ro_host` using SDL, and run `tools/perf_snapshot.sh` for **eight yaws per converted map** (up to 213, subject to time budget). Each map needs eight actual profiler rows for `host_render=PASS`; partial/wrong measurements remain FAIL/NOT_RUN. This **does not** prove visually correct frames.
7. Clean up worktree and staged private data, preserve JSON + Markdown reports and logs under `~/miyoo-realdata-agent-runs/map-qa-215-*/`.

The `MAPS.md` report is per map; `SUMMARY.md` records all gates, warnings, blockers and exact source SHA. Device memory/FPS (target <48 MiB/~60 FPS), actual player transitions, human/vision screenshot correctness and 20-warp device soak **always remain NOT_RUN** until separately evidenced by real device or images. Static warp connectivity cannot prove pixel quality.

If a source mutation is needed to fix a discovered defect, open a **separate narrow issue** and submit it to Swift/Inkling with trusted RED/GREEN tests. The QA runner never edits gameplay or GitHub source on its own.

## Verification on package construction host (not the G14)

- 15 independent map-audit/report regression tests PASS (including malformed map headers, source/landing cells, one-way SCC, eight yaw coverage and no false PASS).
- 22 embedded Atlas v4 supervisor/transport race tests PASS; these use temporary bare Git remotes and mocked AI reviews, **not actual GPU inference**.
- End-to-end `mission.py --skip-atlas02 --no-render` tested on an isolated synthetic GitHub-shaped local remote and fixture map.
- Python and Bash syntax, ZIP CRC checked. **Actual G14 and original RO data not accessible from this environment**.

Security note: only the *test runner* is isolated by Podman; Swift process has the ordinary G14 WSL account permissions. Do not treat this as OS-hard sandboxing for model code generation.
