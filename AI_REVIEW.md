# AI review brief

## Current assignment: integration playtest

Read `docs/integration-playtest.md` for the current hand-off and
`docs/integration-results-template.md` for the evidence format. Prepare the
automated coverage, real-asset package and physical Miyoo checklist before
adding features. Older status sections below are historical and must not
override current code or measured evidence. This assignment has not yet been
executed; its presence in a PR does not mean a test passed.

You are reviewing **ro-miyoo**: a single-player offline Ragnarok-Online-style game engine in C99 for the Miyoo Mini Plus. Read this file first. Do not trust the README's claims over the code; where they disagree, the code wins and the disagreement is a finding.

## Objective and constraints (from README)
- One process, no network/DB. C99 (or C++17 no-exceptions). Runtime deps: SDL2 family + zlib only.
- Engine RSS < 48 MB; target 30 fps. Both are **design targets, never measured on device**.
- No Gravity assets in the repo; user supplies `data.grf`.

## Target hardware
Miyoo Mini Plus: Sigmastar SSD202D (dual Cortex-A7, ARMv7 hard-float), ~128 MB RAM total, 640x480 screen, Onion OS, SDL2 via the steward-fu port over the vendor `libmi_*` GFX stack (EGL/GLES2 only; no direct framebuffer path used). No device was available during review prep.

## Directory map
| Look here | For |
|---|---|
| `engine/core.c` / `core.h` | all game logic, map parsing, save/load (684 + 192 lines) |
| `engine/render.c` | software renderer (soft_gfx), binary asset loaders (`.rspr`, `.rgnd`), PNG load via stb |
| `engine/main.c` | loop, input, CLI flags |
| `engine/test_headless.c` | the only automated test |
| `engine/third_party/stb_image.h` | vendored, do not review for style |
| `tools/ro_convert.py` | asset converter; writes the binary formats the engine reads |
| `build.sh`, `toolchain/`, `packaging/`, `bench/` | build, deploy, device benchmark |
| `docs/progress.md` | author's milestone log with evidence |
| `docs/sources.md` | where formats/flags came from |

## Verified vs unverified

**Verified on 2026-11-11 (Linux x86_64 review-prep machine):**
- `engine/core.c` + `test_headless.c` build with `-Wall -Wextra` and **pass 14/14 checks under ASan + UBSan**.
- `render.c`, `atlas.c`, `main.c` pass `gcc -fsyntax-only -Wall -Wextra` against host SDL2/SDL2_ttf/GLES2 headers with no warnings.
- Git history (12 commits) and tree scanned for keys/tokens/passwords: nothing found.
- Per the author's log (`docs/progress.md`, not re-verified): M0 ARM toolchain gate passed; benchmark ELF built as ARMv7 hard-float.

**Unverified / never done:**
- Any run on a Miyoo device (M1 benchmark is built but never run; no fps, RAM, or cold-start numbers exist).
- The ARM cross build in this environment, the Dockerfile, `package` target, Onion launch.
- Rendering correctness (`render.c`) and the asset converter output (needs a real `data.grf`).
- Memory use against the 48 MB budget.

## Known gaps and technical debt
- README says software 2D blitting; code is GLES2. README says rAthena formulas are ported; `core.h` says formulas are **placeholders** ("exact rAthena port in stage E"). Check `ro_exp_next`, `ro_recalc_stats`, combat in `core.c`.
- No A* (README lists it), no skills, NPCs, jobs beyond one novice sprite, one hardcoded map (`prt_fild08`), 3 monsters, 2 items. M4-M6 not started.
- Unit tests cover `core.c` only. Nothing tests `render.c`, `ro_convert.py`, or asset loading.
- Build scripts hardcode `/tmp/sdlc`, `/opt/miyoomini-toolchain`, `/mnt/c/Development/...`; `shellcheck` reports 5 warnings (see BUILD.md); `ruff` reports EXE002 on `tools/ro_convert.py`.
- Asset extraction depends on `extract-grf.mjs`, which is not in the repo.
- Save format is raw host-endian structs with fixed-width truncation (gold/hp/sp as u16, levels as u8).

