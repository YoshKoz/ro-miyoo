# RO Miyoo — Ragnarok Online pre-renewal engine for the Miyoo Mini Plus

A single-player, offline reimplementation of the pre-renewal Ragnarok Online
client, targeting the **Miyoo Mini Plus** handheld (Onion OS). One process, no
network, no database, no rAthena runtime on the device. All rendering is
software (2D tile blitting); maps and sprites are pre-rendered to 2D tiles and
loaded per-map from the SD card.

> **Current state:** the engine draws with `engine/soft_gfx.c` into an RGB565
> framebuffer and presents it through the "Miyoo Mini" SDL renderer (MI_GFX
> blitter). The GLES2/SwiftShader renderer it replaced ran at 3-9 fps on the
> device; the software path benchmarked at 46 fps (`playtest-results/2026-11-12-soft2d`).
> The switch is host-tested only, **not yet run on the device**. Core combat and
> EXP formulas are ported from rAthena (see `docs/sources.md` for what is and is
> not). Without converted RO assets the engine runs on built-in placeholder
> graphics and an asset-free playtest map. See `docs/progress.md`.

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
| M1 | Device measurements (meminfo, sprites, map scroll) | GL path too slow (3-9 fps); software 2D bench PASS 46 fps (2026-11-12) |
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

Playtest build without any game data (see `BUILD.md` for toolchain setup):

```sh
MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf- \
MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot \
SDLC=$HOME/miyoo/sdlc ./build.sh all     # -> build/ROMiyoo-playtest.zip
```

Game build, from your own `data.grf` (iRO 0x300 supported):

```sh
# Windows: extract + convert (node, uv)
node C:\Tools\ragassets\extract-grf.mjs --extract data/raw --grf data.grf --match "<sprite/map regex>"
node C:\Tools\ragassets\extract-grf.mjs --maps data/rawmaps --grf data.grf --map prt_fild08
uv run tools/ro_convert.py sprite|gat|gnd ...      # outputs to data/conv/
# then stage, test, build and package
./build.sh all            # -> build/ROMiyoo-playtest.zip
```

Install: copy the zip's `App/` folder onto the SD card root and launch
"RO Miyoo" (and "RO Bench") from Apps; see `packaging/PLAYTEST.md`. Controls:
D-pad move, A attack (hold to keep attacking), B drink a potion (red first),
START/MENU pause, SELECT save + quit. Items are picked up by walking over them.
Progress is saved on quit (`save.dat`, written atomically); start-up info,
fps and memory every 10 s, and errors go to `log.txt` in the app folder.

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
