# Performance budget and how it is measured

The device target is **~60 FPS** and **< 48 MB** resident memory on a Miyoo Mini Plus (ARMv7 Cortex-A7,
software rendering, MI-GFX blitter). This page records what the engine costs today, how to reproduce
it, and what is still unmeasured.

Every new measurement must record the exact `assetSetId` and manifest SHA-256
from `config/assets.lock.json`, alongside source and binary identities.
Measurements below are historical and have no recorded accepted asset-set ID;
do not treat them as measurements of the current candidate set or compare them
as if their assets were identical. See [asset workflow](asset-workflow.md).

## Reproduce

```sh
python3 tools/asset_manifest_check.py \
    --manifest config/assets.lock.json --asset-root /path/to/accepted/assets
bash build.sh assets                 # only after the accepted lock matches
bash build.sh host                   # SDL host build of build/ro_host
tools/perf_snapshot.sh               # the table below: 3 maps x 8 yaws
MAPS=prontera YAWS="0 3" tools/perf_snapshot.sh    # a quick subset
```

The asset lock is currently **BLOCKED**, so the real-asset commands above are
not authorized for the current conflicting candidate copies.

`tools/perf_snapshot.sh` runs the real game loop headless (`SDL_VIDEODRIVER=dummy`) for 12 s per
cell and parses the engine's own `perf` / `prof` log lines (`engine/main.c`). It exits non-zero only
on a catastrophic result (`PERF_MAX_DRAW_MS`, default 8 ms/frame; `PERF_MAX_RSS_MB`, default 200), so
it is safe as a smoke check but **not** a CI gate — a shared runner's noise would make a tight
threshold flaky.

## Measured (host, 2026-11-16, after PR #74)

ms per frame, averaged over the 10 s window after a 12 s run:

| map | yaw | tick | draw | copy | present | busiest frame | peak VmHWM |
|---|---|---|---|---|---|---|---|
| prontera | 0 / 3 / 6 | 0.00 | 0.29 / 0.72 / 0.66 | 0.07–0.09 | 0.06–0.07 | 11–16 ms (startup) | ~30 MB |
| prt_fild08 | 0 / 3 / 6 | 0.00 | 0.23 / 0.59 / 0.58 | 0.08–0.11 | 0.07–0.08 | 9–12 ms (startup) | ~32 MB |
| prt_in | 0 / 3 / 6 | 0.00 | 0.15 / 0.30 / 0.27 | 0.07–0.08 | 0.07–0.08 | 9–10 ms (startup) | ~31 MB |

Worst draw over the full 24-cell matrix: **0.73 ms/frame** (prontera, yaw 3) against a 16.7 ms
budget. Per-frame total (`tick + draw + copy + present`) stays under **0.9 ms**. `busy_max` spikes
only in the first window (asset/atlas warm-up); after that every window reports
`busy>16.7ms = 0`.

A 60 s combat soak on `prt_fild08` (140 monsters, `--demo`) holds `tick ≈ 0.00–0.01 ms`,
`draw ≈ 0.24–0.29 ms`, `VmRSS` flat at **31,936 → 32,000 kB** (no growth = no steady-state leak),
`text_renders ≈ 1–2/s` (the 64-entry text cache is doing its job).

Draw time splits roughly: ground 0.04–0.49 ms, sprites 0.07–0.15 ms, HUD 0.08–0.10 ms, shadows
0.01 ms, text ~0.00 ms. Ground work scales with visible cells (`cells/frame` 0–272) and decor
placements (prontera 1302, prt_in 507).

## Why the numbers stay bounded

- **Fixed-size tables.** `RO_MAX_ITEM_DEFS 256`, `RO_MAX_MOB_DEFS 64`, `RO_MAX_MONSTERS`,
  `RO_MAX_INV 24`, 7 equipment slots. Item/monster lookups are linear over those caps (≤ 256
  iterations worst case), which is why `tick` is ~0.00 ms even with weight checks every tick.
- **Fixed-size caches.** Icon LRU `ICON_CACHE 96`, text LRU `TEXT_CACHE 64`, decor texture budget
  `DECOR_BUDGET` 6 MiB (least-recently-used billboards are dropped to stay under it).
- **No allocation in the steady-state loop.** Every `malloc`/`calloc`/`realloc` in `engine/` is
  load-time (`assets.c`, map parse in `core.c`, renderer init in `render.c`) or a cache fill on a
  miss (icon/text LRU). The soak run's flat RSS confirms nothing accumulates.
- **Toolchain.** Host and ARM builds share `-std=c99 -O2 -Wall -Wextra`; the ARM build adds
  `-march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard` and strips the binary.
  Test builds add ASan/UBSan (`-fno-sanitize-recover=all`), which is how the fuzz suites catch
  memory bugs; `gcc -fanalyzer` on `engine/core.c` reports nothing.

## What is NOT verified

- **Device.** The last successful device measurement is **2026-11-13**: 8/8 camera angles on
  `prt_fild08` at **57.5–59.6 FPS**, **19.0 MiB** peak. The 2026-11-15 device run was **BLOCKED**
  by the device itself (`/config` 100 % full, ~27 MB free RAM, no core dumps) on *every* candidate,
  including older builds, so it says nothing about the engine. Everything merged since then (jobs,
  job change, skills, seven equipment slots, size/weight rules, Kafra, decor changes) is
  **host-verified only**.
- **ARM ISA (offline emulation, 2026-11-16).** `tools/arm_qemu_test.sh` cross-compiles the SDL-free
  suites for ARMv7 (`-march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard`) and runs them
  under `qemu-arm -cpu cortex-a7`: **516 checks across 5 suites pass** (headless/regress/soft/gameplay/jobs),
  and the ARM build of the game binary loads a converted map and item db. A v8 save written by the ARM
  binary loads identically on the host (job, job level, refine, card, element, ailment, storage intact),
  so the save format is ISA-clean. qemu's timings are **not** device numbers — it is a TCG translator,
  and the SDL Mini/MI-GFX renderer cannot run without `/dev/mi/*`, so frame cost still needs hardware.
- **Open device item.** The old content audit still asked for the decor-budget re-check on hardware (Prontera has
  165 billboard types and a 6 MiB lazy texture budget) — watch the `decor: N types` line and RSS.
- **Audio and hand-played feel** are not measured by any of the numbers above.

A device verdict needs: `bash build.sh arm`, `bash build.sh package`, copy `App/` to the SD card,
then the device scripts in `tools/device/` (see `packaging/PLAYTEST.md`). Until that runs, treat
performance as *host-proven with headroom*, not *device-proven*.
