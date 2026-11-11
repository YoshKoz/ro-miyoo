# RO Miyoo — Ragnarok Online pre-renewal engine for the Miyoo Mini Plus

A single-player, offline reimplementation of the pre-renewal Ragnarok Online
client, targeting the **Miyoo Mini Plus** handheld (Onion OS). One process, no
network, no database, no rAthena runtime on the device. All rendering is
software (2D tile blitting); maps and sprites are pre-rendered to 2D tiles and
loaded per-map from the SD card.

> **Doc/code mismatch (found during review prep):** the paragraph above and the
> "Hard constraints" list describe the *design intent*. The current code
> (`engine/render.c`) renders through **GLES2** (the only presentation path on
> the device's SDL2 port), not software blitting, and the formulas in
> `engine/core.c` are still **placeholders**, not yet ported from rAthena.
> See `AI_REVIEW.md` and `docs/progress.md` for the verified state.

Game rules and combat formulas are ported from **rAthena** (pre-renewal), which
is GPL-3 — therefore this repository is **GPL-3** and credits rAthena.

## Scope (v1)
- Pre-renewal content only.
- Jobs: Novice + the 6 first jobs + their 2nd jobs (Swordman/Knight first).
- Max base level 99.
- No party / trade / guild / chat / PvP / WoE.

## Hard constraints
- One process. No DB / network / MySQL / rAthena runtime on device.
- C99 (or C++17, no exceptions / no RTTI).
- Runtime deps: SDL2 + SDL2_image / SDL2_mixer / SDL2_ttf + zlib + one
  ogg/mp3 decoder. No other runtime deps.
- All software rendering; maps pre-rendered to 2D tiles; fixed camera.
- Engine RSS < 48 MB.
- Maps / sprites loaded per-map from SD.
- Gravity assets are never committed; the user supplies their own `data.grf`.
  This repo contains only code + converters.

## Layout
```
engine/     C engine source (single process)
tools/      PC-side asset converters (GRF reader, sprite/map/db)
toolchain/  Dockerfile, CMake toolchain files, build scripts
bench/      device benchmark programs (meminfo, sprites, map scroll)
docs/       progress.md, sources.md, measurements.md
```

## Milestones
| M  | Milestone | Status |
|----|-----------|--------|
| M0 | Toolchain (GCC 8.3 armv7 hard-float + sysroot, SDL2 family) | DONE |
| M1 | Device measurements (meminfo, sprites, map scroll) | pending |
| M2 | PC asset pipeline (GRF → PNG atlas + tile/gat + packed db) | sprites, gat, gnd done |
| M3 | Engine core (tick, streaming, camera, A*, animation, input) | playable slice |
| M4 | Combat / stats (pre-renewal formulas, mob AI) | pending |
| M5 | Content slice (Novice→Knight, skills, NPC scripts, save/load) | pending |
| M6 | Polish (BGM/SFX, UI, Onion app package, cold start) | pending |

See `docs/progress.md` for status + evidence, and `docs/sources.md` for the
source of every format/flag/formula used.

## Build
The toolchain is defined in `toolchain/Dockerfile`. On the dev host (Windows,
no Docker) the identical build runs under WSL via `toolchain/build-wsl.sh`.
See `docs/progress.md` (M0) for the exact commands and gate evidence.

Game build, from your own `data.grf` (iRO 0x300 supported):

```sh
# Windows: extract + convert (node, uv)
node C:\Tools\ragassets\extract-grf.mjs --extract data/raw --grf data.grf --match "<sprite/map regex>"
node C:\Tools\ragassets\extract-grf.mjs --maps data/rawmaps --grf data.grf --map prt_fild08
uv run tools/ro_convert.py sprite|gat|gnd ...      # outputs to data/conv/
# WSL: stage assets, test, host + ARM build, Onion package
./build.sh all            # -> build/ROMiyoo.zip
```

Install: unzip `build/ROMiyoo.zip` into `/mnt/SDCARD/App/` on the SD card and
launch "RO Miyoo" from Apps. Controls: D-pad move, A attack (hold to keep
attacking), B drink a potion, START pause, SELECT save + quit. Items are picked
up by walking over them. Progress autosaves on quit (`save.dat` in the app
folder); errors go to `log.txt` there.

## Review / further docs
- `ARCHITECTURE.md` — subsystems and data flow
- `BUILD.md` — build + deploy, with what is and is not reproducible from this repo
- `AI_REVIEW.md` — hand-off brief for an independent reviewer, known issues, verified vs unverified
- `CHANGELOG.md` — history reconstructed from git
- `THIRD_PARTY.md` — dependencies, licenses, asset/IP notes

## Legal
- This project is licensed under the GNU GPL v3.0 (see `LICENSE`).
- Combat / game formulas are ported from rAthena (GPL-3); rAthena is credited.
- No Gravity assets are included or committed.
