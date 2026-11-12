# Architecture

Facts below come from reading the source (`engine/`, `tools/`, `build.sh`) and `docs/progress.md`. Nothing here was measured on a Miyoo device.

## Big picture

```
 PC (one-time, needs the user's own data.grf)            Device / host runtime
 ┌────────────────────────────────────────────┐          ┌───────────────────────────────┐
 │ extract-grf.mjs  (NOT in repo, see BUILD)   │          │ main.c   SDL2 window + present │
 │   data.grf ──► raw .spr .act .gat .gnd      │          │   │  fixed 25 ms tick loop    │
 │ tools/ro_convert.py                         │  assets  │   ▼                           │
 │   .spr/.act ─► PNG atlas + .rspr            ├─────────►│ core.c   pure C simulation    │
 │   .gat      ─► .rmap (walk grid)            │ (SD card)│   │  RoWorld, RoInput         │
 │   .gnd      ─► .rgnd + ground PNG           │          │   ▼                           │
 └────────────────────────────────────────────┘          │ render.c soft_gfx draw + HUD  │
                                                          │ atlas.c  procedural fallback  │
                                                          └───────────────────────────────┘
```

## Components

| Path | Role |
|---|---|
| `engine/core.h`, `core.c` | Pure-C99 simulation. No SDL, no GL. `RoWorld` holds map, player, up to 32 monsters, 32 ground items. `ro_tick()` advances one 25 ms step (40 Hz). Map parsing (`.rmap` binary, plus a legacy ASCII format), monster AI (idle/chase/attack/dead + respawn), player movement/attack, potions, EXP/level, xorshift32 RNG, versioned binary save/load (`save.dat`, magic `ROMS`, v1). Only allocation: map tile buffer (`ro_world_new` / `ro_world_free`). |
| `engine/render.c`, `render.h` | Software renderer (draws into a 640x480 RGB565 framebuffer, `ro_render_pixels`): RO ground cells from `.rgnd`, sprite atlases from `.rspr` + PNG (decoded via vendored `stb_image`, alpha < 128 becomes a colour key), Y-sorted entities, SDL2_ttf text HUD (5 cached glyph-coverage masks). `main.c` presents the framebuffer through SDL_Renderer. |
| `engine/assets.c`, `assets.h` | GL-free, bounds-checked parsers for `.rspr` and `.rgnd` plus file reading; unit- and fuzz-tested. |
| `engine/atlas.c`, `atlas.h` | Deterministic procedural placeholder atlas (tiles, player, 3 monsters, items), used when no RO assets exist. |
| `engine/ui.c`, `ui.h` | START menu (Items, Status) and NPC shops. SDL-free: key edges in, drawing through the render.h drawing API (`ro_draw_text/rect/panel/icon`). |
| `engine/main.c` | Entry point. SDL2 init, input mapping, fixed-timestep loop, `--headless`, `--map`, `--font`, `--assets`, `--save-path`, screenshot/demo autoplay flags. |
| `engine/test_headless.c` | Core-only test (movement, collision, combat, pickup, save/load round-trip). |
| `engine/test_regress.c` | Regression and robustness tests: save/load (truncation + bit-flip fuzzing), maps, inventory, asset parsers. |
| `tools/ro_convert.py` | PC-side converter, run with `uv` (Pillow). Subcommands: `sprite`, `gat`, `gnd`. |
| `toolchain/` | Cross toolchain files, `build-wsl.sh` (static SDL2 family), `Dockerfile` (never executed, see BUILD). |
| `packaging/` | Onion OS app manifest (`config.json`) and `launch.sh` (pauses MainUI, sets `LD_LIBRARY_PATH`, runs binary). |
| `engine/soft_gfx.c` | GL-free RGB565 2D rasteriser used by `render.c` (fill, blend, ellipse, blit, colour-keyed blit/quad, textured+tinted quad, coverage mask); tested by `engine/test_soft.c`. |
| `bench/` | On-device benchmark: `robench` (meminfo + software 2D path, `soft.c`) and `robench_gl` (GLES2/SwiftShader baseline, `gles.c`). Source only; ELFs are gitignored. |
| `build.sh` | Orchestrates assets staging, host test, host build, ARM build, Onion package. |

## Key interfaces

- Input is a per-tick `RoInput` (held direction flags + edge-triggered attack/interact/pause). Core never touches SDL.
- Render reads `RoWorld` read-only each frame.
- Constants of note (`core.h`): 640x480 screen, 48 px tile, 25 ms tick, 512x512 max map, 24 inventory slots.
- Asset formats are private to this project: `.rmap` ("RMAP", u16 w, u16 h, w*h cells), `.rgnd` ("RGND", 20 bytes/cell), `.rspr` ("RSPR", actions/frames). Defined by `ro_convert.py` (writer) and `core.c`/`render.c` (readers); there is no separate spec.

## Runtime model

Single process, single thread (the `-lpthread` link is for SDL2/driver needs; the engine code itself starts no threads, from reading — not verified at runtime). On device the SDL2 build is the steward-fu Miyoo port, which forces EGL/GLES2 via `libmi_gfx`; `launch.sh` `SIGSTOP`s `MainUI` for the duration.

## Design intent vs. current state

Documented in `README.md` (A* pathing, streaming per-map, rAthena formulas, 2nd jobs, skills) but **not present in code yet**: monsters chase greedily (`ro_monster_step`), there is no A*, no skills, no NPCs, one hardcoded map, 3 monster types, 2 item types, combat/EXP formulas are placeholders (`core.h`: "exact rAthena port in stage E").