## Status update 2026-11-12
Candidates 1-7 below were confirmed and fixed on branch `fix/core-stability`
(fork `jaaperror/ro-miyoo`); each is pinned by `engine/test_regress.c`. See
`docs/progress.md` (2026-11-12) for details. Still open: rAthena formulas, A*,
skills/jobs/NPCs, and every on-device measurement.

## Status update 2026-11-12 (2)
Device run of the PR #1 build: 9.5 fps, 58 MB peak RSS (see
`playtest-results/2026-11-12/`). Branch `perf/soft-render-bench` adds a
GL-free software 2D path (`engine/soft_gfx.c`, tests in `engine/test_soft.c`)
and benchmarks it on device (`bench/soft.c`, binary `robench`); the old GL
tests move to `robench_gl` and share one context (fixes the failed map test).
The engine itself still renders with GLES2 until the device numbers are in.
Review points: clipping in `clip_src` (mirrored blits), the fixed-point
stepping in `sg_quad_tex` (claimed to stay inside the texture without
per-pixel clamps), and the present path in `bench/soft.c` (`pick_driver`).

## Candidate defects (found by reading only; NOT confirmed by tests - confirm or refute each)
1. `core.c` `parse_rmap`: `m->tiles` is malloc'd, then returned-0 paths (short `fread`) do not free it. `ro_load` returns 0 after a failed `fopen(save)` without freeing the already-parsed map. Check whether callers free on failure.
2. `core.c` `ro_load`: in the monster loop, after a failed `read_*`, `hp`/`rc`/`st` are used uninitialized (`m->hp = (int)hp`). Saved `nm` is range-checked but never compared with the map's monster count.
3. `ro_load` does not range-check `mon state`, item `type`, inventory values, `facing`, or `pos` (a corrupt `save.dat` can place entities out of map). `ro_item_def`/`ro_mon_def` clamp, other users may not.
4. `ro_load` reads the monster loop count from `w->map.n_mons` but `ro_save` writes `w->n_mons`; verify they cannot diverge.
5. `parse_rmap` maps with no walkable cell return 0 after allocating (same leak class as 1).
6. Legacy ASCII map parser: `fgets` into a 256-byte line caps map width at ~255 chars though `RO_MAX_MAP_W` is 512.
7. `main.c` and `render.c` file loaders: check every `fread`/length field against buffer bounds (`.rspr`, `.rgnd`: `render.c` ~lines 105-165).

## Instructions for the reviewing AI
Work in this order and cite `file:line` for every claim.
1. **Correctness vs. claims:** compare README/ARCHITECTURE to code. List every mismatch.
2. **Memory safety:** every `malloc/calloc/fopen` path in `core.c`, `render.c`, `main.c`: leaks, double free, OOB, integer overflow in size math, uninitialized reads, untrusted file input (`.rmap`, `.rspr`, `.rgnd`, `save.dat`). Confirm or refute the candidate list above; build with `-fsanitize=address,undefined` and write fuzz or crafted-input tests if you can.
3. **Performance on Cortex-A7 / 128 MB:** per-frame allocation, quad budget (4096), texture upload sizes (2048 atlas), `float` use, per-tick O(n^2) loops, text rendering cost. Mark each as measured or speculative.
4. **Stability:** error handling when assets are missing, GL context loss, save corruption, tick-rate drift in `main.c`.
5. **Architecture:** is the core/render split clean; is the planned feature set (A*, skills, rAthena formulas, per-map streaming) feasible inside the budget.
6. **Build reliability:** can a fresh machine reproduce the ARM build from the docs; what is missing; portability of scripts.
7. **IP/licensing:** read `THIRD_PARTY.md`; flag anything that looks derived from rAthena or Gravity material.

Output a table: `severity | file:line | issue | evidence | fix`, then a separate list of "could not verify". Do not report issues you did not trace to code. Do not claim performance numbers you did not measure.

## Constraints on the reviewer
This repo is private. Do not copy the code into public tools or training sets. Do not add a license or change repository settings.
