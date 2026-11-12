# Changelog

Reconstructed from `git log` and `docs/progress.md`. All 12 commits are dated 2026-11-11 (the project is new; no releases or version numbers exist). No claim here goes beyond what those two sources say.

## 2026-11-12 (fork jaaperror/ro-miyoo, branch perf/render-profile, on feat/soft-render)
- Device result (PR #8 build, `playtest-results/2026-11-12-pr8/`): 48.1 fps avg when played, down to 34 fps per 10 s while fighting, worst frame 34-35 ms, VmHWM 16.9 MB.
- Add: a `prof` line in the perf log every 10 s. It shows the per-frame cost of logic (`tick`), drawing per section (clear, ground, shadow, sprite, hud, text = SDL_ttf re-renders), `copy` (to the MI_GFX blitter) and `present`. It also shows `busy_max` and how many frames exceeded 16.7 ms of busy time, plus counters for text re-renders, ground cells and sprites. Why: a frame that needs just over one 60 Hz refresh waits for the next one, so 59 fps can drop to about 30 without any spikes; the split shows which part crosses the line.
- `ro_render_prof_take()` in `render.h`; no change to what is drawn.

## 2026-11-12 (feat/soft-render)
- Change: the engine now renders with `soft_gfx` instead of GLES2. `render.c` draws into an RGB565 framebuffer; `main.c` presents it through the "Miyoo Mini" SDL renderer (no window needed for `--shot`). Sprite/ground PNGs load as RGB565 with alpha < 128 as a colour key; HUD text is cached as 8-bit coverage masks.
- Add: `sg_blit_key`, `sg_quad_key`, `sg_mask` in `soft_gfx` with reference + fuzz checks in `test_soft.c`.
- Not done on the device yet: only host-built (ASan/UBSan clean) and run headless with placeholder assets. The ARM build, real-asset look and fps need the toolchain on the desktop.

## 2026-11-12 (fork jaaperror/ro-miyoo, branch perf/soft-render-bench)
- Device result (PR #1 build): 9.5 fps in game, 3.16 fps in the GL sprite test, peak RSS 58 MB. SwiftShader (CPU GLES2) is too slow.
- Add: `engine/soft_gfx.c/h`, a GL-free RGB565 2D rasteriser (fill, blend, ellipse, opaque blit, palettised colour-keyed blit with mirroring, textured + tinted ground quad). `engine/test_soft.c`: 17 checks vs naive references plus fuzzing, in `build.sh test`.
- Add: `bench/soft.c` (`robench`): the same 50-sprite test and an RO-like scene drawn on the CPU and presented through the "Miyoo Mini" SDL renderer (MI_GFX 2D blitter), with draw/present time per frame and a 30 fps gate.
- Fix: the GL map test failed on device ("SDL_GL_CreateContext failed: That operation is not supported") because each test created a new context after `SDL_Quit`. The GL tests (`robench_gl`) now share one context; they request the ES profile like the engine.
- Fix: build version showed "unknown" on WSL (`git describe` refused the /mnt/c checkout); now uses `safe.directory` and honours `RO_VERSION`.

## 2026-11-12 (fork jaaperror/ro-miyoo, branch fix/core-stability)
- Fix: `ro_load` freeing an uninitialised pointer; map/save failure-path leaks.
- Fix: potion stacking (item id was incremented); inventory now type + count.
- Fix: save truncated gold/hp/sp to 16 bit; save format v2 (little-endian, validated, atomic). v1 saves start a new game.
- Fix: out-of-bounds reads in `.rspr`/`.rgnd` loaders; parsers moved to `engine/assets.c`.
- Fix: ASCII map row width cap; shader/font/init error handling; diagonal chase zig-zag.
- Add: `engine/test_regress.c` (41 checks incl. fuzzing), placeholder-sprite fallback, asset-free playtest map, on-screen fps/RSS and 10 s perf log.
- Build: configurable toolchain paths, in-tree SDL2 configure fix, `bench` target, packaging of all needed libs, `ROMiyoo-playtest.zip` with ROBench app and `PLAYTEST.md`.

## Unreleased
- Add review hand-off docs: `ARCHITECTURE.md`, `BUILD.md`, `AI_REVIEW.md`, `CHANGELOG.md`, `THIRD_PARTY.md`.
- Add `bench/` sources (M1 on-device benchmark: meminfo, GLES sprite throughput); ignore the built `bench/robench` ELF.
- Extend `.gitignore` (benchmark binary, saves/logs, zips, caches, key material).
- `docs/progress.md`: record M1 deferred (benchmark built, never run on device), M2 blocked on assets, M3 started.
- README: note that code is GLES2 and formulas are placeholders.

## Commit history (oldest first)
- `f6b01c0` M0: cross toolchain + static SDL2 family; ARM hard-float gate ELF passes
- `fa9a714` Add GPLv3 LICENSE
- `6302037` Record M0 commit hashes in progress log
- `2391f1a` Add SPR/ACT and GAT converter for engine assets
- `fe41104`, `c7fcd70`, `1d70dd3` Converter type-annotation fixes
- `28ad0d2` M3: engine core, GLES2 renderer, headless test
- `de4305f` Converter: ground mesh, binary sprite metadata, 2048 atlas cap
- `c51874d` Render real RO ground and sprites, load `.rmap` maps
- `a7afebf` Onion OS app package with SwiftShader GL libs
- `5d85290` Document game build, install and controls
